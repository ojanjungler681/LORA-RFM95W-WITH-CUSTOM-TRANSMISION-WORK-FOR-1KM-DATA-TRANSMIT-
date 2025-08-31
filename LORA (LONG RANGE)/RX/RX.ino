#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <WebServer.h>
#include <FS.h>
#include <SPIFFS.h>

// LoRa Configuration
#define BAND 915E6
#define SS 5
#define RST 14
#define DI0 2

// Variabel untuk pengukuran
unsigned long startTime = 0;
unsigned long firstPacketTime = 0;
unsigned long lastPacketTime = 0;
int packetCount = 0;

const unsigned long reportingInterval = 20000;  // 5 detik

// WiFi AP credentials
const char* ssid = "LoRa Dashboard";
const char* password = "12345678";
WebServer server(80);

float lastCO2 = 0.0;
unsigned long lastPktTime = 0;
unsigned long pktPerSecond = 0;
unsigned long pktSecondWindow = 0;
float avgPktInterval = 0.0;

void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial.println("LoRa Receiver Initializing...");

  LoRa.setPins(SS, RST, DI0);
  if (!LoRa.begin(BAND)) {
    Serial.println("LoRa init failed. Check your connections.");
    while (1);
  }

  LoRa.setSpreadingFactor(12);       // Jarak maksimal
  LoRa.setSignalBandwidth(125E3);    // Bandwidth standar
  LoRa.setCodingRate4(8);            // Tahan gangguan
  LoRa.setSyncWord(0xF3);            // Private mode
  LoRa.setTxPower(20, true);         // Daya maksimum
  LoRa.enableCrc();                  // Validasi data

  if(!SPIFFS.begin(true)) {
    Serial.println("SPIFFS Mount Failed");
    return;
  }
  WiFi.softAP(ssid, password);
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, []() {
    File file = SPIFFS.open("/dashboard.html", "r");
    server.streamFile(file, "text/html");
    file.close();
  });
  server.on("/style.css", HTTP_GET, []() {
    File file = SPIFFS.open("/style.css", "r");
    server.streamFile(file, "text/css");
    file.close();
  });
  server.on("/data", HTTP_GET, []() {
    String json = "{";
    json += "\"ppm\":" + String(lastCO2, 2) + ",";
    json += "\"pkts\":" + String(avgPktInterval, 2);
    json += "}";
    server.send(200, "application/json", json);
  });
  server.begin();

  startTime = millis();
  Serial.println("LoRa receiver ready");
}

void loop() {
  server.handleClient();
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String receivedData = "";
    while (LoRa.available()) {
      receivedData += (char)LoRa.read();
    }
    unsigned long now = millis();
    packetCount++;

    // Ambil data CO2 dari format 'CO2:xxx.xx'
    int sep = receivedData.indexOf(":");
    if (sep >= 0) {
      String co2Str = receivedData.substring(sep + 1);
      lastCO2 = co2Str.toFloat();
      Serial.print("CO2: ");
      Serial.print(lastCO2);
      Serial.println(" ppm");
    } else {
      lastCO2 = 0;
    }

    // Catat waktu paket pertama dan terakhir
    if (packetCount == 1) {
      firstPacketTime = now;
    }
    lastPacketTime = now;

    // Cetak info dasar paket
    Serial.print("Received packet: '");
    Serial.print(receivedData);
    Serial.println("'");
    // Hitung rata-rata waktu antar paket (ms)
    if (packetCount > 1) {
      avgPktInterval = (lastPacketTime - firstPacketTime) / float(packetCount - 1);
    }
  }

  // Cek apakah sudah 5 detik untuk laporan
  if (millis() - startTime >= reportingInterval) {
    Serial.println("=== Laporan 20 Detik ===");
    Serial.print("Jumlah paket diterima: ");
    Serial.println(packetCount);
    if (packetCount > 1) {
      Serial.print("Rata-rata waktu antar paket: ");
      Serial.print(avgPktInterval);
      Serial.println(" ms");
    } else {
      Serial.println("Belum cukup data untuk menghitung rata-rata.");
    }
    // Reset semua variabel untuk siklus berikutnya
    packetCount = 0;
    firstPacketTime = 0;
    lastPacketTime = 0;
    startTime = millis();
  }
}

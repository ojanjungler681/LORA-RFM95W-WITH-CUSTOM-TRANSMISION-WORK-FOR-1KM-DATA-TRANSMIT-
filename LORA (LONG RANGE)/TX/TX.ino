#include <SPI.h>
#include <LoRa.h>

// Pin MQ135
#define MQ135_PIN 34
#define RL 20.0           // 20KΩ untuk power 5V
#define VREF 5.0          // Tegangan power MQ-135 (5V)
#define ADC_MAX 4095.0

// LoRa Configuration
#define BAND 915E6        // Sesuaikan dengan frekuensi negara Anda
#define SS 5              // GPIO5 - CS pin
#define RST 14            // GPIO14 - Reset pin
#define DI0 2             // GPIO2 - IRQ pin

float R0 = 10.0;          // Nilai default, akan dikalibrasi
bool calibrated = false;

// Fungsi untuk menghitung resistansi sensor
float calculateRs(int adc) {
  float voltage = (adc * VREF) / ADC_MAX;
  voltage = voltage * (3.3 / 5.0);  // Konversi ke 3.3V jika pakai voltage divider
  return ((VREF * RL) / voltage) - RL;
}

// Fungsi untuk menghitung CO2 ppm
float getCO2ppm(float ratio) {
  // Expanded range untuk low ppm
  if(ratio > 3.8) return 400;   // Batas bawah
  if(ratio < 0.8) return 5000;  // Batas atas
  
  // Rumus alternatif untuk sensitivitas rendah
  float ppm = 400 * pow(3.6/ratio, 3.2);
  return constrain(ppm, 400, 5000);
}

// Fungsi kalibrasi sensor
void calibrateR0() {
  Serial.println("Letakkan sensor di udara segar (outdoor) selama 10 menit...");
  delay(1000); // Tunggu 10 menit (600000 ms)
  float sum_rs = 0;
  int n = 500;
  float ratio_400ppm = 3.9; // Ubah sesuai hasil referensi, makin besar makin turun ppm
  for(int i=0; i<n; i++) {
    sum_rs += calculateRs(analogRead(MQ135_PIN));
    delay(20);
  }
  float avg_rs = sum_rs / n;
  R0 = avg_rs / ratio_400ppm;
  Serial.print("R0 baru = "); Serial.println(R0);
  Serial.print("ratio_400ppm yang digunakan: "); Serial.println(ratio_400ppm);
  if(R0 > 150 || R0 < 1) {
    Serial.println("ERROR: Nilai R0 tidak realistis!");
  }
}
void setup() {
  Serial.begin(115200);
  while (!Serial);
  
  Serial.println("LoRa Sender Initializing...");
  
  // Initialize LoRa
  LoRa.setPins(SS, RST, DI0);
  if (!LoRa.begin(BAND)) {
    Serial.println("LoRa init failed. Check your connections.");
    while (1);
  }
  
  // Set LoRa parameters (must match receiver)
LoRa.setSpreadingFactor(12);       // Jarak terjauh, tapi lambat
LoRa.setSignalBandwidth(125E3);    // Standar BW
LoRa.setCodingRate4(8);            // Tahan gangguan
LoRa.setSyncWord(0xF3);            // Private mode
LoRa.setTxPower(20, true);         // Power maksimum
LoRa.enableCrc();                  // Untuk validasi data
  
  // Kalibrasi sensor
  calibrateR0();
}

void loop() {
  // Baca sensor
  int adc = analogRead(MQ135_PIN);
  float RS = calculateRs(adc);
  float ratio = RS / R0;
  float co2ppm = getCO2ppm(ratio);

  // Tampilkan di serial monitor
  Serial.print("ADC = "); Serial.print(adc);
  Serial.print(" | RS = "); Serial.print(RS);
  Serial.print(" | R0 = "); Serial.print(R0);
  Serial.print(" | CO₂ = "); Serial.print(co2ppm);
  Serial.println(" ppm");
  
  // Kirim data via LoRa
  LoRa.beginPacket();
  LoRa.print("CO2:");
  LoRa.print(co2ppm);
  
  LoRa.endPacket();
  
  delay(1000); // Kirim data setiap 5 detik
}
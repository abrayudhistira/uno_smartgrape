#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SoftwareSerial.h>

// OLED setup
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Sensor & power
const int sensorPin = A0;
const int powerPin = 8; // switched VCC to sensor

// SoftwareSerial (UNO side)
const int SW_RX = 2; // UNO receives from ESP32 TX (GPIO17)
const int SW_TX = 3; // UNO transmits to ESP32 RX (GPIO16) -> use level shifter here
SoftwareSerial ss(SW_RX, SW_TX);
const long SS_BAUD = 9600;

// Relays (example)
const int RELAY1_PIN = 4;
const int RELAY2_PIN = 5;

// Timing
const unsigned long READ_INTERVAL = 2000UL;
unsigned long lastRead = 0;

// Current states
int lastHumidity = -1;
String settingsBuffer = ""; // buffer for incoming settings via ss
bool relay1State = false;
bool relay2State = false;

void setup() {
  // USB serial for debugging
  Serial.begin(115200);
  while (!Serial) {}

  // init OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED init failed"));
    // continue anyway
  } else {
    display.clearDisplay();
    display.display();
  }

  // Pins
  pinMode(powerPin, OUTPUT);
  digitalWrite(powerPin, LOW);

  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, HIGH); // ensure off (adjust if your relay is active LOW)
  digitalWrite(RELAY2_PIN, LOW);

  // SoftwareSerial to ESP32
  ss.begin(SS_BAUD);
  Serial.println(F("UNO: SoftwareSerial started on RX=2, TX=3"));
  delay(100);
  // show startup
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.println("UNO ready");
  display.display();
}

// void loop() {
//   unsigned long now = millis();

//   // 1) Ambil Data Sensor & Kirim ke ESP
//   if (now - lastRead >= READ_INTERVAL) {
//     lastRead = now;
//     int h = readSensor(); 
//     lastHumidity = h;

//     // PASTIKAN PAYLOAD TERISI
//     String dataKirim = String(h);
//     dataKirim += "\n"; 
    
//     // Gunakan fungsi kirim yang lebih stabil
//     ss.print(dataKirim); 
    
//     Serial.print("[UNO->ESP] Sent: "); 
//     Serial.println(h); // Log angka yang dikirim

//     displayValueOnOLED(h);
//   }

//   // 2) Baca Settings dari ESP
//   while (ss.available() > 0) {
//     char c = ss.read();
//     if (c == '\n') {
//       if (settingsBuffer.length() > 0) {
//         processSettingsLine(settingsBuffer);
//         settingsBuffer = "";
//       }
//     } else if (c != '\r') {
//       settingsBuffer += c;
//     }
//   }
// }
// Update pada loop() Arduino Uno
void loop() {
  unsigned long now = millis();

  // 1. Baca Sensor (Tetap 2 detik)
  if (now - lastRead >= 2000) {
    lastRead = now;
    int h = readSensor();
    ss.println(h); 
    lastHumidity = h; // Simpan ke variabel global agar OLED tidak 0
    Serial.print("[UNO->ESP] Sent: "); Serial.println(h);
    displayValueOnOLED(h);
  }

  // 2. Baca Settings dengan Buffer yang lebih aman
  while (ss.available() > 0) {
    char c = ss.read();
    
    // Proteksi: Jika karakter aneh atau buffer kepanjangan, reset.
    if (settingsBuffer.length() > 64) { 
      settingsBuffer = ""; 
    }

    if (c == '\n') {
      settingsBuffer.trim();
      if (settingsBuffer.length() > 0) {
        processSettingsLine(settingsBuffer);
      }
      settingsBuffer = ""; 
    } else {
      settingsBuffer += c;
    }
  }
}
// read sensor, toggling power pin to conserve power (same logic as your original)
int readSensor() {
  digitalWrite(powerPin, HIGH);
  delay(300); // wait sensor stable
  int raw = analogRead(sensorPin);
  digitalWrite(powerPin, LOW);
  // based on your original: more wet -> higher output -> you used 1023 - raw
  int humidity = 1023 - raw;
  Serial.print("[SENSOR] raw="); Serial.print(raw); Serial.print(" hum="); Serial.println(humidity);
  return humidity;
}

// send string to ESP (SoftwareSerial) byte-by-byte with tiny gap for reliability
void sendToESP(const String &txt) {
  for (size_t i=0;i<txt.length();++i) {
    ss.write((uint8_t)txt[i]);
    delayMicroseconds(200);
  }
  ss.flush();
}

// update OLED display
void displayValueOnOLED(int value) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.println("Nilai Kelembaban:");
  display.setTextSize(3);
  display.setCursor(0,16);
  display.println(value);
  display.setTextSize(1);
  display.setCursor(0, 56);
  display.print("Relay1: "); display.print(relay1State ? "ON" : "OFF");
  display.print("  Relay2: "); display.print(relay2State ? "ON" : "OFF");
  display.display();
}

// parse settings line such as "Valve=ON;Valve_Mode=Auto\n"
// void processSettingsLine(const String &line) {
//   Serial.print("[UNO<-ESP] Got settings: '"); Serial.print(line); Serial.println("'");
//   // split by ';'
//   int start = 0;
//   while (start < (int)line.length()) {
//     int sep = line.indexOf(';', start);
//     String pair;
//     if (sep == -1) {
//       pair = line.substring(start);
//       start = line.length();
//     } else {
//       pair = line.substring(start, sep);
//       start = sep + 1;
//     }
//     pair.trim();
//     if (pair.length() == 0) continue;
//     int eq = pair.indexOf('=');
//     if (eq == -1) continue;
//     String name = pair.substring(0, eq);
//     String value = pair.substring(eq+1);
//     name.trim(); value.trim();
//     Serial.print("[UNO] Setting: "); Serial.print(name); Serial.print(" -> "); Serial.println(value);

//     // map to relays: example mapping
//     if (name.equalsIgnoreCase("Valve")) {
//       if (value.equalsIgnoreCase("ON") || value == "1") {
//         digitalWrite(RELAY1_PIN, LOW); // adjust if relay active low
//         relay1State = true;
//       } else {
//         digitalWrite(RELAY1_PIN, HIGH);
//         relay1State = false;
//       }
//     } else if (name.equalsIgnoreCase("Valve_Mode")) {
//       // for example map Valve_Mode=Auto => control relay2
//       if (value.equalsIgnoreCase("Auto")) {
//         // we won't toggle here, just mark state or implement behaviour
//         // Example: set relay2 ON in Auto (change to suit your logic)
//         digitalWrite(RELAY2_PIN, HIGH);
//         relay2State = true;
//       } else {
//         digitalWrite(RELAY2_PIN, LOW);
//         relay2State = false;
//       }
//     }
//     // add other mapping as needed
//   }
//   // reflect updated states on OLED immediately
//   displayValueOnOLED(lastHumidity >= 0 ? lastHumidity : 0);
// }
void processSettingsLine(const String &line) {
  // Gunakan kata kunci yang sangat pendek untuk deteksi
  if (line.indexOf("Valve=ON") >= 0) {
      digitalWrite(RELAY1_PIN, LOW); // Nyalakan (Jika Active Low)
      relay1State = true;
  } 
  else if (line.indexOf("Valve=OFF") >= 0) {
      digitalWrite(RELAY1_PIN, HIGH); // Matikan (Jika Active Low)
      relay1State = false;
  }
  // Jangan panggil displayValueOnOLED di sini jika traffic data terlalu cepat
}

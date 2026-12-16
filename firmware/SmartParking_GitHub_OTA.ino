/*
 * Smart Parking System IoT (ESP32) — Pull-Based OTA via GitHub Releases
 *
 * Alur kerja OTA via GitHub:
 * 1. Developer push perubahan firmware + tag rilis (mis. v2.0.0) ke GitHub.
 * 2. GitHub Actions otomatis compile sketch menjadi .bin dan mengunggah ke GitHub Releases
 *    serta memperbarui file ota/version.json.
 * 3. ESP32 melakukan HTTPS GET ke raw.githubusercontent.com/.../ota/version.json.
 * 4. Jika version_code di GitHub > CURRENT_FW_CODE, ESP32 mengunduh .bin dari bin_url
 *    (mengikuti HTTP 302 redirect GitHub Releases) lalu auto-flash & reboot.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>

// ================= KONFIGURASI WIFI & GITHUB OTA =================
const char* WIFI_SSID     = "NAMA_WIFI_ANDA";
const char* WIFI_PASSWORD = "PASSWORD_WIFI_ANDA";

// Ganti OWNER dan REPO sesuai repositori GitHub Anda
#define GITHUB_OWNER  "akmalseptain"
#define GITHUB_REPO   "tugaskapita"
#define GITHUB_BRANCH "main"

// Versi firmware saat ini (naikkan menjadi "2.0.0" & code 2 untuk rilis v2.0.0)
#define CURRENT_FW_VERSION "1.0.0"
#define CURRENT_FW_CODE    1
#define ENABLE_FULL_SLOT_LOCK (CURRENT_FW_CODE >= 2)

// Interval cek OTA otomatis (ms) - default 60 detik
const unsigned long OTA_CHECK_INTERVAL_MS = 60000UL;
// ===============================================================

// Pin Definitions (sesuai Skematik KiCad & SmartParking_OTA.ino)
#define IR_SENSOR_ENTRY_VEHICLE_DETECT 35
#define LED_RED_1                      13
#define LED_GREEN_1                    12
#define BUZZER_1                       14
#define SERVO_1                        32
#define RFID_1_PIN_RST                 33
#define RFID_1_PIN_SS                  17

#define IR_SENSOR_EXIT_VEHICLE_DETECT  34
#define LED_RED_2                      0
#define LED_GREEN_2                    2
#define BUZZER_2                       15
#define SERVO_2                        4
#define RFID_2_PIN_RST                 16
#define RFID_2_PIN_SS                  5

#define SONAR_SENSOR_SLOT_1            27
#define SONAR_SENSOR_SLOT_2            26
#define SONAR_SENSOR_SLOT_3            25

#define I2C_ADDR 0x27

LiquidCrystal_I2C lcd(I2C_ADDR, 16, 2);
MFRC522 rfid1(RFID_1_PIN_SS, RFID_1_PIN_RST);
MFRC522 rfid2(RFID_2_PIN_SS, RFID_2_PIN_RST);
Servo servo1;
Servo servo2;

struct CardInfo {
  byte uid[4];
  const char* name;
};

CardInfo allowedCards[] = {
  {{0xD3, 0x2F, 0x75, 0x1E}, "Nowrin"},
  {{0xE3, 0x85, 0x7C, 0x1E}, "Aliya"},
  {{0x43, 0x17, 0x9C, 0xAA}, "Sanam"},
  {{0xF3, 0x09, 0xA4, 0x9A}, "Nowrin"},
  {{0x93, 0x66, 0x5F, 0xA6}, "Aliya"},
};

String githubOwner  = GITHUB_OWNER;
String githubRepo   = GITHUB_REPO;
String githubBranch = GITHUB_BRANCH;

bool slot1 = false;
bool slot2 = false;
bool slot3 = false;
unsigned long lastOtaCheck = 0;

String buildManifestUrl() {
  return "https://raw.githubusercontent.com/" + githubOwner + "/" + githubRepo + "/" + githubBranch + "/ota/version.json";
}

// Ekstrak nilai string sederhana dari JSON: "key": "value"
String extractJsonString(const String& json, const String& key) {
  String pattern = "\"" + key + "\"";
  int keyIdx = json.indexOf(pattern);
  if (keyIdx < 0) return "";
  int colonIdx = json.indexOf(':', keyIdx + pattern.length());
  if (colonIdx < 0) return "";
  int firstQuote = json.indexOf('"', colonIdx + 1);
  if (firstQuote < 0) return "";
  int secondQuote = json.indexOf('"', firstQuote + 1);
  if (secondQuote < 0) return "";
  return json.substring(firstQuote + 1, secondQuote);
}

// Ekstrak nilai integer sederhana dari JSON: "key": 2
int extractJsonInt(const String& json, const String& key) {
  String pattern = "\"" + key + "\"";
  int keyIdx = json.indexOf(pattern);
  if (keyIdx < 0) return -1;
  int colonIdx = json.indexOf(':', keyIdx + pattern.length());
  if (colonIdx < 0) return -1;
  int i = colonIdx + 1;
  while (i < (int)json.length() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) {
    i++;
  }
  String num = "";
  while (i < (int)json.length() && isDigit(json[i])) {
    num += json[i++];
  }
  return num.length() > 0 ? num.toInt() : -1;
}

void lcdShowTwoLines(const String& line1, const String& line2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(line2.substring(0, 16));
}

void beepTone(int pin, unsigned int freq, unsigned long durationMs, int count = 1) {
  for (int i = 0; i < count; i++) {
    tone(pin, freq, durationMs);
    delay(durationMs + 60);
  }
  noTone(pin);
}

bool isAllowedCard(byte* uid, byte uidSize, const char*& holderName) {
  if (uidSize < 4) return false;
  for (const auto& card : allowedCards) {
    if (memcmp(uid, card.uid, 4) == 0) {
      holderName = card.name;
      return true;
    }
  }
  return false;
}

bool isSlotOccupied(int trigPin) {
  pinMode(trigPin, OUTPUT);
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  pinMode(trigPin, INPUT);
  long duration = pulseIn(trigPin, HIGH, 25000);
  if (duration == 0) return false;
  float distanceCm = duration * 0.034f / 2.0f;
  return (distanceCm > 0.1f && distanceCm < 4.0f);
}

void showSlotStatus() {
  int freeCount = (!slot1) + (!slot2) + (!slot3);
  String l1 = String("FW:v") + CURRENT_FW_VERSION + (ENABLE_FULL_SLOT_LOCK ? " LOCK" : " BASE");
  String l2 = "Free:" + String(freeCount) + "/3 S:" + (slot1 ? "1" : "0") + (slot2 ? "1" : "0") + (slot3 ? "1" : "0");
  lcdShowTwoLines(l1, l2);
}

void checkGitHubOTA() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[OTA] WiFi belum terhubung, cek GitHub dilewati.");
    return;
  }
  if (githubOwner == "OWNER" || githubRepo == "REPO") {
    Serial.println("[OTA] Placeholder OWNER/REPO masih aktif. Ganti dengan repo GitHub Anda.");
    return;
  }

  String manifestUrl = buildManifestUrl();
  Serial.println("[OTA] Cek manifest GitHub: " + manifestUrl);
  lcdShowTwoLines("GitHub OTA Check", "Fetching JSON...");

  WiFiClientSecure client;
  // Untuk kemudahan demo/simulasi kampus. Produksi sebaiknya gunakan root CA GitHub.
  client.setInsecure();

  HTTPClient http;
  if (!http.begin(client, manifestUrl)) {
    Serial.println("[OTA] Gagal inisialisasi HTTPClient.");
    showSlotStatus();
    return;
  }

  int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    Serial.printf("[OTA] Gagal ambil version.json (HTTP %d)\n", httpCode);
    http.end();
    showSlotStatus();
    return;
  }

  String payload = http.getString();
  http.end();

  String remoteVersion = extractJsonString(payload, "version");
  int remoteCode       = extractJsonInt(payload, "version_code");
  String binUrl        = extractJsonString(payload, "bin_url");
  String notes         = extractJsonString(payload, "release_notes");

  Serial.printf("[OTA] Lokal: v%s (code %d) | GitHub: v%s (code %d)\n",
                CURRENT_FW_VERSION, CURRENT_FW_CODE, remoteVersion.c_str(), remoteCode);

  if (remoteCode > 0 && remoteCode != CURRENT_FW_CODE && binUrl.length() > 0) {
    bool isRollback = (remoteCode < CURRENT_FW_CODE);
    Serial.println(String(isRollback ? "[OTA] Rollback terdeteksi! Catatan: " : "[OTA] Update baru ditemukan! Catatan: ") + notes);
    Serial.println("[OTA] Mengunduh binary dari: " + binUrl);
    lcdShowTwoLines((isRollback ? "Rollback v" : "OTA v") + remoteVersion, "Downloading .bin");

    // GitHub Releases mengembalikan HTTP 302 redirect ke CDN GitHub
    httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    t_httpUpdate_return ret = httpUpdate.update(client, binUrl);

    switch (ret) {
      case HTTP_UPDATE_FAILED:
        Serial.printf("[OTA] Update gagal (%d): %s\n",
                      httpUpdate.getLastError(),
                      httpUpdate.getLastErrorString().c_str());
        lcdShowTwoLines("OTA Failed!", httpUpdate.getLastErrorString());
        delay(2000);
        break;
      case HTTP_UPDATE_NO_UPDATES:
        Serial.println("[OTA] Tidak ada update.");
        break;
      case HTTP_UPDATE_OK:
        Serial.println("[OTA] Update sukses! ESP32 akan reboot...");
        break;
    }
  } else {
    Serial.println("[OTA] Firmware sudah versi terbaru.");
  }

  showSlotStatus();
}

void handleEntryGate() {
  if (digitalRead(IR_SENSOR_ENTRY_VEHICLE_DETECT) != LOW) return;
  if (!rfid1.PICC_IsNewCardPresent() || !rfid1.PICC_ReadCardSerial()) return;

  const char* holderName = nullptr;
  bool allowed = isAllowedCard(rfid1.uid.uidByte, rfid1.uid.size, holderName);
  rfid1.PICC_HaltA();
  rfid1.PCD_StopCrypto1();

  if (!allowed) {
    digitalWrite(LED_RED_1, HIGH);
    lcdShowTwoLines("Access Denied!", "Invalid Card");
    beepTone(BUZZER_1, 400, 120, 2);
    delay(1200);
    digitalWrite(LED_RED_1, LOW);
    showSlotStatus();
    return;
  }

  bool allFull = slot1 && slot2 && slot3;
  if (ENABLE_FULL_SLOT_LOCK && allFull) {
    digitalWrite(LED_RED_1, HIGH);
    lcdShowTwoLines("Parking Full!", "v2.0 Gate Locked");
    beepTone(BUZZER_1, 500, 200, 2);
    delay(1400);
    digitalWrite(LED_RED_1, LOW);
    showSlotStatus();
    return;
  }

  digitalWrite(LED_GREEN_1, HIGH);
  lcdShowTwoLines("Access Granted", String("Welcome ") + holderName);
  beepTone(BUZZER_1, 1400, 100, 2);
  servo1.write(90);
  delay(2500);
  servo1.write(0);
  digitalWrite(LED_GREEN_1, LOW);
  showSlotStatus();
}

void handleExitGate() {
  if (digitalRead(IR_SENSOR_EXIT_VEHICLE_DETECT) != LOW) return;
  if (!rfid2.PICC_IsNewCardPresent() || !rfid2.PICC_ReadCardSerial()) return;

  const char* holderName = nullptr;
  bool allowed = isAllowedCard(rfid2.uid.uidByte, rfid2.uid.size, holderName);
  rfid2.PICC_HaltA();
  rfid2.PCD_StopCrypto1();

  if (!allowed) {
    digitalWrite(LED_RED_2, HIGH);
    beepTone(BUZZER_2, 400, 120, 2);
    delay(800);
    digitalWrite(LED_RED_2, LOW);
    return;
  }

  digitalWrite(LED_GREEN_2, HIGH);
  lcdShowTwoLines("Exit Gate Open", String("Bye ") + holderName);
  beepTone(BUZZER_2, 1400, 100, 2);
  servo2.write(90);
  delay(2500);
  servo2.write(0);
  digitalWrite(LED_GREEN_2, LOW);
  showSlotStatus();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcdShowTwoLines("Smart Parking", String("FW v") + CURRENT_FW_VERSION);
  delay(1500);

  pinMode(IR_SENSOR_ENTRY_VEHICLE_DETECT, INPUT_PULLUP);
  pinMode(IR_SENSOR_EXIT_VEHICLE_DETECT, INPUT_PULLUP);
  pinMode(LED_RED_1, OUTPUT);
  pinMode(LED_GREEN_1, OUTPUT);
  pinMode(BUZZER_1, OUTPUT);
  pinMode(LED_RED_2, OUTPUT);
  pinMode(LED_GREEN_2, OUTPUT);
  pinMode(BUZZER_2, OUTPUT);

  servo1.attach(SERVO_1);
  servo2.attach(SERVO_2);
  servo1.write(0);
  servo2.write(0);

  SPI.begin();
  rfid1.PCD_Init();
  rfid2.PCD_Init();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lcdShowTwoLines("Connecting WiFi", WIFI_SSID);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 10000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[WIFI] Connected IP: " + WiFi.localIP().toString());
    checkGitHubOTA();
  } else {
    Serial.println("[WIFI] Timeout, berjalan dalam mode offline.");
  }

  lastOtaCheck = millis();
  showSlotStatus();
}

void loop() {
  // Perintah Serial untuk demo manual: ketik CHECK_OTA
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.equalsIgnoreCase("CHECK_OTA")) {
      checkGitHubOTA();
    }
  }

  // Polling berkala ke GitHub
  if (millis() - lastOtaCheck >= OTA_CHECK_INTERVAL_MS) {
    lastOtaCheck = millis();
    checkGitHubOTA();
  }

  // Update sensor slot parkir
  bool s1 = isSlotOccupied(SONAR_SENSOR_SLOT_1);
  bool s2 = isSlotOccupied(SONAR_SENSOR_SLOT_2);
  bool s3 = isSlotOccupied(SONAR_SENSOR_SLOT_3);
  if (s1 != slot1 || s2 != slot2 || s3 != slot3) {
    slot1 = s1;
    slot2 = s2;
    slot3 = s3;
    showSlotStatus();
  }

  handleEntryGate();
  handleExitGate();
  delay(50);
}

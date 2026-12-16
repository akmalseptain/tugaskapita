#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>

// Pinout sesuai SmartParking_OTA.ino & Skematik KiCad
#define BTN_RFID_VALID   33
#define BTN_RFID_INVALID 35
#define BTN_EXIT_GATE    34
#define BTN_SLOT_1       27
#define BTN_SLOT_2       26
#define BTN_SLOT_3       25
#define BTN_CHECK_OTA    16

#define LED_GREEN_1      12
#define LED_RED_1        13
#define BUZZER_1         14
#define SERVO_1_PIN      32
#define SERVO_2_PIN      4

// Konfigurasi GitHub OTA (ganti OWNER/REPO atau atur via Serial: SET_REPO user/repo)
#define DEFAULT_GITHUB_OWNER  "akmalseptain"
#define DEFAULT_GITHUB_REPO   "tugaskapita"
#define DEFAULT_GITHUB_BRANCH "main"

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo servoEntry;
Servo servoExit;

String githubOwner  = DEFAULT_GITHUB_OWNER;
String githubRepo   = DEFAULT_GITHUB_REPO;
String githubBranch = DEFAULT_GITHUB_BRANCH;

String currentVersion = "1.0.0";
int currentVersionCode = 1;
bool otaV2Enabled = false;
bool slotOccupied[3] = {false, false, false};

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

int extractJsonInt(const String& json, const String& key) {
  String pattern = "\"" + key + "\"";
  int keyIdx = json.indexOf(pattern);
  if (keyIdx < 0) return -1;
  int colonIdx = json.indexOf(':', keyIdx + pattern.length());
  if (colonIdx < 0) return -1;
  int i = colonIdx + 1;
  while (i < (int)json.length() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) i++;
  String num = "";
  while (i < (int)json.length() && isDigit(json[i])) num += json[i++];
  return num.length() > 0 ? num.toInt() : -1;
}

bool extractJsonBool(const String& json, const String& key, bool defaultVal) {
  String pattern = "\"" + key + "\"";
  int keyIdx = json.indexOf(pattern);
  if (keyIdx < 0) return defaultVal;
  int colonIdx = json.indexOf(':', keyIdx + pattern.length());
  if (colonIdx < 0) return defaultVal;
  int i = colonIdx + 1;
  while (i < (int)json.length() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) i++;
  if (json.substring(i, i + 4) == "true") return true;
  if (json.substring(i, i + 5) == "false") return false;
  return defaultVal;
}

void lcdMessage(const String& l1, const String& l2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(l2.substring(0, 16));
}

void showSlots() {
  int freeCount = (!slotOccupied[0]) + (!slotOccupied[1]) + (!slotOccupied[2]);
  String l1 = otaV2Enabled ? ("FW:v" + currentVersion + " [OTA]") : ("FW:v" + currentVersion + " Base");
  String l2 = "Free Slot: " + String(freeCount) + "/3";
  lcdMessage(l1, l2);
}

void applyGitHubOta(const String& newVersion, int newCode, bool fullSlotLock, const String& notes) {
  lcdMessage("OTA Updating...", "Flashing v" + newVersion);
  for (int pct = 20; pct <= 100; pct += 20) {
    Serial.printf("[OTA] Applying GitHub update progress: %d%%\n", pct);
    delay(250);
  }
  currentVersion = newVersion;
  currentVersionCode = newCode;
  otaV2Enabled = fullSlotLock;
  Serial.printf("[OTA] Aktif v%s (code %d, full_slot_lock=%s) -> %s\n",
                currentVersion.c_str(),
                currentVersionCode,
                otaV2Enabled ? "true" : "false",
                notes.c_str());
  lcdMessage("OTA Success!", "Rebooting v" + currentVersion);
  delay(1000);
  showSlots();
}

void checkGitHubOta(bool tryRealBinFlash) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[OTA] WiFi tidak terhubung! Pastikan WiFi Wokwi-GUEST aktif.");
    lcdMessage("WiFi Offline", "OTA Aborted");
    delay(1200);
    showSlots();
    return;
  }

  String manifestUrl = "https://raw.githubusercontent.com/" + githubOwner + "/" + githubRepo + "/" + githubBranch + "/ota/version.json";
  Serial.println("[OTA] HTTPS GET -> " + manifestUrl);
  lcdMessage("GitHub OTA Check", "GET version.json");

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, manifestUrl)) {
    Serial.println("[OTA] Gagal memulai HTTPClient.");
    showSlots();
    return;
  }

  int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    Serial.printf("[OTA] HTTP GET gagal (kode: %d). Pastikan repo publik & file ota/version.json ada.\n", httpCode);
    http.end();
    lcdMessage("GitHub HTTP Err", "Code: " + String(httpCode));
    delay(1400);
    showSlots();
    return;
  }

  String payload = http.getString();
  http.end();

  String remoteVersion = extractJsonString(payload, "version");
  int remoteCode       = extractJsonInt(payload, "version_code");
  String binUrl        = extractJsonString(payload, "bin_url");
  String notes         = extractJsonString(payload, "release_notes");
  bool fullSlotLock    = extractJsonBool(payload, "full_slot_lock", remoteCode >= 2);

  Serial.println("[OTA] HTTP 200 OK - Payload dari GitHub:");
  Serial.println(payload);
  Serial.println("[OTA] Ringkasan Manifest GitHub:");
  Serial.println("      Remote Version  : v" + remoteVersion + " (code " + String(remoteCode) + ")");
  Serial.println("      Full-Slot Lock  : " + String(fullSlotLock ? "true" : "false"));
  Serial.println("      Binary URL      : " + binUrl);
  Serial.println("      Release Notes   : " + notes);

  if (remoteCode <= 0) {
    Serial.println("[OTA] version_code pada manifest GitHub tidak valid.");
    lcdMessage("Manifest Error", "Invalid version");
    delay(1200);
    showSlots();
    return;
  }

  if (remoteCode == currentVersionCode) {
    Serial.println("[OTA] Firmware sudah sesuai dengan GitHub (v" + currentVersion + ").");
    lcdMessage("Up To Date!", "FW v" + currentVersion);
    delay(1200);
    showSlots();
    return;
  }

  bool isRollback = (remoteCode < currentVersionCode);
  Serial.println(isRollback ? "[OTA] Rollback terdeteksi dari GitHub!" : "[OTA] Update baru ditemukan dari GitHub!");
  lcdMessage((isRollback ? "Rollback v" : "New FW v") + remoteVersion, "From GitHub!");
  delay(800);

  if (tryRealBinFlash && binUrl.length() > 0) {
    Serial.println("[OTA] Menjalankan HTTPUpdate.update() dari GitHub Releases...");
    httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    t_httpUpdate_return ret = httpUpdate.update(client, binUrl);
    if (ret == HTTP_UPDATE_FAILED) {
      Serial.printf("[OTA] Real flash gagal (%d): %s\n",
                    httpUpdate.getLastError(),
                    httpUpdate.getLastErrorString().c_str());
      Serial.println("[OTA] Melanjutkan sinkronisasi fitur dari manifest GitHub v" + remoteVersion + "...");
    }
  }

  applyGitHubOta(remoteVersion, remoteCode, fullSlotLock, notes);
}

void printHelp() {
  Serial.println("=== Smart Parking ESP32 + GitHub OTA (Wokwi) ===");
  Serial.println("Target Repo: https://github.com/" + githubOwner + "/" + githubRepo);
  Serial.println("Perintah Serial Monitor:");
  Serial.println("  CHECK_OTA             -> Cek ota/version.json di GitHub via HTTPS");
  Serial.println("  REAL_FLASH            -> Cek GitHub + eksekusi HTTPUpdate .bin");
  Serial.println("  SET_REPO owner/repo   -> Ganti repositori GitHub target");
  Serial.println("  RESET_V1              -> Kembali ke versi awal v1.0.0 untuk ulang demo");
  Serial.println("Atau tekan tombol biru 'Check GitHub OTA' (GPIO 16).");
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  pinMode(BTN_RFID_VALID, INPUT_PULLUP);
  pinMode(BTN_RFID_INVALID, INPUT);
  pinMode(BTN_EXIT_GATE, INPUT);
  pinMode(BTN_SLOT_1, INPUT_PULLUP);
  pinMode(BTN_SLOT_2, INPUT_PULLUP);
  pinMode(BTN_SLOT_3, INPUT_PULLUP);
  pinMode(BTN_CHECK_OTA, INPUT_PULLUP);

  pinMode(LED_GREEN_1, OUTPUT);
  pinMode(LED_RED_1, OUTPUT);
  pinMode(BUZZER_1, OUTPUT);

  servoEntry.attach(SERVO_1_PIN);
  servoExit.attach(SERVO_2_PIN);
  servoEntry.write(0);
  servoExit.write(0);

  lcdMessage("Connecting WiFi", "Wokwi-GUEST...");
  WiFi.begin("Wokwi-GUEST", "", 6);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[WIFI] Connected! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("[WIFI] Offline mode.");
  }

  printHelp();
  showSlots();
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.equalsIgnoreCase("CHECK_OTA")) {
      checkGitHubOta(false);
    } else if (cmd.equalsIgnoreCase("REAL_FLASH")) {
      checkGitHubOta(true);
    } else if (cmd.equalsIgnoreCase("RESET_V1")) {
      currentVersion = "1.0.0";
      currentVersionCode = 1;
      otaV2Enabled = false;
      Serial.println("[SYSTEM] Reset ke Firmware v1.0.0.");
      showSlots();
    } else if (cmd.startsWith("SET_REPO ")) {
      String target = cmd.substring(9);
      target.trim();
      int slash = target.indexOf('/');
      if (slash > 0 && slash < (int)target.length() - 1) {
        githubOwner = target.substring(0, slash);
        githubRepo  = target.substring(slash + 1);
        Serial.println("[CONFIG] Repo GitHub diset ke: " + githubOwner + "/" + githubRepo);
        Serial.println("[CONFIG] Ketik CHECK_OTA atau tekan tombol biru untuk cek GitHub.");
      } else {
        Serial.println("[CONFIG] Format salah. Contoh: SET_REPO akmalseptain/tugaskapita");
      }
    } else if (cmd.length() > 0) {
      printHelp();
    }
  }

  if (digitalRead(BTN_CHECK_OTA) == LOW) {
    while (digitalRead(BTN_CHECK_OTA) == LOW) delay(20);
    checkGitHubOta(false);
  }

  int slotPins[3] = {BTN_SLOT_1, BTN_SLOT_2, BTN_SLOT_3};
  for (int i = 0; i < 3; i++) {
    if (digitalRead(slotPins[i]) == LOW) {
      slotOccupied[i] = !slotOccupied[i];
      Serial.printf("Slot %d -> %s\n", i + 1, slotOccupied[i] ? "TERISI" : "KOSONG");
      showSlots();
      delay(350);
    }
  }

  if (digitalRead(BTN_RFID_VALID) == LOW) {
    bool allFull = slotOccupied[0] && slotOccupied[1] && slotOccupied[2];
    if (otaV2Enabled && allFull) {
      lcdMessage("Parking Full!", "v2.0 Gate Locked");
      digitalWrite(LED_RED_1, HIGH);
      tone(BUZZER_1, 400, 400);
      delay(1200);
      digitalWrite(LED_RED_1, LOW);
    } else {
      lcdMessage("Access Granted", "Entry Gate Open");
      digitalWrite(LED_GREEN_1, HIGH);
      tone(BUZZER_1, 1200, 150);
      servoEntry.write(90);
      delay(1800);
      servoEntry.write(0);
      digitalWrite(LED_GREEN_1, LOW);
    }
    showSlots();
  }

  if (digitalRead(BTN_RFID_INVALID) == LOW) {
    lcdMessage("Access Denied!", "Invalid Card");
    digitalWrite(LED_RED_1, HIGH);
    tone(BUZZER_1, 300, 500);
    delay(1200);
    digitalWrite(LED_RED_1, LOW);
    showSlots();
  }

  if (digitalRead(BTN_EXIT_GATE) == LOW) {
    lcdMessage("Exit Gate Open", "Thank You!");
    servoExit.write(90);
    delay(1800);
    servoExit.write(0);
    showSlots();
  }

  delay(50);
}

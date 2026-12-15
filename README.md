# Smart Parking System IoT (ESP32 + OTA)

Sistem parkir pintar berbasis **ESP32 DevKit V1** dengan Dual RFID MFRC522, sensor slot parkir, palang servo, LCD 16×2 I2C, dan pembaruan firmware nirkabel **Over-The-Air (OTA)** menggunakan `AsyncElegantOTA`.

---

## Mengapa Berkelanjutan & Wajib OTA?
* **Multi-Node di Lapangan:** Gerbang masuk/keluar dan sensor slot terpasang permanen di area parkir (tidak praktis dihubungkan kabel USB satu per satu).
* **Aturan Dinamis:** Tarif, *whitelist* kartu RFID, dan logika *full-slot lock* terus berubah setelah alat dipasang.
* **Evolusi Firmware:** `v1.0` (RFID & monitoring dasar) → `v2.0` via OTA (*Full-Slot Lock*) → `v3.0` via OTA (MQTT Cloud & QRIS).

---

## Referensi Jurnal
1. **Cyberpark: An-IoT based Automated Parking Management and Monitoring System using RFID and ESP32** (*Journal of Computing Research and Innovation*, 2025) — [ResearchGate](https://www.researchgate.net/publication/402923837_Cyberpark_An-IoT_based_Automated_Parking_Management_and_Monitoring_System_using_RFID_and_ESP32)
2. **Program Modification On The NodeMCU Using The Over The Air (OTA) Method** (*TELECTRICAL*, 2024) — [PDF](https://jurnal.untan.ac.id/index.php/TELECTRICAL/article/view/84927/pdf)

---

## Skematik & Simulasi

### 1. Skematik KiCad (Fedora Linux)
File: [`hardware/kicad/SmartParking_ESP32_OTA.kicad_pro`](hardware/kicad/SmartParking_ESP32_OTA.kicad_pro)

![Skematik KiCad](docs/images/kicad_schematic.png)

### 2. Simulasi Proteus 8 Professional
File:
* Skematik lengkap ESP32 (referensi GitHub [Muhaiminul-Hasan/RFID-based-Smart-Parking-System-using-ESP32](https://github.com/Muhaiminul-Hasan/RFID-based-Smart-Parking-System-using-ESP32)): [`hardware/proteus/SPS_circuit_diagram.pdsprj`](hardware/proteus/SPS_circuit_diagram.pdsprj)
* Simulasi live **gabungan LCD I2C 16×2 (`JHD-2X16-I2C`) + Servo PWM (`MOTOR-PWMSERVO`) + LED Indikator** dalam satu skematik: [`hardware/proteus/SmartParking_Proteus_Combined.pdsprj`](hardware/proteus/SmartParking_Proteus_Combined.pdsprj) (kode sumber: [`hardware/proteus/SmartParking_Combined.c`](hardware/proteus/SmartParking_Combined.c))
* **Dokumentasi Lengkap Simulasi Gabungan (Pemetaan Pin, 6 Tahap Alur, & Kompilasi Ulang):** [`docs/DOKUMENTASI_PROTEUS_COMBINED.md`](docs/DOKUMENTASI_PROTEUS_COMBINED.md)

![Simulasi Live Gabungan Proteus 8 (LCD I2C + Servo + LED)](docs/images/proteus_live_simulation.png)

> **Catatan Teknis ESP32 vs ATmega328P di Proteus 8:**
> Proteus 8 Professional (`8.13`) belum memiliki model simulator CPU VSM untuk mikrokontroler **ESP32 (Xtensa LX6)**, sehingga simbol `ESP32 WROOM` pada skematik asli hanya berfungsi sebagai simbol skematik/PCB. Agar periferal (`JHD-2X16-I2C`, `MOTOR-PWMSERVO`, dan LED indikator) dapat disimulasikan secara nyata (*live*) di Proteus, digunakan mikrokontroler **ATmega328P (`AVR2.DLL`, 16 MHz)** sebagai *proxy* penggerak yang menjalankan alur logika RFID (`Nowrin` / `Aliya` / `Sanam`), manajemen slot parkir, LCD I2C, dan kontrol PWM palang gerbang. Untuk eksekusi firmware **ESP32 asli**, gunakan simulasi Wokwi di bawah ini.

### 3. Simulasi Live ESP32 Asli + GitHub OTA di Wokwi (`wokwi.com`)
File: [`simulation/wokwi/`](simulation/wokwi/) (`diagram.json`, `sketch.ino`, `libraries.txt`)
* Mendukung **cek manifest OTA langsung dari GitHub (`ota/version.json`)** melalui Wi-Fi `Wokwi-GUEST`, tombol **Check GitHub OTA (GPIO 16)**, serta perintah Serial Monitor `SET_REPO owner/repo` dan `CHECK_OTA`.

![Simulasi Wokwi Berjalan](docs/images/wokwi_simulation_running.png)

### 3b. Simulasi Pull-Based OTA via GitHub (GitHub Actions + Releases + Web Simulator)
* **Manifest Versi OTA:** [`ota/version.json`](ota/version.json)
* **Firmware ESP32 GitHub OTA (`WiFiClientSecure` + `HTTPUpdate`):** [`firmware/SmartParking_GitHub_OTA.ino`](firmware/SmartParking_GitHub_OTA.ino)
* **Workflow CI/CD Auto-Build `.bin` & Release:** [`.github/workflows/ota-firmware-release.yml`](.github/workflows/ota-firmware-release.yml)
* **Live Web Simulator GitHub OTA:** [`simulation/live_simulator/index.html`](simulation/live_simulator/index.html)
* **Panduan Lengkap Simulasi OTA via GitHub:** [`docs/DOKUMENTASI_OTA_GITHUB.md`](docs/DOKUMENTASI_OTA_GITHUB.md)

### 4. Pinout ESP32

| Subsistem | Komponen | Pin GPIO ESP32 |
| :--- | :--- | :--- |
| **SPI Bus** | MFRC522 MOSI / MISO / SCK | `23`, `19`, `18` |
| **I2C Bus** | LCD 16×2 I2C (`0x27`) | `21` (SDA), `22` (SCL) |
| **Entry Gate** | RFID 1 (`SS`/`RST`), IR, Servo 1, LED, Buzzer | `17`, `33`, `35`, `32`, `12`, `13`, `14` |
| **Exit Gate** | RFID 2 (`SS`/`RST`), IR, Servo 2, LED, Buzzer | `5`, `16`, `34`, `4`, `2`, `0`, `15` |
| **Parking Slots** | Sensor Slot 1, 2, 3 | `27`, `26`, `25` |

---

## Dokumentasi Foto, Video & Presentasi

| Perakitan & Wiring | Prototipe Final |
| :---: | :---: |
| ![Wiring](docs/images/hardware_wiring.jpg) | ![Final](docs/images/hardware_final_1.jpg) |

* **Video Simulasi Live Proteus 8 (LCD I2C + Servo + Skematik):** [`video_proteus_combined/SmartParking_Proteus_Combined_Simulation.mp4`](video_proteus_combined/SmartParking_Proteus_Combined_Simulation.mp4)
* **Video Rekaman Layar Wokwi OTA via GitHub (v1.0.0 → v2.0.0):** [`docs/video/SmartParking_Wokwi_GitHub_OTA_Tutorial.mp4`](docs/video/SmartParking_Wokwi_GitHub_OTA_Tutorial.mp4)
* **Video Simulasi Asli Wokwi (ESP32):** [`docs/video/SmartParking_Wokwi_Real_Simulation.mp4`](docs/video/SmartParking_Wokwi_Real_Simulation.mp4)
* **Video Demo OTA:** [`docs/video/SmartParking_OTA_Live_Simulation_Demo.mp4`](docs/video/SmartParking_OTA_Live_Simulation_Demo.mp4)
Presentasi:** [`presentation/SmartParking_IoT_OTA_Canva_Interactive.pptx`](presentation/SmartParking_IoT_OTA_Canva_Interactive.pptx)
* **Presentasi Web:** [`presentation/index.html`](presentation/index.html)

---

## Langkah-Langkah Menjalankan Proyek

### A. Simulasi di Proteus 8 Professional
1. Buka **Proteus 8 Professional**.
2. Untuk melihat skematik lengkap ESP32 + RFID RC522 + 3× HC-SR04 + IR + Servo + LCD I2C, buka [`hardware/proteus/SPS_circuit_diagram.pdsprj`](hardware/proteus/SPS_circuit_diagram.pdsprj) lalu tekan **F12** / klik **Play**.
3. Untuk menjalankan simulasi live gabungan **LCD I2C (`JHD-2X16-I2C`) + Servo Gerbang (`MOTOR-PWMSERVO`, `-90° ↔ +90°`) + LED Indikator** sekaligus dalam satu rancangan (`Slots Free: 3/3` → `IR Entry: Car In` → `Welcome Nowrin! / Access Granted!` → `Gate Open: +90` → `RFID: Unknown / Access Denied!` → `Exit: Nowrin`), buka [`hardware/proteus/SmartParking_Proteus_Combined.pdsprj`](hardware/proteus/SmartParking_Proteus_Combined.pdsprj) lalu tekan **F12** / klik **Play**.

### B. Simulasi ESP32 Asli di Wokwi
1. Masuk ke folder [`simulation/wokwi/`](simulation/wokwi/) (`diagram.json`, `sketch.ino`, `libraries.txt`).
2. Buka [wokwi.com](https://wokwi.com) atau gunakan ekstensi **Wokwi Simulator** di VS Code pada `wokwi.toml`.
3. Jalankan simulasi untuk menguji kode ESP32 secara penuh beserta WiFi/OTA.

### C. Upload & Update Firmware OTA pada Hardware ESP32 Asli
1. Buka [`firmware/SmartParking_OTA.ino`](firmware/SmartParking_OTA.ino) di Arduino IDE, sesuaikan kredensial WiFi (`ssid`, `password`), lalu unggah versi awal (`v1.0`) ke **ESP32 DevKit V1** melalui kabel USB.
2. Catat alamat IP ESP32 yang tampil di Serial Monitor (`115200 baud`).
3. Saat ingin memperbarui firmware tanpa kabel USB, ubah kode lalu pilih **Sketch → Export Compiled Binary** untuk menghasilkan file `.bin`.
4. Buka `http://<IP-ESP32>/update` di browser, unggah file `.bin` baru, dan ESP32 akan *reboot* otomatis ke versi terbaru.

### D. Push Perubahan ke GitHub
```bash
git status
git add .
git commit -m "Update simulasi live Proteus 8, video dokumentasi MP4, dan panduan README"
git push -u origin main
```

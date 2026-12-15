# Dokumentasi Simulasi OTA via GitHub (ESP32 Smart Parking)

Dokumen ini menjelaskan arsitektur, file konfigurasi, dan cara menjalankan **simulasi Over-The-Air (OTA) Firmware Update via GitHub** pada proyek **Smart Parking System IoT (ESP32)**.

---

## 1. Perbandingan dengan Proteus 8 (Peran Tiap Simulator)

Agar pembagian simulasi jelas saat presentasi ke dosen:

| Platform | Fungsi Utama | Bisa OTA via GitHub? | Alasan Teknis |
| :--- | :--- | :---: | :--- |
| **Proteus 8 Professional** | Simulasi skematik rangkaian, LCD I2C, Servo PWM, LED | **Tidak** | Proteus `8.13` tidak memiliki model CPU VSM ESP32/Wi-Fi (hanya *proxy* ATmega328P *offline* tanpa stack TCP/IP & HTTPS). |
| **Wokwi Simulator** | Simulasi firmware **ESP32 asli + Wi-Fi (`Wokwi-GUEST`)** | **Ya** | Wokwi menyediakan *virtual Wi-Fi gateway* ke internet sehingga ESP32 virtual bisa melakukan `HTTPS GET` langsung ke `raw.githubusercontent.com` / GitHub Releases. |
| **Live Web Simulator** | Visualisasi alur GitHub CI/CD → OTA → perilaku hardware | **Ya** | Browser memvisualisasikan 5 tahap pipeline GitHub OTA dan bisa `fetch()` langsung ke `ota/version.json` & GitHub Releases API repo Anda. |
| **Hardware ESP32 Asli** | Eksekusi nyata `HTTPUpdate` dari GitHub Releases | **Ya** | Menggunakan `firmware/SmartParking_GitHub_OTA.ino` (`WiFiClientSecure` + `HTTPUpdate`). |

> **Kesimpulan untuk Proteus:** File Proteus ([`hardware/proteus/SmartParking_Proteus_Combined.pdsprj`](../hardware/proteus/SmartParking_Proteus_Combined.pdsprj)) **tidak perlu** dipaksakan terhubung ke GitHub. Proteus tetap dipakai untuk validasi kelistrikan & aktuator, sedangkan **simulasi OTA via GitHub** didemonstrasikan melalui **GitHub Actions/Releases + Wokwi + Live Web Simulator**.

---

## 2. Arsitektur Pull-Based OTA via GitHub

1. **Developer Push / Rilis Tag (`v2.0.0`)** ke repositori GitHub.
2. **GitHub Actions** ([`.github/workflows/ota-firmware-release.yml`](../.github/workflows/ota-firmware-release.yml)) otomatis:
   - Menginstal `arduino-cli` + board core `esp32:esp32` + library (`LiquidCrystal I2C`, `ESP32Servo`, `MFRC522`).
   - Mengompilasi [`firmware/SmartParking_GitHub_OTA.ino`](../firmware/SmartParking_GitHub_OTA.ino) menjadi `SmartParking_GitHub_OTA.ino.bin`.
   - Memperbarui manifest [`ota/version.json`](../ota/version.json) dan mempublikasikan **GitHub Release** beserta aset `.bin`.
3. **ESP32 / Simulator Wokwi** melakukan `HTTPS GET` ke:
   `https://raw.githubusercontent.com/<OWNER>/<REPO>/main/ota/version.json`
4. Jika `version_code` di GitHub lebih tinggi dari versi lokal (`v1.0.0` → `v2.0.0`), ESP32 mengunduh `.bin` dari `bin_url` (mengikuti *HTTP 302 redirect* GitHub Releases) dan me-reboot ke firmware terbaru (**Full-Slot Lock aktif**).

---

## 3. Langkah Setup di GitHub

1. **Buat repositori publik di GitHub** (misalnya `akmal/smart-parking-ota`) dan *push* seluruh isi proyek ini:
   ```bash
   git init
   git add .
   git commit -m "Setup Smart Parking ESP32 dengan simulasi OTA via GitHub"
   git branch -M main
   git remote add origin https://github.com/OWNER/REPO.git
   git push -u origin main
   ```
   *(Ganti `OWNER/REPO` dengan username dan nama repositori GitHub Anda.)*

2. **Set repo dalam 1 perintah (sebelum *push*):**
   ```bash
   python3 set_repo.py username/nama-repo-anda
   ```
   Skrip [`set_repo.py`](../set_repo.py) otomatis memperbarui `OWNER/REPO` di [`ota/version.json`](../ota/version.json), [`firmware/SmartParking_GitHub_OTA.ino`](../firmware/SmartParking_GitHub_OTA.ino), [`simulation/wokwi/sketch.ino`](../simulation/wokwi/sketch.ino), dan [`simulation/live_simulator/index.html`](../simulation/live_simulator/index.html).

3. **Build `.bin` & Release `v2.0.0` Otomatis:**
   - Saat Anda *push* ke branch `main` (yang menyertakan `firmware/`, `ota/version.json`, atau `.github/workflows/`), **GitHub Actions** langsung otomatis compile `.bin`, memperbarui `ota/version.json`, dan menerbitkan **GitHub Release `v2.0.0`**.
   - Anda juga bisa memicu versi baru kapan saja lewat tab **Actions → Run workflow** atau `git tag v2.1.0 && git push origin v2.1.0`.
   - Setelah workflow selesai, cek menu **Releases** di GitHub untuk melihat aset `SmartParking_GitHub_OTA.ino.bin` dan `version.json`.

---

## 4. Cara Demo Simulasi OTA via GitHub ke Dosen

### A. Demo di Wokwi (`simulation/wokwi/`)
1. Buka proyek Wokwi dari [`simulation/wokwi/`](../simulation/wokwi/) (`diagram.json`, `sketch.ino`, `libraries.txt`) lalu tekan **Start Simulation**.
2. ESP32 terhubung ke `Wokwi-GUEST` dalam kondisi awal **Firmware `v1.0.0`** (ketika 3 slot terisi semua, RFID valid masih bisa membuka palang).
3. Di **Serial Monitor**, ketik:
   ```text
   SET_REPO username/nama-repo-anda
   CHECK_OTA
   ```
   *(Atau langsung tekan tombol biru **Check GitHub OTA** pada papan simulasi.)*
4. Jika belum sempat *push* ke GitHub, tombol biru / `CHECK_OTA` otomatis menjalankan **mode demo manifest GitHub**, sedangkan jika sudah ada repo GitHub publik, ESP32 benar-benar melakukan **HTTPS GET** ke `raw.githubusercontent.com/.../ota/version.json`!
5. Setelah update ke **`v2.0.0`** selesai, isi penuh ketiga slot parkir (`Slot 1`, `Slot 2`, `Slot 3`) lalu tekan **Tap RFID Valid** — LCD akan menampilkan `Parking Full! / v2.0 Gate Locked`.

### B. Demo di Live Web Simulator (`simulation/live_simulator/index.html`)
1. Buka [`simulation/live_simulator/index.html`](../simulation/live_simulator/index.html) di browser.
2. Masukkan `username/nama-repo-anda` di kolom repo GitHub.
3. Klik **Simulasi Alur GitHub OTA** (untuk animasi 5 tahap lengkap dari `git push` sampai reboot) atau **Cek Repo GitHub Asli** (untuk mengambil `ota/version.json` & data *Release* langsung dari GitHub).

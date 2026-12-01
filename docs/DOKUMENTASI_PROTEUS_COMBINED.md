# Dokumentasi Simulasi Gabungan Proteus 8 (LCD I2C + Servo PWM + LED)

Dokumentasi ini menjelaskan rancangan, alur kerja 6 tahap, pemetaan pin, kode firmware, dan langkah menjalankan serta memodifikasi simulasi gabungan **Smart Parking System** pada file [`SmartParking_Proteus_Combined.pdsprj`](../hardware/proteus/SmartParking_Proteus_Combined.pdsprj).

![Pratinjau Simulasi Gabungan Proteus 8](images/proteus_live_simulation.png)

---

## 1. Latar Belakang & Arsitektur Gabungan
- **Referensi Utama:** Skematik ESP32 pada [`hardware/proteus/SPS_circuit_diagram.pdsprj`](../hardware/proteus/SPS_circuit_diagram.pdsprj) dan firmware [`firmware/SmartParking_OTA.ino`](../firmware/SmartParking_OTA.ino) (dari repositori [Muhaiminul-Hasan/RFID-based-Smart-Parking-System-using-ESP32](https://github.com/Muhaiminul-Hasan/RFID-based-Smart-Parking-System-using-ESP32)).
- **Alasan Penggunaan Proxy ATmega328P di Proteus 8:** Proteus 8 Professional (`8.13`) hanya menyertakan model simulator CPU VSM untuk keluarga AVR (`AVR2.DLL`), ARM Cortex-M, PIC, MSP430, dan 8051 — **tidak terdapat model VSM untuk mikrokontroler ESP32 (Xtensa LX6)**. Oleh karena itu, simulasi *live* gabungan menggunakan **Arduino Uno (`ATmega328P`, 16 MHz)** sebagai mikrokontroler *proxy* agar **LCD 16×2 I2C (`JHD-2X16-I2C`)**, **Servo PWM (`MOTOR-PWMSERVO`)**, dan **LED Indikator** dapat berjalan sinkron dalam satu jendela Proteus.
- **Untuk eksekusi firmware ESP32 asli:** gunakan simulasi Wokwi pada [`simulation/wokwi/`](../simulation/wokwi/).

---

## 2. Pemetaan Pin & Konfigurasi Hardware Simulasi

| Komponen Proteus | Pin Arduino / ATmega328P | Fungsi & Konfigurasi Sinyal |
| :--- | :--- | :--- |
| **LCD 16×2 I2C (`JHD-2X16-I2C`)** | `PC4` (`SDA`), `PC5` (`SCL`) | Hardware TWI 100 kHz (`TWSR=0`, `TWBR=72`), alamat I2C write `0x7C` (`0x3E << 1`) |
| **Servo Palang (`MOTOR-PWMSERVO`)** | `PB1` (`IO9` / `OC1A`) | Timer1 Fast PWM 50 Hz (`ICR1=39999`, 0.5 µs/tick): `OCR1A=2000` (`1.0 ms` = `-90°`), `OCR1A=4000` (`2.0 ms` = `+90°`) |
| **LED Indikator Status** | `PB5` (`IO13`) | `HIGH` (`LED ON` kuning) saat akses diterima & palang terbuka, `LOW` (`LED OFF`) saat siaga/ditolak |

---

## 3. Alur Siklus 6 Tahap pada Simulasi Gabungan

Firmware sumber [`hardware/proteus/SmartParking_Combined.c`](../hardware/proteus/SmartParking_Combined.c) mengeksekusi siklus berulang berikut secara sinkron pada LCD, Servo, dan LED:

| Tahap | Kondisi Sistem Smart Parking | Tampilan LCD (`JHD-2X16-I2C`) | Sudut Servo (`PB1`) | Status LED (`PB5`) | Durasi |
| :---: | :--- | :--- | :---: | :---: | :---: |
| **1** | Standby & kapasitas awal kosong | Baris 1: `Smart Parking`<br>Baris 2: `Slots Free: 3/3` | `-90.0°` (`-89.9°`, Tertutup) | OFF | `750 ms` |
| **2** | Sensor IR Entry mendeteksi mobil | Baris 1: `IR Entry: Car In`<br>Baris 2: `Scan RFID Card` | `-90.0°` (Siaga) | OFF | `750 ms` |
| **3** | Kartu RFID valid (`Nowrin`) dipindai | Baris 1: `Welcome Nowrin!`<br>Baris 2: `Access Granted!` | `+90.0°` (Terbuka) | **ON** | `900 ms` |
| **4** | Mobil masuk, palang terbuka, slot berkurang | Baris 1: `Gate Open: +90`<br>Baris 2: `Slots Free: 2/3` | `+90.0°` (Terbuka) | **ON** | `800 ms` |
| **5** | Kartu RFID tidak terdaftar dipindai | Baris 1: `RFID: Unknown`<br>Baris 2: `Access Denied!` | `-90.0°` (Tertutup) | OFF | `850 ms` |
| **6** | Mobil keluar lewat Exit Gate (`Nowrin`) | Baris 1: `Exit: Nowrin`<br>Baris 2: `Gate Open->3/3` | `+90.0°` (Terbuka) | **ON** | `900 ms` |

---

## 4. Video Dokumentasi Hasil Rekaman Proteus
Rekaman video langsung dari Proteus 8 Professional (`1280×720`, 24 fps, durasi `25.0 detik`, 600 frame) tersedia di:
- [`video_proteus_combined/SmartParking_Proteus_Combined_Simulation.mp4`](../video_proteus_combined/SmartParking_Proteus_Combined_Simulation.mp4)

Isi video:
1. **00:00 – 00:04:** Tampilan skematik lengkap ESP32 dari GitHub ([`SPS_circuit_diagram.pdsprj`](../hardware/proteus/SPS_circuit_diagram.pdsprj)) aktif di Proteus 8 (`3× HC-SR04 = 50.0 cm`).
2. **00:04 – 00:25:** Eksekusi *live* [`SmartParking_Proteus_Combined.pdsprj`](../hardware/proteus/SmartParking_Proteus_Combined.pdsprj) memperlihatkan perubahan teks LCD I2C, perputaran Servo `-89.9° ↔ +90.0°`, dan LED indikator secara bersamaan dengan subtitle bahasa Indonesia.

---

## 5. Langkah Menjalankan & Mengubah Firmware Simulasi

### A. Menjalankan Langsung di Proteus 8
1. Buka **Proteus 8 Professional**.
2. Pilih **File → Open Project**, lalu buka [`hardware/proteus/SmartParking_Proteus_Combined.pdsprj`](../hardware/proteus/SmartParking_Proteus_Combined.pdsprj).
3. Klik tab **Schematic Capture**.
4. Tekan **F12** atau klik tombol **Play** di pojok kiri bawah untuk memulai simulasi *live*.

### B. Mengubah Kode & Kompilasi Ulang (`avr-gcc` Bawaan Proteus 8)
Jika ingin memodifikasi teks LCD atau sudut/durasi Servo:
1. Edit file [`hardware/proteus/SmartParking_Combined.c`](../hardware/proteus/SmartParking_Combined.c).
2. Kompilasi menjadi `Debug.elf` menggunakan `avr-gcc.exe` bawaan Proteus 8:
   ```powershell
   & "C:\Program Files (x86)\Labcenter Electronics\Proteus 8 Professional\Tools\ARDUINO\hardware\tools\avr\bin\avr-gcc.exe" `
     -std=gnu99 -mmcu=atmega328p -DF_CPU=16000000UL -Os `
     "hardware\proteus\SmartParking_Combined.c" -o "Debug.elf"
   ```
3. Perbarui entri `FIRMWARE/ARDUINO UNO/Debug/Debug.elf` di dalam arsip ZIP `SmartParking_Proteus_Combined.pdsprj` (atau arahkan properti *Program File* pada komponen `ARDUINO UNO` di Proteus ke `Debug.elf` hasil kompilasi), lalu jalankan ulang simulasi dengan **F12**.

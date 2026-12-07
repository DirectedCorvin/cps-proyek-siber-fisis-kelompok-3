# 🌱 Smart Greenhouse Berbasis ESP32 (RHCP)

Prototipe **Smart Greenhouse** untuk mata kuliah **Sistem Siber Fisis (*Cyber-Physical Systems*)** yang mengintegrasikan pemantauan lingkungan *real-time*, kendali aktuator otomatis (*closed-loop*) pada mikrokontroler **ESP32 DevKit V1**, serta *dashboard* pemantauan berbasis web melalui protokol **MQTT**.

---

## 📋 Daftar Isi

1. [Deskripsi Singkat Proyek](#1-deskripsi-singkat-proyek)
2. [Arsitektur Sistem](#2-arsitektur-sistem)
3. [Daftar Hardware dan Software](#3-daftar-hardware-dan-software)
4. [Cara Instalasi](#4-cara-instalasi)
5. [Cara Menjalankan Sistem](#5-cara-menjalankan-sistem)
6. [Cara Melakukan Pengujian](#6-cara-melakukan-pengujian)
7. [Hasil Utama Proyek](#7-hasil-utama-proyek)
8. [Tautan Video Demonstrasi](#8-tautan-video-demonstrasi)
9. [Anggota Kelompok dan Kontribusinya](#9-anggota-kelompok-dan-kontribusinya)

---

## 1. Deskripsi Singkat Proyek

**Smart Greenhouse (RHCP)** adalah sistem otomasi rumah kaca skala prototipe yang membaca lima parameter fisik secara berkala—**suhu udara**, **kelembapan udara**, **kelembapan tanah**, **intensitas cahaya**, dan **jarak permukaan air tandon**—lalu mengendalikan **kipas DC**, **pompa penyiram**, dan **LED pencahayaan tambahan** secara mandiri di sisi *edge* (ESP32).

Fitur utama sistem:
- **Kendali Otomatis Lokal (*Closed-Loop*):** Pengambilan keputusan aktuator berjalan langsung di ESP32 dengan mekanisme histeresis suhu serta pengaman durasi dan jeda pompa, sehingga sistem tetap bekerja meskipun koneksi *dashboard* ditutup.
- **Telemetri *Real-Time* via MQTT:** ESP32 memublikasikan data sensor dan status aktuator dalam format JSON ke broker publik **HiveMQ** (frekuensi kirim 5 data/detik) lengkap dengan fitur *Last Will and Testament* (`online`/`offline`).
- **Dashboard Web & Ekspor CSV:** Antarmuka web statis (`DASHBOARD.html`) berbasis `MQTT.js` menampilkan nilai sensor, status aktuator, grafik historis dengan berbagai rentang waktu, peringatan ketinggian air tandon, serta fitur ekspor data ke format **CSV** (mendukung format Excel Indonesia maupun standar internasional).

### Struktur Direktori Repositori

```text
.
├── Dependencies yang digunakan/
│   ├── Arduino.h
│   ├── DHT.h
│   ├── PubSubClient.h
│   └── WiFi.h
├── Diagram-Dokumentasi Arsitektur/
│   ├── Diagram_Schematic-Wiring_RHCP.jpeg
│   ├── Layer_Diagrams_RHCP.jpeg
│   └── System-Architecture_RHCP.jpeg
├── Dokumentasi Instalasi penggunaan/
│   └── Panduan_Instalasi_dan_Penggunaan_Smart_Greenhouse_RHCP.docx
├── File Konfigurasi/
│   └── Konfigurasi WiFi.txt
├── Hasil pengujian/
│   └── greenhouse_20261127_144747.csv
├── Kebutuhan Perangkat keras dan Perangkat lunak/
│   └── Kebutuhan_Perangkat_RHCP.pdf
├── Source Code/
│   ├── DASHBOARD.html
│   └── smart_greenhouse.ino
└── README.md
```

---

## 2. Arsitektur Sistem

### A. Diagram Blok Sistem Kendali (*Closed-Loop*)

Sistem bekerja dalam lup tertutup (*closed-loop*). ESP32 membandingkan pembacaan sensor (*feedback*) terhadap nilai ambang (*set point*) untuk menggerakkan aktuator yang memengaruhi kondisi fisik *greenhouse*, sekaligus mengirimkan data pemantauan ke broker MQTT melalui Wi-Fi.

![Diagram Arsitektur Sistem](Diagram-Dokumentasi%20Arsitektur/System-Architecture_RHCP.jpeg)

> **Catatan:** Pada diagram umpan balik terdapat label `BH1750`, namun implementasi aktual pada perangkat keras dan *firmware* menggunakan **Capacitive Soil Moisture Sensor** pada `GPIO 34` dan **Modul LDR** pada `GPIO 35`.

### B. Arsitektur Berlapis (*Layer Architecture*)

![Layer Diagrams Smart Greenhouse](Diagram-Dokumentasi%20Arsitektur/Layer_Diagrams_RHCP.jpeg)

| Lapisan (*Layer*) | Komponen & Peran |
| :--- | :--- |
| **Physical Layer** | Lingkungan *Smart Greenhouse* (tanaman, tanah, udara, cahaya, dan air tandon). |
| **Sensing Layer** | DHT22 (suhu & kelembapan udara), Capacitive Soil Moisture Sensor (kelembapan tanah), Modul LDR (intensitas cahaya), dan HC-SR04 (jarak permukaan air). |
| **Edge / Embedded Layer** | ESP32 DevKit V1 — melakukan akuisisi sensor, pengolahan ADC, logika *threshold*, dan kendali aktuator. Ditenagai oleh adaptor USB Type-C 5V 2A melalui modul XY-USB4. |
| **Actuation Layer** | MOSFET Driver Module → Fan DC 5V; Modul Relay 5V → Pompa DC; LED pencahayaan tambahan. |
| **Communication Layer** | Wi-Fi 2,4 GHz menggunakan protokol MQTT (TCP port `1883` untuk ESP32; WebSocket TLS port `8884` untuk *dashboard*). |
| **Application / Cloud Layer** | Broker MQTT (`broker.hivemq.com`) dan *Dashboard* Web (`DASHBOARD.html`) untuk visualisasi *real-time*, pemantauan status perangkat, dan unduh log CSV. |

### C. Skematik Rangkaian (*Wiring*) & Pemetaan Pin ESP32

![Diagram Skematik Wiring](Diagram-Dokumentasi%20Arsitektur/Diagram_Schematic-Wiring_RHCP.jpeg)

| Komponen | Koneksi Pin ESP32 | Catu Daya & Catatan |
| :--- | :--- | :--- |
| **DHT22** | `OUT/DATA` → `GPIO 4` | `VCC` → 5V (jika jalur DATA tertarik ke 5V, disarankan memakai *level shifter*). |
| **Soil Moisture Kapasitif** | `AO/AOUT` → `GPIO 34` | `VCC` → 3V3 (gunakan keluaran analog). |
| **Modul LDR** | `AO` → `GPIO 35` | `VCC` → 3V3 (pin `DO` dibiarkan kosong). |
| **HC-SR04** | `TRIG` → `GPIO 5`<br>`ECHO` → `GPIO 18` | `VCC` → 5V. *(Saran perbaikan: gunakan pembagi tegangan / level shifter pada pin ECHO menuju GPIO 18 agar sesuai logika 3,3V ESP32).* |
| **MOSFET Driver Kipas** | `SIG` → `GPIO 25` | Input daya sesuai label modul; keluaran dihubungkan ke Kipas DC 5V. |
| **Relay Pompa** | `S/IN` → `GPIO 27` | Sisi kontrol ke jalur 5V. Sisi beban: `+Suplai` → `COM`, `NO` → `+Pompa`, `-Pompa` → `-Suplai`. |
| **LED** | `Anoda (+)` → `GPIO 2` | `Katoda (-)` → `GND`. *(Saran perbaikan: tambahkan resistor seri pembatas arus).* |

---

## 3. Daftar Hardware dan Software

### A. Perangkat Keras (*Hardware*)

#### Mikrokontroler, Daya, & Pendukung Rangkaian
| No | Komponen | Fungsi |
| :-: | :--- | :--- |
| 1 | **ESP32 DevKit V1** | Unit pemroses utama: membaca sensor, menjalankan logika kontrol, mengendalikan aktuator, dan mengirim data via Wi-Fi/MQTT. |
| 2 | **USB Breakout Board (Modul XY-USB4)** | Penyedia distribusi daya 5V dari adaptor/power bank untuk ESP32, pompa, dan kipas. |
| 3 | **Adaptor USB Type-C 5V 2A** | Sumber catu daya utama rangkaian. |
| 4 | **PCB Bolong** | Tempat meletakkan dan menyolder komponen agar rangkaian rapi dan kokoh. |
| 5 | **Pin Header** | Penyambung modular agar komponen mudah dilepas-pasang saat pengujian. |
| 6 | **Kabel AWG** | Jalur daya untuk komponen berarus lebih besar (pompa dan kipas). |
| 7 | **Kabel Jumper** | Jalur sinyal antar pin mikrokontroler dan modul sensor/driver. |
| 8 | **Kabel USB Data** | Media pemrograman (*upload firmware*) dan pemantauan Serial Monitor dari komputer ke ESP32. |

#### Sensor
| No | Sensor | Besaran Diukur | Kegunaan |
| :-: | :--- | :--- | :--- |
| 1 | **DHT22** | Suhu & kelembapan udara | Suhu memicu kipas; data dikirim ke *dashboard*. |
| 2 | **Capacitive Soil Moisture Sensor + Modul** | Kelembapan tanah | Memicu penyiraman pompa otomatis. |
| 3 | **Modul LDR** | Intensitas cahaya | Memicu pencahayaan LED otomatis. |
| 4 | **HC-SR04** | Jarak permukaan air (ultrasonik) | Peringatan ketinggian air tandon (`> 10 cm`). |

#### Aktuator & Driver
| No | Aktuator | Driver | Fungsi |
| :-: | :--- | :--- | :--- |
| 1 | **Pompa Air DC** | Modul Relay 5V | Menyiram tanaman saat tanah kering tanpa membebani arus pin ESP32. |
| 2 | **Kipas DC 5V** | Modul MOSFET Driver | Menurunkan suhu melalui sirkulasi udara dan melindungi pin ESP32 dari arus beban. |
| 3 | **LED** | Langsung dari pin (`GPIO 2`) | Pencahayaan tambahan saat kondisi cahaya redup/gelap. |

### B. Perangkat Lunak (*Software*) & Library

| Kategori | Nama Software / Library | Keterangan / Sumber |
| :--- | :--- | :--- |
| **IDE** | **Arduino IDE** (disarankan v2.x) | Kompilasi, *upload firmware*, dan Serial Monitor (`115200 baud`). |
| **Board Package** | `esp32` by Espressif Systems | Dukungan *board* ESP32 (termasuk `WiFi.h` dan `Arduino.h`). |
| **Library Firmware** | `DHT sensor library` | by Adafruit — membaca suhu dan kelembapan DHT22 (`DHT.h`). |
| **Library Firmware** | `Adafruit Unified Sensor` | by Adafruit — dependensi `DHT sensor library`. |
| **Library Firmware** | `PubSubClient` | by Nick O'Leary — koneksi dan publikasi data MQTT (`PubSubClient.h`). |
| **MQTT Broker** | **HiveMQ Public Broker** | `broker.hivemq.com` (TCP `1883` & WSS `8884`). |
| **Dashboard Web** | `Source Code/DASHBOARD.html` | HTML/CSS/JS menggunakan **MQTT.js v5.10.1** (via CDN), dibuka di Chrome/Edge. |
| **Repository & Hosting** | **GitHub** | Manajemen kode sumber dan *hosting* dokumentasi/dashboard. |

---

## 4. Cara Instalasi

### Langkah 1: Merakit Perangkat Keras (*Hardware*)
1. Pastikan seluruh catu daya dalam kondisi **terlepas** selama proses perakitan kabel.
2. Sambungkan adaptor USB Type-C 5V 2A ke konektor USB-C pada modul **XY-USB4**, lalu hubungkan terminal `VCC` dan `GND` modul ke rel 5V dan *ground* rangkaian.
3. Ukur tegangan dan polaritas keluaran 5V terlebih dahulu sebelum memasang ESP32 (pastikan pin `VIN/5V` board mendukung input 5V).
4. Hubungkan seluruh sensor, MOSFET, relay, dan LED sesuai **Tabel Pemetaan Pin** pada Bagian 2.C, serta pastikan *ground* semua sensor dan sisi kontrol *driver* terhubung ke `GND` ESP32.
5. Lakukan pengujian awal logika relay dan MOSFET **tanpa menghubungkan daya motor** (pompa/kipas) terlebih dahulu hingga polaritas pemicu terkonfirmasi aman.

### Langkah 2: Menyiapkan Arduino IDE & Library
1. Buka **Arduino IDE 2**, masuk ke **File → Preferences**, lalu tambahkan URL berikut pada kolom **Additional Boards Manager URLs**:
   ```text
   [https://espressif.github.io/arduino-esp32/package_esp32_index.json](https://espressif.github.io/arduino-esp32/package_esp32_index.json)
   ```
2. Buka **Boards Manager**, cari `esp32`, lalu instal paket **`esp32` by Espressif Systems**.
3. Buka **Library Manager**, kemudian pasang library berikut:
   - **`DHT sensor library`** by Adafruit *(pilih **Install All** agar `Adafruit Unified Sensor` ikut terpasang)*
   - **`PubSubClient`** by Nick O'Leary

### Langkah 3: Konfigurasi Firmware (`smart_greenhouse.ino`)
1. Buka file `Source Code/smart_greenhouse.ino` di Arduino IDE.
2. Sesuaikan konfigurasi jaringan Wi-Fi (2,4 GHz) dan parameter MQTT pada bagian `3. WIFI & MQTT` (mengacu juga pada `File Konfigurasi/Konfigurasi WiFi.txt`):
   ```cpp
   const char* ssid     = "NAMA_WIFI_ANDA";
   const char* password = "PASSWORD_WIFI_ANDA";

   const char* MQTT_HOST      = "broker.hivemq.com";
   const uint16_t MQTT_PORT   = 1883;
   const char* MQTT_USER      = "";
   const char* MQTT_PASS      = "";
   const char* MQTT_CLIENT_ID = "smart-greenhouse-esp32-01"; // pastikan unik per perangkat

   const char* TOPIC_DATA     = "greenhouse/data";
   const char* TOPIC_STATUS   = "greenhouse/status";
   ```
   > **Tips Keamanan & Broker Publik:** Karena `broker.hivemq.com` bersifat publik, gunakan nama topik yang unik (misal `rhcp-kel3/greenhouse/data`) agar tidak bentrok dengan perangkat lain, lalu samakan pada pengaturan *dashboard*.
3. Cek konstanta polaritas aktuator pada bagian `4. PENGATURAN OUTPUT`:
   ```cpp
   const bool FAN_ACTIVE_HIGH   = true;
   const bool POMPA_ACTIVE_HIGH = true; // ubah ke false jika modul relay aktif LOW
   ```
4. Jika menggunakan media tanam atau posisi sensor berbeda, sesuaikan nilai kalibrasi ADC pada bagian `6. KALIBRASI SENSOR` (`SOIL_KERING = 3777`, `SOIL_BASAH = 3396`, `LDR_GELAP = 4095`, `LDR_TERANG = 200`).

### Langkah 4: Upload Program ke ESP32
1. **Putuskan suplai adaptor eksternal dari pin `VIN`** sebelum menyambungkan kabel USB data ke komputer.
2. Hubungkan ESP32 ke komputer menggunakan kabel USB data.
3. Pilih board **DOIT ESP32 DEVKIT V1** (atau **ESP32 Dev Module** untuk board ESP-WROOM-32 generik) dan pilih **Port COM** yang terdeteksi.
4. Klik **Verify** untuk mengecek kompilasi, lalu klik **Upload**. *(Jika proses berhenti di `Connecting…`, tekan dan tahan tombol **BOOT** pada ESP32 hingga proses penulisan dimulai).*

---

## 5. Cara Menjalankan Sistem

### 1. Mengaktifkan Prototipe
1. Isi tandon air secukupnya dan arahkan sensor ultrasonik **HC-SR04** menghadap permukaan air.
2. Lepaskan kabel USB dari komputer setelah *upload* selesai, kemudian nyalakan sistem melalui adaptor 5V 2A dan modul **XY-USB4**.
3. *(Opsional untuk pemantauan lokal)* Jika masih tersambung ke komputer, buka **Serial Monitor** pada baud rate **`115200`** untuk melihat pembacaan sensor, nilai ADC mentah, serta status koneksi Wi-Fi dan MQTT.

### 2. Membuka dan Menghubungkan Dashboard Web
1. Buka file `Source Code/DASHBOARD.html` menggunakan browser **Google Chrome** atau **Microsoft Edge** (pastikan komputer terhubung ke internet agar library `MQTT.js` dapat dimuat dan tersambung ke broker).
2. Klik tombol **Pengaturan** dan pastikan isian sesuai tabel berikut:

| Bidang di Dashboard | Nilai Konfigurasi |
| :--- | :--- |
| **URL broker (WebSocket)** | `wss://broker.hivemq.com:8884/mqtt` |
| **Topik data** | `greenhouse/data` *(sesuaikan jika diubah di firmware)* |
| **Topik status** | `greenhouse/status` *(sesuaikan jika diubah di firmware)* |
| **Username & Password** | Kosongkan untuk broker publik HiveMQ |

3. Klik **Simpan dan sambungkan**, lalu tunggu hingga indikator menampilkan **`Broker: terhubung`** dan **`ESP32: online`**.

### 3. Logika Kendali Otomatis & Format Data
Kendali otomatis (**Mode Auto**) langsung berjalan di ESP32 begitu perangkat aktif (mode kendali manual belum tersedia pada versi ini):

| Aktuator | Aturan Kerja Otomatis (`smart_greenhouse.ino`) |
| :--- | :--- |
| **Kipas** | **ON** saat suhu `> 20,0 °C`. **OFF** saat suhu `≤ 19,5 °C` (histeresis `0,5 °C`) atau jika DHT22 gagal terbaca. |
| **Pompa** | **ON** saat kelembapan tanah `< 30%` (di luar masa jeda). **OFF** saat kelembapan tanah `≥ 50%`, data tidak valid, atau durasi ON mencapai batas pengaman **10 detik** (diikuti **jeda istirahat 60 detik**). |
| **LED** | **ON** saat indeks cahaya `≤ 45%`. **OFF** saat indeks cahaya `≥ 46%` atau data LDR tidak valid. |
| **Peringatan Tandon** | Jika jarak permukaan air HC-SR04 **`> 10 cm`**, peringatan muncul pada Serial Monitor dan kartu **Jarak** di *dashboard*. |

Contoh *payload* JSON yang dikirim ESP32 ke topik `greenhouse/data`:
```json
{
  "suhu": 26.7,
  "kelembapan": 74.4,
  "tanah": 45,
  "cahaya": 35,
  "jarak": 8.42,
  "kipas": 1,
  "pompa": 0,
  "led": 1
}
```

### 4. Visualisasi Grafik & Ekspor Data CSV
- Pilih rentang grafik pada *dashboard*: `5 menit`, `30 menit`, `1 jam`, `6 jam`, atau `Semua data`.
- Pilih **Format CSV** (pilih **Excel Indonesia** untuk pemisah `;` dan desimal `,`), lalu klik **Unduh CSV** sebelum menutup atau memuat ulang halaman karena riwayat disimpan pada memori sesi browser.

---

## 6. Cara Melakukan Pengujian

### A. Skenario Pengujian Fungsional

Lakukan rangkaian pengujian berikut setelah instalasi selesai (contoh log hasil pengujian tersimpan pada `Hasil pengujian/greenhouse_20261127_144747.csv`):

| No | Aspek Pengujian | Prosedur Pengujian | Hasil yang Diharapkan |
| :-: | :--- | :--- | :--- |
| 1 | **Sensor & Telemetri** | Buka Serial Monitor (`115200 baud`) dan buka `DASHBOARD.html` secara bersamaan. | Seluruh variabel sensor tampil, sinkron, dan waktu penerimaan data di *dashboard* terus diperbarui. |
| 2 | **LED & Sensor LDR** | Tutup permukaan LDR agar gelap (`≤ 45%`), lalu buka kembali ke sumber cahaya (`≥ 46%`). | LED otomatis **ON** saat cahaya `≤ 45%` dan **OFF** saat cahaya `≥ 46%`. |
| 3 | **Kipas & Sensor DHT22** | Berikan kondisi suhu di atas `20,0 °C`, lalu turunkan hingga `≤ 19,5 °C`. | Kipas **ON** saat suhu `> 20,0 °C` dan **OFF** saat suhu `≤ 19,5 °C`. |
| 4 | **Pompa & Soil Moisture** | Pastikan air tersedia di tandon, uji sensor pada media kering (`< 30%`) lalu basah (`≥ 50%`), serta amati timer. | Pompa **ON** saat `< 30%`, **OFF** saat `≥ 50%` atau maksimal `10 detik` (masuk jeda istirahat `60 detik`). |
| 5 | **Tandon & HC-SR04** | Uji jarak permukaan air/objek di bawah `10 cm` dan di atas `10 cm`. | Status normal pada `≤ 10 cm`; peringatan muncul di Serial Monitor dan *dashboard* saat jarak `> 10 cm`. |

### B. Prosedur Kalibrasi Ulang Sensor (Opsional)
1. Buka Serial Monitor (`115200 baud`) dan amati nilai `Soil raw` serta `LDR raw`.
2. Catat nilai `Soil raw` saat sensor dalam kondisi benar-benar kering (`SOIL_KERING`) dan saat dicelup/ditancap ke media basah (`SOIL_BASAH`).
3. Catat nilai `LDR raw` saat kondisi gelap total (`LDR_GELAP`) dan terang penuh (`LDR_TERANG`).
4. Perbarui konstanta pada `Source Code/smart_greenhouse.ino` lalu *upload* ulang.

### C. Pemecahan Masalah (*Troubleshooting*)

| Gejala | Langkah Pemeriksaan |
| :--- | :--- |
| **Port COM tidak muncul** | Pastikan menggunakan kabel USB **data** (bukan kabel *charger* saja), ganti port USB, dan periksa *driver* di Device Manager. |
| **Header library tidak ditemukan** | Pastikan *board* ESP32 sudah dipilih dan `DHT sensor library`, `Adafruit Unified Sensor`, serta `PubSubClient` sudah terpasang. |
| **Upload berhenti di `Connecting…`** | Cek pilihan *board* & port; tekan dan tahan tombol **BOOT** saat muncul `Connecting…` hingga proses penulisan berjalan. |
| **Dashboard tidak menerima data** | Cek status Wi-Fi/MQTT di Serial Monitor, samakan URL WebSocket dan kedua topik di menu **Pengaturan**, serta cek koneksi internet komputer. |
| **Aktuator terbalik / ESP32 restart** | Cek nilai `FAN_ACTIVE_HIGH` / `POMPA_ACTIVE_HIGH`, pastikan *ground* kontrol menyatu, dan cek kestabilan suplai 5V saat motor menyala. |
| **Indeks tanah/cahaya mentok** | Bandingkan nilai `Soil raw` dan `LDR raw` di Serial Monitor, cek kabel `VCC`/`GND`/`AO`, lalu kalibrasi ulang konstanta acuan di *sketch*. |

---

## 7. Hasil Utama Proyek

<!-- TODO: Lengkapi bagian ini dengan ringkasan hasil pengujian, analisis data log CSV, serta dokumentasi foto/grafik performa sistem. -->

*_[Belum diisi — akan ditambahkan setelah pengujian akhir dan analisis data selesai.]_*

---

## 8. Tautan Video Demonstrasi

<!-- TODO: Masukkan tautan video demonstrasi proyek (YouTube / Google Drive). -->

*_[Belum diisi — tautan video demonstrasi akan ditambahkan di sini.]_*

---

## 9. Anggota Kelompok dan Kontribusinya

**Kelompok 3 — Tim RHCP (Sistem Siber Fisis)**

<!-- TODO: Sesuaikan nama, NIM, dan rincian kontribusi masing-masing anggota kelompok. -->

| No | Nama Anggota | NIM | Kontribusi |
| :-: | :--- | :--- | :--- |
| 1 | *[Nama Anggota 1]* | *[NIM]* | *[Perancangan skematik & perakitan hardware]* |
| 2 | *[Nama Anggota 2]* | *[NIM]* | *[Pengembangan firmware ESP32 & integrasi sensor/aktuator]* |
| 3 | *[Nama Anggota 3]* | *[NIM]* | *[Pengembangan dashboard web & integrasi MQTT]* |
| 4 | *[Nama Anggota 4]* | *[NIM]* | *[Pengujian sistem, kalibrasi, & dokumentasi]* |

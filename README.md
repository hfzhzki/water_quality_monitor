# 💧 Water Quality Monitor — Pemantau Kualitas Air Perkebunan Melon

![ESP32](https://img.shields.io/badge/MCU-ESP32-blue?logo=espressif&logoColor=white)
![Arduino](https://img.shields.io/badge/Framework-Arduino-00979D?logo=arduino&logoColor=white)
![MQTT](https://img.shields.io/badge/Protocol-MQTT%20TLS-660066?logo=mqtt&logoColor=white)
![KiCad](https://img.shields.io/badge/PCB-KiCad-314CB0?logo=kicad&logoColor=white)
![License](https://img.shields.io/badge/License-MIT-green)

> **EN:** An ESP32-based IoT device that measures **EC, pH, and TDS** of irrigation water in a melon plantation, shows the readings on a 4" TFT touchless UI, and publishes them to the cloud over **MQTT (TLS)**.

Alat monitoring kualitas air berbasis **ESP32** untuk perkebunan melon. Alat membaca **EC, pH, dan TDS** air secara langsung, menampilkannya di layar **TFT 4.0"** dengan antarmuka menu navigasi 5 tombol, lalu mengirim datanya ke cloud lewat **MQTT** agar bisa dipantau dan dianalisis dari jarak jauh.

Dikembangkan untuk program **Pengabdian Masyarakat (PENGMAS) PENS 2026** — Politeknik Elektronika Negeri Surabaya.


<p align="center">
  <img src="docs/images/foto-alat.jpg" width="48%" />
  <img src="docs/images/tampilan-lcd.jpg" width="48%" />
</p>


## ✨ Fitur

- **3 sensor analog**: EC (konduktivitas), pH (keasaman), TDS (zat terlarut)
- **UI TFT 480×320 landscape** — splash screen beranimasi, menu grid, gauge melingkar, badge kategori, indikator status
- **Navigasi 5 tombol** (atas, bawah, kiri, kanan, select) — tanpa touchscreen
- **Setting WiFi langsung dari alat**: *scan* jaringan sekitar lalu pilih dari daftar (seperti di HP), atau input SSID manual lewat keyboard di layar
- **Pengiriman data via MQTT over TLS** ke EMQX Cloud, plus subscribe topik rekomendasi
- **Monitoring on-demand** — membuka halaman sensor tidak langsung membaca; tekan `SELECT` untuk mulai, `KIRI` untuk mengakhiri
- **Kalibrasi 2 titik** untuk sensor pH dan TDS
- **PCB custom** dirancang di KiCad, dilengkapi proteksi daya (fuse, filter kapasitor)

---

## 🧩 Arsitektur Sistem

```mermaid
flowchart LR
    subgraph Sensor
        EC[Sensor EC]
        PH[Sensor pH]
        TDS[Sensor TDS]
    end

    EC -->|ADC1| ESP
    PH -->|ADC1| ESP
    TDS -->|ADC1| ESP

    BTN[5 Tombol] --> ESP
    ESP[ESP32<br/>DevKitC-32U] -->|SPI| LCD[TFT 4.0 inch<br/>ST7796]
    ESP -->|WiFi + TLS| BROKER[(MQTT Broker<br/>EMQX Cloud)]
    BROKER --> APP[Dashboard / Backend]
    APP -->|rekomendasi| BROKER
    BROKER -->|subscribe| ESP
```

---

## 🔧 Hardware

| Komponen | Tipe / Model | Keterangan |
|---|---|---|
| Mikrokontroler | ESP32-DevKitC-32U | WiFi + antena eksternal (U.FL) |
| Sensor EC | DFRobot Gravity Analog EC Meter K=1 V2.0 | Output analog |
| Sensor pH | DFRobot SEN0161 V1.1 | Output analog |
| Sensor TDS | DFRobot Gravity Analog TDS V1.0 | Output analog |
| Layar | TFT 4.0" SPI, driver **ST7796**, 320×480 (SKU MSP4021) | Landscape 480×320 |
| Input | 5 push button | Memakai `INPUT_PULLUP` internal ESP32 |
| Sumber daya | Holder baterai 18650 (paralel) | |
| Regulator | Boost converter XL6009 (→ 5V) + modul AMS1117 (→ 3.3V) | |
| Proteksi | Fuse 5×20 mm *slow-blow* T1A + holder PCB | Di jalur utama |
| Monitor daya | INA219 *(terpasang di PCB, opsional)* | Lihat catatan di bawah |



### Pin Mapping ESP32

| Fungsi | GPIO | Catatan |
|---|---|---|
| Sensor EC | 34 | ADC1 (input only) |
| Sensor pH | 35 | ADC1 (input only) |
| Sensor TDS | 32 | ADC1 |
| Tombol UP / DOWN | 25 / 26 | `INPUT_PULLUP`, aktif LOW |
| Tombol KIRI / KANAN | 27 / 14 | `INPUT_PULLUP`, aktif LOW |
| Tombol SELECT | 13 | `INPUT_PULLUP`, aktif LOW |
| TFT CS / DC / RST | 5 / 17 / 4 | |
| TFT MOSI / SCK / MISO | 23 / 18 / 19 | VSPI default |
| TFT backlight (LED) | 15 | PWM — pengatur kecerahan |
| I2C SDA / SCL (INA219) | 21 / 22 | |

> Semua sensor analog memakai **ADC1** supaya tetap bisa dibaca saat WiFi aktif (ADC2 konflik dengan WiFi). Pastikan nilai `#define PIN_*` di kode sama dengan wiring-mu. Detail lengkap: [`docs/wiring.md`](docs/wiring.md).

---

## 🚀 Cara Install

### 1. Siapkan Arduino IDE
- Install **Arduino IDE** dan board package **ESP32** (Espressif).
- Pilih board: `ESP32 Dev Module`.

### 2. Install library
Lewat *Library Manager*:

| Library | Pembuat | Catatan |
|---|---|---|
| `TFT_eSPI` | Bodmer | Versi **2.5.0+** (UI memakai *smooth graphics*) |
| `PubSubClient` | Nick O'Leary | MQTT |
| `ArduinoJson` | Benoit Blanchon | Payload JSON |
| `Adafruit INA219` | Adafruit | Hanya jika memakai INA219 |

`WiFi`, `WiFiClientSecure`, dan `Preferences` sudah bawaan ESP32 core.

### 3. Konfigurasi TFT_eSPI ⚠️
Timpa file `User_Setup.h` milik library TFT_eSPI dengan file dari repo ini:

```
firmware/tft_espi/User_Setup.h
        ↓ salin ke ↓
Documents/Arduino/libraries/TFT_eSPI/User_Setup.h
```

Tanpa langkah ini layar akan **putih/kosong** karena driver dan pin tidak cocok.

### 4. Konfigurasi server (kredensial)
```bash
cd firmware/water_quality_monitor
cp secrets.example.h secrets.h
```
Edit `secrets.h` dan isi broker, username, password, serta topic MQTT milikmu. File `secrets.h` **sudah di-ignore Git** — jangan pernah di-commit.

### 5. Upload
Buka `firmware/water_quality_monitor/water_quality_monitor.ino`, pilih port, lalu **Upload**.

---

## 🎮 Cara Pakai

| Tombol | Fungsi |
|---|---|
| `UP` / `DOWN` | Pindah baris di menu / geser pilihan |
| `KIRI` / `KANAN` | Pindah kolom di menu / kembali |
| `SELECT` | Buka menu, mulai monitoring, atau konfirmasi |
| `KIRI` (di halaman sensor) | Mengakhiri monitoring & kembali |

**Menu utama:** Sensor EC · Sensor pH · Sensor TDS · Semua Sensor · Setting WiFi · Kecerahan Layar

**Menghubungkan WiFi:** `Setting WiFi` → `Scan Jaringan` → pilih SSID → ketik password → *Connect*. Atau pilih `Input Manual` untuk mengetik SSID sendiri.

---

## 📐 Kalibrasi Sensor

Sensor elektrokimia akan *drift* seiring waktu dan perlu dikalibrasi ulang berkala. Konstanta kalibrasi ada di bagian `==== KALIBRASI ====` pada kode.

**pH (2 titik)** — larutan buffer **pH 4.01** dan **pH 6.86**
1. Bilas probe dengan air bersih, celup ke buffer pH 6.86, tunggu stabil, catat tegangan dari Serial Monitor.
2. Bilas lagi, celup ke buffer pH 4.01, catat tegangannya.
3. Masukkan kedua tegangan ke konstanta kalibrasi pH di kode, lalu upload ulang.

**TDS (2 titik)** — larutan standar **500 ppm** dan **1000 ppm**
1. Celup probe ke larutan 500 ppm, catat tegangan setelah stabil.
2. Ulangi dengan larutan 1000 ppm.
3. Hitung faktor kalibrasi dari kedua titik dan isi pada konstanta TDS.

**Tips:** pakai larutan yang masih baru, bilas probe di antara pengukuran, dan pastikan suhu larutan mendekati suhu kalibrasi (25 °C).

---

## 📡 Format Data MQTT

Perangkat **publish** ke topic data sensor (`MQTT_PUB_TOPIC`) dalam format JSON:

```json
{
  "water": {
    "ph": 6.86,
    "tds": 500,
    "ec": 1000
  },
  "device_code": "STATION-001",
  "latitude": -7.197,
  "longitude": 113.239
}
```

> Versi firmware yang memakai INA219 menambahkan field `battery` dan data daya sistem. Sesuaikan contoh di atas dengan payload di versi yang kamu pakai.

Perangkat juga **subscribe** ke topic rekomendasi (`MQTT_SUB_TOPIC`) untuk menerima hasil analisis dari backend.

Koneksi memakai **MQTT over TLS (port 8883)**.

---

## 📁 Struktur Repository

```
water-quality-monitor/
├── README.md
├── LICENSE
├── .gitignore
├── firmware/
│   ├── water_quality_monitor/
│   │   ├── water_quality_monitor.ino    # program utama
│   │   └── secrets.example.h            # template kredensial (salin → secrets.h)
│   └── tft_espi/
│       └── User_Setup.h                 # konfigurasi driver layar ST7796
├── hardware/
│   ├── kicad/                           # project KiCad (skematik + PCB)
│   ├── schematic.pdf
│   └── pcb.pdf
└── docs/
    ├── wiring.md                        # tabel wiring & jalur daya
    └── images/                          # foto & screenshot
```

---

## 🛠️ Troubleshooting

| Masalah | Penyebab umum | Solusi |
|---|---|---|
| Layar putih / mati | `User_Setup.h` belum diganti | Salin file dari `firmware/tft_espi/` lalu compile ulang |
| Warna terbalik | Inversi panel | Aktifkan `tft.invertDisplay(true)` |
| Layar glitch / bergaris | SPI terlalu cepat | Turunkan `SPI_FREQUENCY` ke `20000000` |
| Nilai sensor ngawur | Probe kotor / belum dikalibrasi | Bersihkan probe, kalibrasi ulang |
| Sensor terbaca 0 | Kabel sensor lepas | Cek wiring dan pin ADC1 |
| MQTT tidak konek | Kredensial / WiFi salah | Cek `secrets.h` dan koneksi WiFi |

---

## 🗺️ Roadmap

- [ ] Estimasi sisa baterai yang akurat
- [ ] Dashboard web untuk visualisasi data
- [ ] Penyimpanan data offline saat WiFi putus
- [ ] Casing alat tahan air (IP65)
- [ ] Kompensasi suhu otomatis (sensor suhu DS18B20)

---

## 👤 Author

**Hafizh Zaki Amrullah**
D4 Teknologi Rekayasa Internet — Politeknik Elektronika Negeri Surabaya (PENS)

GitHub: [hfzhzki](https://github.com/hfzhzki)

## 📄 Lisensi

Dirilis di bawah lisensi **MIT** — lihat berkas [LICENSE](LICENSE).

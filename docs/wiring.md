# Wiring & Jalur Daya

> Sesuaikan dengan `#define` di kode dan skematik KiCad (`hardware/`).

## Jalur Daya

```
Holder 18650 (paralel)
        │
   [Fuse T1A 5x20]
        │
   [INA219 VIN+ → VIN-]   ← opsional, di sisi baterai (sebelum boost)
        │
   [Boost XL6009]  3.0–4.2 V  →  5 V
        │
        ├──→ Sensor EC / pH / TDS (VCC 5 V)
        ├──→ TFT (VCC / LED sesuai datasheet modul)
        └──→ [AMS1117]  5 V → 3.3 V  →  ESP32 (pin 3V3)
```

**Catatan penting**
- Baterai paralel → tegangan tetap 3.0–4.2 V (kapasitas yang bertambah).
- INA219 harus **seri** di jalur daya (VIN+ dari sumber, VIN− ke beban), bukan paralel.
- Fuse **slow-blow (T1A)** agar tidak putus oleh lonjakan arus WiFi ESP32.
- Pasang kapasitor decoupling 100 nF dekat pin VCC tiap modul.

## Sensor Analog (ADC1)

Tiap sinyal sensor melewati **RC low-pass filter** (R 1 kΩ seri + C 100 nF ke GND) dekat pin ADC.

```
Sinyal sensor ──[1 kΩ]──┬── GPIO (ADC1)
                        │
                     [100 nF]
                        │
                       GND
```

| Sensor | Pin | VCC |
|---|---|---|
| EC | GPIO34 | 5 V |
| pH | GPIO35 | 5 V |
| TDS | GPIO32 | 5 V |

## Tombol (INPUT_PULLUP internal)

Satu kaki tombol ke GPIO, kaki lain ke GND. Tidak butuh resistor eksternal.

| Tombol | GPIO |
|---|---|
| UP | 25 |
| DOWN | 26 |
| KIRI | 27 |
| KANAN | 14 |
| SELECT | 13 |

## TFT ST7796 (SPI)

| Pin TFT | GPIO ESP32 |
|---|---|
| CS | 5 |
| RST | 4 |
| DC | 17 |
| MOSI | 23 |
| SCK | 18 |
| MISO | 19 |
| LED (backlight) | 15 (PWM) |

Konfigurasi driver ada di `firmware/tft_espi/User_Setup.h`.

## I2C (INA219)

| Sinyal | GPIO |
|---|---|
| SDA | 21 |
| SCL | 22 |
| VCC | 3.3 V |

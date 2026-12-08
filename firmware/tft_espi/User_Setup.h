// =============================================================
//  TFT_eSPI — User_Setup.h untuk ST7796 4.0" SPI + ESP32
//  SKU: MSP4021  |  Resolusi: 320x480 (portrait) / 480x320 (landscape)
//
//  CARA PAKAI:
//  1. Buka folder library TFT_eSPI di Arduino:
//       Windows : C:\Users\<nama>\Documents\Arduino\libraries\TFT_eSPI\
//       Mac/Linux: ~/Arduino/libraries/TFT_eSPI/
//  2. Timpa (replace) file User_Setup.h yang sudah ada dengan file ini
//  3. Jangan ubah apa-apa lagi di folder library tersebut
// =============================================================

// ── DRIVER ──────────────────────────────────────────────────
#define ST7796_DRIVER         // ST7796 — sesuai label display MSP4021
// Pastikan HANYA satu #define driver yang aktif (hapus/comment yang lain)

// ── RESOLUSI (portrait, akan di-rotate oleh setRotation) ────
#define TFT_WIDTH  320
#define TFT_HEIGHT 480

// ── PIN ESP32 ────────────────────────────────────────────────
#define TFT_CS    5     // Chip Select
#define TFT_DC   17     // Data/Command
#define TFT_RST   4     // Reset
#define TFT_MOSI 23     // SPI MOSI
#define TFT_SCLK 18     // SPI Clock
#define TFT_MISO 19     // SPI MISO (bisa diabaikan kalau tidak dipakai)

// ── SPI FREQUENCY ────────────────────────────────────────────
#define SPI_FREQUENCY       27000000   // 27 MHz — aman untuk sebagian besar kabel
// Kalau tampilan glitch/noise, turunkan ke 20000000 atau 16000000
// Kalau stabil dan mau lebih cepat, coba naikkan ke 40000000

// ── FONT ─────────────────────────────────────────────────────
#define LOAD_GLCD    // Font 1 (standar, wajib)
#define LOAD_FONT2   // Font 2
#define LOAD_FONT4   // Font 4
#define LOAD_FONT6   // Font 6
#define LOAD_FONT7   // Font 7
#define LOAD_FONT8   // Font 8
#define LOAD_GFXFF   // Kompatibilitas Adafruit GFX
#define SMOOTH_FONT

// ── TOUCH (tidak dipakai di project ini) ─────────────────────
// #define TOUCH_CS 21   // uncomment kalau mau pakai touchscreen


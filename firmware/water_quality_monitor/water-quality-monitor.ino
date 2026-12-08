/*
  =====================================================================
  WATER QUALITY MONITOR - ESP32 (PROGRAM UTAMA)  —  UI v2 (redesign)
  Disesuaikan: Nilai EC diturunkan dari TDS (Sensor EC fisik rusak)
  =====================================================================
*/

#include <Wire.h>
#include <SPI.h>
#include <TFT_eSPI.h>           
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>

// ---------------------------------------------------------------
// PALET WARNA (RGB565)
// ---------------------------------------------------------------
#define C565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

#define C_BG        C565(6, 11, 24)       
#define C_CARD      C565(15, 25, 46)      
#define C_CARD_HI   C565(24, 42, 78)      
#define C_TRACK     C565(32, 46, 76)      
#define C_LINE      C565(38, 56, 92)      
#define C_TEXT      C565(236, 243, 255)   
#define C_SUB       C565(132, 150, 186)   
#define C_DIM       C565(84, 100, 134)    
#define C_AQUA      C565(0, 212, 255)
#define C_GREEN     C565(60, 228, 138)
#define C_AMBER     C565(255, 196, 64)
#define C_ORANGE    C565(255, 140, 50)
#define C_RED       C565(255, 82, 92)
#define C_PURPLE    C565(170, 140, 255)
#define C_BLUE      C565(84, 156, 255)
#define C_TEAL      C565(0, 196, 168)     
#define C_DARKTXT   C565(8, 14, 28)       

// ---------------------------------------------------------------
// PIN DEFINITION
// ---------------------------------------------------------------
#define I2C_SDA         21
#define I2C_SCL         22

#define PIN_EC          34
#define EC_SENSOR_ENABLED false   // Dimatikan karena sensor EC rusak
#define PIN_PH          32
#define PIN_TDS         35

#define BTN_UP          25
#define BTN_DOWN        26
#define BTN_KIRI        27
#define BTN_KANAN       14
#define BTN_SELECT      13

#define TFT_LED         15   

// ---------------------------------------------------------------
// OBJEK
// ---------------------------------------------------------------
TFT_eSPI tft = TFT_eSPI();    
Preferences wifiPrefs;

// ---------------------------------------------------------------
// ==== KALIBRASI ====
// ---------------------------------------------------------------
float PH7_VOLTAGE     = 2.370;   
float PH4_VOLTAGE     = 2.199;   
float EC_K            = 1.0;   
float EC_CAL_FACTOR   = 0.56;   
float TDS_TEMPERATURE = 25.0;  
float TDS_CAL_FACTOR  = 14.89;   

// ---------------------------------------------------------------
// DATA SENSOR
// ---------------------------------------------------------------
float ecValue = 0, phValue = 0, tdsValue = 0;

bool   wifiConnected = false;
String wifiSSID      = "-";
String wifiIP        = "-";

unsigned long lastRead = 0;
const unsigned long READ_INTERVAL = 1000;

// ===============================================================
// MQTT
// ===============================================================
const char* DEVICE_CODE = "water001";
#include "secrets.h"

WiFiClientSecure mqttSecureClient;
PubSubClient mqttClient(mqttSecureClient);
bool mqttConnected = false;
unsigned long lastMqttReconnect = 0;
const unsigned long MQTT_RECONNECT_INTERVAL = 8000;

float latitude  = -7.197;
float longitude = 113.239;

unsigned long lastSend = 0;
const unsigned long SEND_INTERVAL = 10000; 

int screenBrightness = 150;
const int BRIGHTNESS_MIN  = 60;
const int BRIGHTNESS_MAX  = 230;
const int BRIGHTNESS_STEP = 15;

enum Screen { SCR_MENU, SCR_EC, SCR_PH, SCR_TDS, SCR_ALL, SCR_WIFI, SCR_WIFI_SCANNING, SCR_WIFI_SCAN, SCR_WIFI_KEYBOARD, SCR_BRIGHTNESS };
Screen currentScreen = SCR_MENU;

const char* menuItems[] = {
  "Sensor EC", "Sensor PH", "Sensor TDS", "Semua Sensor",
  "Setting WiFi", "Kecerahan Layar"
};
const int MENU_COUNT = 6;
int menuIndex = 0;

bool sensorMonitoringActive = false;
unsigned long lastBtnPress = 0;
const unsigned long DEBOUNCE_MS = 180;

enum KbTarget { KB_SSID, KB_PASSWORD };
KbTarget kbTarget = KB_SSID;
String kbInputSSID = "";
String kbInputPass = "";
String kbBuffer = "";
bool   kbCaps = true;

const int KB_ROWS = 4;
const int KB_COLS = 10;
const char charGrid[KB_ROWS][KB_COLS] = {
  {'1','2','3','4','5','6','7','8','9','0'},
  {'Q','W','E','R','T','Y','U','I','O','P'},
  {'A','S','D','F','G','H','J','K','L','-'},
  {'Z','X','C','V','B','N','M','.','@','_'}
};
const char* controlLabels[5] = {"SPASI", "CAPS", "DEL", "BATAL", "OK"};
int kbCursorRow = 0;
int kbCursorCol = 0;

#define WIFI_SCAN_MAX 15
String  scanSSIDs[WIFI_SCAN_MAX];
int32_t scanRSSI[WIFI_SCAN_MAX];
bool    scanSecure[WIFI_SCAN_MAX];
int     scanCount = 0;
int     scanIndex = 0;
int     scanScrollTop = 0;
const int SCAN_ROW_H = 34;
const int SCAN_VISIBLE_ROWS = 6;

enum WifiFlowState {
  WIFI_FLOW_IDLE,
  WIFI_FLOW_CONNECTING,
  WIFI_FLOW_CONNECTED,
  WIFI_FLOW_FAILED,
  WIFI_FLOW_SCANNING
};

WifiFlowState wifiFlowState = WIFI_FLOW_IDLE;
String pendingWifiSSID = "";
String pendingWifiPassword = "";
bool savePendingWifi = false;
bool wifiForegroundAction = false;
unsigned long wifiFlowStartedAt = 0;
const unsigned long WIFI_CONNECT_TIMEOUT = 12000;

enum FontLvl : uint8_t { F_XS = 0, F_S, F_M, F_L, F_XL };

const int ARC_A0 = 45;
const int ARC_A1 = 315;

struct Gauge {
  int cx, cy, r, ir;
  uint16_t bg;
  int shown;          
  uint16_t color;     
};

struct SensorUI {
  const char* fullName;
  const char* unit;
  const char* normal;
  uint16_t color;
  float minV, maxV;
  uint8_t decimals;
  const char* minLbl;
  const char* maxLbl;
};

const SensorUI SENS[3] = {
  {"ELECTRICAL CONDUCTIVITY", "uS/cm", "400 - 1200 uS/cm", C_AQUA,  0, 2000, 1, "0", "2000"},
  {"DERAJAT KEASAMAN",        "pH",    "6.5 - 7.5",        C_GREEN, 0, 14,   2, "0", "14"},
  {"TOTAL DISSOLVED SOLIDS",  "ppm",   "< 300 ppm",        C_AMBER, 0, 1000, 0, "0", "1000"}
};

Gauge gSingle;
Gauge gAll[3];
Gauge gBattery;

const int SG_CX = 139, SG_CY = 178, SG_R = 100, SG_IR = 85;

const int ALL_X[3] = {12, 167, 322};
const int ALL_CARD_Y = 46, ALL_CARD_W = 146, ALL_CARD_H = 166;
const int ALL_CY = 124, ALL_R = 50, ALL_IR = 39;

const int TILE_W = 144, TILE_H = 110, TILE_GX = 10, TILE_GY = 10;
const int TILE_X0 = 14, TILE_Y0 = 50;
const float ICON_SCALE = 1.0f;
const uint16_t TILE_CLR[6] = {C_AQUA, C_GREEN, C_AMBER, C_PURPLE, C_BLUE, C_ORANGE};
const char* TILE_LBL[6] = {"EC", "pH", "TDS", "Semua", "WiFi", "Layar"};
const char* TILE_SUB[6] = {"Konduktivitas", "Keasaman", "Zat Terlarut", "Semua Sensor", "", "Kecerahan"};

bool splashSkip = false;
unsigned long lastAnim = 0;
unsigned long lastStatusTick = 0;
bool lastWifiShown = false;

// Deklarasi fungsi lebih awal agar tidak ada "not declared in this scope"
void mqttCallback(char* topic, byte* payload, unsigned int length);
bool connectMqtt();
void serviceMqtt();
void publishSensorDataMqtt();
void handleKeyboardInput(bool up, bool down, bool kiri, bool kanan, bool select);
void openWifiKeyboard(KbTarget t);
void confirmKeyboardInput();
void startSensorMonitoring();
void stopSensorMonitoring();
void openSelectedMenu();
void runSplash();
void fadeBacklight(int from, int to, uint16_t ms);
void splashWait(uint16_t ms);
void splashDrop();
void splashRipples();
void splashRing();
void splashTitle();
void splashProgress();
void drawHeaderStatus();
void drawHeader(const char* title);
void drawTileIcon(int i, int cx, int cy, uint16_t a, uint16_t b);
void drawTile(int i, bool sel);
void drawMenu();
void drawFooterHint();
void drawSubPage();
void drawSensorDynamic(int idx);
void drawAllDynamic();
void drawBrightnessDynamic();
void drawBrightnessPage();
void startWifiScan();
void sortScanResults();
String clipText(String s, int maxW, FontLvl f);
void drawWifiScanList();
void drawWifiScanPage();
void handleWifiScanInput(bool up, bool down, bool kiri, bool select);
void drawInputBox();
void drawKey(int row, int col, bool sel);
void drawAllKeys();

// ---------------------------------------------------------------
// UTILITAS WARNA, FONT, TEKS
// ---------------------------------------------------------------
uint16_t lerpColor(uint16_t a, uint16_t b, uint8_t t) {
  int ar = (a >> 11) << 3, ag = ((a >> 5) & 0x3F) << 2, ab = (a & 0x1F) << 3;
  int br = (b >> 11) << 3, bg = ((b >> 5) & 0x3F) << 2, bb = (b & 0x1F) << 3;
  return tft.color565(ar + (br - ar) * t / 255,
                      ag + (bg - ag) * t / 255,
                      ab + (bb - ab) * t / 255);
}

void useFont(FontLvl f) {
#ifdef LOAD_GFXFF
  switch (f) {
    case F_XS: tft.setFreeFont(&FreeSans9pt7b);      break;
    case F_S:  tft.setFreeFont(&FreeSansBold9pt7b);  break;
    case F_M:  tft.setFreeFont(&FreeSansBold12pt7b); break;
    case F_L:  tft.setFreeFont(&FreeSansBold18pt7b); break;
    default:   tft.setFreeFont(&FreeSansBold24pt7b); break;
  }
#else
  static const uint8_t sizes[5] = {1, 2, 2, 3, 5};
  tft.setTextFont(1);
  tft.setTextSize(sizes[f]);
#endif
}

void drawTxt(const char* s, int x, int y, FontLvl f, uint16_t fg, uint16_t bg, uint8_t datum) {
  useFont(f);
  tft.setTextColor(fg, bg);
  tft.setTextDatum(datum);
  tft.drawString(s, x, y);
}

FontLvl fitFont(const char* s, int maxW, FontLvl start) {
  for (int f = (int)start; f > (int)F_XS; f--) {
    useFont((FontLvl)f);
    if (tft.textWidth(s) <= maxW) return (FontLvl)f;
  }
  return F_XS;
}

void drawFooter(const char* text) {
  tft.fillRect(0, 300, 480, 20, C_BG);
  drawTxt(text, 240, 311, F_XS, C_DIM, C_BG, MC_DATUM);
}

void drawDropIcon(TFT_eSPI* g, int cx, int cy, int R, uint16_t col) {
  int apex = (R * 12) / 5;
  int tx = (R * 91) / 100;
  int ty = (R * 42) / 100;
  g->fillCircle(cx, cy, R, col);
  g->fillTriangle(cx, cy - apex, cx - tx, cy - ty, cx + tx, cy - ty, col);
}

void drawWifiGlyph(int cx, int cy, int r1, int r2, int r3, int th, uint16_t col, uint16_t bg) {
  const int a0 = 140, a1 = 220;
  tft.drawSmoothArc(cx, cy, r1, r1 - th, a0, a1, col, bg);
  tft.drawSmoothArc(cx, cy, r2, r2 - th, a0, a1, col, bg);
  tft.drawSmoothArc(cx, cy, r3, r3 - th, a0, a1, col, bg);
  tft.fillSmoothCircle(cx, cy, th - 1, col, bg);
}

// ----------------------------------------------------------------
// GAUGE MELINGKAR
// ----------------------------------------------------------------
int valueToAngle(float v, float mn, float mx) {
  float r = (v - mn) / (mx - mn);
  if (isnan(r)) r = 0;
  r = constrain(r, 0.0f, 1.0f);
  return ARC_A0 + (int)lroundf(r * (ARC_A1 - ARC_A0));
}

void paintArc(const Gauge& g, int angle, uint16_t color) {
  if (angle < ARC_A1) tft.drawSmoothArc(g.cx, g.cy, g.r, g.ir, angle, ARC_A1, C_TRACK, g.bg);
  if (angle > ARC_A0) tft.drawSmoothArc(g.cx, g.cy, g.r, g.ir, ARC_A0, angle, color, g.bg);
}

void animateArc(Gauge& g, int target, uint16_t color) {
  if (g.shown == target && g.color == color) return;
  int cur = g.shown;
  int delta = target - cur;
  int step = max(4, abs(delta) / 6);
  bool moved = false;
  while (cur != target) {
    if (abs(target - cur) <= step) cur = target;
    else cur += (delta > 0 ? step : -step);
    paintArc(g, cur, color);
    moved = true;
  }
  if (!moved) paintArc(g, cur, color);   
  g.shown = target;
  g.color = color;
}

// ----------------------------------------------------------------
// KATEGORI SENSOR
// ----------------------------------------------------------------
float sensorValue(int idx) {
  return (idx == 0) ? ecValue : (idx == 1) ? phValue : tdsValue;
}

void getCategory(int idx, float v, const char*& txt, uint16_t& col) {
  if (idx == 0) {
    if (v < 400)       { txt = "RENDAH"; col = C_AMBER; }
    else if (v < 1200) { txt = "SEDANG"; col = C_GREEN; }
    else               { txt = "TINGGI"; col = C_RED;   }
  } else if (idx == 1) {
    if (v < 6.5)       { txt = "ASAM";   col = C_ORANGE; }
    else if (v <= 7.5) { txt = "NETRAL"; col = C_GREEN;  }
    else               { txt = "BASA";   col = C_AQUA;   }
  } else {
    if (v < 300)       { txt = "BAIK";   col = C_GREEN; }
    else if (v < 600)  { txt = "SEDANG"; col = C_AMBER; }
    else               { txt = "TINGGI"; col = C_RED;   }
  }
}

int sensorIndexOf(Screen s) {
  if (s == SCR_EC) return 0;
  if (s == SCR_PH) return 1;
  if (s == SCR_TDS) return 2;
  return -1;
}

// ===============================================================
// WIFI STORAGE & FLOW
// ===============================================================
void saveWifiCredentials(String ssid, String password) {
  wifiPrefs.begin("wifi", false);
  wifiPrefs.putString("ssid", ssid);
  wifiPrefs.putString("password", password);
  wifiPrefs.end();
}

bool loadWifiCredentials(String &ssid, String &password) {
  wifiPrefs.begin("wifi", true);
  ssid = wifiPrefs.getString("ssid", "");
  password = wifiPrefs.getString("password", "");
  wifiPrefs.end();
  return (ssid.length() > 0);
}

void beginWifiConnection(const String &ssid, const String &password, bool saveOnSuccess, bool foreground) {
  if (ssid.length() == 0) return;
  pendingWifiSSID = ssid;
  pendingWifiPassword = password;
  savePendingWifi = saveOnSuccess;
  wifiForegroundAction = foreground;
  wifiFlowStartedAt = millis();

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.disconnect(false, false);
  WiFi.begin(pendingWifiSSID.c_str(), pendingWifiPassword.c_str());

  wifiConnected = false;
  wifiSSID = pendingWifiSSID;
  wifiIP = "-";
  wifiFlowState = WIFI_FLOW_CONNECTING;

  if (wifiForegroundAction) {
    currentScreen = SCR_WIFI;
    drawSubPage();
  }
}

void beginSavedWifiConnection() {
  String savedSSID, savedPassword;
  if (!loadWifiCredentials(savedSSID, savedPassword)) {
    wifiFlowState = WIFI_FLOW_IDLE;
    wifiConnected = false;
    wifiSSID = "-";
    wifiIP = "-";
    return;
  }
  beginWifiConnection(savedSSID, savedPassword, false, false);
}

void finishWifiConnection(bool success) {
  if (success) {
    wifiConnected = true;
    wifiSSID = WiFi.SSID();
    wifiIP = WiFi.localIP().toString();
    wifiFlowState = WIFI_FLOW_CONNECTED;
    if (savePendingWifi) saveWifiCredentials(pendingWifiSSID, pendingWifiPassword);
  } else {
    wifiConnected = false;
    wifiIP = "-";
    wifiFlowState = WIFI_FLOW_FAILED;
  }
  savePendingWifi = false;
  pendingWifiPassword = "";
  if (wifiForegroundAction && currentScreen == SCR_WIFI) drawSubPage();
  wifiForegroundAction = false;
}

void serviceWifiFlow() {
  if (wifiFlowState == WIFI_FLOW_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) { finishWifiConnection(true); return; }
    if (millis() - wifiFlowStartedAt >= WIFI_CONNECT_TIMEOUT) { finishWifiConnection(false); return; }
  }
  if (wifiFlowState == WIFI_FLOW_SCANNING) {
    int16_t result = WiFi.scanComplete();
    if (result == WIFI_SCAN_RUNNING) return;
    scanCount = (result > 0) ? min((int)result, WIFI_SCAN_MAX) : 0;
    for (int i = 0; i < scanCount; i++) {
      scanSSIDs[i]  = WiFi.SSID(i);
      scanRSSI[i]   = WiFi.RSSI(i);
      scanSecure[i] = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    }
    WiFi.scanDelete();
    sortScanResults();
    scanIndex = 0;
    scanScrollTop = 0;
    wifiFlowState = WIFI_FLOW_IDLE;
    currentScreen = SCR_WIFI_SCAN;
    drawWifiScanPage();
  }
}

// =================================================================
// SETUP & LOOP
// =================================================================
void setup() {
  Serial.begin(115200);
  delay(300);

  mqttSecureClient.setInsecure();
  mqttSecureClient.setHandshakeTimeout(3);
  mqttClient.setSocketTimeout(2);
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(1024);

  Wire.begin(I2C_SDA, I2C_SCL);

  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_KIRI, INPUT_PULLUP);
  pinMode(BTN_KANAN, INPUT_PULLUP);
  pinMode(BTN_SELECT, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_EC, ADC_11db);
  analogSetPinAttenuation(PIN_PH, ADC_11db);
  analogSetPinAttenuation(PIN_TDS, ADC_11db);

  ledcAttach(TFT_LED, 5000, 8);
  ledcWrite(TFT_LED, 0);            

  tft.init();                       
  tft.setRotation(1);               
  tft.fillScreen(C_BG);
  wifiConnected = false;
  lastWifiShown = wifiConnected;

  runSplash();                      
  while (digitalRead(BTN_SELECT) == LOW) delay(10);
  lastBtnPress = millis();

  beginSavedWifiConnection();
  drawMenu();
  fadeBacklight(0, screenBrightness, 250);
}

void loop() {
  handleButtons();             
  serviceWifiFlow();           
  serviceMqtt();               
  statusTick();                
  serviceSensorMonitoring();   
  animTick();                  
}

void serviceSensorMonitoring() {
  if (!sensorMonitoringActive) return;
  unsigned long now = millis();

  if (now - lastRead >= READ_INTERVAL) {
    lastRead = now;
    readSensors();
    updateDisplay();
    printSerialDebug();
  }

  if (now - lastSend >= SEND_INTERVAL) {
    lastSend = now;
    publishSensorDataMqtt();
  }
}

void updateDisplay() {
  switch (currentScreen) {
    case SCR_EC:  drawSensorDynamic(0); break;
    case SCR_PH:  drawSensorDynamic(1); break;
    case SCR_TDS: drawSensorDynamic(2); break;
    case SCR_ALL: drawAllDynamic();     break;
    default: break;
  }
}

void statusTick() {
  if (millis() - lastStatusTick < 1000) return;
  lastStatusTick = millis();

  bool w = (WiFi.status() == WL_CONNECTED);
  wifiConnected = w;

  if (w != lastWifiShown) {
    lastWifiShown = w;
    drawHeaderStatus();
    if (currentScreen == SCR_WIFI) drawSubPage();
    if (currentScreen == SCR_MENU) drawTile(4, menuIndex == 4);   
  }
}

void animTick() {
  unsigned long now = millis();
  if (now - lastAnim < 60) return;
  lastAnim = now;

  int idx = sensorIndexOf(currentScreen);
  if (idx >= 0) {
    if (!sensorMonitoringActive) {
      float ph = (now % 1600) / 1600.0f;
      uint8_t t = (uint8_t)(127.5f + 127.5f * sinf(ph * TWO_PI));
      drawTxt("Tekan SELECT", SG_CX, SG_CY + 10, F_XS, lerpColor(C_SUB, C_AQUA, t), C_CARD, MC_DATUM);
    } else {
      bool on = ((now / 500) % 2) == 0;
      tft.fillCircle(452, 210, 4, on ? C_GREEN : C_TRACK);
    }
  } else if (currentScreen == SCR_ALL) {
    if (!sensorMonitoringActive) {
      float ph = (now % 1600) / 1600.0f;
      uint8_t t = (uint8_t)(127.5f + 127.5f * sinf(ph * TWO_PI));
      drawTxt("Tekan SELECT untuk mulai monitoring", 240, 272, F_XS, lerpColor(C_SUB, C_AQUA, t), C_CARD, MC_DATUM);
    } else {
      bool on = ((now / 500) % 2) == 0;
      tft.fillCircle(452, 240, 4, on ? C_GREEN : C_TRACK);
    }
  }
}

// =================================================================
// BACA SENSOR (EC diturunkan dari TDS karena sensor EC fisik rusak)
// =================================================================
float readVoltageAveraged(int pin, int samples = 20) {
  long sum = 0;
  for (int i = 0; i < samples; i++) {
    sum += analogReadMilliVolts(pin);
    delay(2);
  }
  return (sum / (float)samples) / 1000.0;
}

void readSensors() {
  // 1. Baca Sensor pH
  float voltPH = readVoltageAveraged(PIN_PH);
  float slope = (7.0 - 4.0) / (PH7_VOLTAGE - PH4_VOLTAGE);
  phValue = 7.0 + slope * (voltPH - PH7_VOLTAGE);

  // 2. Baca Sensor TDS
  float voltTDS = readVoltageAveraged(PIN_TDS);
  float compensationCoefficient = 1.0 + 0.02 * (TDS_TEMPERATURE - 25.0);
  float compensationVoltage = voltTDS / compensationCoefficient;

  tdsValue = (133.42 * pow(compensationVoltage, 3)
            - 255.86 * pow(compensationVoltage, 2)
            + 857.39 * compensationVoltage) * 0.5 * TDS_CAL_FACTOR;

  if (tdsValue < 0) tdsValue = 0;

  // 3. Estimasi Nilai EC dari TDS (karena sensor EC rusak)
  ecValue = tdsValue / 0.5; 
}

void printSerialDebug() {
  float voltPH = readVoltageAveraged(PIN_PH);
  float voltTDS = readVoltageAveraged(PIN_TDS);
  Serial.printf("VoltPH=%.3fV | VoltTDS=%.3fV | pH=%.2f | TDS=%.0f ppm\n", voltPH, voltTDS, phValue, tdsValue);
}

// =================================================================
// TOMBOL & KONTROL MENU
// =================================================================
void handleButtons() {
  if (millis() - lastBtnPress < DEBOUNCE_MS) return;

  bool up     = digitalRead(BTN_UP)     == LOW;
  bool down   = digitalRead(BTN_DOWN)   == LOW;
  bool kiri   = digitalRead(BTN_KIRI)   == LOW;
  bool kanan  = digitalRead(BTN_KANAN)  == LOW;
  bool select = digitalRead(BTN_SELECT) == LOW;

  if (!(up || down || kiri || kanan || select)) return;
  lastBtnPress = millis();

  switch (currentScreen) {
    case SCR_MENU: {
      int oldIndex = menuIndex;
      int row = menuIndex / 3;
      int col = menuIndex % 3;

      if (up || down) row = 1 - row;
      if (kanan) col = (col + 1) % 3;
      if (kiri)  col = (col + 2) % 3;

      menuIndex = row * 3 + col;

      if (select) { openSelectedMenu(); return; }
      if (menuIndex != oldIndex) {
        drawTile(oldIndex, false);
        drawTile(menuIndex, true);
      }
      break;
    }

    case SCR_WIFI_KEYBOARD:
      handleKeyboardInput(up, down, kiri, kanan, select);
      break;

    case SCR_BRIGHTNESS:
      if (up)   screenBrightness = min(BRIGHTNESS_MAX, screenBrightness + BRIGHTNESS_STEP);
      if (down) screenBrightness = max(BRIGHTNESS_MIN, screenBrightness - BRIGHTNESS_STEP);
      if (up || down) {
        ledcWrite(TFT_LED, screenBrightness);
        drawBrightnessDynamic();
      }
      if (kiri) { currentScreen = SCR_MENU; drawMenu(); return; }
      break;

    case SCR_EC:
    case SCR_PH:
    case SCR_TDS:
    case SCR_ALL:
      if (kiri) {
        stopSensorMonitoring();
        currentScreen = SCR_MENU;
        drawMenu();
        return;
      }
      if (select && !sensorMonitoringActive) {
        startSensorMonitoring();
        return;
      }
      break;

    case SCR_WIFI_SCANNING:
      if (kiri) {
        WiFi.scanDelete();
        wifiFlowState = WIFI_FLOW_IDLE;
        currentScreen = SCR_WIFI;
        drawSubPage();
      }
      break;

    case SCR_WIFI_SCAN:
      handleWifiScanInput(up, down, kiri, select);
      break;

    default:
      if (kiri) {
        currentScreen = SCR_MENU;
        drawMenu();
        return;
      }
      if (select && currentScreen == SCR_WIFI) {
        startWifiScan();   
        return;
      }
      break;
  }
}

void startSensorMonitoring() {
  sensorMonitoringActive = true;
  readSensors();
  printSerialDebug();
  updateDisplay();
  drawFooterHint();
  publishSensorDataMqtt();
  lastRead = millis();
  lastSend = millis();
}

void stopSensorMonitoring() {
  sensorMonitoringActive = false;
}

void openSelectedMenu() {
  switch (menuIndex) {
    case 0: currentScreen = SCR_EC;         drawSubPage();        break;
    case 1: currentScreen = SCR_PH;         drawSubPage();        break;
    case 2: currentScreen = SCR_TDS;        drawSubPage();        break;
    case 3: currentScreen = SCR_ALL;        drawSubPage();        break;
    case 4: currentScreen = SCR_WIFI;       drawSubPage();        break;
    case 5: currentScreen = SCR_BRIGHTNESS; drawBrightnessPage(); break;
  }
}

// =================================================================
// TAMPILAN (UI) & SPLASH SCREEN
// =================================================================
void fadeBacklight(int from, int to, uint16_t ms) {
  const int steps = 20;
  for (int i = 0; i <= steps; i++) {
    ledcWrite(TFT_LED, from + (to - from) * i / steps);
    delay(ms / steps);
  }
}

void splashWait(uint16_t ms) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    if (digitalRead(BTN_SELECT) == LOW) splashSkip = true;
    if (splashSkip) return;
    delay(5);
  }
}

const int SPL_LCX = 240, SPL_LCY = 128;

void splashDrop() {
  TFT_eSprite spr = TFT_eSprite(&tft);
  spr.setColorDepth(16);
  void* ok = spr.createSprite(40, 88);
  const int yEnd = SPL_LCY - 55;          
  uint16_t hi = lerpColor(C_AQUA, C_TEXT, 120);

  if (!ok) {                              
    drawDropIcon(&tft, SPL_LCX, SPL_LCY, 14, C_AQUA);
    splashWait(300);
    return;
  }

  auto frame = [&](int yTop) {
    spr.fillSprite(C_BG);
    drawDropIcon(&spr, 20, 55, 14, C_AQUA);
    spr.fillCircle(15, 58, 3, hi);        
    spr.pushSprite(SPL_LCX - 20, yTop);
  };

  const int N = 14;
  for (int i = 0; i <= N && !splashSkip; i++) {
    float t = (float)i / N;
    frame((int)(yEnd * t * t));           
    splashWait(20);
  }

  const int bounce[7] = {-10, -14, -10, -4, 0, -3, 0};
  for (int i = 0; i < 7 && !splashSkip; i++) {
    frame(yEnd + bounce[i]);
    splashWait(22);
  }
  spr.deleteSprite();
}

void splashRipples() {
  const int RF = 22;          
  const int R0 = 42, RSPAN = 76;
  for (int f = 0; f < RF + 14 && !splashSkip; f++) {
    for (int k = 0; k < 3; k++) {
      int lf = f - k * 7;
      if (lf - 1 >= 0 && lf - 1 < RF) {                 
        int pr = R0 + (lf - 1) * RSPAN / RF;
        tft.drawCircle(SPL_LCX, SPL_LCY, pr, C_BG);
        tft.drawCircle(SPL_LCX, SPL_LCY, pr + 1, C_BG);
      }
      if (lf >= 0 && lf < RF) {                         
        int r = R0 + lf * RSPAN / RF;
        uint16_t col = lerpColor(C_AQUA, C_BG, (uint8_t)(lf * 255 / RF));
        tft.drawCircle(SPL_LCX, SPL_LCY, r, col);
        tft.drawCircle(SPL_LCX, SPL_LCY, r + 1, col);
      }
    }
    splashWait(18);
  }
}

void splashRing() {
  const int R = 62, IR = 54;
  tft.drawSmoothArc(SPL_LCX, SPL_LCY, R, IR, ARC_A0, ARC_A1, C_TRACK, C_BG);
  for (int a = ARC_A0; a < ARC_A1 && !splashSkip; a += 10) {
    float t = (float)(a - ARC_A0) / (ARC_A1 - ARC_A0);
    uint16_t col = (t < 0.5f) ? lerpColor(C_BLUE, C_AQUA, (uint8_t)(t * 2 * 255))
                              : lerpColor(C_AQUA, C_GREEN, (uint8_t)((t - 0.5f) * 2 * 255));
    int a1 = min(a + 11, ARC_A1);
    tft.drawSmoothArc(SPL_LCX, SPL_LCY, R, IR, a, a1, col, C_BG);
    splashWait(12);
  }
}

void splashTitle() {
  for (int i = 0; i <= 8 && !splashSkip; i++) {
    drawTxt("WATER QUALITY MONITOR", 240, 214, F_M,
            lerpColor(C_BG, C_TEXT, (uint8_t)(i * 255 / 8)), C_BG, MC_DATUM);
    splashWait(30);
  }
  for (int i = 0; i <= 8 && !splashSkip; i++) {
    drawTxt("PENGMAS PENS 2026", 240, 238, F_S,
            lerpColor(C_BG, C_AQUA, (uint8_t)(i * 255 / 8)), C_BG, MC_DATUM);
    splashWait(25);
  }
  for (int w = 0; w <= 160 && !splashSkip; w += 20) {
    tft.drawFastHLine(240 - w / 2, 252, w, C_AQUA);
    splashWait(12);
  }
}

void splashProgress() {
  const int bx = 120, by = 272, bw = 240, bh = 6;
  tft.fillSmoothRoundRect(bx, by, bw, bh, 3, C_TRACK, C_BG);

  int shown = 0;
  auto step = [&](const char* msg, uint16_t col, int target) {
    tft.fillRect(40, 285, 400, 18, C_BG);
    drawTxt(msg, 240, 294, F_XS, col, C_BG, MC_DATUM);
    while (shown < target) {
      shown = min(shown + 4, target);
      int fw = max(bh, bw * shown / 100);
      tft.fillSmoothRoundRect(bx, by, fw, bh, 3, C_AQUA, C_TRACK);
      delay(8);
    }
    splashWait(220);
  };

  step("Menyiapkan sensor pH & TDS...", C_SUB, 25);
  if (splashSkip) return;  
  step("Siap digunakan", C_AQUA, 100);
}

void runSplash() {
  splashSkip = false;
  tft.fillScreen(C_BG);
  drawTxt("SELECT: lewati", 472, 10, F_XS, C_DIM, C_BG, MR_DATUM);
  fadeBacklight(0, screenBrightness, 250);

  do {
    splashDrop();      if (splashSkip) break;
    splashRipples();   if (splashSkip) break;
    splashRing();      if (splashSkip) break;
    splashTitle();     if (splashSkip) break;
    splashProgress();  if (splashSkip) break;
    splashWait(350);
  } while (false);

  fadeBacklight(screenBrightness, 0, 220);
}

void drawHeaderStatus() {
  tft.fillRect(380, 0, 100, 38, C_CARD);
  drawWifiGlyph(402, 28, 6, 12, 18, 3, wifiConnected ? C_TEXT : C_DIM, C_CARD);
  if (!wifiConnected) tft.drawWideLine(391, 31, 413, 9, 2.5f, C_RED, C_CARD);
  lastWifiShown = wifiConnected;
}

void drawHeader(const char* title) {
  tft.fillRect(0, 0, 480, 38, C_CARD);
  tft.fillRect(0, 38, 480, 1, C_LINE);
  tft.fillRect(0, 37, 64, 2, C_AQUA);

  if (title == nullptr) {
    drawDropIcon(&tft, 22, 22, 6, C_AQUA);
    drawTxt("PENGMAS PENS 2026", 40, 19, F_S, C_TEXT, C_CARD, ML_DATUM);
  } else {
    tft.drawWideLine(20, 12, 12, 19, 3, C_SUB, C_CARD);
    tft.drawWideLine(12, 19, 20, 26, 3, C_SUB, C_CARD);
    drawTxt(title, 32, 19, F_M, C_TEXT, C_CARD, ML_DATUM);
  }
  drawHeaderStatus();
}

void drawTileIcon(int i, int cx, int cy, uint16_t a, uint16_t b) {
  float s = ICON_SCALE;
  switch (i) {
    case 0:   
      tft.fillTriangle(cx + 6*s, cy - 22*s, cx - 10*s, cy + 4*s, cx + 2*s, cy + 4*s, a);
      tft.fillTriangle(cx - 6*s, cy + 22*s, cx + 10*s, cy - 4*s, cx - 2*s, cy - 4*s, a);
      break;
    case 1:   
      tft.fillRect(cx - 9*s, cy - 24*s, 18*s, 4*s, a);
      tft.fillRect(cx - 5*s, cy - 22*s, 10*s, 16*s, a);
      tft.fillTriangle(cx - 5*s, cy - 8*s, cx + 5*s, cy - 8*s, cx + 20*s, cy + 20*s, a);
      tft.fillTriangle(cx - 5*s, cy - 8*s, cx + 20*s, cy + 20*s, cx - 20*s, cy + 20*s, a);
      tft.fillCircle(cx - 4*s, cy + 10*s, max(1, (int)(3*s)), b);
      tft.fillCircle(cx + 5*s, cy + 13*s, max(1, (int)(2*s)), b);
      break;
    case 2:   
      tft.fillCircle(cx - 12*s, cy - 8*s,  max(1, (int)(6*s)), a);
      tft.fillCircle(cx + 10*s, cy - 12*s, max(1, (int)(4*s)), a);
      tft.fillCircle(cx + 2*s,  cy + 4*s,  max(1, (int)(8*s)), a);
      tft.fillCircle(cx - 14*s, cy + 14*s, max(1, (int)(4*s)), a);
      tft.fillCircle(cx + 16*s, cy + 10*s, max(1, (int)(5*s)), a);
      break;
    case 3:   
      tft.fillSmoothRoundRect(cx - 20*s, cy - 20*s, 18*s, 18*s, max(2,(int)(4*s)), C_AQUA,  b);
      tft.fillSmoothRoundRect(cx + 2*s,  cy - 20*s, 18*s, 18*s, max(2,(int)(4*s)), C_GREEN, b);
      tft.fillSmoothRoundRect(cx - 20*s, cy + 2*s,  18*s, 18*s, max(2,(int)(4*s)), C_AMBER, b);
      tft.fillSmoothRoundRect(cx + 2*s,  cy + 2*s,  18*s, 18*s, max(2,(int)(4*s)), a,       b);
      break;
    case 4:   
      drawWifiGlyph(cx, cy + 16*s, max(4,(int)(12*s)), max(8,(int)(24*s)), max(12,(int)(36*s)), max(3,(int)(6*s)), wifiConnected ? a : C_DIM, b);
      break;
    case 5:   
      tft.fillCircle(cx, cy, max(4, (int)(10*s)), a);
      for (int k = 0; k < 8; k++) {
        float ang = k * PI / 4.0f;
        tft.drawWideLine(cx + cosf(ang) * 15*s, cy + sinf(ang) * 15*s,
                         cx + cosf(ang) * 23*s, cy + sinf(ang) * 23*s, max(2.0f,3*s), a, b);
      }
      break;
    default: break;
  }
}

void drawTile(int i, bool sel) {
  if (i < 0 || i >= MENU_COUNT) return;
  int x = TILE_X0 + (i % 3) * (TILE_W + TILE_GX);
  int y = TILE_Y0 + (i / 3) * (TILE_H + TILE_GY);
  uint16_t acc = TILE_CLR[i];
  uint16_t bg  = sel ? C_CARD_HI : C_CARD;

  tft.fillSmoothRoundRect(x, y, TILE_W, TILE_H, 12, bg, C_BG);
  if (sel) tft.fillSmoothRoundRect(x + 24, y + TILE_H - 6, TILE_W - 48, 3, 1, acc, bg);

  drawTileIcon(i, x + TILE_W / 2, y + 40, acc, bg);
  drawTxt(TILE_LBL[i], x + TILE_W / 2, y + 78, F_S, C_TEXT, bg, MC_DATUM);

  const char* sub = TILE_SUB[i];
  if (i == 4) sub = wifiConnected ? wifiSSID.c_str() : "Belum terhubung";
  drawTxt(sub, x + TILE_W / 2, y + 96, fitFont(sub, TILE_W - 16, F_XS), sel ? C_SUB : C_DIM, bg, MC_DATUM);
}

void drawMenu() {
  tft.fillScreen(C_BG);
  drawHeader(nullptr);
  for (int i = 0; i < MENU_COUNT; i++) drawTile(i, i == menuIndex);
  drawFooter("Panah: pilih menu   |   SELECT: buka");
}

void drawFooterHint() {
  int idx = sensorIndexOf(currentScreen);
  bool isAll = (currentScreen == SCR_ALL);
  if (idx < 0 && !isAll) return;

  drawFooter(sensorMonitoringActive ? "Monitoring aktif   |   KIRI: stop & kembali"
                                    : "SELECT: mulai monitoring   |   KIRI: kembali");

  if (idx >= 0) {
    tft.fillRect(372, 198, 72, 24, C_CARD);
    drawTxt(sensorMonitoringActive ? "LIVE" : "STANDBY", 440, 210, F_XS,
            sensorMonitoringActive ? C_GREEN : C_SUB, C_CARD, MR_DATUM);
  } else {
    tft.fillRect(372, 228, 72, 24, C_CARD);
    drawTxt(sensorMonitoringActive ? "LIVE" : "STANDBY", 440, 240, F_XS,
            sensorMonitoringActive ? C_GREEN : C_SUB, C_CARD, MR_DATUM);
    if (sensorMonitoringActive) tft.fillRect(60, 258, 360, 28, C_CARD);
  }
}

void drawSubPage() {
  tft.fillScreen(C_BG);
  int idx = sensorIndexOf(currentScreen);

  if (idx >= 0) {
    drawHeader(menuItems[idx]);
    const SensorUI& s = SENS[idx];
    tft.fillSmoothRoundRect(12, 48, 254, 244, 14, C_CARD, C_BG);
    tft.fillSmoothRoundRect(278, 48, 190, 244, 14, C_CARD, C_BG);

    gSingle = {SG_CX, SG_CY, SG_R, SG_IR, C_CARD, ARC_A0, C_TRACK};
    paintArc(gSingle, ARC_A0, C_TRACK);

    drawTxt(s.fullName, SG_CX, 63, F_XS, C_SUB, C_CARD, MC_DATUM);
    drawTxt(s.minLbl, SG_CX - 52, 262, F_XS, C_DIM, C_CARD, MC_DATUM);
    drawTxt(s.maxLbl, SG_CX + 52, 262, F_XS, C_DIM, C_CARD, MC_DATUM);
    drawTxt("--", SG_CX, SG_CY - 22, F_L, C_DIM, C_CARD, MC_DATUM);

    drawTxt("RENTANG NORMAL", 290, 70, F_XS, C_DIM, C_CARD, ML_DATUM);
    drawTxt(s.normal, 290, 96, fitFont(s.normal, 160, F_S), s.color, C_CARD, ML_DATUM);
    drawTxt("KATEGORI", 290, 140, F_XS, C_DIM, C_CARD, ML_DATUM);
    tft.fillSmoothRoundRect(290, 154, 166, 30, 15, C_TRACK, C_CARD);
    drawTxt("--", 373, 169, F_S, C_SUB, C_TRACK, MC_DATUM);
    drawTxt("STATUS", 290, 210, F_XS, C_DIM, C_CARD, ML_DATUM);

    char buf[40];
    snprintf(buf, sizeof(buf), "Baca tiap %lu detik", READ_INTERVAL / 1000);
    drawTxt(buf, 290, 250, F_XS, C_DIM, C_CARD, ML_DATUM);
    snprintf(buf, sizeof(buf), "Kirim MQTT tiap %lu detik", SEND_INTERVAL / 1000);
    drawTxt(buf, 290, 270, F_XS, C_DIM, C_CARD, ML_DATUM);

    drawFooterHint();
    return;
  }

  if (currentScreen == SCR_ALL) {
    drawHeader(menuItems[3]);
    for (int i = 0; i < 3; i++) {
      int x  = ALL_X[i];
      int cx = x + ALL_CARD_W / 2;
      tft.fillSmoothRoundRect(x, ALL_CARD_Y, ALL_CARD_W, ALL_CARD_H, 12, C_CARD, C_BG);
      drawTxt(TILE_LBL[i], cx, 64, F_S, SENS[i].color, C_CARD, MC_DATUM);
      gAll[i] = {cx, ALL_CY, ALL_R, ALL_IR, C_CARD, ARC_A0, C_TRACK};
      paintArc(gAll[i], ARC_A0, C_TRACK);
      drawTxt("--", cx, ALL_CY - 2, F_M, C_DIM, C_CARD, MC_DATUM);
      drawTxt(SENS[i].unit, cx, ALL_CY + 40, F_XS, C_SUB, C_CARD, MC_DATUM);
      tft.fillSmoothRoundRect(cx - 40, 184, 80, 22, 11, C_TRACK, C_CARD);
    }
    tft.fillSmoothRoundRect(12, 222, 456, 70, 14, C_CARD, C_BG);
    char buf[48];
    snprintf(buf, sizeof(buf), "Baca %lu dtk  |  MQTT %lu dtk", READ_INTERVAL / 1000, SEND_INTERVAL / 1000);
    drawTxt(buf, 28, 240, F_XS, C_DIM, C_CARD, ML_DATUM);
    drawFooterHint();
    return;
  }

  if (currentScreen == SCR_WIFI) {
    drawHeader(menuItems[4]);
    tft.fillSmoothRoundRect(14, 50, 452, 170, 14, C_CARD, C_BG);

    const char* st; uint16_t sc;
    if (wifiFlowState == WIFI_FLOW_CONNECTING)  { st = "Menyambung...";   sc = C_AMBER; }
    else if (wifiConnected)                     { st = "Terhubung";      sc = C_GREEN; }
    else if (wifiFlowState == WIFI_FLOW_FAILED) { st = "Gagal terhubung"; sc = C_RED;   }
    else                                        { st = "Belum terhubung"; sc = C_SUB;   }

    drawWifiGlyph(62, 142, 12, 24, 36, 6, wifiConnected ? C_AQUA : C_DIM, C_CARD);
    if (!wifiConnected) tft.drawWideLine(40, 146, 84, 100, 3.0f, C_RED, C_CARD);

    drawTxt("STATUS",   118, 82,  F_XS, C_DIM, C_CARD, ML_DATUM);
    drawTxt(st,         236, 82,  F_S,  sc,    C_CARD, ML_DATUM);
    drawTxt("JARINGAN", 118, 116, F_XS, C_DIM, C_CARD, ML_DATUM);
    drawTxt(wifiSSID.c_str(), 236, 116, fitFont(wifiSSID.c_str(), 210, F_S), C_TEXT, C_CARD, ML_DATUM);
    drawTxt("ALAMAT IP", 118, 150, F_XS, C_DIM, C_CARD, ML_DATUM);
    drawTxt(wifiIP.c_str(), 236, 150, F_S, C_TEXT, C_CARD, ML_DATUM);
    if (wifiConnected) {
      char buf[20];
      snprintf(buf, sizeof(buf), "%d dBm", (int)WiFi.RSSI());
      drawTxt("SINYAL", 118, 184, F_XS, C_DIM, C_CARD, ML_DATUM);
      drawTxt(buf, 236, 184, F_S, C_TEXT, C_CARD, ML_DATUM);
    }

    tft.fillSmoothRoundRect(14, 236, 452, 44, 22, C_CARD_HI, C_BG);
    drawTxt("SELECT  -  Cari Jaringan WiFi", 240, 258, F_S, C_AQUA, C_CARD_HI, MC_DATUM);
    drawFooter("SELECT: scan jaringan   |   KIRI: kembali");
    return;
  }
}

void drawSensorDynamic(int idx) {
  const SensorUI& s = SENS[idx];
  float v = sensorValue(idx);
  const char* cat; uint16_t cc;
  getCategory(idx, v, cat, cc);

  animateArc(gSingle, valueToAngle(v, s.minV, s.maxV), cc);

  char buf[16];
  snprintf(buf, sizeof(buf), "%.*f", s.decimals, v);
  tft.fillRect(SG_CX - 70, SG_CY - 38, 140, 80, C_CARD);
  drawTxt(buf, SG_CX, SG_CY - 8, fitFont(buf, 130, F_XL), C_TEXT, C_CARD, MC_DATUM);
  drawTxt(s.unit, SG_CX, SG_CY + 30, F_S, C_SUB, C_CARD, MC_DATUM);

  tft.fillSmoothRoundRect(290, 154, 166, 30, 15, cc, C_CARD);
  drawTxt(cat, 373, 169, F_S, C_DARKTXT, cc, MC_DATUM);
}

void drawAllDynamic() {
  for (int i = 0; i < 3; i++) {
    int cx = ALL_X[i] + ALL_CARD_W / 2;
    float v = sensorValue(i);
    const char* cat; uint16_t cc;
    getCategory(i, v, cat, cc);
    char buf[16];
    snprintf(buf, sizeof(buf), "%.*f", SENS[i].decimals, v);
    animateArc(gAll[i], valueToAngle(v, SENS[i].minV, SENS[i].maxV), cc);

    tft.fillRect(cx - 30, ALL_CY - 16, 60, 32, C_CARD);
    drawTxt(buf, cx, ALL_CY - 2, fitFont(buf, 58, F_M), C_TEXT, C_CARD, MC_DATUM);
    tft.fillSmoothRoundRect(cx - 40, 184, 80, 22, 11, cc, C_CARD);
    drawTxt(cat, cx, 195, F_XS, C_DARKTXT, cc, MC_DATUM);
  }
}

void drawBrightnessDynamic() {
  int pct = map(screenBrightness, BRIGHTNESS_MIN, BRIGHTNESS_MAX, 0, 100);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", pct);
  tft.fillRect(140, 84, 200, 70, C_CARD);
  drawTxt(buf, 240, 118, F_XL, C_TEXT, C_CARD, MC_DATUM);

  const int bx = 50, by = 186, bw = 380, bh = 18;
  tft.fillSmoothRoundRect(bx, by, bw, bh, 9, C_TRACK, C_CARD);
  int fw = max(bh, (int)((long)bw * pct / 100));
  tft.fillSmoothRoundRect(bx, by, fw, bh, 9, C_AMBER, C_CARD);
}

void drawBrightnessPage() {
  tft.fillScreen(C_BG);
  drawHeader(menuItems[5]);
  tft.fillSmoothRoundRect(14, 50, 452, 236, 14, C_CARD, C_BG);
  drawTxt("Redup",  50,  232, F_XS, C_DIM, C_CARD, ML_DATUM);
  drawTxt("Terang", 430, 232, F_XS, C_DIM, C_CARD, MR_DATUM);
  drawBrightnessDynamic();
  drawFooter("UP: lebih terang   |   DOWN: lebih redup   |   KIRI: kembali");
}

void startWifiScan() {
  if (wifiFlowState == WIFI_FLOW_CONNECTING) WiFi.disconnect(false, false);
  WiFi.mode(WIFI_STA);
  WiFi.scanDelete();
  WiFi.scanNetworks(true);          
  wifiFlowState = WIFI_FLOW_SCANNING;
  currentScreen = SCR_WIFI_SCANNING;

  tft.fillScreen(C_BG);
  drawHeader(menuItems[4]);
  tft.fillSmoothRoundRect(14, 50, 452, 236, 14, C_CARD, C_BG);
  drawTxt("Mencari jaringan...", 240, 150, F_M, C_TEXT, C_CARD, MC_DATUM);
  drawTxt("Mohon tunggu beberapa detik", 240, 188, F_XS, C_SUB, C_CARD, MC_DATUM);
  drawFooter("KIRI: batal");
}

void sortScanResults() {
  int n = 0;
  for (int i = 0; i < scanCount; i++) {
    if (scanSSIDs[i].length() == 0) continue;
    int dup = -1;
    for (int j = 0; j < n; j++) {
      if (scanSSIDs[j] == scanSSIDs[i]) { dup = j; break; }
    }
    if (dup >= 0) {
      if (scanRSSI[i] > scanRSSI[dup]) { scanRSSI[dup] = scanRSSI[i]; scanSecure[dup] = scanSecure[i]; }
      continue;
    }
    scanSSIDs[n]  = scanSSIDs[i];
    scanRSSI[n]   = scanRSSI[i];
    scanSecure[n] = scanSecure[i];
    n++;
  }
  scanCount = n;

  for (int i = 1; i < scanCount; i++) {
    String  s   = scanSSIDs[i];
    int32_t r   = scanRSSI[i];
    bool    sec = scanSecure[i];
    int j = i - 1;
    while (j >= 0 && scanRSSI[j] < r) {
      scanSSIDs[j + 1]  = scanSSIDs[j];
      scanRSSI[j + 1]   = scanRSSI[j];
      scanSecure[j + 1] = scanSecure[j];
      j--;
    }
    scanSSIDs[j + 1]  = s;
    scanRSSI[j + 1]   = r;
    scanSecure[j + 1] = sec;
  }
}

String clipText(String s, int maxW, FontLvl f) {
  useFont(f);
  if (tft.textWidth(s.c_str()) <= maxW) return s;
  while (s.length() > 1 && tft.textWidth((s + "..").c_str()) > maxW) s.remove(s.length() - 1);
  return s + "..";
}

void drawWifiScanList() {
  const int LX = 14, LW = 452, LY = 48;
  const int total = scanCount + 1;                 

  tft.fillRect(0, LY - 2, 480, SCAN_VISIBLE_ROWS * SCAN_ROW_H + 4, C_BG);

  for (int r = 0; r < SCAN_VISIBLE_ROWS; r++) {
    int item = scanScrollTop + r;
    if (item >= total) break;

    int y   = LY + r * SCAN_ROW_H;
    int cy  = y + (SCAN_ROW_H - 4) / 2;
    bool sel = (item == scanIndex);
    uint16_t bg = sel ? C_CARD_HI : C_CARD;

    tft.fillSmoothRoundRect(LX, y, LW, SCAN_ROW_H - 4, 8, bg, C_BG);
    if (sel) tft.fillSmoothRoundRect(LX, y + 5, 4, SCAN_ROW_H - 14, 2, C_AQUA, bg);

    if (item == 0) {
      drawTxt("+  Input SSID Manual", LX + 18, cy, F_S, C_AQUA, bg, ML_DATUM);
      continue;
    }

    int k = item - 1;
    String name = clipText(scanSSIDs[k], 300, F_S);
    drawTxt(name.c_str(), LX + 18, cy, F_S, C_TEXT, bg, ML_DATUM);

    if (scanSecure[k]) {                           
      tft.fillRoundRect(378, cy - 1, 12, 9, 2, C_SUB);
      tft.drawRoundRect(380, cy - 8, 8, 10, 3, C_SUB);
    }

    int32_t rs = scanRSSI[k];                      
    int lit = (rs >= -55) ? 4 : (rs >= -65) ? 3 : (rs >= -75) ? 2 : 1;
    for (int b = 0; b < 4; b++) {
      int bh = 5 + b * 4;
      tft.fillRect(410 + b * 8, cy + 8 - bh, 5, bh, b < lit ? C_AQUA : C_TRACK);
    }
  }

  tft.fillRect(471, LY, 6, SCAN_VISIBLE_ROWS * SCAN_ROW_H - 4, C_BG);
  if (total > SCAN_VISIBLE_ROWS) {
    int trackH = SCAN_VISIBLE_ROWS * SCAN_ROW_H - 4;
    int thumbH = max(16, trackH * SCAN_VISIBLE_ROWS / total);
    int thumbY = LY + (trackH - thumbH) * scanScrollTop / (total - SCAN_VISIBLE_ROWS);
    tft.fillSmoothRoundRect(472, thumbY, 4, thumbH, 2, C_LINE, C_BG);
  }
}

void drawWifiScanPage() {
  tft.fillScreen(C_BG);
  drawHeader("Pilih Jaringan");
  char buf[40];
  if (scanCount > 0) snprintf(buf, sizeof(buf), "%d jaringan ditemukan", scanCount);
  else               snprintf(buf, sizeof(buf), "Tidak ada jaringan ditemukan");
  drawTxt(buf, 240, 274, F_XS, C_SUB, C_BG, MC_DATUM);
  drawFooter("UP/DOWN: pilih   |   SELECT: sambung   |   KIRI: kembali");
  drawWifiScanList();
}

void handleWifiScanInput(bool up, bool down, bool kiri, bool select) {
  const int total = scanCount + 1;
  if (kiri) {
    currentScreen = SCR_WIFI;
    drawSubPage();
    return;
  }
  if (up || down) {
    if (up)   scanIndex = (scanIndex + total - 1) % total;
    if (down) scanIndex = (scanIndex + 1) % total;
    if (scanIndex < scanScrollTop) scanScrollTop = scanIndex;
    if (scanIndex >= scanScrollTop + SCAN_VISIBLE_ROWS) scanScrollTop = scanIndex - SCAN_VISIBLE_ROWS + 1;
    drawWifiScanList();
    return;
  }
  if (select) {
    if (scanIndex == 0) {                          
      kbInputSSID = "";
      openWifiKeyboard(KB_SSID);
    } else {
      int k = scanIndex - 1;
      kbInputSSID = scanSSIDs[k];
      if (scanSecure[k]) openWifiKeyboard(KB_PASSWORD);
      else               beginWifiConnection(kbInputSSID, "", true, true);   
    }
  }
}

const int KB_X0 = 12, KB_Y0 = 90, KB_KW = 42, KB_KH = 36, KB_GAP = 4;
const int KB_CTRL_Y = 254, KB_CTRL_W = 86, KB_CTRL_GAP = 6;

void drawInputBox() {
  tft.fillSmoothRoundRect(12, 46, 456, 36, 10, C_CARD, C_BG);
  if (kbBuffer.length() == 0) {
    drawTxt("Ketik di sini", 26, 64, F_S, C_DIM, C_CARD, ML_DATUM);
    return;
  }
  String disp = kbBuffer;
  useFont(F_S);
  while (disp.length() > 1 && tft.textWidth((disp + "_").c_str()) > 420) disp.remove(0, 1);
  disp += "_";
  drawTxt(disp.c_str(), 26, 64, F_S, C_TEXT, C_CARD, ML_DATUM);
}

void drawKey(int row, int col, bool sel) {
  int x, y, w;
  char lbl[8];
  uint16_t fg = C_TEXT;

  if (row < KB_ROWS) {
    x = KB_X0 + col * (KB_KW + KB_GAP);
    y = KB_Y0 + row * (KB_KH + KB_GAP);
    w = KB_KW;
    char c = charGrid[row][col];
    if (!kbCaps && c >= 'A' && c <= 'Z') c += 32;
    lbl[0] = c; lbl[1] = 0;
  } else {
    x = KB_X0 + col * (KB_CTRL_W + KB_CTRL_GAP);
    y = KB_CTRL_Y;
    w = KB_CTRL_W;
    strncpy(lbl, controlLabels[col], sizeof(lbl) - 1);
    lbl[sizeof(lbl) - 1] = 0;
    if (col == 1 && kbCaps) fg = C_AQUA;
    if (col == 3) fg = C_RED;
    if (col == 4) fg = C_GREEN;
  }

  uint16_t bg = sel ? C_AQUA : C_CARD;
  tft.fillSmoothRoundRect(x, y, w, KB_KH, 7, bg, C_BG);
  drawTxt(lbl, x + w / 2, y + KB_KH / 2, F_S, sel ? C_DARKTXT : fg, bg, MC_DATUM);
}

void drawAllKeys() {
  for (int r = 0; r < KB_ROWS; r++)
    for (int c = 0; c < KB_COLS; c++)
      drawKey(r, c, r == kbCursorRow && c == kbCursorCol);
  for (int c = 0; c < 5; c++)
    drawKey(KB_ROWS, c, kbCursorRow == KB_ROWS && c == kbCursorCol);
}

void openWifiKeyboard(KbTarget t) {
  kbTarget = t;
  kbBuffer = "";
  kbCursorRow = 1;
  kbCursorCol = 0;
  currentScreen = SCR_WIFI_KEYBOARD;

  tft.fillScreen(C_BG);
  drawHeader(t == KB_SSID ? "Input SSID" : "Password WiFi");
  drawInputBox();
  drawAllKeys();

  if (t == KB_PASSWORD) {
    String info = "Jaringan: " + clipText(kbInputSSID, 300, F_XS);
    drawFooter(info.c_str());
  } else {
    drawFooter("Panah: pindah   |   SELECT: ketik");
  }
}

void handleKeyboardInput(bool up, bool down, bool kiri, bool kanan, bool select) {
  const int ROWS = KB_ROWS + 1;                    
  int oldR = kbCursorRow, oldC = kbCursorCol;

  if (up)   kbCursorRow = (kbCursorRow + ROWS - 1) % ROWS;
  if (down) kbCursorRow = (kbCursorRow + 1) % ROWS;

  if (kbCursorRow != oldR) {                       
    if (kbCursorRow == KB_ROWS) kbCursorCol = min(oldC / 2, 4);
    else if (oldR == KB_ROWS)   kbCursorCol = oldC * 2;
  }

  int n = (kbCursorRow == KB_ROWS) ? 5 : KB_COLS;
  if (kanan) kbCursorCol = (kbCursorCol + 1) % n;
  if (kiri)  kbCursorCol = (kbCursorCol + n - 1) % n;

  if (kbCursorRow != oldR || kbCursorCol != oldC) {
    drawKey(oldR, oldC, false);
    drawKey(kbCursorRow, kbCursorCol, true);
  }

  if (!select) return;

  if (kbCursorRow < KB_ROWS) {
    char c = charGrid[kbCursorRow][kbCursorCol];
    if (!kbCaps && c >= 'A' && c <= 'Z') c += 32;
    if (kbBuffer.length() < 63) { kbBuffer += c; drawInputBox(); }
  } else {
    switch (kbCursorCol) {
      case 0: if (kbBuffer.length() < 63) { kbBuffer += ' '; drawInputBox(); } break;
      case 1: kbCaps = !kbCaps; drawAllKeys(); break;
      case 2: if (kbBuffer.length() > 0) { kbBuffer.remove(kbBuffer.length() - 1); drawInputBox(); } break;
      case 3: currentScreen = SCR_WIFI; drawSubPage(); return;
      case 4:
        if (kbTarget == KB_SSID && kbBuffer.length() == 0) break;   
        confirmKeyboardInput();
        return;
    }
  }
}

void confirmKeyboardInput() {
  if (kbTarget == KB_SSID) {
    kbInputSSID = kbBuffer;
    openWifiKeyboard(KB_PASSWORD);
  } else {
    kbInputPass = kbBuffer;
    beginWifiConnection(kbInputSSID, kbInputPass, true, true);
  }
}

// ===============================================================
// MQTT FUNCTIONS
// ===============================================================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message;
  message.reserve(length);
  for (unsigned int i = 0; i < length; i++) message += (char)payload[i];

  Serial.println("\n=== MQTT MESSAGE ===");
  Serial.println("Topic   : " + String(topic));
  Serial.println("Payload : " + message);
}

bool connectMqtt() {
  if (WiFi.status() != WL_CONNECTED) {
    mqttConnected = false;
    return false;
  }

  if (mqttClient.connected()) {
    mqttConnected = true;
    return true;
  }

  Serial.println("Menghubungkan MQTT ke EMQX...");
  bool ok = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USERNAME, MQTT_PASSWORD);

  if (ok) {
    mqttConnected = true;
    Serial.println("MQTT CONNECTED");
    if (mqttClient.subscribe(MQTT_SUB_TOPIC)) {
      Serial.println("SUB berhasil: " + String(MQTT_SUB_TOPIC));
    }
  } else {
    mqttConnected = false;
  }
  return ok;
}

void serviceMqtt() {
  if (WiFi.status() != WL_CONNECTED) {
    mqttConnected = false;
    return;
  }

  if (!mqttClient.connected()) {
    mqttConnected = false;
    if (millis() - lastMqttReconnect >= MQTT_RECONNECT_INTERVAL) {
      lastMqttReconnect = millis();
      connectMqtt();
    }
  } else {
    mqttConnected = true;
    mqttClient.loop();
  }
}

void publishSensorDataMqtt() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (!mqttClient.connected()) return;

  DynamicJsonDocument doc(512);
  JsonObject water = doc.createNestedObject("water");
  water["ph"] = round(phValue * 100) / 100.0;
  water["tds"] = round(tdsValue);
  water["ec"] = round(ecValue);
  water["battery"] = 0;  

  doc["device_code"] = DEVICE_CODE;
  doc["latitude"] = latitude;
  doc["longitude"] = longitude;

  String payload;
  serializeJson(doc, payload);

  if (mqttClient.publish(MQTT_PUB_TOPIC, payload.c_str())) {
    Serial.println("MQTT publish berhasil:");
    Serial.println("Data  : " + payload);
  } else {
    Serial.println("MQTT publish GAGAL.");
  }
}
// KORTLINJE × XIAO ESP32-C6：Wi-Fi 時鐘 + U6 溫濕度
//
// 接線（74HCT245 方案，U3 已拆除）
//   D5  GPIO23 → 245 A1/A2/A3 → B1/B2/B3 → U1/U2/U4 CLK（R1、R4、R77）
//   D6  GPIO16 → 245 A4 → B4 → U1 DATA（R37）
//   D8  GPIO19 → 245 A5 → B5 → U2 DATA（R12）
//   D10 GPIO18 → 245 A6 → B6 → U4 DATA（R78）
//   D4  GPIO22 → U6 Enable
//   D7  GPIO17 ← 10k/20k 分壓 ← U6 PDM（U6 電源實測 4.8V）
//
// LED 座標對應參考 kobebeefg/ikea-clock-lab 的 IkeaMatrixMap；
// U6 溫濕度協定參考 VIPnytt/Kortlinje 的 EnvironmentExtension（MIT）。
//
// 開發環境：Arduino IDE + esp32 by Espressif 3.x，開發板選「XIAO_ESP32C6」。
// 不需要額外函式庫。

#include <WiFi.h>
#include <time.h>
#include "esp_timer.h"

// 型別放在最前面：Arduino IDE 會把自動產生的函式宣告插在第一個函式之前
struct Glyph { char c; uint8_t w; uint8_t r[7]; };
struct Edge { uint32_t delta; uint8_t level; };

// ───── 使用者設定 ─────
const char *WIFI_SSID = "你的WiFi名稱";   // 只支援 2.4 GHz
const char *WIFI_PASS = "你的WiFi密碼";
const char *TZ_INFO   = "CST-8";          // 台灣時區
const uint8_t BRIGHTNESS = 4;             // 0–7
const bool ROTATE180 = true;              // 畫面上下顛倒就改成 false
const bool USE_24H = true;

// ───── 腳位 ─────
const uint8_t PIN_CLK = 23;                     // D5
const uint8_t PIN_DATA[3] = {16, 19, 18};       // D6=U1, D8=U2, D10=U4
const uint8_t PIN_EN  = 22;                     // D4
const uint8_t PIN_PDM = 17;                     // D7

// ═════════════ VK1640 顯示 ═════════════
const uint8_t W = 42, H = 9;
const uint8_t HALF_US = 10;  // 和 ikea-clock-lab 相同的穩定時序

uint8_t ram[3][16];
uint8_t lastRam[3][16];
bool shown = false;

void clearFrame() { memset(ram, 0, sizeof(ram)); }

void setPixel(int x, int y, bool on) {
  if (x < 0 || x >= W || y < 0 || y >= H) return;
  if (ROTATE180) { x = W - 1 - x; y = H - 1 - y; }
  const int lx = x % 14;
  const int chip = 2 - x / 14;                 // 0=U1 1=U2 2=U4
  const int idx = lx < 6 ? 125 - 6 * y - lx : 71 - 8 * y - (lx - 6);
  uint8_t &b = ram[chip][idx / 8];
  const uint8_t m = 1U << (idx % 8);
  if (on) b |= m; else b &= ~m;
}

inline void clk(bool v) { digitalWrite(PIN_CLK, v); }
inline void dataAll(bool v) { for (auto p : PIN_DATA) digitalWrite(p, v); }

void busStart() {
  clk(LOW); dataAll(HIGH); delayMicroseconds(HALF_US);
  clk(HIGH); delayMicroseconds(HALF_US);
  dataAll(LOW); delayMicroseconds(HALF_US); clk(LOW);
}
void busStop() {
  clk(LOW); dataAll(LOW); delayMicroseconds(HALF_US);
  clk(HIGH); delayMicroseconds(HALF_US);
  dataAll(HIGH); delayMicroseconds(HALF_US);
}
// 三顆晶片共用 CLK，各自的 DATA 同時送出（LSB 先送）
void busBytes(uint8_t a, uint8_t b, uint8_t c) {
  const uint8_t v[3] = {a, b, c};
  for (uint8_t bit = 0; bit < 8; ++bit) {
    clk(LOW);
    for (uint8_t i = 0; i < 3; ++i) digitalWrite(PIN_DATA[i], (v[i] >> bit) & 1);
    delayMicroseconds(HALF_US); clk(HIGH);
    delayMicroseconds(HALF_US); clk(LOW);
  }
}
void busCommand(uint8_t c) { busStart(); busBytes(c, c, c); busStop(); }

void showFrame(bool force) {
  if (!force && shown && memcmp(ram, lastRam, sizeof(ram)) == 0) return;
  busCommand(0x40);                       // 自動遞增位址
  busStart(); busBytes(0xC0, 0xC0, 0xC0); // 從位址 0 開始
  for (int a = 0; a < 16; ++a) busBytes(ram[0][a], ram[1][a], ram[2][a]);
  busStop();
  busCommand(0x88 | (BRIGHTNESS & 7));    // 開顯示 + 亮度
  memcpy(lastRam, ram, sizeof(ram));
  shown = true;
}

void displayBegin() {
  pinMode(PIN_CLK, OUTPUT); clk(LOW);
  for (auto p : PIN_DATA) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  busStop();
  busCommand(0x80);                       // 先關顯示
  clearFrame(); showFrame(true);
}

// ═════════════ 5×7 字型 ═════════════
const Glyph FONT[] = {
  {'0',5,{0b01110,0b10001,0b10011,0b10101,0b11001,0b10001,0b01110}},
  {'1',5,{0b00100,0b01100,0b00100,0b00100,0b00100,0b00100,0b01110}},
  {'2',5,{0b01110,0b10001,0b00001,0b00010,0b00100,0b01000,0b11111}},
  {'3',5,{0b11111,0b00010,0b00100,0b00010,0b00001,0b10001,0b01110}},
  {'4',5,{0b00010,0b00110,0b01010,0b10010,0b11111,0b00010,0b00010}},
  {'5',5,{0b11111,0b10000,0b11110,0b00001,0b00001,0b10001,0b01110}},
  {'6',5,{0b00110,0b01000,0b10000,0b11110,0b10001,0b10001,0b01110}},
  {'7',5,{0b11111,0b00001,0b00010,0b00100,0b01000,0b01000,0b01000}},
  {'8',5,{0b01110,0b10001,0b10001,0b01110,0b10001,0b10001,0b01110}},
  {'9',5,{0b01110,0b10001,0b10001,0b01111,0b00001,0b00010,0b01100}},
  {'C',5,{0b01110,0b10001,0b10000,0b10000,0b10000,0b10001,0b01110}},
  {'%',5,{0b11000,0b11001,0b00010,0b00100,0b01000,0b10011,0b00011}},
  {'-',3,{0b000,0b000,0b000,0b111,0b000,0b000,0b000}},
  {'o',3,{0b010,0b101,0b010,0b000,0b000,0b000,0b000}},  // 度數符號
  {'.',1,{0,0,0,0,0,0,1}},
  {':',1,{0,0,1,0,1,0,0}},
  {' ',2,{0,0,0,0,0,0,0}},
};

const Glyph *glyph(char c) {
  for (auto &g : FONT) if (g.c == c) return &g;
  return nullptr;
}
int textWidth(const char *s) {
  int w = 0;
  for (; *s; ++s) if (auto g = glyph(*s)) w += g->w + 1;
  return w > 0 ? w - 1 : 0;
}
void drawText(int x, int y, const char *s) {
  for (; *s; ++s) {
    auto g = glyph(*s);
    if (!g) continue;
    for (int row = 0; row < 7; ++row)
      for (int col = 0; col < g->w; ++col)
        if (g->r[row] & (1 << (g->w - 1 - col))) setPixel(x + col, y + row, true);
    x += g->w + 1;
  }
}
void drawCentered(const char *s) { drawText((W - textWidth(s)) / 2, 1, s); }

// ═════════════ U6 溫濕度（Kortlinje 協定） ═════════════
const uint16_t MAX_EDGES = 200;
const uint32_t SYNC_MIN_US = 3200, SYNC_MAX_US = 4500, BIT_THRESHOLD_US = 1450;

volatile Edge edges[MAX_EDGES];
volatile uint16_t edgeCount = 0;
volatile bool capturing = false;
volatile uint32_t lastEdgeUs = 0;

float temperature = NAN;
int humidity = -1;
uint32_t lastReadMs = 0;

void IRAM_ATTR onPdmChange() {
  const uint32_t now = (uint32_t)esp_timer_get_time();
  if (!capturing) return;
  const uint16_t n = edgeCount;
  if (n < MAX_EDGES) {
    edges[n].delta = n == 0 ? 0 : now - lastEdgeUs;
    edges[n].level = digitalRead(PIN_PDM);
    lastEdgeUs = now;
    edgeCount = n + 1;
  }
}

bool parseFrame(uint16_t sync, uint8_t p[5]) {
  if (sync + 80 >= edgeCount) return false;
  memset(p, 0, 5);
  for (uint8_t bit = 0; bit < 40; ++bit) {
    p[bit / 8] <<= 1;
    if (edges[sync + 2 + bit * 2].delta > BIT_THRESHOLD_US) p[bit / 8] |= 1;
  }
  if (p[0] != 0xA5) return false;
  return (uint8_t)(p[0] + p[1] + p[2] + p[3]) == p[4];
}

bool readSensor() {
  noInterrupts(); edgeCount = 0; capturing = true; interrupts();
  digitalWrite(PIN_EN, HIGH);
  const uint32_t t0 = millis();
  while (millis() - t0 < 650 && edgeCount < 164) delay(1);
  capturing = false;
  digitalWrite(PIN_EN, LOW);

  const uint16_t n = edgeCount;
  Serial.printf("[U6] 收到 %u 個邊沿\n", n);
  if (n < 82) return false;
  uint8_t p[5];
  for (uint16_t i = 1; i < n - 80; ++i) {
    if (edges[i].level == HIGH && edges[i].delta >= SYNC_MIN_US && edges[i].delta <= SYNC_MAX_US
        && parseFrame(i, p)) {
      humidity = p[3];
      temperature = (int16_t)((p[2] << 8) | p[1]) / 10.0f;
      Serial.printf("[U6] 溫度 %.1f°C 濕度 %d%%\n", temperature, humidity);
      return true;
    }
  }
  Serial.println("[U6] 找不到有效資料（檢查 Enable／PDM 是否接反）");
  return false;
}

void sensorBegin() {
  pinMode(PIN_EN, OUTPUT); digitalWrite(PIN_EN, LOW);
  pinMode(PIN_PDM, INPUT);  // 分壓的 20k 已經拉低，不開內建下拉
  attachInterrupt(digitalPinToInterrupt(PIN_PDM), onPdmChange, CHANGE);
}

// ═════════════ 畫面 ═════════════
void drawClock(const tm &t, bool colon) {
  int h = t.tm_hour;
  if (!USE_24H) { h %= 12; if (h == 0) h = 12; }
  char s[8];
  snprintf(s, sizeof s, "%02d:%02d", h, t.tm_min);
  clearFrame(); drawCentered(s);
  if (!colon) {                      // 冒號閃爍：只熄掉那兩點，數字不移動
    const int cx = (W - textWidth(s)) / 2 + 12;
    setPixel(cx, 3, false); setPixel(cx, 5, false);
  }
}

void drawTemperature() {
  clearFrame();
  if (isnan(temperature)) { drawCentered("--oC"); return; }
  char s[12]; snprintf(s, sizeof s, "%.1foC", temperature);
  drawCentered(s);
}

void drawHumidity() {
  clearFrame();
  if (humidity < 0) { drawCentered("--%"); return; }
  char s[8]; snprintf(s, sizeof s, "%d%%", humidity);
  drawCentered(s);
}

// ═════════════ 主程式 ═════════════
void setup() {
  Serial.begin(115200);
  displayBegin();
  sensorBegin();

  clearFrame(); drawCentered("--:--"); showFrame(false);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  configTzTime(TZ_INFO, "time.stdtime.gov.tw", "pool.ntp.org");

  delay(500);
  readSensor();
  lastReadMs = millis();
}

void loop() {
  // 每 60 秒讀一次溫濕度（讀取約 0.65 秒，期間畫面維持不變）
  if (millis() - lastReadMs > 60000) {
    readSensor();
    lastReadMs = millis();
  }

  // 16 秒循環：時間 10 秒 → 溫度 3 秒 → 濕度 3 秒
  const uint32_t phase = millis() % 16000;
  time_t now = time(nullptr);
  tm t; localtime_r(&now, &t);
  const bool timeValid = now > 1700000000;

  if (phase < 10000 || (isnan(temperature) && humidity < 0)) {
    if (timeValid) drawClock(t, (millis() / 500) % 2 == 0);
    else { clearFrame(); drawCentered("--:--"); }
  } else if (phase < 13000) {
    drawTemperature();
  } else {
    drawHumidity();
  }
  showFrame(false);
  delay(50);
}

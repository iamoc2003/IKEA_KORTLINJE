#pragma once
// U6 溫濕度：Enable 拉高後 U6 會在 PDM 線上送出 40 位元訊框
//   [0xA5][溫度 LSB][溫度 MSB][濕度][checksum = 前四位元組相加]
// 同步脈衝為 3.2–4.5 ms 的低電位；資料位元的低電位 > 1.45 ms 為 1。
// 協定來自 VIPnytt/Kortlinje 的 ClimateExtension（MIT）。
// 這裡改成非阻塞：中斷記錄邊沿，loop() 到時間再解碼，讀取期間畫面照常更新。
#include <Arduino.h>
#include "esp_timer.h"
#include "soc/gpio_reg.h"
#include "Config.h"

namespace Climate {
struct Edge { uint32_t delta; uint8_t level; };

constexpr uint16_t MAX_EDGES = 200;
constexpr uint32_t SYNC_MIN_US = 3200, SYNC_MAX_US = 4500, BIT_THRESHOLD_US = 1450;
constexpr uint32_t CAPTURE_MS = 650;

volatile Edge edges[MAX_EDGES];
volatile uint16_t edgeCount = 0;
volatile bool capturing = false;
volatile uint32_t lastEdgeUs = 0;

float temperature = NAN;
int humidity = -1;
uint32_t okCount = 0, failCount = 0;
bool active = false;
uint32_t startedMs = 0, lastMs = 0;
bool fresh = false;

void IRAM_ATTR onEdge() {
  if (!capturing) return;
  const uint32_t now = (uint32_t)esp_timer_get_time();
  const uint16_t n = edgeCount;
  if (n < MAX_EDGES) {
    edges[n].delta = n == 0 ? 0 : now - lastEdgeUs;
    edges[n].level = (REG_READ(GPIO_IN_REG) >> PIN_PDM) & 1;
    lastEdgeUs = now;
    edgeCount = n + 1;
  }
}

bool parseAt(uint16_t sync, uint8_t p[5]) {
  if (sync + 80 >= edgeCount) return false;
  memset(p, 0, 5);
  for (uint8_t bit = 0; bit < 40; ++bit) {
    p[bit / 8] <<= 1;
    if (edges[sync + 2 + bit * 2].delta > BIT_THRESHOLD_US) p[bit / 8] |= 1;
  }
  return p[0] == 0xA5 && (uint8_t)(p[0] + p[1] + p[2] + p[3]) == p[4];
}

bool decode() {
  const uint16_t n = edgeCount;
  if (n < 82) return false;
  uint8_t p[5];
  for (uint16_t i = 1; i + 80 < n; ++i) {
    if (edges[i].level == HIGH && edges[i].delta >= SYNC_MIN_US && edges[i].delta <= SYNC_MAX_US &&
        parseAt(i, p)) {
      humidity = p[3];
      temperature = (int16_t)((p[2] << 8) | p[1]) / 10.0f + TEMP_OFFSET_C;
      return true;
    }
  }
  return false;
}

void begin() {
  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_EN, LOW);
  pinMode(PIN_PDM, INPUT);  // 分壓電阻已經把線拉低，不開內建上下拉
  attachInterrupt(digitalPinToInterrupt(PIN_PDM), onEdge, CHANGE);
  lastMs = millis() - CLIMATE_PERIOD_S * 1000UL + 500;  // 開機 0.5 秒後第一次讀取
}

// 回傳 true 表示剛讀到新數值
bool handle() {
  const uint32_t now = millis();
  if (!active && now - lastMs >= CLIMATE_PERIOD_S * 1000UL) {
    noInterrupts(); edgeCount = 0; capturing = true; interrupts();
    digitalWrite(PIN_EN, HIGH);
    active = true;
    startedMs = now;
  } else if (active && (now - startedMs >= CAPTURE_MS || edgeCount >= MAX_EDGES)) {
    capturing = false;
    digitalWrite(PIN_EN, LOW);
    active = false;
    lastMs = now;
    if (decode()) {
      ++okCount;
      Serial.printf("[U6] %.1f°C %d%%（%u 個邊沿）\n", temperature, humidity, edgeCount);
      return true;
    }
    ++failCount;
    Serial.printf("[U6] 解碼失敗，收到 %u 個邊沿（檢查 Enable／PDM 是否接反、分壓是否正確）\n", edgeCount);
  }
  return false;
}
}  // namespace Climate

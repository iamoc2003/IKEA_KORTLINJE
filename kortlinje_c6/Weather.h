#pragma once
// 室外天氣：先用公開 IP 查出大概位置（ip-api.com），再向 Open-Meteo 查目前天氣。
// 兩個服務都免金鑰、走 HTTP；查詢放在獨立的 FreeRTOS 任務，網路慢的時候也不會卡住畫面與按鍵。
// 天氣代碼是 WMO 4677（Open-Meteo 的 weather_code），只用來挑圖示。
#include <WiFi.h>
#include <HTTPClient.h>
#include "Config.h"
#include "Panel.h"

namespace Weather {
enum Icon : uint8_t { NONE, CLEAR, PARTLY, CLOUDY, FOG, RAIN, SNOW, THUNDER };
constexpr uint8_t ICON_W = 9, ICON_H = 9;
constexpr uint32_t STALE_MS = 3 * 3600000UL;  // 超過 3 小時沒更新就不顯示圖示

volatile uint8_t icon = NONE;
volatile bool isDay = true;
volatile int code = -1;
volatile uint32_t updatedMs = 0;
float outdoor = NAN;
float lat = WEATHER_LAT, lon = WEATHER_LON;
char city[32] = "";
uint32_t okCount = 0, failCount = 0;

// 9×9 圖示，'#' = 亮；可以直接改圖
const char *const SUN[ICON_H] = {
  "....#....",
  ".#.....#.",
  "...###...",
  "..#####..",
  "#.#####.#",
  "..#####..",
  "...###...",
  ".#.....#.",
  "....#....",
};
const char *const MOON[ICON_H] = {
  "..####...",
  ".##......",
  "##.......",
  "##.......",
  "##.......",
  "##.......",
  "##.......",
  ".##....#.",
  "..#####..",
};
const char *const PARTLY_SUN[ICON_H] = {
  "..#......",
  ".###.....",
  "#####....",
  ".###.##..",
  "..#.#..#.",
  "...#....#",
  "...#....#",
  "....####.",
  ".........",
};
const char *const PARTLY_MOON[ICON_H] = {
  ".##......",
  "#........",
  "#........",
  ".##..##..",
  "....#..#.",
  "...#....#",
  "...#....#",
  "....####.",
  ".........",
};
const char *const CLOUD[ICON_H] = {
  ".........",
  ".........",
  "...###...",
  "..#...##.",
  ".#......#",
  "#.......#",
  "#.......#",
  ".#######.",
  ".........",
};
const char *const FOG_ART[ICON_H] = {
  ".........",
  ".#######.",
  ".........",
  "#######..",
  ".........",
  "..#######",
  ".........",
  ".#######.",
  ".........",
};
const char *const RAIN_ART[ICON_H] = {
  "...###...",
  "..#...##.",
  ".#......#",
  "#.......#",
  ".#######.",
  ".........",
  "..#..#..#",
  ".#..#..#.",
  ".........",
};
const char *const SNOW_ART[ICON_H] = {
  "...###...",
  "..#...##.",
  ".#......#",
  "#.......#",
  ".#######.",
  ".........",
  ".#...#...",
  ".........",
  "...#...#.",
};
const char *const THUNDER_ART[ICON_H] = {
  "...###...",
  "..#...##.",
  ".#......#",
  "#.......#",
  ".####.##.",
  "....#....",
  "...####..",
  ".....#...",
  "....#....",
};

Icon iconFor(int c) {
  if (c <= 1) return CLEAR;
  if (c == 2) return PARTLY;
  if (c == 3) return CLOUDY;
  if (c == 45 || c == 48) return FOG;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return SNOW;
  if (c >= 95) return THUNDER;
  return RAIN;  // 51–67 毛毛雨／雨／凍雨、80–82 陣雨
}

const char *const *art() {
  switch (icon) {
    case CLEAR: return isDay ? SUN : MOON;
    case PARTLY: return isDay ? PARTLY_SUN : PARTLY_MOON;
    case CLOUDY: return CLOUD;
    case FOG: return FOG_ART;
    case RAIN: return RAIN_ART;
    case SNOW: return SNOW_ART;
    case THUNDER: return THUNDER_ART;
    default: return nullptr;
  }
}

bool valid() { return icon != NONE && millis() - updatedMs < STALE_MS; }

// 圖示佔滿面板高度（y = 0–8），x0 為左緣
void draw(int x0) {
  const char *const *a = art();
  if (!a) return;
  for (int y = 0; y < ICON_H; ++y)
    for (int x = 0; x < ICON_W; ++x)
      if (a[y][x] == '#') Panel::setPixel(x0 + x, y);
}

// ───── 網路查詢（只在天氣任務裡呼叫） ─────
bool get(const char *url, String &body) {
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(url)) return false;
  const int rc = http.GET();
  if (rc == HTTP_CODE_OK) body = http.getString();
  else Serial.printf("[WX] HTTP %d：%s\n", rc, url);
  http.end();
  return rc == HTTP_CODE_OK;
}

// 在 body 的 from 之後找 "key": 並讀出數字（簡易 JSON 解析，不需要 ArduinoJson）
bool number(const String &body, const char *key, float &out, int from = 0) {
  const String k = String('"') + key + "\":";
  const int i = body.indexOf(k, from);
  if (i < 0) return false;
  char *end;
  out = strtof(body.c_str() + i + k.length(), &end);
  return end != body.c_str() + i + k.length();
}

bool locate() {
  String body;
  if (!get("http://ip-api.com/json/?fields=status,city,lat,lon", body)) return false;
  float la, lo;
  if (body.indexOf("\"success\"") < 0 || !number(body, "lat", la) || !number(body, "lon", lo)) {
    Serial.printf("[WX] 定位失敗：%s\n", body.c_str());
    return false;
  }
  lat = la; lon = lo;
  const int c = body.indexOf("\"city\":\"");
  if (c >= 0) {
    size_t n = 0;
    for (int i = c + 8; i < (int)body.length() && body[i] != '"' && n < sizeof city - 1; ++i)
      if (body[i] != '\\') city[n++] = body[i];
    city[n] = 0;
  }
  Serial.printf("[WX] 位置：%s（%.3f, %.3f）\n", city, lat, lon);
  return true;
}

bool update() {
  char url[192];
  snprintf(url, sizeof url,
           "http://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f"
           "&current=temperature_2m,weather_code,is_day",
           lat, lon);
  String body;
  if (!get(url, body)) return false;
  const int cur = body.indexOf("\"current\":{");  // 跳過 current_units 裡同名的單位欄位
  float c, d, t;
  if (cur < 0 || !number(body, "weather_code", c, cur) || !number(body, "is_day", d, cur)) {
    Serial.printf("[WX] 回應無法解析：%s\n", body.c_str());
    return false;
  }
  if (number(body, "temperature_2m", t, cur)) outdoor = t;
  code = (int)c;
  isDay = d != 0;
  icon = iconFor(code);
  updatedMs = millis();
  Serial.printf("[WX] 天氣代碼 %d、%s、室外 %.1f°C\n", code, isDay ? "白天" : "夜間", outdoor);
  return true;
}

void task(void *) {
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) { vTaskDelay(pdMS_TO_TICKS(2000)); continue; }
    const bool located = (!isnan(lat) && !isnan(lon)) || locate();
    const bool ok = located && update();
    if (ok) ++okCount; else ++failCount;
    vTaskDelay(pdMS_TO_TICKS(ok ? WEATHER_PERIOD_MIN * 60000UL : 60000UL));  // 失敗 1 分鐘後重試
  }
}

void begin() {
  if (USE_WEATHER) xTaskCreate(task, "weather", 8192, nullptr, 1, nullptr);
}
}  // namespace Weather

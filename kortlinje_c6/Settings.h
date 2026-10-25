#pragma once
// 可在執行中修改的設定，存放在 NVS（斷電保留）。
#include <Preferences.h>

namespace Settings {
enum Page : uint8_t { AUTO, CLOCK, DATE, WEEKDAY, TEMPERATURE, WEATHER, HUMIDITY, TICKER, PAGE_COUNT };
enum Night : uint8_t { NIGHT_NONE, NIGHT_DIM, NIGHT_OFF };
const char *PAGE_NAMES[] = {"AUTO", "CLOCK", "DATE", "DAY", "INDOOR", "WEATHER", "HUMI", "TEXT"};

struct Values {
  uint8_t brightness = 4;     // 0–7
  uint8_t page = AUTO;
  uint8_t night = NIGHT_DIM;  // 環境變暗時：不動作／調到最暗／關閉顯示
  bool use24h = true;
  bool keyClick = true;
  bool hourlyChime = false;
  bool alarmOn = false;
  uint8_t alarmH = 7, alarmM = 0;
  char ticker[96] = "Hej KORTLINJE";
};

Values v;
Preferences prefs;

void begin() {
  prefs.begin("kortlinje", false);
  if (prefs.getBytesLength("v1") == sizeof(Values)) prefs.getBytes("v1", &v, sizeof(Values));
  v.ticker[sizeof(v.ticker) - 1] = 0;
  if (v.brightness > 7) v.brightness = 4;
  if (v.page >= PAGE_COUNT) v.page = AUTO;
}

void save() { prefs.putBytes("v1", &v, sizeof(Values)); }
}  // namespace Settings

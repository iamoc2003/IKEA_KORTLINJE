#pragma once
// 可在執行中修改的設定，存放在 NVS（斷電保留）。
#include <Preferences.h>

namespace Settings {
// 新頁面加在最後，已存的頁面編號才不會跑掉
enum Page : uint8_t { AUTO, CLOCK, DATE, WEEKDAY, TEMPERATURE, WEATHER, HUMIDITY, LUNAR, TEXT, ANNIV, PAGE_COUNT };
enum Night : uint8_t { NIGHT_NONE, NIGHT_DIM, NIGHT_OFF };
const char *PAGE_NAMES[] = {"AUTO", "CLOCK", "DATE", "DAY", "INDOOR", "WEATHER", "HUMI", "LUNAR", "TEXT", "ANNIV"};

constexpr uint8_t ALARMS = 2;
struct Alarm {
  bool on;
  uint8_t h, m;
};

// 紀念日：month = 0 表示空位；lunar = 用農曆月日；year > 0 時顯示「第 N 週年」（只對國曆有效）
constexpr uint8_t ANNIVS = 8;
struct Anniv {
  uint8_t month, day;
  uint8_t lunar;
  uint8_t reserved;
  uint16_t year;
  char name[32];
};

struct Values {
  uint8_t brightness = 4;     // 0–7
  uint8_t page = AUTO;
  uint8_t night = NIGHT_DIM;  // 環境變暗時：不動作／調到最暗／關閉顯示
  bool use24h = true;
  bool keyClick = true;
  bool hourlyChime = false;
  Alarm alarms[ALARMS] = {{false, 7, 0}, {false, 8, 0}};
  char ticker[96] = "";  // 跑馬燈頁已移除，不再使用；保留這個欄位，後面欄位的存檔位置才不會跑掉
  // 新欄位一律加在最後：讀到較短的舊存檔時，後面的欄位保留預設值
  uint8_t volume = 10;  // 蜂鳴器音量 0–10
  bool hourlyScene = true;  // 整點動畫（與整點報時聲各自獨立）
  char text[192] = "";      // 自訂文字頁（UTF-8，可含中文，約 60 個中文字）
  Anniv annivs[ANNIVS] = {};
  uint8_t annivDays = 3;    // 紀念日前幾天開始提醒（0 = 只有當天）
};

// 舊版（只有一組鬧鐘）的存檔格式，讀到時轉成第 1 組鬧鐘
struct ValuesV1 {
  uint8_t brightness, page, night;
  bool use24h, keyClick, hourlyChime, alarmOn;
  uint8_t alarmH, alarmM;
  char ticker[96];
};

Values v;
Preferences prefs;

void save() { prefs.putBytes("v2", &v, sizeof(Values)); }

void begin() {
  prefs.begin("kortlinje", false);
  // 最早的 v2 存檔到 ticker 為止（沒有 volume）
  const size_t n = prefs.getBytesLength("v2");
  if (n >= offsetof(Values, volume) && n <= sizeof(Values)) {
    prefs.getBytes("v2", &v, n);
  } else if (prefs.getBytesLength("v1") == sizeof(ValuesV1)) {
    ValuesV1 o;
    prefs.getBytes("v1", &o, sizeof o);
    v.brightness = o.brightness; v.page = o.page; v.night = o.night;
    v.use24h = o.use24h; v.keyClick = o.keyClick; v.hourlyChime = o.hourlyChime;
    v.alarms[0] = {o.alarmOn, o.alarmH, o.alarmM};
    save();
    prefs.remove("v1");
  }
  if (v.brightness > 7) v.brightness = 4;
  if (v.page >= PAGE_COUNT) v.page = AUTO;
  if (v.volume > 10) v.volume = 10;
  v.text[sizeof v.text - 1] = 0;
  if (v.annivDays > 30) v.annivDays = 3;
  for (Anniv &a : v.annivs) {
    a.name[sizeof a.name - 1] = 0;
    if (a.month < 1 || a.month > 12 || a.day < 1 || a.day > 31) a.month = 0;
  }
  for (Alarm &a : v.alarms) { a.h %= 24; a.m %= 60; }
}
}  // namespace Settings

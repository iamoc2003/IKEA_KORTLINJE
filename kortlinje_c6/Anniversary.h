#pragma once
// 紀念日提醒：最多 8 筆，可選國曆或農曆月日，當天以及前 N 天會在畫面上顯示。
//   今天：「名稱 今天」，有設定年份的國曆紀念日則顯示「名稱 3週年」
//   之前：「名稱 還有3天」
// 結果文字存在 text（給自動輪播／ANNIV 頁用），當天的存在 today（給提醒用）。
#include <time.h>
#include "Settings.h"
#include "Lunar.h"

namespace Anniv {
char text[384] = "";   // 今天與即將到來的紀念日，用空白隔開
char today[192] = "";  // 只有今天的
int32_t cacheKey = -1;
bool dirty = true;     // 設定被修改後要重算

inline bool isLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

// 某一天（已正規化的 tm）是否為這筆紀念日
bool occursOn(const Settings::Anniv &a, const tm &d) {
  if (!a.month) return false;
  if (a.lunar) {
    Lunar::Date ld;
    if (!Lunar::fromSolar(d.tm_year + 1900, d.tm_mon + 1, d.tm_mday, ld) || ld.leap) return false;
    return ld.month == a.month && ld.day == a.day;
  }
  if (d.tm_mon + 1 == a.month && d.tm_mday == a.day) return true;
  // 2/29 的紀念日在平年改到 2/28
  return a.month == 2 && a.day == 29 && d.tm_mon == 1 && d.tm_mday == 28 && !isLeap(d.tm_year + 1900);
}

void append(char *buf, size_t size, const char *s) {
  const size_t n = strlen(buf);
  if (n) {
    if (n + 4 >= size) return;
    strlcat(buf, "   ", size);
  }
  strlcat(buf, s, size);
}

void describe(char *out, size_t size, const Settings::Anniv &a, int daysAhead, const tm &d) {
  if (daysAhead > 0) {
    snprintf(out, size, "%s 還有%d天", a.name, daysAhead);
  } else if (!a.lunar && a.year > 0 && d.tm_year + 1900 > a.year) {
    snprintf(out, size, "%s %d週年", a.name, d.tm_year + 1900 - a.year);
  } else {
    snprintf(out, size, "%s 今天", a.name);
  }
}

// 需要重算時才算（每天一次，或設定被改過）；時間還沒同步時清空
void refresh(const tm &t, bool valid) {
  const int32_t key = valid ? (t.tm_year * 400 + t.tm_yday) : -2;
  if (!dirty && key == cacheKey) return;
  dirty = false;
  cacheKey = key;
  text[0] = today[0] = 0;
  if (!valid) return;
  char item[96];
  for (uint8_t k = 0; k <= Settings::v.annivDays; ++k) {
    tm d = t;
    d.tm_mday += k;
    d.tm_hour = 12; d.tm_min = 0; d.tm_sec = 0; d.tm_isdst = -1;
    mktime(&d);  // 正規化日期（跨月、跨年）
    for (const Settings::Anniv &a : Settings::v.annivs) {
      if (!occursOn(a, d)) continue;
      describe(item, sizeof item, a, k, d);
      append(text, sizeof text, item);
      if (k == 0) append(today, sizeof today, item);
    }
  }
}
}  // namespace Anniv

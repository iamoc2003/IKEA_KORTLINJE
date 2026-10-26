#pragma once
// 農曆：國曆換算農曆月日，並用 7×9 點陣中文字顯示（例如「九月十七」「閏六月初八」）。
// 資料表由 .NET ChineseLunisolarCalendar 產生（2000–2100 年），每年一個 32 位元值：
//   bit 0–12  第 i 個月（含閏月，依實際順序）為大月 30 天則為 1，否則 29 天
//   bit 13–16 閏月在第幾個月（閏六月 = 7）；0 = 無閏月
//   bit 17–22 正月初一是國曆該年的第幾天（從 0 起算）
#include "Panel.h"

namespace Lunar {
constexpr int FIRST_YEAR = 2000;
const uint32_t INFO[] = {
  0x0460693, 0x02EB52B, 0x054052B, 0x03E0A5B, 0x02A755A, 0x04E056A, 0x0391B55, 0x0600BA4,
  0x04A0B49, 0x032DA93, 0x0580A95, 0x042052D, 0x02CAAAD, 0x0500AB5, 0x03D55AA, 0x06205D2,
  0x04C0DA5, 0x036FD4A, 0x05C0D4A, 0x0460C95, 0x030B52E, 0x0540556, 0x03E0AB5, 0x02A75B2,
  0x05006D2, 0x038EEA5, 0x05E0725, 0x048064B, 0x032CC97, 0x0560CAB, 0x042055A, 0x02C8AD6,
  0x0520B69, 0x03D9752, 0x0620B52, 0x04C0B25, 0x036FA4B, 0x05A0A4B, 0x04404AB, 0x02EC55B,
  0x05405AD, 0x03E0B6A, 0x02A7B52, 0x0500D92, 0x03B1D25, 0x05E0D25, 0x0480A55, 0x032D4AD,
  0x05804B6, 0x04005B5, 0x02C8DAA, 0x0520EC9, 0x03F3E92, 0x0620E92, 0x04C0D26, 0x036EA56,
  0x05A0A57, 0x04404D6, 0x02EA6D5, 0x0540755, 0x0400749, 0x0288E93, 0x04E0693, 0x039152B,
  0x05E052B, 0x0460A5B, 0x032D55A, 0x058056A, 0x0420B65, 0x02CB74A, 0x0520B4A, 0x03D3A95,
  0x0620A95, 0x04A052D, 0x034EAAD, 0x05A0AB5, 0x04605AA, 0x02EABA5, 0x0540DA5, 0x0400D4A,
  0x02A9C95, 0x04E0C96, 0x039194E, 0x05E0556, 0x0480AB5, 0x032D5B2, 0x05806D2, 0x0420EA5,
  0x02EAE4A, 0x050064B, 0x03B2C97, 0x06004AB, 0x04A055B, 0x034EAD6, 0x05A0B6A, 0x0460752,
  0x030B725, 0x0540B25, 0x03E0A8B, 0x028749B, 0x04E04AB,
};
constexpr int LAST_YEAR = FIRST_YEAR + sizeof(INFO) / sizeof(INFO[0]) - 1;

struct Date {
  uint8_t month, day;  // 1–12、1–30
  bool leap;
};

// 1970-01-01 起算的天數（Howard Hinnant 的 days_from_civil）
int32_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const int yoe = y - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

int32_t newYear(int y) { return daysFromCivil(y, 1, 1) + (INFO[y - FIRST_YEAR] >> 17 & 0x3F); }

// 國曆 y/m/d → 農曆；超出資料表範圍回傳 false
bool fromSolar(int y, int m, int d, Date &out) {
  if (y < FIRST_YEAR || y > LAST_YEAR) return false;
  const int32_t days = daysFromCivil(y, m, d);
  int ly = y;
  if (days < newYear(ly)) --ly;  // 還沒過農曆年，算前一年
  if (ly < FIRST_YEAR) return false;
  const uint32_t info = INFO[ly - FIRST_YEAR];
  const int leap = info >> 13 & 0xF;
  int32_t off = days - newYear(ly);
  for (int i = 0; i < (leap ? 13 : 12); ++i) {
    const int len = (info >> i & 1) ? 30 : 29;
    if (off < len) {
      out.leap = leap && i == leap - 1;
      out.month = leap && i >= leap - 1 ? i : i + 1;
      out.day = off + 1;
      return true;
    }
    off -= len;
  }
  return false;
}

// ───── 7×9 中文點陣字 ─────
enum Glyph : uint8_t { G1, G2, G3, G4, G5, G6, G7, G8, G9, G10, ZHENG, YUE, CHU, NIAN, RUN };
constexpr uint8_t GW = 7, GH = 9;
const char *const UTF8[] = {"一", "二", "三", "四", "五", "六", "七", "八", "九", "十", "正", "月", "初", "廿", "閏"};
const char *const GLYPHS[][GH] = {
  {".......", ".......", ".......", ".......", "#######", ".......", ".......", ".......", "......."},  // 一
  {".......", ".......", ".#####.", ".......", ".......", ".......", "#######", ".......", "......."},  // 二
  {".......", ".#####.", ".......", ".......", "..###..", ".......", ".......", "#######", "......."},  // 三
  {".......", "#######", "#.#.#.#", "#.#.#.#", "#.#.#.#", "##...##", "#.....#", "#######", "......."},  // 四
  {"#######", "...#...", "...#...", ".#####.", "..#..#.", "..#..#.", "..#..#.", "#######", "......."},  // 五
  {"...#...", "....#..", "#######", ".......", "..#.#..", ".#...#.", ".#...#.", "#.....#", "......."},  // 六
  {".......", "..#....", "..#...#", "..####.", "###....", "..#....", "..#...#", "..#...#", "...###."},  // 七
  {".......", "..#.#..", "..#.#..", "..#.#..", ".#...#.", ".#...#.", "#.....#", "#.....#", "......."},  // 八
  {".......", "..#....", "..#....", "######.", "..#..#.", "..#..#.", ".#...#.", ".#...#.", "#....##"},  // 九
  {"...#...", "...#...", "...#...", "#######", "...#...", "...#...", "...#...", "...#...", "...#..."},  // 十
  {"#######", "...#...", "...#...", ".#.###.", ".#.#...", ".#.#...", ".#.#...", "#######", "......."},  // 正
  {".#####.", ".#...#.", ".#####.", ".#...#.", ".#####.", ".#...#.", ".#...#.", "#....#.", "#...##."},  // 月
  {".#.####", "###...#", "..#.#.#", ".#..#.#", "##..#.#", ".##.#.#", ".#..#.#", ".#.#..#", ".##..##"},  // 初
  {".......", ".#...#.", ".#...#.", "#######", ".#...#.", ".#...#.", ".#...#.", ".#####.", "......."},  // 廿
  {"###.###", "#.#.#.#", "###.###", "#.....#", "#.###.#", "#..#..#", "#.###.#", "#..#..#", "#.###.#"},  // 閏
};

// 組出要顯示的字：[閏]月份＋月＋日，最多 6 個字
uint8_t glyphs(const Date &d, uint8_t g[6]) {
  uint8_t n = 0;
  if (d.leap) g[n++] = RUN;
  if (d.month == 1) g[n++] = ZHENG;
  else if (d.month <= 10) g[n++] = G1 + d.month - 1;
  else { g[n++] = G10; g[n++] = G1 + d.month - 11; }
  g[n++] = YUE;
  if (d.day <= 10) { g[n++] = CHU; g[n++] = G1 + d.day - 1; }                 // 初一–初十
  else if (d.day < 20) { g[n++] = G10; g[n++] = G1 + d.day - 11; }            // 十一–十九
  else if (d.day == 20) { g[n++] = G2; g[n++] = G10; }                        // 二十
  else if (d.day < 30) { g[n++] = NIAN; g[n++] = G1 + d.day - 21; }           // 廿一–廿九
  else { g[n++] = G3; g[n++] = G10; }                                         // 三十
  return n;
}

// 給網頁用的 UTF-8 文字
String text(const Date &d) {
  uint8_t g[6];
  const uint8_t n = glyphs(d, g);
  String s;
  for (uint8_t i = 0; i < n; ++i) s += UTF8[g[i]];
  return s;
}

// 置中顯示；超過面板寬度（閏十一月這類 6 個字）就捲動
void draw(const Date &d) {
  uint8_t g[6];
  const uint8_t n = glyphs(d, g);
  const int w = n * (GW + 1) - 1;
  int x0 = (Panel::W - w) / 2;
  if (w > Panel::W) x0 = Panel::W - (int)((millis() / 50) % (w + Panel::W));
  for (uint8_t i = 0; i < n; ++i)
    for (int y = 0; y < GH; ++y)
      for (int x = 0; x < GW; ++x)
        if (GLYPHS[g[i]][y][x] == '#') Panel::setPixel(x0 + i * (GW + 1) + x, y);
}
}  // namespace Lunar

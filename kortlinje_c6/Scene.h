#pragma once
// 整點動畫：每個整點依那個時段的特點播一段約 3.6 秒的小劇場，播完由主程式接著顯示時間。
//   0 煙火（跨日）  1–4、23 睡覺  5–6 日出  7 鬧鐘叫起床  8 上班  9、11、13、14 打電腦
//   10、15 咖啡／下午茶  12、19 吃飯  16 運動  17 下班  18 日落  20–21 跳舞  22 星空
// 非阻塞：render() 每次依經過時間重畫一格，期間按鍵與鬧鐘照常運作。
// 圖都是 ASCII（'#' = 亮），想改造型直接改字元。
#include "Panel.h"
#include "Dance.h"
#include "Weather.h"

namespace Scene {
enum Id : uint8_t { NONE, FIREWORKS, SLEEP, SUNRISE, WAKE, TO_WORK, WORK, COFFEE, MEAL, EXERCISE, TO_HOME,
                    SUNSET, DANCE, STARRY };
constexpr uint32_t LENGTH_MS = 3600;

const uint8_t BY_HOUR[24] = {
  FIREWORKS, SLEEP, SLEEP,  SLEEP,    SLEEP,   SUNRISE, SUNRISE, WAKE,   //  0–7
  TO_WORK,   WORK,  COFFEE, WORK,     MEAL,    WORK,    WORK,    COFFEE, //  8–15
  EXERCISE,  TO_HOME, SUNSET, MEAL,   DANCE,   DANCE,   STARRY,  SLEEP,  // 16–23
};

uint8_t current = NONE;
uint32_t startMs = 0;

// ───── 圖 ─────
const char *const BED[] = {  // 側睡的人＋床
  ".##..........",
  "#..#.........",
  ".##.#########",
  "#############",
  "#...........#",
};
const char *const Z_SMALL[] = {"###", ".#.", "###"};
const char *const Z_BIG[] = {"####", "..#.", ".#..", "####"};
const char *const CRESCENT[] = {".##", "#..", "#..", "#..", ".##"};

const char *const ALARM_CLOCK[] = {
  "##.....##",
  "#.#####.#",
  ".#..#..#.",
  "#...#...#",
  "#...#...#",
  "#....#..#",
  ".#.....#.",
  "..#####..",
  ".#.....#.",
};

const char *const HOUSE[] = {
  "...#...",
  "..#.#..",
  ".#...#.",
  "#######",
  ".#...#.",
  ".#.#.#.",
  ".#.#.#.",
};
const char *const OFFICE[] = {"#####", "#.#.#", "#####", "#.#.#", "#####", "#.#.#", "#####", "#.#.#", "#####"};

const char *const WALK[2][9] = {
  {  // 跨步
    "....###..",
    "....#.#..",
    "....###..",
    ".....#...",
    "....###..",
    "...#.#.#.",
    ".....#...",
    "....#.#..",
    "...#...#.",
  },
  {  // 雙腳併攏
    "....###..",
    "....#.#..",
    "....###..",
    ".....#...",
    ".....#...",
    "....###..",
    ".....#...",
    ".....#...",
    ".....##..",
  },
};

const char *const TYPING[2][9] = {  // 坐在椅子上打字（面向右）
  {
    "...###...",
    "...#.#...",
    "...###...",
    "....#....",
    "....####.",
    "....#....",
    "....####.",
    "....#..#.",
    "....#..#.",
  },
  {
    "...###...",
    "...#.#...",
    "...###...",
    "....#....",
    "....###..",
    "....#..#.",
    "....####.",
    "....#..#.",
    "....#..#.",
  },
};
const char *const MONITOR[] = {
  "############",
  "#..........#",
  "#..........#",
  "#..........#",
  "############",
  ".....##.....",
};

const char *const CUP[] = {
  "#######..",
  "#.....###",
  "#.....#.#",
  "#.....###",
  ".#...#...",
  "..###....",
};
const char *const BOWL[] = {
  "...#####...",
  "###########",
  "#.........#",
  ".#.......#.",
  "..#######..",
  "....###....",
};

// ───── 畫圖小工具 ─────
void px(int x, int y) { Panel::setPixel(x, y); }
void hline(int x0, int x1, int y) { for (int x = x0; x <= x1; ++x) px(x, y); }

void sprite(int x0, int y0, const char *const *rows, uint8_t h, bool mirror = false) {
  for (int y = 0; y < h; ++y) {
    const int w = strlen(rows[y]);
    for (int x = 0; x < w; ++x)
      if (rows[y][mirror ? w - 1 - x : x] == '#') px(x0 + x, y0 + y);
  }
}

// 從 (x, bottom) 往上飄的蒸氣，三個點輪流上升並左右搖擺
void steam(int x, int bottom, uint32_t t) {
  for (int k = 0; k < 2; ++k) {
    const int phase = (t / 140 + k * 3) % 6;
    px(x + (phase / 2) % 2, bottom - phase / 2);
  }
}

void twinkle(uint32_t t, int maxX) {
  static const int8_t STARS[][2] = {{2, 1}, {6, 6}, {10, 3}, {14, 0}, {17, 5}, {21, 2}, {25, 7}, {28, 1}, {31, 4},
                                    {12, 8}, {4, 3}, {19, 7}};
  for (uint8_t i = 0; i < sizeof STARS / sizeof STARS[0]; ++i)
    if (STARS[i][0] <= maxX && (t / 220 + i * 3) % 5 != 0) px(STARS[i][0], STARS[i][1]);
}

// ───── 各場景（t = 開始後經過的毫秒數） ─────
void fireworks(uint32_t t) {
  static const int8_t X[] = {9, 31, 20, 13}, Y[] = {3, 4, 2, 4};
  static const int8_t D[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
  for (int i = 0; i < 4; ++i) {
    const int32_t dt = (int32_t)t - i * 700;
    if (dt < 0) continue;
    if (dt < 500) { px(X[i], 8 - (8 - Y[i]) * dt / 500); continue; }  // 升空
    const int r = 1 + (dt - 500) / 140;                                 // 炸開
    if (r > 5) continue;
    for (const auto &d : D) {
      const int k = d[0] && d[1] ? (r * 7 + 5) / 10 : r;  // 斜向縮成 0.7 倍，看起來比較圓
      px(X[i] + d[0] * k, Y[i] + d[1] * k);
      if (r >= 3) px(X[i] + d[0] * (k - 1), Y[i] + d[1] * (k - 1));
    }
  }
}

void sleep(uint32_t t) {
  sprite(2, 4, BED, 5);
  sprite(37, 0, CRESCENT, 5);
  // 每 0.6 秒從枕頭邊冒出一個 Z，往右上飄，飄遠了變大
  for (uint32_t k = 0; k * 600 <= t; ++k) {
    const uint32_t age = t - k * 600;
    if (age >= 1800) continue;
    const int x = 8 + age / 100, y = 2 - (int)(age / 600);
    if (age < 900) sprite(x, y, Z_SMALL, 3); else sprite(x, y - 1, Z_BIG, 4);
  }
}

// 太陽從地平線升起（rising）或落下；到頂時光芒閃爍
void sun(uint32_t t, bool rising) {
  constexpr int CX = 21, TOP = 4, TRAVEL = 7;
  hline(0, Panel::W - 1, 8);
  const uint32_t moveStart = rising ? 0 : 900, moveMs = 2400;
  const uint32_t p = t < moveStart ? 0 : min<uint32_t>(t - moveStart, moveMs);
  const int cy = rising ? TOP + TRAVEL - (int)(p * TRAVEL / moveMs) : TOP + (int)(p * TRAVEL / moveMs);
  for (int dy = -2; dy <= 2; ++dy)
    for (int dx = -2; dx <= 2; ++dx)
      if (dx * dx + dy * dy <= 5 && cy + dy < 8) px(CX + dx, cy + dy);
  const bool rays = rising ? t > moveMs : t < moveStart;
  if (rays && (t / 200) % 2) {
    for (int k = 4; k <= 5; ++k) { px(CX - k, cy); px(CX + k, cy); }
    px(CX, cy - 4);
    px(CX - 3, cy - 3); px(CX + 3, cy - 3); px(CX - 3, cy + 3); px(CX + 3, cy + 3);
  }
}

void wake(uint32_t t) {
  const bool ringing = t < 2000;
  sprite(8 + (ringing && (t / 60) % 2), 0, ALARM_CLOCK, 9);
  if (ringing && (t / 120) % 2)
    for (int y = 1; y <= 3; ++y) { px(6, y); px(19, y); }
  // 先賴床（蹲著），鬧鐘停了就伸懶腰
  const uint8_t f = ringing ? Dance::SQUAT : (t / 350) % 2 ? Dance::HANDS_UP : Dance::T_POSE;
  Dance::drawFrame(26, f, false);
}

// 家 ↔ 公司：toWork 往右走去上班，否則鏡像往左走回家
void commute(uint32_t t, bool toWork) {
  constexpr int FROM = 7, TO = 28;
  constexpr uint32_t WALK_MS = 3200;
  sprite(0, 2, HOUSE, 7);
  sprite(37, 0, OFFICE, 9);
  const int step = min<uint32_t>(t, WALK_MS) * (TO - FROM) / WALK_MS;
  const bool stride = t < WALK_MS && (t / 180) % 2;
  sprite(toWork ? FROM + step : TO - step, 0, WALK[stride ? 0 : 1], 9, !toWork);
}

void work(uint32_t t) {
  sprite(8, 0, TYPING[(t / 150) % 2], 9);
  hline(13, 16, 5);  // 鍵盤
  sprite(19, 0, MONITOR, 6);
  hline(17, 33, 6);  // 桌面
  px(32, 7); px(32, 8);
  // 螢幕上一行一行打出程式碼，滿了換頁
  static const uint8_t LEN[3] = {8, 10, 6};
  int typed = (t / 60) % 30;
  for (int line = 0; line < 3; ++line) {
    const int n = min<int>(max(typed, 0), LEN[line]);
    for (int c = 0; c < n; ++c)
      if ((c + line) % 4 != 3) px(20 + c, 1 + line);
    typed -= LEN[line];
  }
}

void coffee(uint32_t t) {
  constexpr int X = 16;
  sprite(X, 3, CUP, 6);
  hline(X - 1, X + 8, 8);  // 盤子
  steam(X + 1, 2, t);
  steam(X + 3, 2, t + 280);
  steam(X + 5, 2, t + 560);
}

void meal(uint32_t t) {
  constexpr int X = 13;
  sprite(X, 3, BOWL, 6);
  steam(X + 2, 2, t);
  steam(X + 5, 2, t + 420);
  // 筷子夾起麵條再放下
  static const int8_t LIFT[] = {0, 1, 2, 2, 1, 0};
  const int lift = LIFT[(t / 200) % 6];
  for (int i = 0; i < 6; ++i) { px(X + 8 + i, 3 - lift - i); px(X + 10 + i, 3 - lift - i); }
  for (int y = 3 - lift; y < 4; ++y) px(X + 9, y);
}

void exercise(uint32_t t) {  // 三個人一起做開合跳
  const bool open = (t / 250) % 2;
  for (int x : {3, 16, 29}) Dance::drawFrame(x, open ? Dance::HANDS_UP : Dance::T_POSE, false);
}

void starry(uint32_t t) {
  twinkle(t, 30);
  sprite(33, 0, Weather::MOON, 9);
  if (t > 1200 && t < 2400) {  // 流星
    const int k = (t - 1200) / 45;
    for (int j = 0; j < 3; ++j) px(30 - k + j, (k - j) / 3);
  }
}

// ───── 對外介面 ─────
void start(int hour) {
  current = BY_HOUR[hour % 24];
  startMs = millis();
}
void stop() { current = NONE; }

bool running(uint32_t now) {
  if (current != NONE && now - startMs >= LENGTH_MS) current = NONE;
  return current != NONE;
}

void draw(uint32_t now) {
  const uint32_t t = now - startMs;
  switch (current) {
    case FIREWORKS: fireworks(t); break;
    case SLEEP: sleep(t); break;
    case SUNRISE: sun(t, true); break;
    case WAKE: wake(t); break;
    case TO_WORK: commute(t, true); break;
    case WORK: work(t); break;
    case COFFEE: coffee(t); break;
    case MEAL: meal(t); break;
    case EXERCISE: exercise(t); break;
    case TO_HOME: commute(t, false); break;
    case SUNSET: sun(t, false); break;
    case DANCE: Dance::draw(t); break;
    case STARRY: starry(t); break;
    default: break;
  }
}
}  // namespace Scene

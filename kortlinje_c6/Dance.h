#pragma once
// 開機動畫：線條小人在面板上跳舞約 3 秒。
// 每格 9×9（'#' = 亮），左右鏡像可以重複利用同一格；想改舞步直接改 STEPS。
#include "Panel.h"

namespace Dance {
constexpr uint8_t FW = 9, FH = 9;
constexpr uint16_t STEP_MS = 170;

enum Frame : uint8_t { HANDS_UP, T_POSE, KICK, SQUAT };
const char *const FRAMES[][FH] = {
  {  // 雙手舉高、雙腳張開
    "...###...",
    "#..#.#..#",
    ".#.###.#.",
    "..#.#.#..",
    "....#....",
    "....#....",
    "...#.#...",
    "..#...#..",
    ".#.....#.",
  },
  {  // 雙手平舉、雙腳併攏
    "...###...",
    "...#.#...",
    "...###...",
    ".#######.",
    "....#....",
    "....#....",
    "...#.#...",
    "...#.#...",
    "...#.#...",
  },
  {  // 左手舉高、右手放下、右腳踢出（鏡像就是反方向）
    "...###...",
    "#..#.#...",
    ".#.###...",
    "..#.#....",
    "....#.#..",
    "....#..#.",
    "...#.###.",
    "...#.....",
    "...#.....",
  },
  {  // 蹲下、雙手叉腰
    ".........",
    "...###...",
    "...#.#...",
    "...###...",
    "..#.#.#..",
    "..##.##..",
    "...#.#...",
    "..#...#..",
    "..#...#..",
  },
};

struct Step { uint8_t frame; bool mirror; int8_t dx; };
const Step STEPS[] = {
  {T_POSE, false, 0},  {HANDS_UP, false, 0}, {T_POSE, false, 0},  {HANDS_UP, false, 0},
  {KICK, false, -3},   {T_POSE, false, -3},  {KICK, true, 3},     {T_POSE, false, 3},
  {SQUAT, false, 0},   {T_POSE, false, 0},   {SQUAT, false, 0},   {HANDS_UP, false, 0},
  {KICK, true, 6},     {KICK, false, 0},     {KICK, true, -6},    {KICK, false, 0},
  {SQUAT, false, 0},   {HANDS_UP, false, 0},
};

constexpr uint8_t STEP_COUNT = sizeof(STEPS) / sizeof(STEPS[0]);
constexpr uint32_t LENGTH_MS = STEP_COUNT * STEP_MS + 400;  // 最後停 0.4 秒謝幕

void drawFrame(int x0, uint8_t frame, bool mirror) {
  for (int y = 0; y < FH; ++y)
    for (int x = 0; x < FW; ++x)
      if (FRAMES[frame][y][mirror ? FW - 1 - x : x] == '#') Panel::setPixel(x0 + x, y);
}

// 依經過時間畫出那一步；超過長度就停在最後一步
void draw(uint32_t elapsed) {
  const uint32_t i = min<uint32_t>(elapsed / STEP_MS, STEP_COUNT - 1);
  drawFrame((Panel::W - FW) / 2 + STEPS[i].dx, STEPS[i].frame, STEPS[i].mirror);
}

// 阻塞播放，只在 setup() 用
void play() {
  const uint32_t t0 = millis();
  for (uint32_t e; (e = millis() - t0) < LENGTH_MS; delay(10)) {
    Panel::clear();
    draw(e);
    Panel::flush();
  }
}
}  // namespace Dance

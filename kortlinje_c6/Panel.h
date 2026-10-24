#pragma once
// VK1640 ×3 面板驅動：共用 CLK + 三條 DATA，經 74HCT245 升到 5V。
//
// 時序與指令參考 kobebeefg/ikea-clock-lab 的 DisplayDriver（start/stop、LSB 先送、0x40/0xC0/0x88）
// 與 VIPnytt/Kortlinje 的 DisplayService（只送有變動的位址、8 段亮度、6 顆指示燈位址）。
// 三顆晶片共用 CLK，所以每次交易三條 DATA 同步送出；
// 用 GPIO_OUT_W1TS/W1TC 一次寫入，三條 DATA 沒有先後偏移。
#include <Arduino.h>
#include "soc/gpio_reg.h"
#include "Config.h"

namespace Panel {
constexpr uint8_t W = 42, H = 9;

// 指示燈（Kortlinje LED_MAP 最後 6 項；STATUS 在部分機板上沒有實體 LED）
enum Symbol : uint8_t { AM, PM, ALARM1, SNOOZE, ALARM2, STATUS };
constexpr uint8_t SYMBOL_ADDR[6][2] = {{0, 126}, {0, 127}, {1, 126}, {2, 126}, {1, 127}, {2, 127}};

uint8_t ram[3][16];
uint8_t sent[3][16];
bool sentValid = false;
uint8_t sentControl = 0xFF;
uint8_t brightness = 4;  // 0–7
bool power = true;

const uint32_t CLK = 1UL << PIN_CLK;
const uint32_t DATA[3] = {1UL << PIN_DA1, 1UL << PIN_DA2, 1UL << PIN_DA3};
const uint32_t DATA_ALL = DATA[0] | DATA[1] | DATA[2];

inline void lines(uint32_t high, uint32_t low) {
  if (low) REG_WRITE(GPIO_OUT_W1TC_REG, low);
  if (high) REG_WRITE(GPIO_OUT_W1TS_REG, high);
}
inline void wait() { delayMicroseconds(BUS_HALF_US); }

// 每個函式結束時 CLK 都是低電位，DATA 只會在 CLK 低時改變
void start() {
  lines(DATA_ALL, CLK); wait();
  lines(CLK, 0); wait();
  lines(0, DATA_ALL); wait();
  lines(0, CLK);
}
void stop() {
  lines(0, CLK | DATA_ALL); wait();
  lines(CLK, 0); wait();
  lines(DATA_ALL, 0); wait();
  lines(0, CLK);
}
void bytes(uint8_t a, uint8_t b, uint8_t c) {
  for (uint8_t bit = 0; bit < 8; ++bit) {
    uint32_t hi = 0;
    if ((a >> bit) & 1) hi |= DATA[0];
    if ((b >> bit) & 1) hi |= DATA[1];
    if ((c >> bit) & 1) hi |= DATA[2];
    lines(hi, DATA_ALL & ~hi); wait();
    lines(CLK, 0); wait();
    lines(0, CLK);
  }
}
void command(uint8_t c) { start(); bytes(c, c, c); stop(); }

void clear() { memset(ram, 0, sizeof(ram)); }

void setAddr(uint8_t chip, uint8_t idx, bool on) {
  uint8_t &b = ram[chip][idx >> 3];
  const uint8_t m = 1U << (idx & 7);
  if (on) b |= m; else b &= ~m;
}

void setPixel(int x, int y, bool on = true) {
  if (x < 0 || x >= W || y < 0 || y >= H) return;
  if (!PANEL_FLIP) { x = W - 1 - x; y = H - 1 - y; }
  const int lx = x % 14;
  const uint8_t chip = 2 - x / 14;  // 0=U1 1=U2 2=U4
  const int idx = lx < 6 ? 125 - 6 * y - lx : 71 - 8 * y - (lx - 6);
  setAddr(chip, idx, on);
}

void setSymbol(Symbol s, bool on) { setAddr(SYMBOL_ADDR[s][0], SYMBOL_ADDR[s][1], on); }

void fill(bool on) {
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) setPixel(x, y, on);
}

// 只送有變動的位址範圍；force 時整頁重送（定期呼叫，可從靜電／接觸不良造成的錯亂中自動恢復）
void flush(bool force = false) {
  int first = 16, last = -1;
  for (int a = 0; a < 16; ++a)
    for (int c = 0; c < 3; ++c)
      if (force || !sentValid || ram[c][a] != sent[c][a]) {
        if (a < first) first = a;
        last = a;
      }
  if (last >= 0) {
    command(0x40);  // 寫資料、位址自動遞增
    start();
    bytes(0xC0 | first, 0xC0 | first, 0xC0 | first);
    for (int a = first; a <= last; ++a) bytes(ram[0][a], ram[1][a], ram[2][a]);
    stop();
    memcpy(sent, ram, sizeof(ram));
    sentValid = true;
  }
  const uint8_t control = power ? (0x88 | (brightness & 7)) : 0x80;
  if (force || control != sentControl) {
    command(control);
    sentControl = control;
  }
}

void begin() {
  REG_WRITE(GPIO_OUT_W1TC_REG, CLK | DATA_ALL);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_DA1, OUTPUT);
  pinMode(PIN_DA2, OUTPUT);
  pinMode(PIN_DA3, OUTPUT);
  stop();
  command(0x80);  // 先關顯示，避免上電亂碼
  clear();
  flush(true);
}
}  // namespace Panel

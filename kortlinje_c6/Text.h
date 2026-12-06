#pragma once
// UTF-8 文字顯示：ASCII 用 Font（5×7 或 6×9），中文等用 FontCJK 的 8×8 點陣。
// 字庫裡沒有的字會顯示成 '?'。
#include "Panel.h"
#if FONT_9X6
#include "Font9x6.h"
#else
#include "Font5x7.h"
#endif
#include "FontCJK.h"

namespace Text {
constexpr int CJK_W = 8;   // 中文字寬（字形已含左右留白，所以不再加字距）
constexpr int CJK_Y = 0;   // 中文字上緣 y（8 列字放在 9 列面板上緣）

// 解一個 UTF-8 字元，回傳消耗的位元組數；錯誤的序列算 1 byte、碼位 '?'
inline uint8_t decode(const char *s, uint32_t &cp) {
  const uint8_t c = s[0];
  if (c < 0x80) { cp = c; return 1; }
  uint8_t n = 0;
  if ((c & 0xE0) == 0xC0) { n = 2; cp = c & 0x1F; }
  else if ((c & 0xF0) == 0xE0) { n = 3; cp = c & 0x0F; }
  else if ((c & 0xF8) == 0xF0) { n = 4; cp = c & 0x07; }
  else { cp = '?'; return 1; }
  for (uint8_t i = 1; i < n; ++i) {
    if (((uint8_t)s[i] & 0xC0) != 0x80) { cp = '?'; return i; }
    cp = (cp << 6) | ((uint8_t)s[i] & 0x3F);
  }
  return n;
}

// 在字庫中二分搜尋，找不到回傳 -1
inline int find(uint32_t cp) {
  if (cp > 0xFFFF) return -1;
  int lo = 0, hi = FontCJK::COUNT - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    const uint16_t c = pgm_read_word(FontCJK::CODES + mid);
    if (c == cp) return mid;
    if (c < cp) lo = mid + 1; else hi = mid - 1;
  }
  return -1;
}

// 某個碼位的寬度（含字距）；draw 時同樣用這個規則
inline int advance(uint32_t cp) {
  if (cp < 0x80) {
    char t[2] = {cp < 0x20 ? ' ' : (char)cp, 0};
    return Font::width(t) + 1;
  }
  return find(cp) >= 0 ? CJK_W : Font::width("?") + 1;
}

// 整串文字的寬度（像素）
int width(const char *s) {
  int w = 0;
  uint32_t cp = 0;
  while (*s) { s += decode(s, cp); w += advance(cp); }
  return w > 0 ? w - (cp < 0x80 || find(cp) < 0 ? 1 : 0) : 0;
}

// 畫在 (x, y)；y 是 ASCII 字的上緣（Font::TOP），回傳結束的 x
int draw(int x, int y, const char *s) {
  uint32_t cp;
  while (*s) {
    s += decode(s, cp);
    if (x >= Panel::W) break;  // 後面都在畫面右邊，不用再畫
    const int adv = advance(cp);
    if (x + adv <= 0) { x += adv; continue; }  // 整個字都在畫面左邊
    const int idx = cp < 0x80 ? -1 : find(cp);
    if (idx >= 0) {
      for (uint8_t col = 0; col < 8; ++col) {
        const int px = x + col;
        if (px < 0 || px >= Panel::W) continue;
        const uint8_t bits = pgm_read_byte(&FontCJK::BITMAPS[idx][col]);
        for (uint8_t row = 0; row < 8; ++row)
          if (bits & (1 << row)) Panel::setPixel(px, CJK_Y + row);
      }
    } else {
      char t[2] = {cp < 0x80 ? (cp < 0x20 ? ' ' : (char)cp) : '?', 0};
      Font::draw(x, y, t);
    }
    x += adv;
  }
  return x;
}

void centered(const char *s) { draw((Panel::W - width(s)) / 2, Font::TOP, s); }

// 捲動一圈需要的時間（毫秒）；放得下就不捲，回傳停留的 minMs
constexpr uint32_t SCROLL_MS_PER_PX = 50;
uint32_t pageMs(const char *s, uint32_t minMs = 3000) {
  const int w = width(s);
  if (w <= Panel::W) return minMs;
  const uint32_t loop = (uint32_t)(w + Panel::W) * SCROLL_MS_PER_PX;
  return loop > minMs ? loop : minMs;
}

// 放得下就置中，放不下就由右往左循環捲動
void scrollLoop(const char *s) {
  const int w = width(s);
  if (w <= Panel::W) { centered(s); return; }
  draw(Panel::W - (int)((millis() / SCROLL_MS_PER_PX) % (w + Panel::W)), Font::TOP, s);
}

// 把 UTF-8 字串截在 maxBytes-1 內，且不留下被切一半的字元（補上結尾 NUL）
void clip(char *s, size_t maxBytes) {
  size_t n = 0;
  while (s[n]) {
    const uint8_t c = s[n];
    size_t len = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    bool ok = len != 0 && n + len <= maxBytes - 1;
    for (size_t i = 1; ok && i < len; ++i) ok = ((uint8_t)s[n + i] & 0xC0) == 0x80;
    if (!ok) break;
    n += len;
  }
  s[n] = 0;
}
}  // namespace Text

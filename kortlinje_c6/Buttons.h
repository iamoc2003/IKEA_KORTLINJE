#pragma once
// 兩組電阻梯形按鍵，每組四鍵共用一條 ADC 線。
// 判斷方式取 Kortlinje 的「相對閒置電壓比例」（自動校正電源誤差）：
//   0 = 最左鍵、1/2、2/3、3/4，閒置約等於供電電壓；
// 實測值與 ikea-clock-lab 的量測（0 / 1630 / 2150 / 2450 mV @3.3V）一致。
// 去彈跳、長按、連發的行為參考 ikea-clock-lab 的 ButtonDecoder。
#include <Arduino.h>
#include "Config.h"

namespace Buttons {
enum Key : uint8_t { NONE, SET, ALARM, PLUS, MINUS, SNOOZE, BELL, BRIGHTNESS, CYCLE, UNKNOWN };
enum Kind : uint8_t { SHORT, LONG, REPEAT };
struct Event { Key key; Kind kind; };

const char *name(Key k) {
  static const char *n[] = {"-", "SET", "ALARM", "PLUS", "MINUS", "SNOOZE", "BELL", "BRIGHTNESS", "CYCLE", "?"};
  return n[k];
}

struct Ladder {
  uint8_t pin;
  Key zero, half, twoThirds, threeQuarters;
  uint16_t idle;
  Key candidate, held;
  uint32_t since, pressedAt, repeatedAt;
  bool longSent;
  uint16_t lastMv;
};

Ladder rear{PIN_BTN_REAR, SET, ALARM, PLUS, MINUS, 3300, NONE, NONE, 0, 0, 0, false, 0};
Ladder top{PIN_BTN_TOP, SNOOZE, BELL, BRIGHTNESS, CYCLE, 3300, NONE, NONE, 0, 0, 0, false, 0};
uint32_t lastSampleMs = 0;

bool repeats(Key k) { return k == PLUS || k == MINUS; }
// 沒有長按功能的鍵（+/−、貪睡）按下就觸發；其他鍵要等放開才知道是短按還是長按
bool firesOnPress(Key k) { return repeats(k) || k == SNOOZE; }

Key classify(Ladder &l, uint16_t mv) {
  if (mv > l.idle) l.idle = mv;  // 學習實際的閒置電壓
  const uint32_t r = (uint32_t)mv * 1000 / l.idle;
  if (r >= 880) return NONE;
  if (r <= 60) return l.zero;
  if (r >= 715 && r <= 790) return l.threeQuarters;
  if (r >= 630 && r < 715) return l.twoThirds;
  if (r >= 440 && r <= 560) return l.half;
  return UNKNOWN;
}

bool update(Ladder &l, uint32_t ms, Event &ev) {
  l.lastMv = analogReadMilliVolts(l.pin);
  const Key k = classify(l, l.lastMv);
  if (k == UNKNOWN) return false;  // 按下／放開途中的過渡電壓：略過，不重新計時去彈跳
  if (k != l.candidate) { l.candidate = k; l.since = ms; }
  if (ms - l.since < 20) return false;  // 20 ms 去彈跳

  if (k == NONE) {
    const Key released = l.held;
    l.held = NONE;
    if (released != NONE && !l.longSent && !firesOnPress(released)) { ev = {released, SHORT}; return true; }
    return false;
  }
  if (l.held == NONE) {  // 新按下
    l.held = k; l.pressedAt = l.repeatedAt = ms; l.longSent = false;
    if (firesOnPress(k)) { ev = {k, SHORT}; return true; }
    return false;
  }
  if (k != l.held) return false;
  if (repeats(k)) {
    if (ms - l.pressedAt >= 600 && ms - l.repeatedAt >= 150) { l.repeatedAt = ms; ev = {k, REPEAT}; return true; }
  } else if (!l.longSent && ms - l.pressedAt >= 2000) {
    l.longSent = true; ev = {k, LONG}; return true;
  }
  return false;
}

void begin() {
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_BTN_REAR, ADC_11db);
  analogSetPinAttenuation(PIN_BTN_TOP, ADC_11db);
  for (Ladder *l : {&rear, &top}) {
    const uint16_t mv = analogReadMilliVolts(l->pin);
    l->idle = mv > 2500 ? mv : 3300;
  }
}

// 每 5 ms 取樣一次；有事件時回傳 true
bool poll(Event &ev) {
  const uint32_t ms = millis();
  if (ms - lastSampleMs < 5) return false;
  lastSampleMs = ms;
  if (update(rear, ms, ev)) return true;
  return update(top, ms, ev);
}
}  // namespace Buttons

#pragma once
// 非阻塞蜂鳴器：LEDC 產生方波，loop() 依節奏開關。
#include <Arduino.h>
#include "Config.h"

namespace Buzzer {
struct Step { uint16_t hz, ms; };

const Step CLICK[] = {{BUZZER_HZ, 25}};
const Step CHIME[] = {{2093, 120}, {0, 40}, {2637, 120}, {0, 40}, {3136, 220}};
const Step ALARM[] = {{BUZZER_HZ, 100}, {0, 80}, {BUZZER_HZ, 100}, {0, 80}, {BUZZER_HZ, 100}, {0, 80},
                      {BUZZER_HZ, 100}, {0, 560}};

const Step *seq = nullptr;
uint8_t len = 0, idx = 0;
bool loopSeq = false;
uint32_t stepStart = 0;
uint16_t current = 0;

void tone(uint16_t hz) {
  if (hz == current) return;
  ledcWriteTone(PIN_BUZ, hz);
  current = hz;
}

void begin() {
  ledcAttach(PIN_BUZ, BUZZER_HZ, 8);
  ledcWriteTone(PIN_BUZ, 0);
}

void play(const Step *s, uint8_t n, bool repeat = false) {
  seq = s; len = n; idx = 0; loopSeq = repeat; stepStart = millis();
  tone(s[0].hz);
}
template <size_t N> void play(const Step (&s)[N], bool repeat = false) { play(s, N, repeat); }

void stop() { seq = nullptr; tone(0); }
bool busy() { return seq != nullptr; }

void handle() {
  if (!seq || millis() - stepStart < seq[idx].ms) return;
  stepStart = millis();
  if (++idx >= len) {
    if (!loopSeq) { stop(); return; }
    idx = 0;
  }
  tone(seq[idx].hz);
}
}  // namespace Buzzer

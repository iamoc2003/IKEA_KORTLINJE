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

// 音量 0–10：用 PWM 工作週期控制（8 位元，128 = 50% 最大聲），聽感接近對數所以用表
constexpr uint8_t MAX_VOLUME = 10;
const uint8_t DUTY[MAX_VOLUME + 1] = {0, 13, 26, 38, 51, 64, 77, 90, 102, 115, 128};
uint8_t volume = MAX_VOLUME;

void tone(uint16_t hz) {
  if (hz == current) return;
  ledcWriteTone(PIN_BUZ, hz);
  if (hz) ledcWrite(PIN_BUZ, DUTY[volume]);
  current = hz;
}

void setVolume(uint8_t vol) {
  volume = vol > MAX_VOLUME ? MAX_VOLUME : vol;
  if (current) ledcWrite(PIN_BUZ, DUTY[volume]);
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

// KORTLINJE × XIAO ESP32-C6 × 74HCT245
//
// 整合兩個專案：
//   VIPnytt/Kortlinje（MIT）     — 拆 U3 的完整接管、U6 溫濕度協定、按鍵梯形比例、CdS、指示燈位址、8 段亮度
//   kobebeefg/ikea-clock-lab     — XIAO ESP32-C6 腳位、VK1640 bit-bang 時序、LED 座標公式、按鍵實測電壓與長按邏輯
// 74HCT245 把 3.3V 的 CLK/DATA 升成 5V，取代 ikea-clock-lab 換 D44 降壓的作法。
//
// 開發環境：Arduino IDE 2 + esp32 by Espressif 3.x，開發板選「XIAO_ESP32C6」。不需要額外函式庫。
// 接線與材料見同層 README.md；使用者設定在 Config.h。

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include "Config.h"
#if ENABLE_OTA
#include <ArduinoOTA.h>
#endif
#include <time.h>
#include "Panel.h"
#if FONT_9X6
#include "Font9x6.h"
#else
#include "Font5x7.h"
#endif
#include "Climate.h"
#include "Weather.h"
#include "Lunar.h"
#include "Text.h"
#include "Anniversary.h"
#include "Dance.h"
#include "Scene.h"
#include "Buttons.h"
#include "Buzzer.h"
#include "Settings.h"
#include "WebPage.h"

using Settings::v;

enum Edit : uint8_t { EDIT_NONE, EDIT_WHICH, EDIT_HOUR, EDIT_MIN };

WebServer server(80);
bool netStarted = false;
bool userPower = true;
bool night = false;
uint32_t lastLightMs = 0, lastCdsMs = 0, wakeUntil = 0;

char message[192] = "";
uint32_t messageStart = 0, messageMs = 0;
uint32_t brightnessOverlayUntil = 0;

Edit edit = EDIT_NONE;
uint8_t editAlarm = 0, editH = 7, editM = 0;
uint32_t editTouched = 0;

bool ringing = false;
uint32_t ringStart = 0, snoozeUntil = 0;
int32_t firedKey = -1, chimedKey = -1;

uint32_t lastFullRefresh = 0;
uint32_t otaProgress = 0;
bool otaActive = false;

// ───── 共用小工具 ─────
bool localNow(tm &t) {
  const time_t now = time(nullptr);
  localtime_r(&now, &t);
  return now > 1700000000;
}

void showMessage(const char *s, uint32_t ms) {
  strlcpy(message, s, sizeof message);
  Text::clip(message, sizeof message);
  const int w = Text::width(message);
  messageStart = millis();
  messageMs = ms + (w > Panel::W ? (w - Panel::W + 2) * 40 + 600 : 0);
}

void beepKey() {
  if (v.keyClick && !ringing) Buzzer::play(Buzzer::CLICK);
}

void formatTime(char *s, size_t n, int h, int m, bool colon) {
  if (!v.use24h) { h %= 12; if (h == 0) h = 12; }
  snprintf(s, n, v.use24h ? "%02d%c%02d" : "%d%c%02d", h, colon ? ':' : ' ', m);
}

// ───── 畫面 ─────
void drawBrightnessBar() {
  for (int x = 3; x <= 38; ++x) { Panel::setPixel(x, 1); Panel::setPixel(x, 7); }
  for (int y = 1; y <= 7; ++y) { Panel::setPixel(3, y); Panel::setPixel(38, y); }
  const int fill = 5 + v.brightness * 32 / 7;
  for (int x = 5; x <= fill; ++x)
    for (int y = 3; y <= 5; ++y) Panel::setPixel(x, y);
}

void drawScrolling(const char *s, uint32_t elapsed) {
  const int w = Text::width(s);
  if (w <= Panel::W) { Text::centered(s); return; }
  int offset = elapsed < 600 ? 0 : (elapsed - 600) / 40;
  if (offset > w - Panel::W + 2) offset = w - Panel::W + 2;
  Text::draw(1 - offset, Font::TOP, s);
}

void drawPage(uint8_t page, const tm &t, bool valid) {
  char s[24];
  switch (page) {
    case Settings::CLOCK:
      if (!valid) { Font::centered("--:--"); break; }
      formatTime(s, sizeof s, t.tm_hour, t.tm_min, (millis() / 500) % 2 == 0);
      Font::centered(s);
      break;
    case Settings::DATE:
      if (!valid) { Font::centered("--/--"); break; }
      snprintf(s, sizeof s, "%02d/%02d", t.tm_mon + 1, t.tm_mday);
      Font::centered(s);
      break;
    case Settings::LUNAR: {
      Lunar::Date ld;
      if (valid && Lunar::fromSolar(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, ld)) Lunar::draw(ld);
      else Font::centered("--/--");
      break;
    }
    case Settings::TEXT:
      if (!v.text[0]) Font::centered("TEXT --");
      else Text::scrollLoop(v.text);
      break;
    case Settings::ANNIV:
      if (!Anniv::text[0]) Font::centered("ANNIV --");
      else Text::scrollLoop(Anniv::text);
      break;
    case Settings::WEEKDAY: {
      static const char *D[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
      if (!valid) { Font::centered("---"); break; }
      snprintf(s, sizeof s, "%s %d", D[t.tm_wday], t.tm_mday);
      Font::centered(s);
      break;
    }
    case Settings::TEMPERATURE:
      if (isnan(Climate::temperature)) snprintf(s, sizeof s, "--%cC", Font::DEGREE);
      else snprintf(s, sizeof s, "%.1f%cC", Climate::temperature, Font::DEGREE);
      Font::centered(s);
      break;
    case Settings::WEATHER: {
      // 左邊天氣圖示、右邊室外溫度；42 欄放不下「圖示 + 23.5°C」，所以省略 C，太寬時再去掉小數
      if (!Weather::valid()) { Font::centered("WX --"); break; }
      const float t = Weather::outdoor;
      if (isnan(t)) snprintf(s, sizeof s, "--%c", Font::DEGREE);
      else snprintf(s, sizeof s, "%.1f%c", t, Font::DEGREE);
      if (Weather::ICON_W + 2 + Font::width(s) > Panel::W) snprintf(s, sizeof s, "%.0f%c", t, Font::DEGREE);
      const int x = (Panel::W - Weather::ICON_W - 2 - Font::width(s)) / 2;
      Weather::draw(x);
      Font::draw(x + Weather::ICON_W + 2, Font::TOP, s);
      break;
    }
    case Settings::HUMIDITY:
      if (Climate::humidity < 0) Font::centered("--%RH");
      else { snprintf(s, sizeof s, "%d%%RH", Climate::humidity); Font::centered(s); }
      break;
  }
}

uint8_t autoPage() {
  // 時間 15 秒 → 室內溫度 3 秒 → 濕度 3 秒 → 天氣 3 秒 → 日期 3 秒 → 農曆 3 秒 → 自訂文字 → 紀念日（沒有資料的頁面跳過）
  const bool climate = !isnan(Climate::temperature), weather = Weather::valid();
  const uint32_t textMs = v.text[0] ? Text::pageMs(v.text) : 0;  // 自訂文字：捲完一圈才換頁
  const uint32_t annivMs = Anniv::text[0] ? Text::pageMs(Anniv::text, 4000) : 0;
  const uint32_t cycle = 21000 + (climate ? 6000 : 0) + (weather ? 3000 : 0) + textMs + annivMs;
  uint32_t p = millis() % cycle;
  if (p < 15000) return Settings::CLOCK;
  p -= 15000;
  if (climate) {
    if (p < 3000) return Settings::TEMPERATURE;
    if (p < 6000) return Settings::HUMIDITY;
    p -= 6000;
  }
  if (weather) {
    if (p < 3000) return Settings::WEATHER;
    p -= 3000;
  }
  if (p < 3000) return Settings::DATE;
  p -= 3000;
  if (p < 3000) return Settings::LUNAR;
  p -= 3000;
  return p < textMs ? Settings::TEXT : Settings::ANNIV;
}

void render() {
  tm t;
  const bool valid = localNow(t);
  const uint32_t now = millis();
  Anniv::refresh(t, valid);
  Panel::clear();

  if (otaActive) {
    Font::draw(0, Font::TOP, "OTA");
    for (int x = 20; x < 20 + (int)(otaProgress * 21 / 100); ++x)
      for (int y = 3; y <= 5; ++y) Panel::setPixel(x, y);
  } else if (edit == EDIT_WHICH) {
    Font::centered(editAlarm == 0 ? "AL 1" : "AL 2");
  } else if (edit != EDIT_NONE) {
    char s[12];
    const bool blink = (now / 300) % 2 == 0 || now - editTouched < 400;
    snprintf(s, sizeof s, "%02d:%02d", editH, editM);
    if (!blink) { if (edit == EDIT_HOUR) { s[0] = ' '; s[1] = ' '; } else { s[3] = ' '; s[4] = ' '; } }
    Font::centered(s);
  } else if (ringing) {
    if ((now / 400) % 2 == 0) drawPage(Settings::CLOCK, t, valid);
  } else if (Scene::running(now)) {
    Scene::draw(now);
  } else if ((int32_t)(brightnessOverlayUntil - now) > 0) {
    drawBrightnessBar();
  } else if (message[0] && now - messageStart < messageMs) {
    drawScrolling(message, now - messageStart);
  } else {
    message[0] = 0;
    drawPage(v.page == Settings::AUTO ? autoPage() : v.page, t, valid);
  }

  // 指示燈
  const bool pm = valid && !v.use24h && t.tm_hour >= 12;
  Panel::setSymbol(Panel::AM, valid && !v.use24h && !pm);
  Panel::setSymbol(Panel::PM, pm);
  Panel::setSymbol(Panel::ALARM1, v.alarms[0].on || (edit != EDIT_NONE && editAlarm == 0));
  Panel::setSymbol(Panel::ALARM2, v.alarms[1].on || (edit != EDIT_NONE && editAlarm == 1));
  Panel::setSymbol(Panel::SNOOZE, snoozeUntil != 0);
  Panel::setSymbol(Panel::STATUS, WiFi.status() == WL_CONNECTED);

  // 夜間：調暗或關閉；鬧鐘響、OTA、按鍵喚醒時強制亮
  const bool forceOn = ringing || otaActive || (int32_t)(wakeUntil - now) > 0;
  Panel::brightness = (night && v.night == Settings::NIGHT_DIM && !forceOn) ? 0 : v.brightness;
  Panel::power = forceOn || (userPower && !(night && v.night == Settings::NIGHT_OFF));

  const bool full = now - lastFullRefresh > 10000;
  if (full) lastFullRefresh = now;
  Panel::flush(full);
}

// 整點動畫，播完接著顯示整點時間（訊息在動畫期間被蓋住，動畫結束才露出來）
void playScene(int hour) {
  Scene::start(hour);
  char s[12];
  formatTime(s, sizeof s, hour, 0, true);
  showMessage(s, Scene::LENGTH_MS + 1500);
}

// ───── 鬧鐘 ─────
void startRing() {
  ringing = true;
  ringStart = millis();
  snoozeUntil = 0;
  Buzzer::play(Buzzer::ALARM, true);
}
void stopRing(bool snooze) {
  ringing = false;
  Buzzer::stop();
  snoozeUntil = snooze ? (millis() + 9 * 60000UL) | 1 : 0;
  showMessage(snooze ? "ZZZ 9" : "OFF", 1200);
}

void handleAlarm() {
  tm t;
  if (!localNow(t)) return;
  const int32_t key = t.tm_yday * 1440 + t.tm_hour * 60 + t.tm_min;
  for (const Settings::Alarm &a : v.alarms) {  // 兩組設在同一分鐘只響一次
    if (!ringing && a.on && edit == EDIT_NONE && t.tm_hour == a.h && t.tm_min == a.m && key != firedKey) {
      firedKey = key;
      startRing();
    }
  }
  if (!ringing && snoozeUntil && (int32_t)(millis() - snoozeUntil) >= 0) startRing();
  if (ringing && millis() - ringStart > 10 * 60000UL) stopRing(false);  // 響 10 分鐘自動停
  // 整點：報時聲與動畫各自有開關
  if ((v.hourlyChime || v.hourlyScene) && !ringing && !night && t.tm_min == 0 && t.tm_sec < 2 && key != chimedKey) {
    chimedKey = key;
    if (v.hourlyChime) Buzzer::play(Buzzer::CHIME);
    if (v.hourlyScene) playScene(t.tm_hour);
  }
}

// 紀念日當天到提醒時間：響一聲，並在面板上顯示一次（每天一次）
void handleAnniv() {
  static int32_t notifiedKey = -1;
  tm t;
  if (!localNow(t) || !Anniv::today[0] || t.tm_hour != ANNIV_NOTIFY_HOUR) return;
  const int32_t key = t.tm_year * 400 + t.tm_yday;
  if (key == notifiedKey || ringing || edit != EDIT_NONE) return;
  notifiedKey = key;
  if (!night) Buzzer::play(Buzzer::CHIME);
  showMessage(Anniv::today, 2500);
}

// ───── 按鍵 ─────
void showAlarm(uint8_t i) {
  const Settings::Alarm &a = v.alarms[i];
  char s[16]; snprintf(s, sizeof s, "AL%u %02u:%02u", i + 1, a.h, a.m);
  showMessage(s, 1500);
}

void finishEdit(bool save) {
  if (save && edit != EDIT_WHICH) {  // 還在選第幾組就逾時：不存
    v.alarms[editAlarm] = {true, editH, editM};
    Settings::save();
    showAlarm(editAlarm);
  }
  edit = EDIT_NONE;
}

void onButton(Buttons::Event ev) {
  using namespace Buttons;
  Serial.printf("[KEY] %s %s（rear %u mV / top %u mV）\n", name(ev.key),
                ev.kind == LONG ? "長按" : ev.kind == REPEAT ? "連發" : "短按", rear.lastMv, top.lastMv);
  const uint32_t now = millis();
  const bool wasDark = !Panel::power;
  wakeUntil = now + 10000;

  if (Scene::running(now)) {  // 動畫中按任何鍵都只是跳過動畫
    Scene::stop();
    message[0] = 0;
    return;
  }
  if (ringing || snoozeUntil) {  // 鬧鐘中：貪睡鍵貪睡，其他鍵關閉
    if (ringing && ev.key == SNOOZE) stopRing(true);
    else if (ev.kind != REPEAT) stopRing(false);
    return;
  }
  if (wasDark && ev.key != BRIGHTNESS) return;  // 夜間關閉時，第一次按鍵只喚醒
  beepKey();

  if (edit != EDIT_NONE) {
    editTouched = now;
    const int d = ev.key == PLUS ? 1 : ev.key == MINUS ? -1 : 0;
    if (d && edit == EDIT_WHICH && ev.kind != REPEAT) editAlarm ^= 1;
    if (d && edit == EDIT_HOUR) editH = (editH + 24 + d) % 24;
    if (d && edit == EDIT_MIN) editM = (editM + 60 + d * (ev.kind == REPEAT ? 5 : 1)) % 60;
    if (ev.key == SET) {
      if (edit == EDIT_WHICH) { edit = EDIT_HOUR; editH = v.alarms[editAlarm].h; editM = v.alarms[editAlarm].m; }
      else if (edit == EDIT_HOUR) edit = EDIT_MIN;
      else finishEdit(true);
    }
    if (ev.key == ALARM) { finishEdit(false); showMessage("CANCEL", 1000); }
    return;
  }

  char s[24];
  switch (ev.key) {
    case CYCLE:
      if (ev.kind == LONG) {
        snprintf(s, sizeof s, "IP %s", WiFi.localIP().toString().c_str());
        showMessage(s, 1500);
      } else {
        v.page = (v.page + 1) % Settings::PAGE_COUNT;
        Settings::save();
        showMessage(Settings::PAGE_NAMES[v.page], 800);
      }
      break;
    case BRIGHTNESS:
      if (ev.kind == LONG) {
        v.night = (v.night + 1) % 3;
        Settings::save();
        static const char *N[] = {"NIGHT -", "NIGHT DIM", "NIGHT OFF"};
        userPower = true;
        showMessage(N[v.night], 1500);
      } else if (!wasDark || !userPower) {
        userPower = !userPower;
      }
      break;
    case PLUS:
    case MINUS:
      userPower = true;
      if (ev.key == PLUS && v.brightness < 7) ++v.brightness;
      if (ev.key == MINUS && v.brightness > 0) --v.brightness;
      Settings::save();
      brightnessOverlayUntil = now + 1200;
      break;
    case SET:
      if (ev.kind == LONG) {
        v.use24h = !v.use24h;
        Settings::save();
        showMessage(v.use24h ? "24H" : "12H", 1000);
      } else {
        edit = EDIT_WHICH; editTouched = now;
      }
      break;
    case ALARM:
      if (ev.kind == LONG) {
        v.hourlyChime = !v.hourlyChime;
        Settings::save();
        showMessage(v.hourlyChime ? "CHIME ON" : "CHIME OFF", 1200);
      } else {
        // 依序切換：全關 → 只開 1 → 只開 2 → 兩組都開 → 全關
        const uint8_t next = (((v.alarms[0].on ? 1 : 0) | (v.alarms[1].on ? 2 : 0)) + 1) & 3;
        v.alarms[0].on = next & 1;
        v.alarms[1].on = next & 2;
        Settings::save();
        if (next == 0) showMessage("OFF", 1200);
        else if (next == 3) showMessage("AL 1+2", 1200);
        else showAlarm(next - 1);
      }
      break;
    case SNOOZE:
      if (ev.kind == LONG) {
        v.hourlyScene = !v.hourlyScene;
        Settings::save();
        showMessage(v.hourlyScene ? "ANIM ON" : "ANIM OFF", 1200);
      } else if (isnan(Climate::temperature)) showMessage("NO SENSOR", 1200);
      else {
        snprintf(s, sizeof s, "%.1f%cC %d%%", Climate::temperature, Font::DEGREE, Climate::humidity);
        showMessage(s, 1500);
      }
      break;
    case BELL:
      if (ev.kind == LONG) {
        v.keyClick = !v.keyClick;
        Settings::save();
        showMessage(v.keyClick ? "BEEP ON" : "BEEP OFF", 1200);
      } else {  // 試聽報時：聲音＋這個小時的整點動畫
        Buzzer::play(Buzzer::CHIME);
        tm t;
        if (localNow(t)) playScene(t.tm_hour);
      }
      break;
    default:
      break;
  }
}

// ───── CdS 環境光 ─────
void handleLight() {
  if (!USE_CDS || millis() - lastCdsMs < 200) return;
  lastCdsMs = millis();
  const bool high = analogReadMilliVolts(PIN_CDS) > CDS_THRESHOLD_MV;
  if (high == CDS_LIGHT_HIGH) { lastLightMs = millis(); night = false; }
  else if (millis() - lastLightMs > NIGHT_DELAY_S * 1000UL) night = true;
}

// ───── 網路 ─────
// 附加一段 JSON 字串內容（跳脫引號與反斜線，略過控制字元）
void jsonEscape(String &out, const char *s) {
  for (; *s; ++s) {
    if (*s == '"' || *s == '\\') out += '\\';
    if ((uint8_t)*s >= 0x20) out += *s;
  }
}

void sendStatus() {
  tm t;
  const bool valid = localNow(t);
  char tbuf[24] = "--:--:--";
  if (valid) strftime(tbuf, sizeof tbuf, "%Y-%m-%d %H:%M:%S", &t);
  char temp[12] = "null", outdoor[12] = "null";
  if (!isnan(Climate::temperature)) snprintf(temp, sizeof temp, "%.1f", Climate::temperature);
  if (Weather::valid() && !isnan(Weather::outdoor)) snprintf(outdoor, sizeof outdoor, "%.1f", Weather::outdoor);
  String lunar;
  Lunar::Date ld;
  if (valid && Lunar::fromSolar(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, ld)) lunar = Lunar::text(ld);
  char buf[896];
  snprintf(buf, sizeof buf,
           "{\"time\":\"%s\",\"lunar\":\"%s\",\"temperature\":%s,\"humidity\":%d,\"power\":%s,\"brightness\":%u,\"page\":%u,"
           "\"nightMode\":%u,\"night\":%s,\"use24h\":%s,\"keyClick\":%s,\"hourlyChime\":%s,\"hourlyScene\":%s,"
           "\"alarmOn\":%s,"
           "\"alarm\":\"%02u:%02u\",\"alarm2On\":%s,\"alarm2\":\"%02u:%02u\","
           "\"ip\":\"%s\",\"rssi\":%d,\"u6ok\":%lu,\"u6fail\":%lu,"
           "\"weather\":%d,\"isDay\":%s,\"outdoor\":%s,\"city\":\"%s\",\"volume\":%u,\"uptime\":%lu}",
           tbuf, lunar.c_str(), temp, Climate::humidity, userPower ? "true" : "false", v.brightness, v.page, v.night,
           night ? "true" : "false", v.use24h ? "true" : "false", v.keyClick ? "true" : "false",
           v.hourlyChime ? "true" : "false", v.hourlyScene ? "true" : "false", v.alarms[0].on ? "true" : "false", v.alarms[0].h, v.alarms[0].m,
           v.alarms[1].on ? "true" : "false", v.alarms[1].h, v.alarms[1].m,
           WiFi.localIP().toString().c_str(), WiFi.RSSI(), (unsigned long)Climate::okCount,
           (unsigned long)Climate::failCount, Weather::valid() ? (int)Weather::code : -1,
           Weather::isDay ? "true" : "false", outdoor, Weather::city, v.volume, millis() / 1000UL);
  // 自訂文字可能含引號、反斜線，要跳脫後附在 JSON 最後
  String json(buf);
  json.remove(json.length() - 1);
  json += ",\"text\":\"";
  jsonEscape(json, v.text);
  json += "\"}";
  server.send(200, "application/json", json);
}

void sendAnniv() {
  String json = "{\"days\":" + String(v.annivDays) + ",\"items\":[";
  bool first = true;
  for (uint8_t i = 0; i < Settings::ANNIVS; ++i) {
    const Settings::Anniv &a = v.annivs[i];
    if (!a.month) continue;
    if (!first) json += ',';
    first = false;
    json += "{\"i\":" + String(i) + ",\"m\":" + a.month + ",\"d\":" + a.day + ",\"y\":" + a.year +
            ",\"lunar\":" + (a.lunar ? "true" : "false") + ",\"name\":\"";
    jsonEscape(json, a.name);
    json += "\"}";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

// 新增／修改／刪除紀念日。del=i 刪除；m、d、name 必填，i 省略時放進第一個空位
void handleAnnivSet() {
  auto has = [](const char *k) { return server.hasArg(k); };
  auto num = [](const char *k) { return (int)server.arg(k).toInt(); };
  if (has("days")) v.annivDays = constrain(num("days"), 0, 30);
  if (has("del")) {
    const int i = num("del");
    if (i >= 0 && i < Settings::ANNIVS) v.annivs[i] = {};
  }
  if (has("m") && has("d")) {
    int i = has("i") ? num("i") : -1;
    if (i < 0 || i >= Settings::ANNIVS) {
      i = -1;
      for (uint8_t j = 0; j < Settings::ANNIVS; ++j) if (!v.annivs[j].month) { i = j; break; }
    }
    const bool lunar = has("lunar") && num("lunar") != 0;
    const int m = num("m"), d = num("d");
    if (i < 0) { server.send(409, "application/json", "{\"error\":\"full\"}"); return; }
    if (m < 1 || m > 12 || d < 1 || d > (lunar ? 30 : 31) || server.arg("name").length() == 0) {
      server.send(400, "application/json", "{\"error\":\"bad\"}");
      return;
    }
    Settings::Anniv &a = v.annivs[i];
    a = {};
    a.month = m; a.day = d; a.lunar = lunar;
    a.year = (!lunar && has("y")) ? constrain(num("y"), 0, 2200) : 0;
    strlcpy(a.name, server.arg("name").c_str(), sizeof a.name);
    Text::clip(a.name, sizeof a.name);
  }
  Anniv::dirty = true;
  Settings::save();
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleSet() {
  auto has = [](const char *k) { return server.hasArg(k); };
  auto num = [](const char *k) { return (int)server.arg(k).toInt(); };
  if (has("power")) userPower = num("power") != 0;
  if (has("brightness")) v.brightness = constrain(num("brightness"), 0, 7);
  if (has("page")) v.page = constrain(num("page"), 0, Settings::PAGE_COUNT - 1);
  if (has("night")) v.night = constrain(num("night"), 0, 2);
  if (has("use24h")) v.use24h = num("use24h") != 0;
  if (has("keyClick")) v.keyClick = num("keyClick") != 0;
  if (has("volume")) {
    v.volume = constrain(num("volume"), 0, Buzzer::MAX_VOLUME);
    Buzzer::setVolume(v.volume);
    if (!ringing) Buzzer::play(Buzzer::CHIME);  // 試聽
  }
  if (has("hourlyChime")) v.hourlyChime = num("hourlyChime") != 0;
  if (has("hourlyScene")) v.hourlyScene = num("hourlyScene") != 0;
  // 第 1 組：alarmOn / alarm；第 2 組：alarm2On / alarm2
  for (uint8_t i = 0; i < Settings::ALARMS; ++i) {
    Settings::Alarm &al = v.alarms[i];
    const String on = i ? "alarm2On" : "alarmOn", at = i ? "alarm2" : "alarm";
    if (has(on.c_str())) al.on = num(on.c_str()) != 0;
    if (has(at.c_str())) {
      const String a = server.arg(at);
      const int c = a.indexOf(':');
      if (c > 0) { al.h = constrain(a.substring(0, c).toInt(), 0, 23); al.m = constrain(a.substring(c + 1).toInt(), 0, 59); }
    }
  }
  if (has("message")) showMessage(server.arg("message").c_str(), 3000);
  if (has("text")) {
    strlcpy(v.text, server.arg("text").c_str(), sizeof v.text);
    Text::clip(v.text, sizeof v.text);
  }
  if (has("scene")) playScene(constrain(num("scene"), 0, 23));  // 預覽某個整點的動畫
  Settings::save();
  server.send(200, "application/json", "{\"ok\":true}");
}

void beginNetwork() {
  if (strlen(WIFI_SSID) == 0) return;
  WiFi.setHostname(HOSTNAME);  // 必須在 WiFi.mode() 之前
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  configTzTime(TZ_INFO, NTP_1, NTP_2);
  Weather::begin();

  server.on("/", [] { server.send_P(200, "text/html; charset=utf-8", WEB_PAGE); });
  server.on("/api/status", sendStatus);
  server.on("/api/set", handleSet);
  server.on("/api/anniv", HTTP_GET, sendAnniv);
  server.on("/api/anniv", HTTP_POST, handleAnnivSet);

#if ENABLE_OTA
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([] { otaActive = true; Buzzer::stop(); });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    otaProgress = total ? done * 100UL / total : 0;
    static uint32_t last = 0;
    if (millis() - last > 100) { last = millis(); render(); }
  });
  ArduinoOTA.onEnd([] { otaProgress = 100; render(); });
  ArduinoOTA.onError([](ota_error_t) { otaActive = false; });
#endif
}

void handleNetwork() {
  if (strlen(WIFI_SSID) == 0) return;
  if (!netStarted && WiFi.status() == WL_CONNECTED) {
    netStarted = true;
    MDNS.begin(HOSTNAME);
    MDNS.addService("http", "tcp", 80);
    server.begin();
#if ENABLE_OTA
    ArduinoOTA.begin();
#endif
    Serial.printf("[NET] %s → http://%s.local/ （%s）\n", WIFI_SSID, HOSTNAME, WiFi.localIP().toString().c_str());
  }
  if (netStarted) {
    server.handleClient();
#if ENABLE_OTA
    ArduinoOTA.handle();
#endif
  }
}

// ───── 主程式 ─────
void setup() {
  Serial.begin(115200);
  Panel::begin();
  Settings::begin();
  Buzzer::begin();
  Buzzer::setVolume(v.volume);
  Climate::begin();
  Buttons::begin();
  if (USE_CDS) analogSetPinAttenuation(PIN_CDS, ADC_11db);
  lastLightMs = millis();

  // 開機燈泡測試：全亮 0.6 秒，方便確認三個區塊與 6 顆指示燈都有接好
  Panel::brightness = v.brightness;
  Panel::fill(true);
  for (int s = 0; s < 6; ++s) Panel::setSymbol((Panel::Symbol)s, true);
  Panel::flush(true);
  delay(600);

  beginNetwork();  // Wi-Fi 在背景連線，同時播開機動畫
  if (BOOT_DANCE) Dance::play();
  showMessage(strlen(WIFI_SSID) ? "WIFI.." : "OFFLINE", 1500);
  Serial.println("[BOOT] KORTLINJE ESP32-C6 ready");
}

void loop() {
  handleNetwork();
  if (otaActive) return;

  Buttons::Event ev;
  if (Buttons::poll(ev)) onButton(ev);

  if (edit != EDIT_NONE && millis() - editTouched > 15000) finishEdit(true);

  Climate::handle();
  handleLight();
  handleAlarm();
  handleAnniv();
  Buzzer::handle();
  render();
  delay(5);
}

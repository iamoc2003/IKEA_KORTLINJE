# KORTLINJE × XIAO ESP32-C6 × SN74HCT245

[繁體中文](README.md) | **English**

This replaces the controller of the IKEA KORTLINJE alarm clock with a XIAO ESP32-C6, with an SN74HCT245 converting 3.3V signals to 5V. It combines two existing projects:

| Source | What was used |
|---|---|
| [VIPnytt/Kortlinje](https://github.com/VIPnytt/Kortlinje) (RP2350, MIT) | Removing U3 and taking over completely, U6 temperature/humidity protocol, ladder-resistor button decoding, CdS ambient light, addresses of the 6 indicator LEDs, 8 brightness levels, sending only changed RAM |
| [kobebeefg/ikea-clock-lab](https://github.com/kobebeefg/ikea-clock-lab) (XIAO ESP32-C6) | XIAO pin assignment, VK1640 bit-bang timing, LED coordinate formula, measured button voltages, long-press and auto-repeat logic, buzzer wiring |
| **Added here** | 74HCT245 level shifting (D44 stays stock), one CLK driving three chips with outputs synchronized by a register, non-blocking U6 reads, automatic night dimming, alarm + snooze, web control, OTA |

> Note: the text shown on the panel and in the web UI is Traditional Chinese.

## Why add a 74HCT245

The VK1640 runs on about 4.6–4.8V, and its high-level input threshold is about 0.7×VDD ≈ 3.3V. The ESP32-C6 can only output 3.3V, which sits right on the edge. The result is the flickering panel and stray dots that ikea-clock-lab ran into. Their fix was to replace D44 with a 1N5408 to drop the driver voltage to 4.3V. That works, but leaves little margin.

HCT-family inputs have a fixed threshold of 2.0V, so 3.3V is plenty, and the output swings to the 245's own VCC. As long as the **245 and the VK1640 share the same supply**, the signal is standard 5V logic:

- D44 stays stock
- The bus can go from 50 kHz (10 µs half-period) up to 250 kHz (2 µs); a full-page refresh takes under 0.5 ms
- One GPIO fans out through the 245 to three CLK lines, freeing two pins for the CdS and the buzzer

## Parts

| Qty | Part | Purpose |
|---|---|---|
| 1 | Seeed XIAO ESP32-C6 | Controller |
| 1 | SN74HCT245 (DIP-20 or SOIC-20) | 3.3V→5V unidirectional buffer |
| 1 | 100 nF capacitor | 245 supply decoupling (close to pin 20) |
| 1 | 10 kΩ | CLK pull-down, keeps CLK low while the ESP32 boots |
| 1 | 10 kΩ + 20 kΩ | PDM voltage divider |
| 1 | Schottky diode (SS14 / 1N5819) | Original 5V → XIAO 5V; stops the panel being back-fed when the XIAO is on USB (recommended) |
| Optional | 100 Ω ×6 | Series resistors on the 245 B side; damp ringing when wires exceed 15 cm |

## Wiring

### 74HCT245 (DIR tied high = A→B)

```
              ┌────┬┬────┐
  DIR → VCC  1┤    └┘    ├20  VCC ← VK1640 VDD rail (same node) + 100nF
  D5  GPIO23 2┤A1      OE├19  GND (always enabled)
  D5  GPIO23 3┤A2      B1├18 → U1 CLK (R1 pad)
  D5  GPIO23 4┤A3      B2├17 → U2 CLK (R4 pad)
  D6  GPIO16 5┤A4      B3├16 → U4 CLK (R77 pad)
  D8  GPIO19 6┤A5      B4├15 → U1 DATA (R37 pad)
  D10 GPIO18 7┤A6      B5├14 → U2 DATA (R12 pad)
  D4  GPIO22 8┤A7      B6├13 → U4 DATA (R78 pad)
        GND  9┤A8      B7├12 → U6 Enable
        GND 10┤GND     B8├11   (not connected)
              └──────────┘
  A1/A2/A3 tied together, then pulled down to GND with 10kΩ
```

- **The 245's VCC must connect to the VK1640's VDD** (measure at U1's VDD pin, or the node after D44), not straight to USB 5V. If the 245 outputs 5.0V while the VK1640 only gets 4.6V, the excess voltage flows into the chip through its input protection diodes.
- Unused A inputs must be grounded; CMOS inputs cannot float.
- U6 Enable can also be driven directly from D4 as it is now (Kortlinje drives it at 3.3V). Routing it through A7→B7 gives a little more level margin; if you skip the 245 for this, ground A7.
- Why the CLK pull-down: GPIO16 (D6) is UART0 TX, and the boot ROM prints logs on it. The VK1640 only treats DATA changes as start/stop conditions while CLK is high, so keeping CLK low during boot prevents U1 from receiving garbage.

### Inputs (the ESP32-C6 is not 5V tolerant)

| XIAO | GPIO | Signal | Connection |
|---|---|---|---|
| D7 | 17 | U6 PDM | U6 PDM ─ 10k ─┬─ D7, ┴ 20k ─ GND |
| D0 | 0 | CdS (Q3 output) | Direct (measured high level 3.2V, no divider needed); read via ADC, threshold 1.6V |
| D1 | 1 | Rear POWER button line | Direct (the ladder resistor is powered from 3.3V) |
| D2 | 2 | Top TOP-KEY button line | Direct |
| D3 | 21 | Buzzer | See below |
| D9 | 20 | — | Reserved |

**Button power**: after removing U3, first measure the 3.3V pin on the button ribbon. If you read 3.3V, just connect the signal lines to D1/D2. If you read 0V or it floats, connect the XIAO's 3V3 to it (or follow ikea-clock-lab: cut the black/blue wire and rewire to XIAO 3V3). The firmware learns the idle voltage automatically, so a slightly off supply is fine.

**Buzzer** can be wired two ways; pick one:
- A (ikea-clock-lab, verified on ESP32-C6): cut the BUZ wire, red BUZ+ to D3, white BUZ− to GND.
- B (Kortlinje): connect D3 to the end of R31 that originally went to U3, so the board's driver transistor drives the buzzer. Before soldering, use a multimeter to confirm that end is continuous with the original U3 buzzer pin.

### Power

- Original 5V (VDD) → Schottky diode → XIAO **5V** pin. **Do not connect to 3V3.**
- Common ground for everything: XIAO, 245, original board.
- The 2×AAA battery backup does not apply: 3V cannot run an ESP32-C6. Use Kortlinje's simplified wiring (Q2/D43 unpowered, Wake line unconnected); time is set by NTP after boot.
- D44 stays stock.

### Differences from your current wiring

Your existing `kortlinje_clock.ino` wiring (D5 CLK through the 245 to three lines, D6/D8/D10 DATA, D4 Enable, D7 PDM divider) needs **no changes**. This design only adds:

1. A 10k pull-down on A1, a decoupling capacitor on the 245, and grounding of unused A pins
2. (Optional) D4 moved to the 245 A7→B7 path to U6 Enable
3. D1/D2 buttons, D3 buzzer, D0 CdS (direct)

## Uploading

1. Arduino IDE 2 → Boards Manager → install **esp32 by Espressif 3.x**
2. Copy `Secrets.example.h` to `Secrets.h` and fill in Wi-Fi (`Secrets.h` is in `.gitignore` and won't be committed)
3. Open `kortlinje_c6/kortlinje_c6.ino`; other settings are in `Config.h`
4. Select the **XIAO_ESP32C6** board and upload
5. Afterwards you can upload wirelessly: pick the port `kortlinje at …`; the password is `OTA_PASS` from `Secrets.h`

Compiled with arduino-cli (esp32 3.3.12, XIAO_ESP32C6) with no warnings; the program uses about 1.26 MB (96%). If you add features and run short of space, change "Tools → Partition Scheme" to **Minimal SPIFFS (1.9MB APP with OTA)**; OTA still works.

## First boot checks

1. On power-up all LEDs and the 6 indicator LEDs light for 0.6 s. If one zone (each chip covers 14 columns) stays dark, check that DATA line. If all three are dark, check CLK and the 245's supply. Then a stick figure dances in the middle for about 3.5 s (Wi-Fi connects in the background). To disable it, set `BOOT_DANCE` to `false` in `Config.h`; the moves and look are in `Dance.h`.
2. Open the serial monitor (115200):
   - `[U6] 23.4°C 52%`: temperature/humidity OK
   - `[U6] 解碼失敗，收到 0 個邊沿` (decode failed, 0 edges received): Enable isn't being driven high, or PDM isn't connected
   - Pressing any key prints `[KEY] PLUS 短按（rear 2153 mV / top 3290 mV）` (short press), useful for checking the ladder voltages
3. If the panel is upside down, set `PANEL_FLIP` to `true` in `Config.h`.
4. CdS: cover the sensor for about 30 s; the display should dim or turn off according to the night setting, and recover immediately when uncovered. If it behaves backwards (dims in bright light), set `CDS_LIGHT_HIGH` to `false`. The CdS high level is measured at 3.2V, wired directly to D0, with threshold `CDS_THRESHOLD_MV` = 1600 mV.
5. For stray dots or garbled output, first check that the 245's VCC equals the VK1640's VDD, then raise `BUS_HALF_US` to 10. The firmware also resends the whole page every 10 s, so it recovers on its own from occasional interference.

## Buttons

| Button | Short press | Long press (2 s) |
|---|---|---|
| MODE (CYCLE) | Switch page: auto / time / date / weekday / indoor temp / weather / humidity / lunar / custom text / anniversary | Show IP |
| BRIGHTNESS | Display on/off | Cycle night behavior: nothing → dimmest → off |
| SNOOZE | Show temperature/humidity; snooze 9 min while the alarm rings | Hourly animation on/off |
| BELL | Preview the chime and this hour's animation | Key click on/off |
| + / − | Brightness 0–7 (hold to repeat) | — |
| SET | Set alarm: +/− choose `AL 1`/`AL 2` → SET → set hour → SET → set minute → SET to save (and enable that alarm) | Toggle 12/24-hour |
| ALARM | Cycle alarms: all off → only 1 → only 2 → both on | Hourly chime on/off |

There are two independent alarms, each with its own time and switch; if both are set to the same minute they ring only once. While an alarm rings, SNOOZE postpones it by 9 minutes and any other key stops it; it also stops by itself after 10 minutes. Indicator LEDs: ALARM1/ALARM2 = alarm 1/2 enabled, SNOOZE = snoozing, AM/PM = 12-hour mode, STATUS = Wi-Fi connected (some boards lack this LED).

## Anniversary reminders

The "Anniversary" card at the bottom of the web page holds up to 8 entries, each with a month, day and name (up to about 10 Chinese characters), plus options:

- **Lunar date**: match on the lunar month/day (good for lunar birthdays; leap months don't count, only regular months trigger).
- **Start year** (solar only): if set, shows e.g. "結婚紀念日 3週年" (3rd anniversary); if empty, shows "結婚紀念日 今天" (today).
- **Advance notice**: same day only, or 1/3/7/14 days ahead (default 3). Advance days display as "name 還有3天" (3 days left).
- A Feb 29 anniversary is observed on Feb 28 in years without a Feb 29.

Display: when an anniversary is due (today or within its notice window), the auto rotation adds an "anniversary" page at the end, which scrolls a full loop before moving on. You can also pin it with the MODE key or the web page. At `ANNIV_NOTIFY_HOUR` (`Config.h`, default 9) on the day, it beeps once and shows on the panel once; no sound at night (when the room is dark). The date is only evaluated after Wi-Fi time sync.

Data is stored in NVS and survives power loss. API: `GET /api/anniv` returns the list and `days`; `POST /api/anniv` adds or edits with `m`, `d`, `name` (required), `y`, `lunar`, `i` (slot index; omitted = first empty slot); `del=i` deletes, `days=n` sets the advance notice.

## Chinese text

Both the web page's "show a message now" and the "custom text page" accept mixed Chinese, English and punctuation:

- Chinese uses the 8×8 Traditional Chinese bitmap font `FontCJK.h` (Fusion Pixel Font 8px, SIL OFL 1.1) with 10,755 glyphs: all 5,401 common Big5 characters, over 4,800 less-common ones (rare characters missing from the font show as `?`), full-width punctuation, kana and bopomofo. English and digits still use the 6×9 font.
- About 5 Chinese characters fit at once; longer text scrolls. An instant message scrolls once and ends; the custom text page scrolls in a loop.
- Custom text is limited to 191 bytes (3 bytes per Chinese character, about 63 characters), stored in NVS and kept across power loss. In auto rotation it comes after the lunar page and stays for one full scroll (skipped entirely if empty). You can also pin it from the web page or with the MODE key.
- To regenerate the font: download the Fusion Pixel 8px monospaced BDF and run `node tools/gen_cjk_font.js <fusion-pixel-8px-monospaced-zh_tw.bdf> kortlinje_c6/FontCJK.h`; to change coverage, edit the Big5 and `addRange` parts of the script.

## Lunar calendar

The lunar page (LUNAR) shows today's lunar month and day in 7×9 bitmap Chinese, for example `九月十七`, `正月初一`, `閏六月初八`. Months use 正月, 二月 … 十一月, 十二月; days use 初一 … 初十, 十一 … 十九, 二十, 廿一 … 廿九, 三十. Anything wider than 42 columns (like the 6-character `閏十一月初五`) scrolls.

- In auto rotation it appears for 3 s after the date; the web page also shows the lunar date under the time, and `/api/status` gains a `lunar` field.
- The conversion table covers 2000–2100, generated from .NET `ChineseLunisolarCalendar` and checked day by day: all 36,855 days across those 101 years match.
- Glyphs are in `Lunar.h`, where `#` = lit; you can edit them directly.

## Hourly animations

Every hour on the hour, a roughly 3.6 s animation fitting that time of day plays, then the panel shows the hour (e.g. `08:00`). Any key press skips it.

The hourly animation and the hourly chime are separate switches, so you can have animation only, sound only, both or neither:

| Switch | Default | Button | Web / API |
|---|---|---|---|
| Hourly chime | Off | Long-press ALARM (`CHIME ON/OFF`) | "Hourly chime" / `hourlyChime` |
| Hourly animation | On | Long-press SNOOZE (`ANIM ON/OFF`) | "Hourly animation" / `hourlyScene` |

| Time | Animation |
|---|---|
| 00:00 | Fireworks |
| 01–04, 23 | Figure sleeping under a blanket, Zs floating up, a crescent moon beside |
| 05–06 | Sun rising over the horizon, rays twinkling |
| 07 | Alarm clock shaking and ringing; figure lingers in bed, then stretches |
| 08 | Walking from home to the office |
| 09, 11, 13, 14 | Typing at a computer, code appearing line by line |
| 10, 15 | Steaming coffee / afternoon tea |
| 12, 19 | Steaming rice bowl, chopsticks lifting noodles |
| 16 | Three figures doing jumping jacks together |
| 17 | Walking from the office back home |
| 18 | Sunset |
| 20–21 | Dancing (same as the boot animation) |
| 22 | Twinkling stars, moon, a shooting star |

- In night mode (dark room), neither chime nor animation plays.
- The web page's "preview hourly animation" plays any hour immediately (regardless of the switches); via API: `curl -d "scene=8" http://kortlinje.local/api/set`.
- The hour mapping and artwork are in `Scene.h`.

## Outdoor weather icons

Temperature is split across two pages:

- **Indoor temperature** (INDOOR): the U6 reading, e.g. `23.5°C`.
- **Weather** (WEATHER): a 9×9 weather icon on the left (clear/moon, partly cloudy, overcast, fog, rain, snow, thunderstorm) and the outdoor temperature on the right, e.g. `☀ 28.3°`. To fit 42 columns this page omits the `C`; when it still doesn't fit (e.g. `-12.5°`) the decimal is dropped. Before weather is available it shows `WX --`.

Auto rotation order: time 15 s → indoor temp → humidity → weather → date (3 s each; pages without data are skipped).

- Location: once on Wi-Fi, a rough (city-level) location is looked up from the public IP via [ip-api.com](https://ip-api.com/). On a VPN or mobile network it may be inaccurate; set `WEATHER_LAT`/`WEATHER_LON` in `Config.h` to override.
- Weather: every `WEATHER_PERIOD_MIN` minutes (default 15), the current weather code and outdoor temperature are fetched from [Open-Meteo](https://open-meteo.com/). Neither service needs an API key.
- Requests run in a separate background task, so a slow network doesn't affect the display or buttons; failures retry after 1 minute, and the icon is hidden if there's been no successful update for over 3 hours.
- The serial port prints `[WX] 位置：Taipei（25.048, 121.532）` (location) and `[WX] 天氣代碼 3、白天、室外 24.1°C` (weather code 3, daytime, outdoor).
- Icons are ASCII art in `Weather.h` (`#` = lit); edit the characters to change them.
- Set `USE_WEATHER` to `false` if you don't want this.

## Web page and API

Open `http://kortlinje.local/` (or the IP directly):

- `GET /api/status`: time, lunar date (`lunar`), temperature/humidity, outdoor weather (`weather` = WMO code, `isDay`, `outdoor`, `city`), all settings, and U6 read success/failure counts (JSON)
- `POST /api/set`: accepts `power`, `brightness`, `page`, `night`, `use24h`, `keyClick`, `volume` (buzzer volume 0–10, 0 = mute), `hourlyChime`, `hourlyScene`, `alarmOn`, `alarm=07:30` (alarm 1), `alarm2On`, `alarm2=08:00` (alarm 2), `message` (show a message on the panel; may contain Chinese; scrolls if long), `text` (custom text page content, UTF-8, up to 191 bytes; also returned by `/api/status`), `scene` (0–23, preview that hour's animation)

```bash
curl -d "message=Hello" http://kortlinje.local/api/set
```

## Files

| File | Contents |
|---|---|
| `Secrets.example.h` | Wi-Fi/OTA credentials template (copy to `Secrets.h`) |
| `Config.h` | Timezone, pins, feature switches |
| `Panel.h` | VK1640 ×3 driver (245, shared CLK, diff updates, indicator LEDs) |
| `Font5x7.h` | 5×7 ASCII font (monospaced digits, default) |
| `Font9x6.h` | 6×9 ASCII large font (fills all 9 rows; set `FONT_9X6 true` in Config.h to use) |
| `Climate.h` | U6 temperature/humidity (non-blocking) |
| `Dance.h` | Stick-figure dance animation (boot, 20–21h) |
| `Scene.h` | Hourly animations (different scene per time of day) |
| `Weather.h` | IP geolocation + Open-Meteo outdoor weather, 9×9 weather icons |
| `FontCJK.h` | 8×8 Traditional Chinese bitmap font (generated by `tools/gen_cjk_font.js`; do not edit by hand) |
| `Text.h` | UTF-8 text drawing: ASCII via Font, Chinese via FontCJK, with scrolling |
| `Anniversary.h` | Anniversary matching (solar/lunar, advance notice) and display text |
| `Lunar.h` | Solar-to-lunar conversion (2000–2100), 7×9 Chinese bitmap glyphs |
| `Buttons.h` | Two ladder-resistor button groups (ratio decoding, debounce, long press, repeat) |
| `Buzzer.h` | Non-blocking buzzer patterns |
| `Settings.h` | NVS settings |
| `WebPage.h` | Built-in web page |

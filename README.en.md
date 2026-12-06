# IKEA KORTLINJE × XIAO ESP32-C6

[繁體中文](README.md) | **English**

Replace the controller of the IKEA KORTLINJE dot-matrix alarm clock with a [Seeed XIAO ESP32-C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/), using an SN74HCT245 to level-shift 3.3V signals to 5V for the panel's VK1640 drivers. The result is a Wi-Fi connected clock.

## Features

- Wi-Fi time sync (NTP), 12/24-hour display
- Indoor temperature and humidity (the original U6 sensor) and outdoor weather icons (Open-Meteo)
- Chinese lunar calendar and configurable anniversary reminders (solar or lunar date, advance notice)
- 8×8 Traditional Chinese bitmap font, with custom text and scrolling messages
- Two alarms with snooze, adjustable buzzer volume, optional hourly chime
- Boot and hourly animations (fireworks, sleeping, commuting, coffee, dancing, and more)
- CdS ambient light sensing for automatic night dimming or turn-off
- Web UI and REST API (`http://kortlinje.local/`), OTA updates
- Settings stored in NVS and kept across power loss

> Note: the on-device text, web UI and detailed documentation are in Traditional Chinese.

## Repository layout

| Path | Contents |
|---|---|
| [kortlinje_c6/](kortlinje_c6/) | Main firmware (Arduino sketch). Wiring, key bindings, API and more are documented in [kortlinje_c6/README.en.md](kortlinje_c6/README.en.md) |
| [kortlinje_clock.ino](kortlinje_clock.ino) | Earlier single-file version (Wi-Fi clock + U6 temperature/humidity) |
| [tools/gen_cjk_font.js](tools/gen_cjk_font.js) | Script that generates `FontCJK.h` from a Fusion Pixel BDF font |

## Quick start

1. In Arduino IDE 2, install **esp32 by Espressif 3.x** from the Boards Manager.
2. Copy `kortlinje_c6/Secrets.example.h` to `Secrets.h` and fill in your Wi-Fi and OTA credentials (it is listed in `.gitignore`).
3. Open `kortlinje_c6/kortlinje_c6.ino`. Other settings are in `Config.h`.
4. Select the **XIAO_ESP32C6** board and upload.
5. Solder following the [wiring guide](kortlinje_c6/README.en.md#wiring), power on, then open `http://kortlinje.local/`.

No additional libraries are required.

## Hardware

| Part | Purpose |
|---|---|
| Seeed XIAO ESP32-C6 | Controller |
| SN74HCT245 + 100 nF + 10 kΩ | 3.3V→5V buffer, decoupling, CLK pull-down |
| 10 kΩ + 20 kΩ | Voltage divider for U6 PDM |
| Schottky diode (SS14 / 1N5819) | Prevents USB back-feeding the panel |

The original U3 chip must be removed. See [kortlinje_c6/README.en.md](kortlinje_c6/README.en.md) for the full parts list, pinout and caveats.

## Credits

- [VIPnytt/Kortlinje](https://github.com/VIPnytt/Kortlinje) (MIT): panel, U6 sensor and button protocols
- [kobebeefg/ikea-clock-lab](https://github.com/kobebeefg/ikea-clock-lab): XIAO ESP32-C6 pinout and VK1640 timing
- [Fusion Pixel Font](https://github.com/TakWolf/fusion-pixel-font) (SIL OFL 1.1): Chinese bitmap font
- [Open-Meteo](https://open-meteo.com/), [ip-api.com](https://ip-api.com/): weather and geolocation

## License

[MIT License](LICENSE). Modifying mains-powered appliances carries risk; use your own judgment and take care with electrical safety.

# IKEA KORTLINJE × XIAO ESP32-C6

**繁體中文** | [English](README.en.md)

把 IKEA KORTLINJE 點陣鬧鐘的主控換成 [Seeed XIAO ESP32-C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/)，並用 SN74HCT245 把 3.3V 訊號轉成 5V 來驅動面板上的 VK1640。改裝後它是一台會連 Wi-Fi 的時鐘。

## 功能

- Wi-Fi 對時（NTP）、12／24 小時制
- 室內溫濕度（原板 U6 感測器）與室外天氣圖示（Open-Meteo）
- 農曆、可自訂的紀念日提醒（國曆／農曆、提前通知）
- 繁體中文 8×8 點陣字庫，支援自訂文字與訊息捲動
- 兩組鬧鐘＋貪睡、可調音量的蜂鳴器、可選的整點報時聲
- 開機與整點動畫（煙火、睡覺、上班、咖啡、跳舞等）
- CdS 環境光感測，夜間自動調暗或關閉
- 網頁控制介面與 REST API（`http://kortlinje.local/`）、OTA 無線更新
- 設定存在 NVS，斷電保留

## 專案結構

| 路徑 | 內容 |
|---|---|
| [kortlinje_c6/](kortlinje_c6/) | 主要韌體（Arduino sketch），接線、按鍵、API 等完整說明在 [kortlinje_c6/README.md](kortlinje_c6/README.md) |
| [kortlinje_clock.ino](kortlinje_clock.ino) | 較早期的單檔版本（Wi-Fi 時鐘＋U6 溫濕度） |
| [tools/gen_cjk_font.js](tools/gen_cjk_font.js) | 由 Fusion Pixel BDF 字型產生 `FontCJK.h` 的腳本 |

## 快速開始

1. Arduino IDE 2 →「開發板管理員」安裝 **esp32 by Espressif 3.x**
2. 把 `kortlinje_c6/Secrets.example.h` 複製成 `Secrets.h`，填入 Wi-Fi 與 OTA 密碼（已列入 `.gitignore`）
3. 開啟 `kortlinje_c6/kortlinje_c6.ino`，其他設定在 `Config.h`
4. 開發板選 **XIAO_ESP32C6**，上傳
5. 照 [接線說明](kortlinje_c6/README.md#接線) 焊接，開機後開啟 `http://kortlinje.local/`

不需要額外函式庫。

## 硬體

| 零件 | 用途 |
|---|---|
| Seeed XIAO ESP32-C6 | 主控 |
| SN74HCT245 ＋ 100 nF ＋ 10 kΩ | 3.3V→5V 緩衝、去耦、CLK 下拉 |
| 10 kΩ ＋ 20 kΩ | U6 PDM 分壓 |
| 肖特基二極體（SS14／1N5819） | 防止 USB 反灌面板 |

原板的 U3 需要拆除。完整材料表、腳位與注意事項請看 [kortlinje_c6/README.md](kortlinje_c6/README.md)。

## 致謝

- [VIPnytt/Kortlinje](https://github.com/VIPnytt/Kortlinje)（MIT）：面板、U6 溫濕度與按鍵協定
- [kobebeefg/ikea-clock-lab](https://github.com/kobebeefg/ikea-clock-lab)：XIAO ESP32-C6 腳位與 VK1640 時序
- [Fusion Pixel Font](https://github.com/TakWolf/fusion-pixel-font)（SIL OFL 1.1）：中文點陣字庫
- [Open-Meteo](https://open-meteo.com/)、[ip-api.com](https://ip-api.com/)：天氣與定位

## 授權

[MIT License](LICENSE)。改裝家電有風險，請自行評估並注意用電安全。

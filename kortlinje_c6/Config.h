#pragma once
// ═════════════ 使用者設定 ═════════════
// Wi-Fi 帳密放在 Secrets.h（第一次使用請把 Secrets.example.h 複製成 Secrets.h）。
// 其他設定（亮度、鬧鐘、顯示頁面…）可以在網頁或按鍵上調整，會存在 NVS。
#include "Secrets.h"

#define HOSTNAME    "kortlinje"             // 網頁：http://kortlinje.local
#define TZ_INFO     "CST-8"                 // 台灣時區（POSIX TZ 格式）
#define NTP_1       "time.stdtime.gov.tw"
#define NTP_2       "pool.ntp.org"

// 面板方向：Kortlinje 原廠方向（數字正立）= false；裝反了改成 true
#define PANEL_FLIP  false

// 字型：false = 經典 5×7（上下各留 1 列）；true = 6×9 大字（佔滿 9 列，數字更大）
#define FONT_9X6    true

// 紀念日當天幾點提醒（響一聲並在面板顯示一次）
#define ANNIV_NOTIFY_HOUR 9

// OTA 無線上傳：需要有兩份程式區的分區（Default 或 Minimal SPIFFS）。
// 使用 Huge APP（單一 3 MB 程式區、沒有 OTA 分區）時必須設成 false，改用 USB 上傳。
#define ENABLE_OTA  false

// VK1640 匯流排半週期（µs）。經 74HCT245 轉成 5V 後 2µs 就很穩；
// 若仍有殘影／亂碼，先檢查 245 供電與共地，再把這裡調到 10（ikea-clock-lab 的 3.3V 直推值）。
#define BUS_HALF_US 2

// ═════════════ 腳位（XIAO ESP32-C6） ═════════════
// 經 74HCT245（DIR=VCC、OE=GND，A→B）：
#define PIN_CLK     23   // D5  → 245 A1/A2/A3 → U1/U2/U4 CLK
#define PIN_DA1     16   // D6  → 245 A4 → U1 DATA
#define PIN_DA2     19   // D8  → 245 A5 → U2 DATA
#define PIN_DA3     18   // D10 → 245 A6 → U4 DATA
#define PIN_EN      22   // D4  → 245 A7 → U6 Enable（或直接接 U6，見 README）
// 輸入（ESP32-C6 不耐 5V，5V 訊號一律先分壓）：
#define PIN_PDM     17   // D7  ← 10k/20k 分壓 ← U6 PDM
#define PIN_CDS     0    // D0  ← CdS（Q3）直接接，實測高電位 3.2V，以 ADC 讀取
#define PIN_BTN_REAR 1   // D1  ← 背面 POWER 按鍵（設定／鬧鐘／加／減）
#define PIN_BTN_TOP  2   // D2  ← 上方 TOP-KEY 按鍵（貪睡／鈴聲／亮度／模式）
#define PIN_BUZ     21   // D3  → 蜂鳴器
// D9（GPIO20）保留

// ═════════════ 功能開關 ═════════════
#define USE_CDS        true    // 沒接 CdS 就改 false
#define CDS_LIGHT_HIGH true    // 亮的時候 CdS 線是高電位（Kortlinje 實測）
#define CDS_THRESHOLD_MV 1600  // 高於此值視為「高」（3.2V 高電位的一半）
#define NIGHT_DELAY_S  5      // 暗多久才進入夜間模式（Kortlinje 約 32 秒）
#define BUZZER_HZ      4096    // Kortlinje 蜂鳴器測試頻率
#define CLIMATE_PERIOD_S 30    // U6 溫濕度讀取週期
#define TEMP_OFFSET_C  0.0f    // 溫度校正（機殼內通常偏高）
#define BOOT_DANCE     true    // 開機時播放線條小人跳舞動畫（約 3.5 秒）
#define USE_WEATHER    true    // 天氣頁：室外天氣圖示＋室外溫度（需要 Wi-Fi）
#define WEATHER_PERIOD_MIN 15  // 天氣更新週期（分鐘）
#define WEATHER_LAT    NAN     // 手動指定位置（例如 25.033 / 121.565）；NAN = 依公開 IP 自動定位
#define WEATHER_LON    NAN

# KORTLINJE × XIAO ESP32-C6 × SN74HCT245

把 IKEA KORTLINJE 鬧鐘的主控換成 XIAO ESP32-C6，由 SN74HCT245 負責把 3.3V 訊號轉成 5V。這份方案整合了兩個專案：

| 來源 | 採用的部分 |
|---|---|
| [VIPnytt/Kortlinje](https://github.com/VIPnytt/Kortlinje)（RP2350，MIT） | 拆掉 U3 完整接管、U6 溫濕度協定、按鍵梯形比例判斷、CdS 環境光、6 顆指示燈位址、8 段亮度、只送有變動的 RAM |
| [kobebeefg/ikea-clock-lab](https://github.com/kobebeefg/ikea-clock-lab)（XIAO ESP32-C6） | XIAO 腳位配置、VK1640 bit-bang 時序、LED 座標公式、按鍵實測電壓、長按與連發邏輯、蜂鳴器接法 |
| **本方案新增** | 74HCT245 電位轉換（不用換 D44）、單一 CLK 驅動三顆晶片並以暫存器同步輸出、非阻塞 U6 讀取、夜間自動調暗、鬧鐘＋貪睡、網頁控制、OTA |

## 為什麼要加 74HCT245

VK1640 用約 4.6–4.8V 供電，輸入高電位門檻約 0.7×VDD ≈ 3.3V，而 ESP32-C6 只能輸出 3.3V，正好卡在邊緣。結果就是 ikea-clock-lab 遇到的面板閃爍與殘點。他們的解法是把 D44 換成 1N5408，把驅動晶片的電壓降到 4.3V；這樣能用，但沒有留下多少餘裕。

HCT 系列的輸入門檻固定在 2.0V，3.3V 輸入綽綽有餘，輸出則拉到 245 自己的 VCC。只要 **245 跟 VK1640 接在同一條電源**，訊號就是標準的 5V 邏輯：

- D44 保持原廠，不用換
- 匯流排可以從 50 kHz（10 µs 半週期）提高到 250 kHz（2 µs），整頁更新不到 0.5 ms
- 一個 GPIO 經 245 分成三路 CLK，省下 2 個腳位給 CdS 和蜂鳴器用

## 材料

| 數量 | 零件 | 用途 |
|---|---|---|
| 1 | Seeed XIAO ESP32-C6 | 主控 |
| 1 | SN74HCT245（DIP-20 或 SOIC-20） | 3.3V→5V 單向緩衝 |
| 1 | 100 nF 電容 | 245 電源去耦（貼近 pin 20） |
| 1 | 10 kΩ | CLK 下拉，讓 ESP32 開機期間 CLK 保持低電位 |
| 1 | 10 kΩ + 20 kΩ | PDM 分壓 |
| 1 | 肖特基二極體（SS14／1N5819） | 原板 5V → XIAO 5V，防止 XIAO 插 USB 時反灌面板（建議加） |
| 選配 | 100 Ω ×6 | 245 B 側串聯電阻；線長超過 15 cm 時用來抑制振鈴 |

## 接線

### 74HCT245（DIR 接高電位 = A→B）

```
              ┌────┬┬────┐
  DIR → VCC  1┤    └┘    ├20  VCC ← VK1640 的 VDD 電源（同一個節點）＋100nF
  D5  GPIO23 2┤A1      OE├19  GND（常時致能）
  D5  GPIO23 3┤A2      B1├18 → U1 CLK（R1 焊盤）
  D5  GPIO23 4┤A3      B2├17 → U2 CLK（R4 焊盤）
  D6  GPIO16 5┤A4      B3├16 → U4 CLK（R77 焊盤）
  D8  GPIO19 6┤A5      B4├15 → U1 DATA（R37 焊盤）
  D10 GPIO18 7┤A6      B5├14 → U2 DATA（R12 焊盤）
  D4  GPIO22 8┤A7      B6├13 → U4 DATA（R78 焊盤）
        GND  9┤A8      B7├12 → U6 Enable
        GND 10┤GND     B8├11   （空接）
              └──────────┘
  A1/A2/A3 接在一起，再用 10kΩ 下拉到 GND
```

- **245 的 VCC 一定要接 VK1640 的 VDD**（量 U1 的 VDD 腳，或 D44 之後的節點），不要直接接 USB 5V。如果 245 輸出 5.0V，而 VK1640 只吃到 4.6V，多出來的電壓會經由輸入保護二極體灌進晶片。
- 沒用到的 A 輸入一定要接地，CMOS 輸入不能浮接。
- U6 Enable 也可以像現在一樣由 D4 直接驅動（Kortlinje 就是用 3.3V 推的）。改走 A7→B7 可以多一點電位餘裕；如果不走 245，就把 A7 也接地。
- 為什麼需要 CLK 下拉：GPIO16（D6）是 UART0 TX，開機時 ROM 會在這腳印出 log。VK1640 只有在 CLK 為高時，DATA 變化才會被當成 start/stop 條件，所以只要開機期間 CLK 保持低，U1 就不會收到亂碼。

### 輸入（ESP32-C6 不耐 5V）

| XIAO | GPIO | 訊號 | 接法 |
|---|---|---|---|
| D7 | 17 | U6 PDM | U6 PDM ─ 10k ─┬─ D7，┴ 20k ─ GND |
| D0 | 0 | CdS（Q3 輸出） | 直接接（實測高電位 3.2V，不需分壓），以 ADC 判斷，門檻 1.6V |
| D1 | 1 | 背面 POWER 按鍵線 | 直接接（梯形電阻由 3.3V 供電） |
| D2 | 2 | 上方 TOP-KEY 按鍵線 | 直接接 |
| D3 | 21 | 蜂鳴器 | 見下方 |
| D9 | 20 | — | 保留 |

**按鍵供電**：U3 拆掉之後，先量按鍵排線上的 3.3V 腳。量得到 3.3V 的話，只要把訊號線接到 D1/D2；量起來是 0V 或浮接的話，就把 XIAO 的 3V3 接上去（也可以照 ikea-clock-lab 的作法，剪斷黑線／藍線改接 XIAO 3V3）。韌體會自動學習閒置電壓，供電有點誤差也沒關係。

**蜂鳴器**有兩種接法，二選一：
- A（ikea-clock-lab，已在 ESP32-C6 上驗證過）：剪斷 BUZ 線，紅線 BUZ+ 接 D3，白線 BUZ− 接 GND。
- B（Kortlinje）：D3 接到 R31 原本通往 U3 的那一端，由原板的驅動電晶體推蜂鳴器。焊之前先用三用電表確認那一端跟原 U3 的蜂鳴器腳是通的。

### 電源

- 原板 5V（VDD）→ 肖特基二極體 → XIAO **5V** 腳。**不要接到 3V3。**
- GND 全部共地：XIAO、245、原板。
- 2×AAA 電池備援不適用：3V 撐不起 ESP32-C6。請採用 Kortlinje 的簡化接法（Q2/D43 不接電、Wake 線不接），開機後由 NTP 對時。
- D44 維持原廠。

### 和你目前接線的差異

你原本的 `kortlinje_clock.ino` 接線（D5 CLK 經 245 分三路、D6/D8/D10 DATA、D4 Enable、D7 PDM 分壓）**完全不用改**。這個方案只是多加：

1. A1 的 10k 下拉、245 的去耦電容、沒用到的 A 腳接地
2. （選配）D4 改走 245 A7→B7 去 U6 Enable
3. D1/D2 按鍵、D3 蜂鳴器、D0 CdS（直接接）

## 上傳

1. Arduino IDE 2 →「開發板管理員」安裝 **esp32 by Espressif 3.x**
2. 把 `Secrets.example.h` 複製成 `Secrets.h`，填入 Wi-Fi（`Secrets.h` 已列入 `.gitignore`，不會被 commit）
3. 開啟 `kortlinje_c6/kortlinje_c6.ino`，其他設定在 `Config.h`
4. 開發板選 **XIAO_ESP32C6**，上傳
5. 之後可以改用無線上傳：連接埠選 `kortlinje at …`，密碼是 `Secrets.h` 的 `OTA_PASS`

已用 arduino-cli（esp32 3.3.12、XIAO_ESP32C6）編譯通過，沒有警告；程式約占 1.26 MB（96%）。之後若還要加功能而空間不夠，可在「工具 → Partition Scheme」改選 **Minimal SPIFFS (1.9MB APP with OTA)**，OTA 仍可使用。

## 第一次開機檢查

1. 開機時全部 LED 和 6 顆指示燈會亮 0.6 秒。如果有某一區（每 14 欄一顆晶片）不亮，檢查那一路 DATA。如果三區都不亮，檢查 CLK 和 245 的供電。接著線條小人會在中間跳舞約 3.5 秒（Wi-Fi 同時在背景連線），不想要的話把 `Config.h` 的 `BOOT_DANCE` 改成 `false`；舞步與造型在 `Dance.h`。
2. 打開序列埠監控（115200）：
   - `[U6] 23.4°C 52%`：溫濕度正常
   - `[U6] 解碼失敗，收到 0 個邊沿`：Enable 沒拉起來，或 PDM 沒接到
   - 按任一鍵會印出 `[KEY] PLUS 短按（rear 2153 mV / top 3290 mV）`，可以拿來確認梯形電壓
3. 面板上下顛倒的話，把 `Config.h` 的 `PANEL_FLIP` 改成 `true`。
4. CdS：遮住感光元件約 30 秒，畫面應該依夜間設定變暗或關閉；拿開後立刻恢復。如果動作相反（亮處反而變暗），把 `CDS_LIGHT_HIGH` 改成 `false`。CdS 高電位實測 3.2V，直接接 D0，判斷門檻 `CDS_THRESHOLD_MV` = 1600 mV。
5. 有殘點或亂碼時，先量 245 的 VCC 是否等於 VK1640 的 VDD，再把 `BUS_HALF_US` 調到 10。另外韌體每 10 秒會整頁重送一次，就算偶爾受到干擾也會自己恢復。

## 按鍵

| 按鍵 | 短按 | 長按 2 秒 |
|---|---|---|
| MODE（CYCLE） | 切換頁面：自動／時間／日期／星期／室內溫度／天氣／濕度／跑馬燈 | 顯示 IP |
| 亮度（BRIGHTNESS） | 開／關顯示 | 切換夜間行為：不動作 → 調到最暗 → 關閉 |
| 貪睡（SNOOZE） | 顯示溫濕度；鬧鐘響時貪睡 9 分鐘 | — |
| 鈴聲（BELL） | 試聽報時聲＋這個小時的整點動畫 | 開／關按鍵聲 |
| + / − | 亮度 0–7（按住連發） | — |
| SET | 設定鬧鐘：+/− 選 `AL 1`／`AL 2` → SET → 調小時 → SET → 調分鐘 → SET 儲存（並開啟該組） | 切換 12／24 小時制 |
| ALARM | 切換鬧鐘：全關 → 只開 1 → 只開 2 → 兩組都開 | 開／關整點報時 |

有兩組獨立的鬧鐘，各自有時間與開關；兩組設在同一分鐘只會響一次。鬧鐘響的時候，按貪睡鍵會延後 9 分鐘，按其他任何鍵則關掉鬧鐘；響滿 10 分鐘也會自動停止。指示燈的對應是：ALARM1／ALARM2 = 第 1／2 組鬧鐘已開啟、SNOOZE = 貪睡中、AM/PM = 12 小時制、STATUS = Wi-Fi 已連線（部分機板沒有這顆燈）。

## 整點動畫

開啟整點報時後，每個整點除了報時聲，還會播一段約 3.6 秒、符合那個時段的動畫，播完顯示整點時間（例如 `08:00`）。動畫期間按任何鍵都會跳過。

| 時間 | 動畫 |
|---|---|
| 0 點 | 煙火 |
| 1–4、23 點 | 小人蓋被睡覺，Z 一個個往上飄，旁邊一彎月亮 |
| 5–6 點 | 太陽從地平線升起，光芒閃爍 |
| 7 點 | 鬧鐘搖晃響鈴，小人賴床後伸懶腰 |
| 8 點 | 從家裡走到公司上班 |
| 9、11、13、14 點 | 坐在電腦前打字，螢幕一行行出現程式碼 |
| 10、15 點 | 冒著熱氣的咖啡／下午茶 |
| 12、19 點 | 冒熱氣的飯碗，筷子夾起麵條 |
| 16 點 | 三個小人一起做開合跳 |
| 17 點 | 從公司走回家 |
| 18 點 | 太陽下山 |
| 20–21 點 | 跳舞（和開機動畫相同） |
| 22 點 | 星空閃爍、月亮、流星劃過 |

- 環境變暗（夜間模式）時不會報時，所以也不會播動畫。
- 網頁「預覽整點動畫」可以選任一小時立即播放；API 是 `curl -d "scene=8" http://kortlinje.local/api/set`。
- 不想要動畫只要報時聲，把 `Config.h` 的 `HOURLY_SCENE` 改成 `false`。時段對應與圖案在 `Scene.h`。

## 室外天氣圖示

溫度分成兩頁：

- **室內溫度**（INDOOR）：U6 感測值，例如 `23.5°C`。
- **天氣**（WEATHER）：左邊一個 9×9 的天氣圖示（晴／月亮、晴時多雲、陰、霧、雨、雪、雷雨），右邊是室外溫度，例如 `☀ 28.3°`。為了塞進 42 欄，這頁省略 `C`；放不下時（如 `-12.5°`）再去掉小數。還沒取得天氣時顯示 `WX --`。

自動輪播順序：時間 15 秒 → 室內溫度 → 濕度 → 天氣 → 日期（各 3 秒，沒有資料的頁面跳過）。

- 位置：連上 Wi-Fi 後用公開 IP 向 [ip-api.com](https://ip-api.com/) 查一次大概位置（城市等級）。走 VPN 或行動網路時位置可能不準，可以在 `Config.h` 填入 `WEATHER_LAT`／`WEATHER_LON` 手動指定。
- 天氣：每 `WEATHER_PERIOD_MIN`（預設 15）分鐘向 [Open-Meteo](https://open-meteo.com/) 查目前天氣代碼與室外溫度。兩個服務都免金鑰。
- 查詢在獨立的背景任務裡執行，網路慢的時候畫面和按鍵不受影響；失敗 1 分鐘後重試，超過 3 小時沒成功更新就不顯示圖示。
- 序列埠會印出 `[WX] 位置：Taipei（25.048, 121.532）` 與 `[WX] 天氣代碼 3、白天、室外 24.1°C`。
- 圖示是 `Weather.h` 裡的 ASCII 圖（`#` = 亮），想改造型直接改字元即可。
- 不需要時把 `USE_WEATHER` 改成 `false`。

## 網頁與 API

開啟 `http://kortlinje.local/`（或直接輸入 IP）即可：

- `GET /api/status`：取得時間、溫濕度、室外天氣（`weather` = WMO 代碼、`isDay`、`outdoor`、`city`）、所有設定、U6 讀取成功／失敗次數（JSON）
- `POST /api/set`：參數可用 `power`、`brightness`、`page`、`night`、`use24h`、`keyClick`、`volume`（蜂鳴器音量 0–10，0 = 靜音）、`hourlyChime`、`alarmOn`、`alarm=07:30`（第 1 組）、`alarm2On`、`alarm2=08:00`（第 2 組）、`ticker`、`message`、`scene`（0–23，預覽該小時的整點動畫）

```bash
curl -d "message=Hello" http://kortlinje.local/api/set
```

## 檔案

| 檔案 | 內容 |
|---|---|
| `Secrets.example.h` | Wi-Fi／OTA 帳密範本（複製成 `Secrets.h`） |
| `Config.h` | 時區、腳位、功能開關 |
| `Panel.h` | VK1640 ×3 驅動（245、共用 CLK、差異更新、指示燈） |
| `Font5x7.h` | 5×7 ASCII 字型（數字等寬，預設） |
| `Font9x6.h` | 6×9 ASCII 大字型（佔滿 9 列；Config.h 設 `FONT_9X6 true` 切換） |
| `Climate.h` | U6 溫濕度（非阻塞） |
| `Dance.h` | 線條小人跳舞動畫（開機、20–21 點） |
| `Scene.h` | 整點動畫（依時段播放不同場景） |
| `Weather.h` | IP 定位＋Open-Meteo 室外天氣、9×9 天氣圖示 |
| `Buttons.h` | 兩組梯形按鍵（比例判斷、去彈跳、長按、連發） |
| `Buzzer.h` | 非阻塞蜂鳴器節奏 |
| `Settings.h` | NVS 設定 |
| `WebPage.h` | 內建網頁 |

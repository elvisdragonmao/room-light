# Room Light

ESP32 + WS2812B room light controller.

韌體只負責 Wi-Fi、LED render loop、開機預設寫入和 JSON API；控制網頁放在 `web/`，可部署到 GitHub Pages，例如：

```text
https://g.elvismao.com/room-light?ip=192.168.1.134
```

這樣 ESP32 不需要在 flash 裡塞整包 HTML/CSS/JS，也比較容易調整前端 UI。

## 功能

- 預設支援 `300` 顆 WS2812B LED。
- 外部靜態網頁控制，不再由 ESP32 內嵌完整頁面。
- 控制項一改就同步到 ESP32，不需要按「套用」。
- 可把目前設定寫入 ESP32 flash，作為重開機後的預設值。
- 自繪色盤與 hue slider，拖曳時即時更新主色。
- 燈效列表可滾動瀏覽，每個燈效都有即時預覽。
- ESP32 API 回應包含 CORS 與 Private Network header，方便外部頁面控制 LAN 裝置。

## 硬體設定

預設硬體參數在 [room-light.ino](room-light.ino) 開頭：

```cpp
#define DATA_PIN 5
#define LED_TYPE WS2812B
#define COLOR_ORDER GRB
#define MAX_LEDS 300
#define POWER_VOLTS 5
#define MAX_MA 3000
```

如果 LED 類型、資料腳位、顏色順序或電源限制不同，先改這裡。

## Wi-Fi 設定

Wi-Fi 帳號密碼放在本機設定檔，不要直接寫進 [room-light.ino](room-light.ino)。

先複製範例：

```sh
cp wifi_config.example.h wifi_config.h
```

再修改 `wifi_config.h`：

```cpp
#define ROOM_LIGHT_WIFI_SSID "你的 WiFi 名稱"
#define ROOM_LIGHT_WIFI_PASS "你的 WiFi 密碼"
```

`wifi_config.h` 已列在 [.gitignore](.gitignore)，不會被 commit 或 push。repo 只保留可公開的 [wifi_config.example.h](wifi_config.example.h)。

如果沒有建立 `wifi_config.h`，或連不上 Wi-Fi，ESP32 會開 AP：

```cpp
#define ROOM_LIGHT_AP_SSID "ESP32-WS2812"
#define ROOM_LIGHT_AP_PASS "12345678"
```

要改 AP 名稱或密碼，也可以在 `wifi_config.h` 裡取消註解並覆寫 `ROOM_LIGHT_AP_SSID` / `ROOM_LIGHT_AP_PASS`。

Serial monitor 會印出目前 IP。外部控制頁使用 query string 指定 ESP32：

```text
https://g.elvismao.com/room-light?ip=192.168.1.134
```

也可以在網頁上的 `ESP32` 欄位手動輸入 IP 或完整 URL。

## 韌體 API

### `GET /api/status`

回傳目前設定：

```json
{
  "mode": "gradient",
  "count": 300,
  "max": 300,
  "brightness": 120,
  "speed": 120,
  "color": "#0078FF",
  "ip": "192.168.1.134",
  "controlPage": "https://g.elvismao.com/room-light"
}
```

### `GET /api/set`

可帶的參數：

| Parameter | Example | Description |
| --- | --- | --- |
| `mode` | `gradient` | 燈效模式 |
| `count` | `300` | 實際使用 LED 顆數 |
| `brightness` | `120` | 亮度，`1` 到 `255` |
| `speed` | `120` | 動畫速度，`1` 到 `255` |
| `color` | `#0078FF` | 主色 |
| `save` | `1` | 寫入 ESP32 flash |

範例：

```text
http://192.168.1.134/api/set?mode=slow-gradient&count=300&brightness=128&speed=80&color=%230078FF
```

把目前設定設為開機預設：

```text
http://192.168.1.134/api/set?save=1
```

## 燈效模式

偏氣氛和高級感的模式：

- `gradient`: 單純漸層。
- `slow-gradient`: 慢慢流動的漸層。
- `lounge`: 酒吧 lounge 洗牆感。
- `motel-neon`: 粉藍橘紫的 motel neon 氛圍。
- `amber-wave`: 溫暖琥珀波。
- `velvet`: 暗紅紫 velvet 質感。
- `aurora`: 柔和 aurora 流動。
- `lava-lamp`: 熔岩燈感。
- `champagne`: 暖金色微閃。

原本偏動態和派對的模式也保留：

- `solid`
- `pulse`
- `rainbow`
- `rave`
- `strobe`
- `confetti`
- `bpm`
- `juggle`
- `scanner`
- `chase`
- `comet`
- `off`

新增或移除模式時，要同步更新：

- [room-light.ino](room-light.ino) 的 `isKnownMode()` 和 `renderCurrentMode()`。
- [web/app.js](web/app.js) 的 `MODES` 和 `previewColor()`。

## 編譯韌體

本專案可用 PlatformIO 或 Arduino CLI。

### PlatformIO

[platformio.ini](platformio.ini) 已設定：

```ini
board_build.partitions = huge_app.csv
```

編譯：

```sh
pio run
```

如果 `pio` 不在本機 `PATH`，可改用 Arduino CLI。

### Arduino CLI

macOS 的 Arduino IDE 內建 CLI 可能在：

```text
/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli
```

編譯：

```sh
'/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli' compile --fqbn 'esp32:esp32:esp32:PartitionScheme=huge_app' /Users/em/uwu/room-light
```

目前 firmware 需要 `huge_app` partition。Arduino ESP32 core 的 default partition app 空間約 1.2 MB，會不夠。

## 部署前端

前端是純靜態檔，位置在：

```text
web/
```

GitHub Pages workflow 在 [.github/workflows/pages.yml](.github/workflows/pages.yml)，會把 `web/` 當 artifact 部署。

因為 repository 名稱是 `room-light`，GitHub Pages 會把 `web/index.html` 放在 repo path 底下。部署後預期路徑：

```text
/room-light/
```

帶 ESP32 IP：

```text
/room-light?ip=192.168.1.134
```

`web/index.html` 就是控制台本體，不需要額外的 `room-light/` 子資料夾。

## 瀏覽器限制

如果控制頁是 HTTPS，但 ESP32 API 是 HTTP，例如：

```text
https://g.elvismao.com/room-light?ip=192.168.1.134
```

Chrome 會把 `192.168.x.x` 視為區網裝置。控制頁需要是 HTTPS secure context，瀏覽器可能會跳出 Local Network Access 權限提示；允許後才會放行控制頁連到 ESP32。

不要用公開網域的 HTTP 版控制頁，例如：

```text
http://g.elvismao.com/room-light?ip=192.168.1.134
```

這會被 Chrome 擋下，錯誤通常會提到 request client is not a secure context。

如果瀏覽器仍然擋 HTTPS 控制頁連 HTTP ESP32，可改用本機控制頁，讓頁面從 `localhost` 開啟：

```sh
python3 -m http.server 8080 --directory web
```

再開：

```text
http://localhost:8080?ip=192.168.1.134
```

## 開發檢查

前端語法檢查：

```sh
node --check web/app.js
```

diff 空白檢查：

```sh
git diff --check
```

Arduino CLI 編譯檢查：

```sh
'/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli' compile --fqbn 'esp32:esp32:esp32:PartitionScheme=huge_app' /Users/em/uwu/room-light
```

不要提交本機建置輸出，例如 `.pio/`。

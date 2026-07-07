#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <FastLED.h>

#define DATA_PIN 5
#define LED_TYPE WS2812B
#define COLOR_ORDER GRB

// 編譯時最大支援顆數，實際使用顆數可在網頁調整
#define MAX_LEDS 300

// 電源限制，避免全白爆電流
#define POWER_VOLTS 5
#define MAX_MA 3000

const char* WIFI_SSID = "你的 WiFi 名稱";
const char* WIFI_PASS = "你的 WiFi 密碼";

// Wi-Fi 連不上時會開這個 AP
const char* AP_SSID = "ESP32-WS2812";
const char* AP_PASS = "12345678";

CRGB leds[MAX_LEDS];

WebServer server(80);
Preferences prefs;

String currentMode = "rave";

uint16_t ledCount = 60;
uint8_t brightness = 120;
uint8_t speedValue = 120;

CRGB pickedColor = CRGB(0, 120, 255);

bool testMode = false;
bool testFillMode = false;
uint16_t testIndex = 0;

uint8_t gHue = 0;
unsigned long lastFrameMs = 0;

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="zh-Hant">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>ESP32 WS2812 控制台</title>
  <style>
    :root {
      color-scheme: dark;
      --bg: #070812;
      --card: rgba(255,255,255,.08);
      --card2: rgba(255,255,255,.12);
      --text: #f4f7ff;
      --muted: #9aa6c8;
      --accent: #7c5cff;
      --danger: #ff3b7b;
      --ok: #23d18b;
      --line: rgba(255,255,255,.15);
    }

    * {
      box-sizing: border-box;
    }

    body {
      margin: 0;
      min-height: 100vh;
      font-family: system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
      color: var(--text);
      background:
        radial-gradient(circle at 20% 10%, rgba(124,92,255,.35), transparent 35%),
        radial-gradient(circle at 80% 0%, rgba(255,59,123,.28), transparent 32%),
        radial-gradient(circle at 50% 100%, rgba(35,209,139,.14), transparent 38%),
        var(--bg);
      padding: 24px;
    }

    .wrap {
      max-width: 920px;
      margin: 0 auto;
    }

    h1 {
      font-size: clamp(28px, 5vw, 48px);
      line-height: 1;
      margin: 0 0 8px;
      letter-spacing: -0.04em;
    }

    .sub {
      color: var(--muted);
      margin-bottom: 24px;
    }

    .grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 16px;
    }

    @media (max-width: 760px) {
      .grid {
        grid-template-columns: 1fr;
      }
    }

    .card {
      background: var(--card);
      border: 1px solid var(--line);
      border-radius: 22px;
      padding: 18px;
      backdrop-filter: blur(18px);
      box-shadow: 0 20px 80px rgba(0,0,0,.24);
    }

    .card h2 {
      font-size: 18px;
      margin: 0 0 14px;
    }

    label {
      display: block;
      color: var(--muted);
      font-size: 13px;
      margin: 14px 0 6px;
    }

    input, select, button {
      width: 100%;
      border-radius: 14px;
      border: 1px solid var(--line);
      background: rgba(0,0,0,.28);
      color: var(--text);
      padding: 12px 14px;
      font-size: 15px;
      outline: none;
    }

    input[type="range"] {
      padding: 0;
    }

    input[type="color"] {
      height: 48px;
      padding: 6px;
    }

    button {
      cursor: pointer;
      border: none;
      background: linear-gradient(135deg, var(--accent), #ff3b7b);
      font-weight: 700;
      margin-top: 10px;
    }

    button.secondary {
      background: var(--card2);
      border: 1px solid var(--line);
    }

    button.good {
      background: linear-gradient(135deg, #23d18b, #00a3ff);
    }

    button.danger {
      background: linear-gradient(135deg, #ff3b7b, #ff8a00);
    }

    .row {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
    }

    .status {
      margin-top: 16px;
      color: var(--muted);
      font-size: 13px;
      line-height: 1.6;
      word-break: break-word;
    }

    .pill {
      display: inline-block;
      padding: 4px 9px;
      border-radius: 999px;
      background: rgba(255,255,255,.1);
      color: var(--text);
      margin: 2px;
    }

    .big {
      font-size: 32px;
      font-weight: 800;
      letter-spacing: -0.04em;
    }

    .hint {
      color: var(--muted);
      font-size: 13px;
      line-height: 1.6;
    }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>WS2812 Control</h1>
    <div class="sub">ESP32 內網 LED 控制台 / Nightclub mode ready.</div>

    <div class="grid">
      <section class="card">
        <h2>動畫控制</h2>

        <label>動畫模式</label>
        <select id="mode">
          <option value="off">Off</option>
          <option value="solid">Solid</option>
          <option value="rainbow">Rainbow</option>
          <option value="rave">Rave / 夜店彩虹閃爍</option>
          <option value="strobe">Strobe / 頻閃</option>
          <option value="pulse">Pulse / 呼吸脈衝</option>
          <option value="confetti">Confetti / 彩色碎片</option>
          <option value="bpm">BPM / 節拍波</option>
          <option value="juggle">Juggle / 多點跳動</option>
          <option value="scanner">Scanner / 掃描光</option>
          <option value="chase">Chase / 追光</option>
          <option value="comet">Comet / 彗星拖尾</option>
        </select>

        <label>LED 顆數</label>
        <input id="count" type="number" min="1" max="300" value="60">

        <label>亮度 <span id="brightnessText"></span></label>
        <input id="brightness" type="range" min="1" max="255" value="120">

        <label>速度 <span id="speedText"></span></label>
        <input id="speed" type="range" min="1" max="255" value="120">

        <label>主色</label>
        <input id="color" type="color" value="#0078ff">

        <button onclick="applySettings()">套用</button>
        <button class="secondary" onclick="saveSettings()">套用並儲存</button>

        <div class="status" id="status"></div>
      </section>

      <section class="card">
        <h2>LED 顆數測量工具</h2>

        <div class="hint">
          用這個確認燈條實際有幾顆。輸入你猜的總顆數，按「只亮最後一顆」。
          如果亮的不是實體最後一顆，就調整顆數直到真正最後一顆亮。
        </div>

        <label>測試顆數</label>
        <input id="testCount" type="number" min="1" max="300" value="60">

        <button class="danger" onclick="testLast()">只亮最後一顆</button>
        <button class="good" onclick="testFill()">填滿到最後一顆，最後一顆紅色</button>

        <label>只亮第 N 顆，從 1 開始</label>
        <input id="testN" type="number" min="1" value="1">

        <div class="row">
          <button class="secondary" onclick="stepTest(-1)">上一顆</button>
          <button class="secondary" onclick="stepTest(1)">下一顆</button>
        </div>

        <button onclick="testIndex()">只亮第 N 顆</button>
        <button class="secondary" onclick="exitTest()">退出測試模式</button>

        <div class="status">
          <div>目前測試位置</div>
          <div class="big" id="testNow">-</div>
        </div>
      </section>
    </div>
  </div>

<script>
const $ = id => document.getElementById(id);

function qs(params) {
  return new URLSearchParams(params).toString();
}

function updateTexts() {
  $("brightnessText").textContent = $("brightness").value;
  $("speedText").textContent = $("speed").value;
}

$("brightness").addEventListener("input", updateTexts);
$("speed").addEventListener("input", updateTexts);

async function getStatus() {
  const r = await fetch("/api/status");
  const s = await r.json();

  $("mode").value = s.mode;
  $("count").value = s.count;
  $("testCount").value = s.count;
  $("brightness").value = s.brightness;
  $("speed").value = s.speed;
  $("color").value = s.color;
  $("count").max = s.max;
  $("testCount").max = s.max;
  $("testN").max = s.count;

  $("status").innerHTML =
    `<span class="pill">IP ${s.ip}</span>` +
    `<span class="pill">Mode ${s.mode}</span>` +
    `<span class="pill">LED ${s.count}/${s.max}</span>` +
    `<span class="pill">Test ${s.test ? "ON" : "OFF"}</span>`;

  $("testNow").textContent = s.test ? `${s.testIndexOneBased} / ${s.count}` : "-";
  updateTexts();
}

async function applySettings() {
  await fetch("/api/set?" + qs({
    mode: $("mode").value,
    count: $("count").value,
    brightness: $("brightness").value,
    speed: $("speed").value,
    color: $("color").value
  }));
  await getStatus();
}

async function saveSettings() {
  await fetch("/api/set?" + qs({
    mode: $("mode").value,
    count: $("count").value,
    brightness: $("brightness").value,
    speed: $("speed").value,
    color: $("color").value,
    save: 1
  }));
  await getStatus();
}

async function testLast() {
  await fetch("/api/test?" + qs({
    action: "last",
    count: $("testCount").value
  }));
  await getStatus();
}

async function testFill() {
  await fetch("/api/test?" + qs({
    action: "fill",
    count: $("testCount").value
  }));
  await getStatus();
}

async function testIndex() {
  await fetch("/api/test?" + qs({
    action: "index",
    count: $("testCount").value,
    n: $("testN").value
  }));
  await getStatus();
}

async function stepTest(delta) {
  let n = parseInt($("testN").value || "1", 10);
  n += delta;
  if (n < 1) n = 1;

  const max = parseInt($("testCount").value || "1", 10);
  if (n > max) n = max;

  $("testN").value = n;
  await testIndex();
}

async function exitTest() {
  await fetch("/api/test?action=off");
  await getStatus();
}

getStatus();
setInterval(getStatus, 3000);
</script>
</body>
</html>
)rawliteral";

String colorToHex(const CRGB& c) {
  char buf[8];
  snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
  return String(buf);
}

CRGB parseHexColor(String hex) {
  hex.trim();
  hex.replace("#", "");

  if (hex.length() != 6) {
    return pickedColor;
  }

  long n = strtol(hex.c_str(), nullptr, 16);
  return CRGB((n >> 16) & 0xff, (n >> 8) & 0xff, n & 0xff);
}

uint16_t clampCount(int v) {
  if (v < 1) return 1;
  if (v > MAX_LEDS) return MAX_LEDS;
  return (uint16_t)v;
}

uint8_t clampByte(int v, uint8_t minValue = 1) {
  if (v < minValue) return minValue;
  if (v > 255) return 255;
  return (uint8_t)v;
}

void clearAll() {
  fill_solid(leds, MAX_LEDS, CRGB::Black);
}

void blackOutUnused() {
  for (uint16_t i = ledCount; i < MAX_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
}

void saveSettingsToFlash() {
  prefs.begin("ws2812", false);
  prefs.putUShort("count", ledCount);
  prefs.putUChar("brightness", brightness);
  prefs.putUChar("speed", speedValue);
  prefs.putString("mode", currentMode);
  prefs.putUInt("color", ((uint32_t)pickedColor.r << 16) | ((uint32_t)pickedColor.g << 8) | pickedColor.b);
  prefs.end();
}

void loadSettingsFromFlash() {
  prefs.begin("ws2812", true);
  ledCount = clampCount(prefs.getUShort("count", ledCount));
  brightness = clampByte(prefs.getUChar("brightness", brightness));
  speedValue = clampByte(prefs.getUChar("speed", speedValue));
  currentMode = prefs.getString("mode", currentMode);

  uint32_t c = prefs.getUInt("color", 0x0078ff);
  pickedColor = CRGB((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
  prefs.end();
}

String getIpString() {
  if (WiFi.status() == WL_CONNECTED) {
    return WiFi.localIP().toString();
  }
  return WiFi.softAPIP().toString();
}

String statusJson() {
  String json = "{";
  json += "\"mode\":\"" + currentMode + "\",";
  json += "\"count\":" + String(ledCount) + ",";
  json += "\"max\":" + String(MAX_LEDS) + ",";
  json += "\"brightness\":" + String(brightness) + ",";
  json += "\"speed\":" + String(speedValue) + ",";
  json += "\"color\":\"" + colorToHex(pickedColor) + "\",";
  json += "\"test\":" + String(testMode ? "true" : "false") + ",";
  json += "\"testIndex\":" + String(testIndex) + ",";
  json += "\"testIndexOneBased\":" + String(testIndex + 1) + ",";
  json += "\"ip\":\"" + getIpString() + "\"";
  json += "}";
  return json;
}

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleStatus() {
  server.send(200, "application/json", statusJson());
}

void handleSet() {
  if (server.hasArg("mode")) {
    currentMode = server.arg("mode");
    testMode = false;
  }

  if (server.hasArg("count")) {
    ledCount = clampCount(server.arg("count").toInt());
  }

  if (server.hasArg("brightness")) {
    brightness = clampByte(server.arg("brightness").toInt());
  }

  if (server.hasArg("speed")) {
    speedValue = clampByte(server.arg("speed").toInt());
  }

  if (server.hasArg("color")) {
    pickedColor = parseHexColor(server.arg("color"));
  }

  if (server.hasArg("save") && server.arg("save") == "1") {
    saveSettingsToFlash();
  }

  server.send(200, "application/json", statusJson());
}

void handleTest() {
  if (server.hasArg("count")) {
    ledCount = clampCount(server.arg("count").toInt());
  }

  String action = server.arg("action");

  if (action == "off") {
    testMode = false;
    testFillMode = false;
    clearAll();
    FastLED.show();
    server.send(200, "application/json", statusJson());
    return;
  }

  testMode = true;
  testFillMode = false;

  if (action == "last") {
    testIndex = ledCount - 1;
  } else if (action == "fill") {
    testIndex = ledCount - 1;
    testFillMode = true;
  } else if (action == "index") {
    int n = server.hasArg("n") ? server.arg("n").toInt() : 1;

    if (n < 1) n = 1;
    if (n > ledCount) n = ledCount;

    testIndex = n - 1;
  }

  server.send(200, "application/json", statusJson());
}

void renderTestMode() {
  clearAll();

  if (testFillMode) {
    for (uint16_t i = 0; i < ledCount; i++) {
      leds[i] = CRGB(0, 0, 32);
    }

    leds[ledCount - 1] = CRGB::Red;
    return;
  }

  leds[testIndex] = CRGB::Red;
}

void renderOff() {
  clearAll();
}

void renderSolid() {
  fill_solid(leds, ledCount, pickedColor);
}

void renderRainbow() {
  fill_rainbow(leds, ledCount, gHue, 7);
}

void renderConfetti() {
  fadeToBlackBy(leds, ledCount, 18);

  uint8_t chance = map(speedValue, 1, 255, 20, 130);
  if (random8() < chance) {
    uint16_t pos = random16(ledCount);
    leds[pos] += CHSV(gHue + random8(64), 200, 255);
  }
}

void renderBpm() {
  uint8_t bpm = map(speedValue, 1, 255, 10, 120);
  uint8_t beat = beatsin8(bpm, 64, 255);

  CRGBPalette16 palette = PartyColors_p;

  for (uint16_t i = 0; i < ledCount; i++) {
    leds[i] = ColorFromPalette(palette, gHue + (i * 2), beat - gHue + (i * 10));
  }
}

void renderJuggle() {
  fadeToBlackBy(leds, ledCount, 25);

  uint8_t bpm = map(speedValue, 1, 255, 8, 80);
  uint8_t dothue = 0;

  for (uint8_t i = 0; i < 8; i++) {
    uint16_t pos = beatsin16(i + bpm, 0, ledCount - 1);
    leds[pos] |= CHSV(dothue, 220, 255);
    dothue += 32;
  }
}

void renderScanner() {
  fadeToBlackBy(leds, ledCount, 35);

  uint8_t bpm = map(speedValue, 1, 255, 8, 90);
  uint16_t pos = beatsin16(bpm, 0, ledCount - 1);

  leds[pos] += CHSV(gHue, 255, 255);

  if (pos > 0) leds[pos - 1] += CHSV(gHue + 20, 255, 160);
  if (pos + 1 < ledCount) leds[pos + 1] += CHSV(gHue + 20, 255, 160);
}

void renderChase() {
  clearAll();

  uint8_t spacing = 10;
  uint8_t width = 3;
  uint8_t offset = gHue / 3;

  for (uint16_t i = 0; i < ledCount; i++) {
    if (((i + offset) % spacing) < width) {
      leds[i] = CHSV(gHue + i * 4, 255, 255);
    }
  }
}

void renderComet() {
  fadeToBlackBy(leds, ledCount, 32);

  static uint16_t pos = 0;
  static int8_t dir = 1;

  uint8_t stepChance = map(speedValue, 1, 255, 40, 255);

  if (random8() < stepChance) {
    if (dir > 0) {
      pos++;
      if (pos >= ledCount - 1) {
        pos = ledCount - 1;
        dir = -1;
      }
    } else {
      if (pos > 0) pos--;
      else dir = 1;
    }
  }

  leds[pos] += CHSV(gHue, 255, 255);
}

void renderPulse() {
  uint8_t bpm = map(speedValue, 1, 255, 5, 80);
  uint8_t pulse = beatsin8(bpm, 10, 255);

  for (uint16_t i = 0; i < ledCount; i++) {
    leds[i] = pickedColor;
    leds[i].nscale8_video(pulse);
  }
}

void renderStrobe() {
  uint16_t period = map(speedValue, 1, 255, 900, 45);
  uint16_t onTime = min<uint16_t>(period / 5, 45);

  bool on = (millis() % period) < onTime;

  if (on) {
    fill_solid(leds, ledCount, CRGB::White);
  } else {
    clearAll();
  }
}

void renderRave() {
  fill_rainbow(leds, ledCount, gHue, 12);

  uint8_t sparkleChance = map(speedValue, 1, 255, 20, 160);

  if (random8() < sparkleChance) {
    uint16_t pos = random16(ledCount);
    leds[pos] = CRGB::White;
  }

  if (random8() < 18) {
    uint16_t burst = random16(ledCount);
    for (int8_t i = -2; i <= 2; i++) {
      int p = burst + i;
      if (p >= 0 && p < ledCount) {
        leds[p] = CHSV(gHue + random8(80), 255, 255);
      }
    }
  }
}

void renderCurrentMode() {
  if (currentMode == "off") {
    renderOff();
  } else if (currentMode == "solid") {
    renderSolid();
  } else if (currentMode == "rainbow") {
    renderRainbow();
  } else if (currentMode == "rave") {
    renderRave();
  } else if (currentMode == "strobe") {
    renderStrobe();
  } else if (currentMode == "pulse") {
    renderPulse();
  } else if (currentMode == "confetti") {
    renderConfetti();
  } else if (currentMode == "bpm") {
    renderBpm();
  } else if (currentMode == "juggle") {
    renderJuggle();
  } else if (currentMode == "scanner") {
    renderScanner();
  } else if (currentMode == "chase") {
    renderChase();
  } else if (currentMode == "comet") {
    renderComet();
  } else {
    renderRave();
  }
}

void updateLeds() {
  uint16_t frameInterval = map(speedValue, 1, 255, 80, 5);

  if (millis() - lastFrameMs < frameInterval) {
    return;
  }

  lastFrameMs = millis();

  FastLED.setBrightness(brightness);

  if (testMode) {
    renderTestMode();
  } else {
    renderCurrentMode();
  }

  blackOutUnused();
  FastLED.show();

  uint8_t hueStep = map(speedValue, 1, 255, 1, 8);
  gHue += hueStep;
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);

  if (strlen(WIFI_SSID) > 0) {
    Serial.println();
    Serial.print("Connecting to WiFi: ");
    Serial.println(WIFI_SSID);

    WiFi.begin(WIFI_SSID, WIFI_PASS);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
      delay(250);
      Serial.print(".");
    }

    Serial.println();
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi connected.");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi failed. Starting AP mode.");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);

    Serial.print("AP SSID: ");
    Serial.println(AP_SSID);
    Serial.print("AP PASS: ");
    Serial.println(AP_PASS);
    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());
  }

  Serial.println("HTTP server listening on 0.0.0.0:80");
}

void setupServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/set", HTTP_GET, handleSet);
  server.on("/api/test", HTTP_GET, handleTest);

  server.begin();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  loadSettingsFromFlash();

  FastLED.addLeds<LED_TYPE, DATA_PIN, COLOR_ORDER>(leds, MAX_LEDS);
  FastLED.setCorrection(TypicalLEDStrip);
  FastLED.setMaxPowerInVoltsAndMilliamps(POWER_VOLTS, MAX_MA);
  FastLED.setBrightness(brightness);

  clearAll();
  FastLED.show();

  connectWiFi();
  setupServer();
}

void loop() {
  server.handleClient();
  updateLeds();
}
const DEFAULT_HOST = "192.168.1.134";
const SECURE_CONTROL_HOSTS = new Set(["g.elvismao.com"]);

maybeUpgradePublicControlPage();

const MODES = [
  { id: "gradient", name: "單純漸層", tag: "still" },
  { id: "slow-gradient", name: "慢慢漸層", tag: "slow" },
  { id: "lounge", name: "Lounge Wash", tag: "bar" },
  { id: "motel-neon", name: "Motel Neon", tag: "neon" },
  { id: "amber-wave", name: "Amber Wave", tag: "warm" },
  { id: "velvet", name: "Velvet", tag: "mood" },
  { id: "aurora", name: "Aurora", tag: "soft" },
  { id: "lava-lamp", name: "Lava Lamp", tag: "melt" },
  { id: "champagne", name: "Champagne", tag: "spark" },
  { id: "solid", name: "固定主色", tag: "solid" },
  { id: "pulse", name: "呼吸脈衝", tag: "pulse" },
  { id: "rainbow", name: "Rainbow", tag: "flow" },
  { id: "rave", name: "Rave", tag: "club" },
  { id: "strobe", name: "Strobe", tag: "flash" },
  { id: "confetti", name: "Confetti", tag: "dots" },
  { id: "bpm", name: "BPM", tag: "beat" },
  { id: "juggle", name: "Juggle", tag: "dots" },
  { id: "scanner", name: "Scanner", tag: "scan" },
  { id: "chase", name: "Chase", tag: "run" },
  { id: "comet", name: "Comet", tag: "tail" },
  { id: "off", name: "關閉", tag: "off" }
];

const PRESET_COLORS = [
  "#0078FF",
  "#24D8FF",
  "#2DD4BF",
  "#7CFF7A",
  "#FFD166",
  "#FF8E23",
  "#FF4D7D",
  "#D946EF",
  "#8B5CF6",
  "#F5EBDD"
];

const $ = (id) => document.getElementById(id);

const els = {
  hostInput: $("hostInput"),
  connectButton: $("connectButton"),
  connectionState: $("connectionState"),
  mixedContentNotice: $("mixedContentNotice"),
  modeList: $("modeList"),
  modeReadout: $("modeReadout"),
  ipReadout: $("ipReadout"),
  syncReadout: $("syncReadout"),
  saveButton: $("saveButton"),
  countInput: $("countInput"),
  countRange: $("countRange"),
  brightnessRange: $("brightnessRange"),
  brightnessValue: $("brightnessValue"),
  speedRange: $("speedRange"),
  speedValue: $("speedValue"),
  colorPlane: $("colorPlane"),
  hueStrip: $("hueStrip"),
  presetColors: $("presetColors"),
  colorSwatch: $("colorSwatch"),
  colorHex: $("colorHex")
};

const state = {
  host: getInitialHost(),
  mode: "gradient",
  count: 300,
  max: 300,
  brightness: 120,
  speed: 120,
  color: "#0078FF",
  hsv: { h: 210, s: 1, v: 1 },
  colorPlaneDrag: false,
  hueDrag: false,
  syncTimer: 0,
  syncInFlight: false,
  needsSync: false,
  lastInputAt: 0,
  hasLoadedStatus: false
};

function getInitialHost() {
  const params = new URLSearchParams(window.location.search);
  return params.get("ip") ||
    params.get("host") ||
    window.localStorage.getItem("room-light-host") ||
    DEFAULT_HOST;
}

function clamp(value, min, max) {
  return Math.min(max, Math.max(min, value));
}

function fract(value) {
  return value - Math.floor(value);
}

function normalizeHex(hex) {
  const clean = String(hex || "").trim().replace("#", "");
  if (!/^[0-9a-fA-F]{6}$/.test(clean)) {
    return state.color;
  }
  return `#${clean.toUpperCase()}`;
}

function hexToRgb(hex) {
  const clean = normalizeHex(hex).slice(1);
  return [
    parseInt(clean.slice(0, 2), 16),
    parseInt(clean.slice(2, 4), 16),
    parseInt(clean.slice(4, 6), 16)
  ];
}

function rgbToHex(rgb) {
  return `#${rgb.map((value) => clamp(Math.round(value), 0, 255).toString(16).padStart(2, "0")).join("").toUpperCase()}`;
}

function rgbToHsv(rgb) {
  const r = rgb[0] / 255;
  const g = rgb[1] / 255;
  const b = rgb[2] / 255;
  const max = Math.max(r, g, b);
  const min = Math.min(r, g, b);
  const delta = max - min;

  let h = 0;
  if (delta !== 0) {
    if (max === r) h = 60 * (((g - b) / delta) % 6);
    else if (max === g) h = 60 * ((b - r) / delta + 2);
    else h = 60 * ((r - g) / delta + 4);
  }

  if (h < 0) h += 360;

  return {
    h,
    s: max === 0 ? 0 : delta / max,
    v: max
  };
}

function hsvToRgb(hsv) {
  const h = ((hsv.h % 360) + 360) % 360;
  const s = clamp(hsv.s, 0, 1);
  const v = clamp(hsv.v, 0, 1);
  const c = v * s;
  const x = c * (1 - Math.abs((h / 60) % 2 - 1));
  const m = v - c;

  let r = 0;
  let g = 0;
  let b = 0;

  if (h < 60) [r, g, b] = [c, x, 0];
  else if (h < 120) [r, g, b] = [x, c, 0];
  else if (h < 180) [r, g, b] = [0, c, x];
  else if (h < 240) [r, g, b] = [0, x, c];
  else if (h < 300) [r, g, b] = [x, 0, c];
  else [r, g, b] = [c, 0, x];

  return [
    (r + m) * 255,
    (g + m) * 255,
    (b + m) * 255
  ];
}

function mixRgb(a, b, amount) {
  const t = clamp(amount, 0, 1);
  return [
    a[0] + (b[0] - a[0]) * t,
    a[1] + (b[1] - a[1]) * t,
    a[2] + (b[2] - a[2]) * t
  ];
}

function scaleRgb(rgb, amount) {
  return rgb.map((value) => value * amount);
}

function rgbCss(rgb) {
  return `rgb(${clamp(Math.round(rgb[0]), 0, 255)} ${clamp(Math.round(rgb[1]), 0, 255)} ${clamp(Math.round(rgb[2]), 0, 255)})`;
}

function paletteSample(colors, position) {
  const x = ((position % 1) + 1) % 1;
  const scaled = x * (colors.length - 1);
  const index = Math.floor(scaled);
  const next = Math.min(index + 1, colors.length - 1);
  return mixRgb(colors[index], colors[next], scaled - index);
}

function selectedModeLabel() {
  return MODES.find((mode) => mode.id === state.mode)?.name || state.mode;
}

function buildModeList() {
  els.modeList.innerHTML = "";

  for (const mode of MODES) {
    const button = document.createElement("button");
    button.className = "mode-option";
    button.type = "button";
    button.role = "option";
    button.dataset.mode = mode.id;
    button.setAttribute("aria-selected", mode.id === state.mode ? "true" : "false");
    button.innerHTML = `
      <span class="mode-title-row">
        <span class="mode-name">${mode.name}</span>
        <span class="mode-tag">${mode.tag}</span>
      </span>
      <canvas class="mode-preview" data-preview="${mode.id}" aria-hidden="true"></canvas>
    `;

    button.addEventListener("click", () => {
      setMode(mode.id);
    });

    els.modeList.append(button);
  }
}

function updateModeSelection() {
  for (const button of els.modeList.querySelectorAll(".mode-option")) {
    button.setAttribute("aria-selected", button.dataset.mode === state.mode ? "true" : "false");
  }
  els.modeReadout.textContent = selectedModeLabel();
}

function updateControls() {
  els.countRange.max = state.max;
  els.countInput.max = state.max;
  els.countRange.value = state.count;
  els.countInput.value = state.count;
  els.brightnessRange.value = state.brightness;
  els.brightnessValue.textContent = state.brightness;
  els.speedRange.value = state.speed;
  els.speedValue.textContent = state.speed;
  updateModeSelection();
  updateColorUi();
}

function updateColorUi() {
  state.color = rgbToHex(hsvToRgb(state.hsv));
  els.colorSwatch.style.background = state.color;
  els.colorHex.textContent = state.color;
}

function setConnectionState(kind, label) {
  els.connectionState.className = `status-badge is-${kind}`;
  els.connectionState.textContent = label;
}

function setSyncReadout(label) {
  els.syncReadout.textContent = label;
}

function getApiBase() {
  let host = els.hostInput.value.trim() || state.host || DEFAULT_HOST;
  if (!/^https?:\/\//i.test(host)) {
    host = `http://${host}`;
  }
  return host.replace(/\/+$/, "");
}

function hostnameFromInput(value) {
  try {
    let host = String(value || "").trim();
    if (!/^https?:\/\//i.test(host)) {
      host = `http://${host}`;
    }
    return new URL(host).hostname.toLowerCase();
  } catch (error) {
    return "";
  }
}

function isLoopbackHostname(hostname) {
  return hostname === "localhost" ||
    hostname === "0.0.0.0" ||
    hostname === "::1" ||
    hostname === "[::1]" ||
    hostname.startsWith("127.");
}

function isPrivateIpv4(hostname) {
  const parts = hostname.split(".").map((part) => Number(part));
  if (parts.length !== 4 || parts.some((part) => !Number.isInteger(part) || part < 0 || part > 255)) {
    return false;
  }

  return parts[0] === 10 ||
    (parts[0] === 172 && parts[1] >= 16 && parts[1] <= 31) ||
    (parts[0] === 192 && parts[1] === 168) ||
    (parts[0] === 169 && parts[1] === 254);
}

function isLocalNetworkHostname(hostname) {
  return isLoopbackHostname(hostname) ||
    isPrivateIpv4(hostname) ||
    hostname.endsWith(".local");
}

function isLocalNetworkUrl(url) {
  return isLocalNetworkHostname(url.hostname.toLowerCase());
}

function maybeUpgradePublicControlPage() {
  if (window.location.protocol !== "http:" || !SECURE_CONTROL_HOSTS.has(window.location.hostname)) {
    return;
  }

  const params = new URLSearchParams(window.location.search);
  const targetHost = hostnameFromInput(params.get("ip") ||
    params.get("host") ||
    window.localStorage.getItem("room-light-host") ||
    DEFAULT_HOST);

  if (!isLocalNetworkHostname(targetHost)) {
    return;
  }

  const secureUrl = new URL(window.location.href);
  secureUrl.protocol = "https:";
  window.location.replace(secureUrl.href);
}

function getCurrentSettings() {
  return {
    mode: state.mode,
    count: state.count,
    brightness: state.brightness,
    speed: state.speed,
    color: state.color
  };
}

function updateMixedContentNotice() {
  const baseUrl = new URL(getApiBase());
  const isHttpApi = baseUrl.protocol === "http:";
  const isLocalNetworkApi = isLocalNetworkUrl(baseUrl);
  const pageHostname = window.location.hostname.toLowerCase();
  const isPublicHttpPage = window.location.protocol === "http:" &&
    !isLocalNetworkHostname(pageHostname) &&
    !window.isSecureContext;

  if (isPublicHttpPage && isLocalNetworkApi) {
    const httpsUrl = new URL(window.location.href);
    httpsUrl.protocol = "https:";
    els.mixedContentNotice.hidden = false;
    els.mixedContentNotice.innerHTML =
      `瀏覽器會阻擋 HTTP 公開頁面控制區網 ESP32。請改開 <a href="${httpsUrl.href}">HTTPS 版控制台</a>，並在跳出區網存取權限時允許。`;
    return;
  }

  if (window.location.protocol === "https:" && isHttpApi && isLocalNetworkApi) {
    els.mixedContentNotice.hidden = false;
    els.mixedContentNotice.innerHTML =
      "瀏覽器可能會要求區網存取權限；若跳出提示，請允許這個控制台連到 ESP32。";
    return;
  }

  els.mixedContentNotice.hidden = true;
  els.mixedContentNotice.textContent = "";
}

async function apiGet(path, params = {}) {
  const url = new URL(path, getApiBase());
  for (const [key, value] of Object.entries(params)) {
    url.searchParams.set(key, value);
  }

  const fetchOptions = {
    method: "GET",
    cache: "no-store",
    mode: "cors"
  };

  if (url.protocol === "http:" && isLocalNetworkUrl(url)) {
    fetchOptions.targetAddressSpace = "local";
  }

  const response = await fetch(url.toString(), fetchOptions);

  const text = await response.text();
  let payload = {};
  if (text) {
    payload = JSON.parse(text);
  }

  if (!response.ok) {
    throw new Error(payload.error || `HTTP ${response.status}`);
  }

  return payload;
}

function applyStatus(status, forceControls = false) {
  state.max = Number(status.max || state.max);
  els.ipReadout.textContent = status.ip || "-";

  const shouldUpdateControls = forceControls || !state.hasLoadedStatus || Date.now() - state.lastInputAt > 800;
  if (shouldUpdateControls) {
    state.mode = status.mode || state.mode;
    state.count = clamp(Number(status.count || state.count), 1, state.max);
    state.brightness = clamp(Number(status.brightness || state.brightness), 1, 255);
    state.speed = clamp(Number(status.speed || state.speed), 1, 255);
    state.color = normalizeHex(status.color || state.color);
    state.hsv = rgbToHsv(hexToRgb(state.color));
    updateControls();
    drawColorCanvases();
  }

  state.hasLoadedStatus = true;
}

async function loadStatus(forceControls = false) {
  updateMixedContentNotice();
  setConnectionState("idle", "連線中");

  try {
    const status = await apiGet("/api/status");
    state.host = els.hostInput.value.trim() || state.host;
    window.localStorage.setItem("room-light-host", state.host);
    applyStatus(status, forceControls);
    setConnectionState("online", "已連線");
    setSyncReadout("完成");
  } catch (error) {
    setConnectionState("error", "連線失敗");
    setSyncReadout("失敗");
    els.ipReadout.textContent = "-";
  }
}

function queueSync(delay = 120) {
  state.lastInputAt = Date.now();
  state.needsSync = true;
  setSyncReadout("同步中");
  window.clearTimeout(state.syncTimer);
  state.syncTimer = window.setTimeout(() => {
    void flushSync(false);
  }, delay);
}

async function flushSync(save) {
  if (state.syncInFlight) {
    state.needsSync = true;
    return;
  }

  state.syncInFlight = true;
  state.needsSync = false;

  try {
    const params = getCurrentSettings();
    if (save) params.save = 1;
    const status = await apiGet("/api/set", params);
    applyStatus(status, save);
    setConnectionState("online", "已連線");
    setSyncReadout(save ? "已設為預設" : "完成");
  } catch (error) {
    setConnectionState("error", "同步失敗");
    setSyncReadout("失敗");
  } finally {
    state.syncInFlight = false;
    if (state.needsSync) {
      queueSync(40);
    }
  }
}

function setMode(modeId) {
  if (state.mode === modeId) return;
  state.mode = modeId;
  updateModeSelection();
  queueSync(0);
}

function setCount(value) {
  state.count = clamp(Math.round(Number(value) || 1), 1, state.max);
  els.countRange.value = state.count;
  els.countInput.value = state.count;
  queueSync();
}

function setBrightness(value) {
  state.brightness = clamp(Math.round(Number(value) || 1), 1, 255);
  els.brightnessRange.value = state.brightness;
  els.brightnessValue.textContent = state.brightness;
  queueSync();
}

function setSpeed(value) {
  state.speed = clamp(Math.round(Number(value) || 1), 1, 255);
  els.speedRange.value = state.speed;
  els.speedValue.textContent = state.speed;
  queueSync();
}

function setColorFromHex(hex, delay = 70) {
  state.color = normalizeHex(hex);
  state.hsv = rgbToHsv(hexToRgb(state.color));
  updateColorUi();
  drawColorCanvases();
  queueSync(delay);
}

function setColorFromPlaneEvent(event) {
  const rect = els.colorPlane.getBoundingClientRect();
  const x = clamp((event.clientX - rect.left) / rect.width, 0, 1);
  const y = clamp((event.clientY - rect.top) / rect.height, 0, 1);
  state.hsv.s = x;
  state.hsv.v = 1 - y;
  updateColorUi();
  drawColorPlane();
  queueSync(55);
}

function setHueFromEvent(event) {
  const rect = els.hueStrip.getBoundingClientRect();
  const x = clamp((event.clientX - rect.left) / rect.width, 0, 1);
  state.hsv.h = x * 360;
  updateColorUi();
  drawColorCanvases();
  queueSync(55);
}

function drawColorPlane() {
  const canvas = els.colorPlane;
  const rect = canvas.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;
  const width = Math.max(1, Math.round(rect.width * dpr));
  const height = Math.max(1, Math.round(rect.height * dpr));

  if (canvas.width !== width || canvas.height !== height) {
    canvas.width = width;
    canvas.height = height;
  }

  const ctx = canvas.getContext("2d");
  const image = ctx.createImageData(width, height);

  for (let y = 0; y < height; y++) {
    const value = 1 - y / Math.max(1, height - 1);
    for (let x = 0; x < width; x++) {
      const saturation = x / Math.max(1, width - 1);
      const rgb = hsvToRgb({ h: state.hsv.h, s: saturation, v: value });
      const offset = (y * width + x) * 4;
      image.data[offset] = rgb[0];
      image.data[offset + 1] = rgb[1];
      image.data[offset + 2] = rgb[2];
      image.data[offset + 3] = 255;
    }
  }

  ctx.putImageData(image, 0, 0);

  const markerX = state.hsv.s * width;
  const markerY = (1 - state.hsv.v) * height;
  ctx.lineWidth = 2 * dpr;
  ctx.strokeStyle = "rgba(0, 0, 0, .85)";
  ctx.beginPath();
  ctx.arc(markerX, markerY, 8 * dpr, 0, Math.PI * 2);
  ctx.stroke();
  ctx.strokeStyle = "rgba(255, 255, 255, .92)";
  ctx.beginPath();
  ctx.arc(markerX, markerY, 6 * dpr, 0, Math.PI * 2);
  ctx.stroke();
}

function drawHueStrip() {
  const canvas = els.hueStrip;
  const rect = canvas.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;
  const width = Math.max(1, Math.round(rect.width * dpr));
  const height = Math.max(1, Math.round(rect.height * dpr));

  if (canvas.width !== width || canvas.height !== height) {
    canvas.width = width;
    canvas.height = height;
  }

  const ctx = canvas.getContext("2d");
  const image = ctx.createImageData(width, height);

  for (let x = 0; x < width; x++) {
    const hue = x / Math.max(1, width - 1) * 360;
    const rgb = hsvToRgb({ h: hue, s: 1, v: 1 });
    for (let y = 0; y < height; y++) {
      const offset = (y * width + x) * 4;
      image.data[offset] = rgb[0];
      image.data[offset + 1] = rgb[1];
      image.data[offset + 2] = rgb[2];
      image.data[offset + 3] = 255;
    }
  }

  ctx.putImageData(image, 0, 0);

  const markerX = state.hsv.h / 360 * width;
  ctx.lineWidth = 2 * dpr;
  ctx.strokeStyle = "rgba(0, 0, 0, .88)";
  ctx.beginPath();
  ctx.moveTo(markerX, 0);
  ctx.lineTo(markerX, height);
  ctx.stroke();
  ctx.strokeStyle = "rgba(255, 255, 255, .92)";
  ctx.beginPath();
  ctx.moveTo(markerX + 2 * dpr, 0);
  ctx.lineTo(markerX + 2 * dpr, height);
  ctx.stroke();
}

function drawColorCanvases() {
  drawColorPlane();
  drawHueStrip();
}

function previewColor(modeId, index, count, seconds) {
  const p = count <= 1 ? 0 : index / (count - 1);
  const baseHue = state.hsv.h;
  const selected = hexToRgb(state.color);
  const speed = .3 + state.speed / 150;
  const t = seconds * speed;

  if (modeId === "off") return [0, 0, 0];
  if (modeId === "solid") return selected;
  if (modeId === "gradient") {
    return paletteSample([
      hsvToRgb({ h: baseHue + 128, s: .82, v: .22 }),
      selected,
      hsvToRgb({ h: baseHue + 24, s: .72, v: .9 }),
      hsvToRgb({ h: baseHue + 176, s: .62, v: .38 })
    ], p);
  }
  if (modeId === "slow-gradient") {
    return paletteSample([
      hsvToRgb({ h: baseHue + 144, s: .8, v: .2 }),
      selected,
      [255, 128, 48],
      hsvToRgb({ h: baseHue + 72, s: .66, v: .55 })
    ], p + t * .025);
  }
  if (modeId === "lounge") {
    const level = .72 + .28 * Math.sin(t * 1.4 + p * Math.PI * 4);
    return scaleRgb(paletteSample([[10, 4, 8], selected, [255, 106, 34], [42, 6, 70]], p + t * .018), level);
  }
  if (modeId === "motel-neon") {
    const a = mixRgb([255, 35, 126], [24, 216, 255], .5 + .5 * Math.sin(p * 18 + t));
    const b = mixRgb([86, 38, 255], [255, 142, 35], .5 + .5 * Math.sin(p * 10 - t * 1.5));
    return mixRgb(a, b, .36);
  }
  if (modeId === "amber-wave") {
    const wave = .5 + .5 * Math.sin(p * Math.PI * 2 + t);
    return scaleRgb(mixRgb([54, 12, 0], [255, 176, 58], wave), .7 + wave * .3);
  }
  if (modeId === "velvet") {
    const spark = fract(Math.sin(index * 127.1 + Math.floor(seconds * 8) * 9.7) * 43758.5453) > .96;
    const base = paletteSample([[16, 0, 18], [92, 8, 52], [160, 24, 60], [20, 4, 42]], p + t * .01);
    return spark ? mixRgb(base, [255, 160, 180], .28) : base;
  }
  if (modeId === "aurora") {
    const noise = .5 + .5 * Math.sin(p * 12 + Math.sin(t + p * 5) * 2);
    return paletteSample([[0, 24, 36], [0, 184, 150], [64, 72, 255], [255, 96, 180]], p * .45 + noise * .55 + t * .035);
  }
  if (modeId === "lava-lamp") {
    const blob = .5 + .5 * Math.sin(p * 16 + Math.sin(t * .8 + p * 6) * 3);
    return paletteSample([[16, 0, 0], [96, 0, 12], [214, 36, 12], [255, 146, 32], [56, 0, 0]], blob);
  }
  if (modeId === "champagne") {
    const wave = .5 + .5 * Math.sin(p * Math.PI * 2 + t * .45);
    const spark = fract(Math.sin(index * 41.9 + Math.floor(seconds * 14)) * 12043.2) > .94;
    return spark ? [255, 236, 190] : scaleRgb(mixRgb([38, 18, 2], [255, 205, 112], wave), .72 + wave * .24);
  }
  if (modeId === "rainbow") {
    return hsvToRgb({ h: p * 360 + t * 60, s: 1, v: 1 });
  }
  if (modeId === "rave") {
    const spark = fract(Math.sin(index * 88.13 + Math.floor(seconds * 18)) * 9382.4) > .9;
    return spark ? [255, 255, 255] : hsvToRgb({ h: p * 360 + t * 120, s: 1, v: 1 });
  }
  if (modeId === "strobe") {
    return Math.floor(seconds * (6 + state.speed / 28)) % 2 === 0 ? [255, 255, 255] : [0, 0, 0];
  }
  if (modeId === "pulse") {
    const level = .08 + .92 * (.5 + .5 * Math.sin(t * 2.8));
    return scaleRgb(selected, level);
  }
  if (modeId === "confetti") {
    const spark = fract(Math.sin(index * 17.43 + Math.floor(seconds * 12) * 34.2) * 6734.1) > .88;
    return spark ? hsvToRgb({ h: baseHue + index * 27, s: .9, v: 1 }) : [6, 5, 5];
  }
  if (modeId === "bpm") {
    const beat = .55 + .45 * Math.sin(t * 3 + p * 24);
    return scaleRgb(hsvToRgb({ h: baseHue + p * 180 + t * 24, s: .82, v: 1 }), beat);
  }
  if (modeId === "juggle") {
    let level = 0;
    for (let dot = 0; dot < 5; dot++) {
      const center = .5 + .5 * Math.sin(t * (1.1 + dot * .12) + dot);
      level = Math.max(level, Math.max(0, 1 - Math.abs(p - center) * 26));
    }
    return scaleRgb(hsvToRgb({ h: baseHue + index * 11, s: .9, v: 1 }), level);
  }
  if (modeId === "scanner") {
    const center = .5 + .5 * Math.sin(t * 1.8);
    const level = Math.max(0, 1 - Math.abs(p - center) * 18);
    return scaleRgb(hsvToRgb({ h: baseHue + t * 20, s: 1, v: 1 }), level);
  }
  if (modeId === "chase") {
    const stripe = fract(p * 7 - t * .9) < .28;
    return stripe ? hsvToRgb({ h: baseHue + p * 160 + t * 60, s: 1, v: 1 }) : [0, 0, 0];
  }
  if (modeId === "comet") {
    const center = fract(t * .18);
    const distance = Math.min(Math.abs(p - center), 1 - Math.abs(p - center));
    const level = Math.max(0, 1 - distance * 9);
    return scaleRgb(hsvToRgb({ h: baseHue + 32, s: 1, v: 1 }), level);
  }

  return selected;
}

function fitPreviewCanvas(canvas) {
  const rect = canvas.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;
  const width = Math.max(1, Math.round(rect.width * dpr));
  const height = Math.max(1, Math.round(rect.height * dpr));

  if (canvas.width !== width || canvas.height !== height) {
    canvas.width = width;
    canvas.height = height;
  }
}

function drawPreview(canvas, modeId, seconds) {
  fitPreviewCanvas(canvas);
  const ctx = canvas.getContext("2d");
  const width = canvas.width;
  const height = canvas.height;
  const segments = 48;
  const segmentWidth = width / segments;

  ctx.clearRect(0, 0, width, height);

  for (let i = 0; i < segments; i++) {
    ctx.fillStyle = rgbCss(previewColor(modeId, i, segments, seconds));
    ctx.fillRect(Math.floor(i * segmentWidth), 0, Math.ceil(segmentWidth), height);
  }

  ctx.fillStyle = "rgba(0, 0, 0, .18)";
  ctx.fillRect(0, 0, width, 1);
  ctx.fillRect(0, height - 1, width, 1);
}

function drawPreviews(now) {
  const seconds = now / 1000;
  for (const canvas of els.modeList.querySelectorAll("[data-preview]")) {
    drawPreview(canvas, canvas.dataset.preview, seconds);
  }
  window.requestAnimationFrame(drawPreviews);
}

function buildPresetColors() {
  els.presetColors.innerHTML = "";

  for (const color of PRESET_COLORS) {
    const button = document.createElement("button");
    button.className = "preset-color";
    button.type = "button";
    button.style.background = color;
    button.setAttribute("aria-label", color);
    button.addEventListener("click", () => setColorFromHex(color));
    els.presetColors.append(button);
  }
}

function bindEvents() {
  els.connectButton.addEventListener("click", () => {
    state.host = els.hostInput.value.trim() || DEFAULT_HOST;
    window.localStorage.setItem("room-light-host", state.host);
    void loadStatus(true);
  });

  els.hostInput.addEventListener("keydown", (event) => {
    if (event.key === "Enter") {
      event.preventDefault();
      els.connectButton.click();
    }
  });

  els.countRange.addEventListener("input", () => setCount(els.countRange.value));
  els.countInput.addEventListener("input", () => {
    if (els.countInput.value !== "") {
      setCount(els.countInput.value);
    }
  });
  els.brightnessRange.addEventListener("input", () => setBrightness(els.brightnessRange.value));
  els.speedRange.addEventListener("input", () => setSpeed(els.speedRange.value));

  els.saveButton.addEventListener("click", () => {
    window.clearTimeout(state.syncTimer);
    void flushSync(true);
  });

  els.colorPlane.addEventListener("pointerdown", (event) => {
    els.colorPlane.setPointerCapture(event.pointerId);
    state.colorPlaneDrag = true;
    setColorFromPlaneEvent(event);
  });
  els.colorPlane.addEventListener("pointermove", (event) => {
    if (state.colorPlaneDrag) setColorFromPlaneEvent(event);
  });
  els.colorPlane.addEventListener("pointerup", () => {
    state.colorPlaneDrag = false;
  });
  els.colorPlane.addEventListener("pointercancel", () => {
    state.colorPlaneDrag = false;
  });

  els.hueStrip.addEventListener("pointerdown", (event) => {
    els.hueStrip.setPointerCapture(event.pointerId);
    state.hueDrag = true;
    setHueFromEvent(event);
  });
  els.hueStrip.addEventListener("pointermove", (event) => {
    if (state.hueDrag) setHueFromEvent(event);
  });
  els.hueStrip.addEventListener("pointerup", () => {
    state.hueDrag = false;
  });
  els.hueStrip.addEventListener("pointercancel", () => {
    state.hueDrag = false;
  });

  window.addEventListener("resize", () => {
    drawColorCanvases();
  });
}

function init() {
  els.hostInput.value = state.host;
  state.hsv = rgbToHsv(hexToRgb(state.color));
  buildModeList();
  buildPresetColors();
  bindEvents();
  updateControls();
  updateMixedContentNotice();
  drawColorCanvases();
  window.requestAnimationFrame(drawPreviews);
  void loadStatus(true);
  window.setInterval(() => {
    void loadStatus(false);
  }, 5000);
}

init();

// openSAMP Web — GTA: San Andreas + SA-MP 0.3.7-R5 Launcher, Server Browser & Streaming Shell
import { initTouchControls } from './touch.js';

const canvas = document.getElementById('canvas');
const launcherOverlay = document.getElementById('launcher-overlay');
const bootOverlay = document.getElementById('boot-overlay');
const bootTitle = document.getElementById('boot-title');
const bootSubtitle = document.getElementById('boot-subtitle');
const bootStatus = document.getElementById('boot-status');
const bootPct = document.getElementById('boot-pct');
const bootBar = document.getElementById('boot-bar');
const bootMeta = document.getElementById('boot-meta');
const bootError = document.getElementById('boot-error');
const bootSampBar = document.getElementById('boot-samp-bar');
const bootSampTitle = document.getElementById('boot-samp-title');
const bootSampStatus = document.getElementById('boot-samp-status');
const bootSampError = document.getElementById('boot-samp-error');

const hud = document.getElementById('hud');
const hudDot = document.getElementById('hud-dot');
const hudStream = document.getElementById('hud-stream');
const hudRestore = document.getElementById('hud-restore');
const btnOpenMenu = document.getElementById('btn-open-menu');
const pointerHint = document.getElementById('pointer-hint');

const ingameMenu = document.getElementById('ingame-menu');
const igModePill = document.getElementById('ig-mode-pill');
const igMainTitle = document.getElementById('ig-main-title');
const igSideFps = document.getElementById('ig-side-fps');
const igSideMb = document.getElementById('ig-side-mb');
const igHeroStatus = document.getElementById('ig-hero-status');
const igHeroStatusText = document.getElementById('ig-hero-status-text');
const igHeroName = document.getElementById('ig-hero-name');
const igHeroMeta = document.getElementById('ig-hero-meta');
const igChipPlayers = document.getElementById('ig-chip-players');
const igValPlayers = document.getElementById('ig-val-players');
const igValFps = document.getElementById('ig-val-fps');
const igValMb = document.getElementById('ig-val-mb');
const igActionsSamp = document.getElementById('ig-actions-samp');
const igActionsSp = document.getElementById('ig-actions-sp');
const igActionsCoop = document.getElementById('ig-actions-coop');
const igActCoopTp = document.getElementById('ig-act-coop-tp');
const inpCoopChat = document.getElementById('inp-coop-chat');
const btnCoopChatSend = document.getElementById('btn-coop-chat-send');
const igCoopTpBtn = document.getElementById('ig-coop-tp-btn');
const igCoopInviteBtn = document.getElementById('ig-coop-invite-btn');
const btnUnlockAudio = document.getElementById('btn-unlock-audio');
const igActionsToast = document.getElementById('ig-actions-toast');
const igCmdInput = document.getElementById('ig-cmd-input');
const igCmdSend = document.getElementById('ig-cmd-send');
const igActInvite = document.getElementById('ig-act-invite');
const igActInviteTitle = document.getElementById('ig-act-invite-title');
const igActReconnect = document.getElementById('ig-act-reconnect');
const igActDisconnect = document.getElementById('ig-act-disconnect');
const igSetTouch = document.getElementById('ig-set-touch');
const igSetDriveBtns = document.getElementById('ig-set-drive-btns');
const igSetDriveStick = document.getElementById('ig-set-drive-stick');
const igSetOpacity = document.getElementById('ig-set-opacity');
const igValOpacity = document.getElementById('ig-val-opacity');
const igSetCamSens = document.getElementById('ig-set-camsens');
const igValCamSens = document.getElementById('ig-val-camsens');
const igSetSfx = document.getElementById('ig-set-sfx');
const igValSfx = document.getElementById('ig-val-sfx');
const igSetMusic = document.getElementById('ig-set-music');
const igValMusic = document.getElementById('ig-val-music');
const igSetShowHud = document.getElementById('ig-set-show-hud');
const igSetFullscreen = document.getElementById('ig-set-fullscreen');

const paneSamp = document.getElementById('pane-samp');
const paneSandbox = document.getElementById('pane-sandbox');
const paneSp = document.getElementById('pane-sp');
const paneCoop = document.getElementById('pane-coop');
const tabModeSamp = document.getElementById('tab-mode-samp');
const tabModeSandbox = document.getElementById('tab-mode-sandbox');
const tabModeSp = document.getElementById('tab-mode-sp');
const tabModeCoop = document.getElementById('tab-mode-coop');
const cntCoop = document.getElementById('cnt-coop');
const coopRoomsList = document.getElementById('coop-rooms-list');
const inpCoopCode = document.getElementById('inp-coop-code');
const inpCoopJoinPass = document.getElementById('inp-coop-join-pass');
const btnCoopJoinCode = document.getElementById('btn-coop-join-code');
const btnCoopRefresh = document.getElementById('btn-coop-refresh');
const inpCoopName = document.getElementById('inp-coop-name');
const selCoopMax = document.getElementById('sel-coop-max');
const selCoopStart = document.getElementById('sel-coop-start');
const inpCoopPass = document.getElementById('inp-coop-pass');
const btnCoopCreate = document.getElementById('btn-coop-create');
const btnDisconnect = document.getElementById('btn-disconnect');
const btnResumeGame = document.getElementById('btn-resume-game');

const sbName = document.getElementById('sb-name');
const sbCity = document.getElementById('sb-city');
const sbLiving = document.getElementById('sb-living');
const sbMaxPlayers = document.getElementById('sb-maxplayers');
const sbPreset = document.getElementById('sb-preset');
const sbPass = document.getElementById('sb-pass');
const btnSbCreate = document.getElementById('btn-sb-create');
const btnSbRefresh = document.getElementById('btn-sb-refresh');
const btnSbRefreshMobile = document.getElementById('btn-sb-refresh-mobile');
const sbStatusText = document.getElementById('sb-status-text');
const sbStatusMobile = document.getElementById('sb-status-mobile');
const sbCreateBar = document.getElementById('sb-create-bar');
const btnToggleSbCreate = document.getElementById('btn-toggle-sb-create');
const sbRoomsTbody = document.getElementById('sb-rooms-tbody');

const sampConnectBar = document.getElementById('samp-connect-bar');
const btnToggleDirect = document.getElementById('btn-toggle-direct');
const inpNick = document.getElementById('inp-nick');
const inpAddr = document.getElementById('inp-addr');
const inpPass = document.getElementById('inp-pass');
const inpSearch = document.getElementById('inp-search');
const chkNoPass = document.getElementById('chk-nopass');
const chkNonEmpty = document.getElementById('chk-nonempty');
const btnPingAddr = document.getElementById('btn-ping-addr');
const btnAddFav = document.getElementById('btn-add-fav');
const btnConnect = document.getElementById('btn-connect');
const btnRefreshList = document.getElementById('btn-refresh-list');
const btnStartSp = document.getElementById('btn-start-sp');
const btnStartSpQuick = document.getElementById('btn-start-sp-quick');
const subtabInternet = document.getElementById('subtab-internet');
const subtabFavorites = document.getElementById('subtab-favorites');
const subtabRecent = document.getElementById('subtab-recent');
const cntInternet = document.getElementById('cnt-internet');
const cntFavorites = document.getElementById('cnt-favorites');
const cntRecent = document.getElementById('cnt-recent');
const cntSandbox = document.getElementById('cnt-sandbox');
const btnInstallPwa = document.getElementById('btn-install-pwa');
const srvTbody = document.getElementById('srv-tbody');
const queryPreview = document.getElementById('query-preview');
const globalOnlineText = document.getElementById('global-online-text');
const nickAvatar = document.getElementById('nick-avatar');
const btnRandNick = document.getElementById('btn-rand-nick');
const btnQuickSandbox = document.getElementById('btn-quick-sandbox');
const uiToastEl = document.getElementById('ui-toast');

let uiToastTimer = null;
let uiToastLeaveTimer = null;
function showUiToast(msg, durationMs = 2400, type = 'success') {
  if (!uiToastEl) return;
  const msgEl = document.getElementById('ui-toast-msg');
  if (msgEl) msgEl.textContent = msg;
  else uiToastEl.textContent = msg;
  uiToastEl.dataset.type = type;
  if (uiToastTimer) clearTimeout(uiToastTimer);
  if (uiToastLeaveTimer) clearTimeout(uiToastLeaveTimer);
  uiToastEl.classList.remove('leaving');
  // Force restart spring entrance on rapid consecutive toasts
  uiToastEl.classList.remove('show');
  void uiToastEl.offsetWidth;
  uiToastEl.classList.add('show');
  uiToastTimer = setTimeout(() => {
    uiToastEl.classList.remove('show');
    uiToastEl.classList.add('leaving');
    uiToastLeaveTimer = setTimeout(() => uiToastEl.classList.remove('leaving'), 240);
  }, durationMs);
}

const CITY_ART = {
  0: '/img/city-ls-airport.webp',
  1: '/img/city-sf.webp',
  2: '/img/city-lv.webp',
  3: '/img/city-chiliad.webp',
  4: '/img/city-grove.webp',
};

const AVATAR_GRADIENTS = [
  'linear-gradient(135deg, #fbbf24, #ea580c)',
  'linear-gradient(135deg, #34d399, #059669)',
  'linear-gradient(135deg, #38bdf8, #2563eb)',
  'linear-gradient(135deg, #f472b6, #db2777)',
  'linear-gradient(135deg, #a78bfa, #7c3aed)',
  'linear-gradient(135deg, #fb923c, #dc2626)',
];

function syncNickAvatar() {
  if (!nickAvatar) return;
  const val = (inpNick?.value || 'P').trim();
  const ch = (val[0] || 'P').toUpperCase();
  let hash = 0;
  for (let i = 0; i < val.length; i++) hash = ((hash << 5) - hash + val.charCodeAt(i)) | 0;
  nickAvatar.textContent = ch;
  nickAvatar.style.background = AVATAR_GRADIENTS[Math.abs(hash) % AVATAR_GRADIENTS.length];
}

function randomGtasaNickname() {
  const prefixes = ['Grove', 'Sunset', 'Drift', 'Cruiser', 'Vagos', 'Santos', 'Fierro', 'Venturas', 'Chiliad', 'Rider', 'Lowrider', 'Turismo'];
  const p = prefixes[Math.floor(Math.random() * prefixes.length)];
  const n = Math.floor(100 + Math.random() * 899);
  return `${p}_${n}`;
}

// ---- Persistent User Settings ----
const LS_NICK = 'opensamp_nick';
const LS_ADDR = 'opensamp_last_addr';
const LS_FAVS = 'opensamp_favorites_v1';
const LS_RECENT = 'opensamp_recent_v1';
const LS_HUD_VISIBLE = 'opensamp_hud_visible_v1';
const LS_SFX_VOL = 'opensamp_sfx_vol_v1';
const LS_MUSIC_VOL = 'opensamp_music_vol_v1';
const LS_RES_PRESET = 'opensamp_res_preset_v1';

const IS_MOBILE_DEVICE = Boolean(window.matchMedia?.('(pointer: coarse)')?.matches || /Android|iPhone|iPad|iPod/i.test(navigator.userAgent || ''));
const IS_WEAK_HARDWARE = Boolean(
  (typeof navigator.deviceMemory === 'number' && navigator.deviceMemory <= 4) ||
  (typeof navigator.hardwareConcurrency === 'number' && navigator.hardwareConcurrency <= 4)
);
const AUTO_ENGINE_TIER = IS_MOBILE_DEVICE ? (IS_WEAK_HARDWARE ? 2 : 1) : (IS_WEAK_HARDWARE ? 1 : 0);
const RES_PRESETS = {
  low:  IS_MOBILE_DEVICE ? (IS_WEAK_HARDWARE ? { w: 640, h: 360 } : { w: 720, h: 405 }) : { w: 960, h: 600 },
  med:  IS_MOBILE_DEVICE ? { w: 854, h: 480 } : { w: 1280, h: 800 },
  high: { w: 1920, h: 1080 },
};
let resPreset = (() => {
  try {
    const saved = localStorage.getItem(LS_RES_PRESET);
    if (saved && RES_PRESETS[saved]) return saved;
    return IS_MOBILE_DEVICE ? 'low' : 'med';
  } catch { return IS_MOBILE_DEVICE ? 'low' : 'med'; }
})();
window.__gtasaResCap = RES_PRESETS[resPreset];

function defaultNickname() {
  const n = Math.floor(1000 + Math.random() * 8999);
  return `Player_${n}`;
}

function loadFavorites() {
  try {
    const raw = localStorage.getItem(LS_FAVS);
    const parsed = raw ? JSON.parse(raw) : [];
    return Array.isArray(parsed) ? parsed : [];
  } catch {
    return [];
  }
}

function saveFavorites(list) {
  try {
    localStorage.setItem(LS_FAVS, JSON.stringify(list));
  } catch {}
}

function loadRecentServers() {
  try {
    const raw = localStorage.getItem(LS_RECENT);
    const parsed = raw ? JSON.parse(raw) : [];
    return Array.isArray(parsed) ? parsed : [];
  } catch {
    return [];
  }
}

function saveRecentServers(list) {
  try {
    localStorage.setItem(LS_RECENT, JSON.stringify(list.slice(0, 10)));
  } catch {}
}

function recordRecentServer(parsed) {
  if (!parsed?.ip) return;
  const known =
    internetServers.find((s) => s.ip.toLowerCase() === parsed.ip.toLowerCase()) ||
    favorites.find((s) => s.ip.toLowerCase() === parsed.ip.toLowerCase()) ||
    sandboxRoomsList.find((r) => r.ip.toLowerCase() === parsed.ip.toLowerCase());
  const live = pingCache.get(parsed.ip);
  const entry = {
    ip: parsed.ip,
    host: parsed.host,
    port: parsed.port,
    hostname: live?.hostname || known?.hostname || known?.name || parsed.ip,
    gamemode: live?.gamemode || known?.gamemode || (known?.cityName ? `Sandbox • ${known.cityName}` : ''),
    language: live?.language || known?.language || '',
    players: live?.players ?? known?.players ?? 0,
    maxPlayers: live?.maxPlayers ?? known?.maxPlayers ?? 0,
    passworded: Boolean(known?.passworded),
    version: known?.version || '0.3.7',
    omp: Boolean(known?.omp),
    lastPlayedAt: Date.now(),
  };
  recentServers = [entry, ...recentServers.filter((r) => r.ip.toLowerCase() !== parsed.ip.toLowerCase())].slice(0, 10);
  saveRecentServers(recentServers);
  updateCounts();
}

function parseAddress(raw) {
  const s = (raw || '').trim();
  if (!s) return null;
  const colon = s.lastIndexOf(':');
  if (colon > 0) {
    const host = s.slice(0, colon).trim();
    const port = parseInt(s.slice(colon + 1).trim(), 10);
    if (!host || !Number.isInteger(port) || port < 1 || port > 65535) return null;
    return { host, port, ip: `${host}:${port}` };
  }
  return { host: s, port: 7777, ip: `${s}:7777` };
}

function sanitizeNickname(raw) {
  let n = (raw || '').trim().replace(/\s+/g, '_');
  if (n.length < 3) n = defaultNickname();
  if (n.length > 20) n = n.slice(0, 20);
  return n;
}

// ---- App State ----
let engineStarted = false;
let engineBooting = false;
let launcherOpen = false;
let ingameMenuOpen = false;
let activeIngameTab = 'game';
let activeMode = 'samp';
let activeSubtab = 'internet';
let activeCategory = 'all';
let internetServers = [];
let favorites = loadFavorites(); // array of { ip, host, port, hostname, gamemode, language, players, maxPlayers, passworded, ping, version, omp }
let recentServers = loadRecentServers();
let pingCache = new Map(); // ip -> { ping, players, maxPlayers, hostname, gamemode, language, online }
let selectedIp = '';
let sortKey = 'players';
let sortDir = -1; // -1 desc, +1 asc
let hudPillVisible = (() => {
  try { return localStorage.getItem(LS_HUD_VISIBLE) !== '0'; } catch { return true; }
})();
let sfxVolumePct = (() => {
  try {
    const v = parseInt(localStorage.getItem(LS_SFX_VOL) ?? '100', 10);
    return Number.isFinite(v) ? Math.max(0, Math.min(100, v)) : 100;
  } catch { return 100; }
})();
let musicVolumePct = (() => {
  try {
    const v = parseInt(localStorage.getItem(LS_MUSIC_VOL) ?? '65', 10);
    return Number.isFinite(v) ? Math.max(0, Math.min(100, v)) : 65;
  } catch { return 65; }
})();
window.__sampAudioMasterVol = musicVolumePct / 100;

inpNick.value = localStorage.getItem(LS_NICK) || defaultNickname();
inpAddr.value = localStorage.getItem(LS_ADDR) || '';
syncNickAvatar();
inpNick.addEventListener('input', syncNickAvatar);
inpNick.addEventListener('change', () => {
  const clean = sanitizeNickname(inpNick.value);
  inpNick.value = clean;
  localStorage.setItem(LS_NICK, clean);
  syncNickAvatar();
});
btnRandNick?.addEventListener('click', () => {
  const n = randomGtasaNickname();
  inpNick.value = n;
  localStorage.setItem(LS_NICK, n);
  syncNickAvatar();
  showUiToast(`Новый никнейм: ${n}`, 1800);
});

// ---- Telemetry & HUD ----
window.__gtasaStreamStats = { bytesFetched: 0, requests: 0, cacheHits: 0, cacheMisses: 0 };
window.__gtasaFps = 0;
window.__gtasaFpsAt = 0;
window.__gtasaHeapMB = 0;
window.__sampStatus = null;
let workerCrashed = false;

function handleFatalEngineError(detail) {
  if (workerCrashed) return;
  workerCrashed = true;
  if (ingameMenuOpen) closeIngameMenu();
  if (document.pointerLockElement) {
    try { document.exitPointerLock(); } catch {}
  }
  const msg = String(detail || 'Неизвестная ошибка WebAssembly движка');
  bootOverlay.classList.add('visible');
  bootOverlay.classList.remove('hidden');
  bootOverlay.style.display = 'flex';
  bootTitle.textContent = 'Движок остановлен';
  bootSubtitle.textContent = 'Произошла ошибка WebAssembly. Нажмите «Перезагрузить» чтобы вернуться в игру.';

  const targetErrBox = bootOverlay.classList.contains('samp-boot') && bootSampError ? bootSampError : bootError;
  if (bootSampStatus) bootSampStatus.textContent = 'Ошибка движка WebAssembly';
  targetErrBox.style.display = 'block';
  targetErrBox.innerHTML = '';
  const pre = document.createElement('div');
  pre.textContent = msg;
  targetErrBox.appendChild(pre);
  const btnRow = document.createElement('div');
  btnRow.style.display = 'flex';
  btnRow.style.gap = '10px';
  btnRow.style.flexWrap = 'wrap';
  btnRow.style.marginTop = '12px';
  const btn = document.createElement('button');
  btn.textContent = 'Перезагрузить страницу';
  btn.className = 'btn btn-primary';
  btn.onclick = () => window.location.reload();
  const btnHome = document.createElement('button');
  btnHome.textContent = 'К списку серверов';
  btnHome.className = 'btn';
  btnHome.onclick = () => { window.location.href = '/'; };
  btnRow.appendChild(btn);
  btnRow.appendChild(btnHome);
  targetErrBox.appendChild(btnRow);
}

window.addEventListener('error', (e) => {
  if (!engineStarted) return;
  const msg = e?.error?.stack || e?.message || '';
  if (/RuntimeError|table index|out of bounds|memory access|unreachable|Aborted/i.test(msg)) {
    handleFatalEngineError(msg);
  }
});

function syncHudPillVisibility() {
  if (!engineStarted) {
    hud.style.display = 'none';
    hudRestore.style.display = 'none';
    return;
  }
  if (hudPillVisible) {
    hud.style.display = 'flex';
    hudRestore.style.display = 'none';
  } else {
    hud.style.display = 'none';
    hudRestore.style.display = 'block';
  }
}

setInterval(() => {
  const s = window.__gtasaStreamStats;
  const mb = (s.bytesFetched / 1048576).toFixed(1);
  const ageMs = window.__gtasaFpsAt ? (Date.now() - window.__gtasaFpsAt) : 999999;
  const fpsFresh = ageMs < 2500;
  const fpsNum = fpsFresh ? (window.__gtasaFps || 0) : 0;
  if (workerCrashed) {
    hudStream.textContent = 'Ошибка';
  } else if (fpsFresh) {
    hudStream.textContent = `${fpsNum} FPS`;
  } else if (engineStarted && ageMs < 8000) {
    hudStream.textContent = 'Загрузка…';
  } else {
    hudStream.textContent = '0 FPS';
  }

  const st = window.__sampStatus;
  if (st && st.uiInteractive && document.pointerLockElement) {
    try { document.exitPointerLock(); } catch {}
  }
  canvas.classList.toggle('samp-cursor', Boolean(st && st.enabled && st.uiInteractive && !touchControls.isEnabled()));
  updatePointerHint();
  if (st && st.enabled) {
    if (st.connected) {
      hudDot.className = 'dot';
    } else if (st.manualDisconnect) {
      hudDot.className = 'dot err';
    } else {
      hudDot.className = 'dot connecting';
    }
    btnDisconnect.style.display = engineStarted ? 'inline-flex' : 'none';
  } else if (engineStarted) {
    hudDot.className = 'dot sp';
    btnDisconnect.style.display = 'none';
  }

  if (ingameMenuOpen) {
    refreshIngameMenuTelemetry(fpsNum, mb);
  }
}, 500);

// ---- Canvas Sizing (matches GetEmscriptenTargetSize in window_sdl2.cpp) ----
let canvasTransferred = false;
const _defaultResScale = IS_MOBILE_DEVICE ? 80 : 100;
let resolutionScalePct = Math.max(40, Math.min(100, parseInt(localStorage.getItem('opensamp_resscale') || String(_defaultResScale), 10) || _defaultResScale));
window.__gtasaResScale = resolutionScalePct / 100;
function syncCanvasSize() {
  const vw = Math.max(320, window.innerWidth || 1280);
  const vh = Math.max(240, window.innerHeight || 720);
  window.__gtasaResScale = resolutionScalePct / 100;
  const dpr = Math.min(IS_MOBILE_DEVICE ? 1.0 : 2, window.devicePixelRatio || 1) * (resolutionScalePct / 100);
  const tw = Math.round(vw * dpr);
  const th = Math.round(vh * dpr);
  const cap = window.__gtasaResCap || { w: 1280, h: 800 };
  const maxW = vw < vh ? Math.min(cap.w, cap.h) : Math.max(cap.w, cap.h);
  const maxH = vw < vh ? Math.max(cap.w, cap.h) : Math.min(cap.w, cap.h);
  const scale = Math.min(1, maxW / tw, maxH / th);
  let w = Math.round(tw * scale);
  let h = Math.round(th * scale);
  if (vw >= vh && h < 480 && w < maxW && resolutionScalePct >= 95) {
    const up = Math.min(480 / h, maxW / w);
    w = Math.round(w * up);
    h = Math.round(h * up);
  }
  w = Math.max(320, (w + 1) & ~1);
  h = Math.max(240, (h + 1) & ~1);
  window.__gtasaTargetW = w;
  window.__gtasaTargetH = h;
  if (!canvasTransferred) {
    try {
      if (canvas.width !== w || canvas.height !== h) {
        canvas.width = w;
        canvas.height = h;
      }
    } catch {
      canvasTransferred = true;
    }
  }
  if (engineStarted && window.__gtasaModule?.ccall) {
    try {
      window.__gtasaModule.ccall('PortWindowWebNotifyResize', null, ['number', 'number'], [w, h]);
    } catch {}
  }
}
syncCanvasSize();
let resizeDebounce = null;
const scheduleCanvasResize = () => {
  clearTimeout(resizeDebounce);
  resizeDebounce = setTimeout(syncCanvasSize, 90);
};
window.addEventListener('resize', scheduleCanvasResize);
window.addEventListener('orientationchange', () => setTimeout(syncCanvasSize, 160));

// Reliable tap helper for mobile HUD controls (works even during multi-touch on phones)
function bindReliableTap(el, handler) {
  if (!el) return;
  let lastTouchTs = 0;
  const invoke = (e) => {
    el.blur?.();
    handler(e);
  };
  el.addEventListener('pointerup', (e) => {
    if (e.pointerType !== 'touch' && e.pointerType !== 'pen') return;
    e.preventDefault();
    e.stopPropagation();
    lastTouchTs = performance.now();
    invoke(e);
  });
  el.addEventListener('touchend', (e) => {
    if (performance.now() - lastTouchTs < 300) return;
    e.preventDefault();
    e.stopPropagation();
    lastTouchTs = performance.now();
    invoke(e);
  }, { passive: false });
  el.addEventListener('click', (e) => {
    if (performance.now() - lastTouchTs < 350) return;
    invoke(e);
  });
}

const touchControls = initTouchControls({
  canvas,
  isEngineActive: () => engineStarted && !workerCrashed,
  isLauncherOpen: () => launcherOpen || ingameMenuOpen || Boolean(window.__sampStatus?.gtaMenuOpen),
  onToggle: () => {
    updatePointerHint();
    if (igSetTouch) igSetTouch.checked = touchControls.isEnabled();
  },
  onOpenMenu: () => {
    if (ingameMenuOpen) closeIngameMenu();
    else openIngameMenu('game');
  },
});

// ---- Pointer Lock, Hint & Audio Auto-Resume ----
function syncPointerLockToWasm() {
  const locked = document.pointerLockElement === canvas;
  const mod = window.__gtasaModule;
  if (mod && typeof mod.ccall === 'function') {
    try {
      mod.ccall('PortWindowSetWebPointerLocked', null, ['number'], [locked ? 1 : 0]);
    } catch {}
  }
}

function updatePointerHint() {
  if (!pointerHint) return;
  if (touchControls.isEnabled()) {
    pointerHint.style.display = 'none';
    return;
  }
  const st = window.__sampStatus;
  const wantsLock = !st?.enabled || (st.spawned && !st.uiInteractive);
  const show = Boolean(
    engineStarted && !launcherOpen && !ingameMenuOpen && !workerCrashed && wantsLock && document.pointerLockElement !== canvas
  );
  pointerHint.style.display = show ? 'block' : 'none';
}

let wasPointerLocked = false;
let intentionalPointerUnlock = false;
let lastUiHotkeyTs = 0;

function releasePointerLockSafely() {
  if (document.pointerLockElement) {
    intentionalPointerUnlock = true;
    try { document.exitPointerLock(); } catch {}
    setTimeout(() => { intentionalPointerUnlock = false; }, 220);
  }
}

document.addEventListener('pointerlockchange', () => {
  const lockedNow = Boolean(document.pointerLockElement);
  syncPointerLockToWasm();
  updatePointerHint();
  // Pressing ESC while pointer-locked exits Pointer Lock without always firing keydown;
  // wait 90ms so any SA-MP chat (T/F6), dialog (ALT/Y), or TAB status update lands first.
  const shouldCheckEsc = wasPointerLocked && !lockedNow && !intentionalPointerUnlock && engineStarted && !launcherOpen && !ingameMenuOpen;
  wasPointerLocked = lockedNow;
  if (shouldCheckEsc) {
    setTimeout(() => {
      if (!engineStarted || launcherOpen || ingameMenuOpen || document.pointerLockElement) return;
      if (document.visibilityState !== 'visible') return;
      if (Date.now() - lastUiHotkeyTs < 550) return;
      const st = window.__sampStatus;
      const sampUi = Boolean(st?.uiInteractive || st?.chatOpen || st?.dialogActive || st?.scoreboardOpen || st?.inClassSelection || st?.selectTextDraw);
      if (!sampUi) {
        openIngameMenu('game');
      }
    }, 90);
  }
});

// Mobile Back-Swipe / Hardware Back Button -> Open/Close Browser ESC Menu
// IMPORTANT: Android Chrome ignores history.pushState() unless called inside a genuine user gesture!
let backGuardPushed = false;
function ensureMobileBackGuard(forceEvenBeforeBoot = false) {
  if ((!engineStarted && !forceEvenBeforeBoot) || backGuardPushed) return;
  try {
    history.pushState({ opensampInGame: true, ts: Date.now() }, '', window.location.href);
    backGuardPushed = true;
  } catch {}
}

// Re-arm the back-swipe guard inside genuine user touch/click gestures so Chrome never skips it!
['pointerdown', 'touchstart'].forEach((evName) => {
  document.addEventListener(evName, () => {
    if ((engineStarted || engineBooting) && !backGuardPushed) {
      ensureMobileBackGuard(true);
    }
  }, { passive: true, capture: true });
});

window.addEventListener('popstate', () => {
  if (!engineStarted && !engineBooting) return;
  backGuardPushed = false;
  if (s0beitOpen) {
    toggleS0beitMenu(false);
    return;
  }
  if (launcherOpen) {
    closeLauncherModal();
    return;
  }
  if (ingameMenuOpen) {
    closeIngameMenu();
  } else {
    openIngameMenu('game');
  }
});

let audioMuted = false;
function applyAudioVolumes() {
  const effMusic = audioMuted ? 0 : musicVolumePct;
  const effSfx = audioMuted ? 0 : sfxVolumePct;
  window.__sampAudioMasterVol = effMusic / 100;
  try {
    if (window.__sampAudio) {
      window.__sampAudio.volume = Math.max(0, Math.min(1, effMusic / 100));
    }
  } catch {}
  const mod = window.__gtasaModule;
  if (mod && typeof mod.ccall === 'function') {
    try {
      mod.ccall('Samp_WebSetAudioVolume', null, ['number', 'number'], [effSfx, effMusic]);
    } catch {}
  }
  const muteBtn = document.getElementById('hud-btn-mute');
  if (muteBtn) muteBtn.textContent = audioMuted ? '🔇' : '🔊';
}

function toggleGameMute() {
  audioMuted = !audioMuted;
  applyAudioVolumes();
  showUiToast(audioMuted ? '🔇 Звук выключен' : '🔊 Звук включён', 1300, 'info');
}

function captureGameScreenshot() {
  const flash = document.getElementById('photo-flash');
  const hideIds = ['hud', 'pointer-hint', 'coop-hud-overlay', 's0beit-hud'];
  const prevVis = hideIds.map((id) => {
    const el = document.getElementById(id);
    if (!el) return null;
    const prev = el.style.visibility;
    el.style.visibility = 'hidden';
    return [el, prev];
  });
  requestAnimationFrame(() => {
    try {
      const a = document.createElement('a');
      a.download = `opensamp_${Date.now()}.png`;
      a.href = canvas.toDataURL('image/png');
      a.click();
      if (flash) {
        flash.classList.add('flash');
        setTimeout(() => flash.classList.remove('flash'), 80);
      }
      showUiToast('📸 Чистый скриншот сохранён (F8)!', 1800, 'success');
    } catch {
      showUiToast('Скриншот недоступен в этом режиме WebGL', 1800, 'warn');
    } finally {
      prevVis.forEach((pair) => { if (pair) pair[0].style.visibility = pair[1]; });
    }
  });
}

document.getElementById('hud-btn-mute')?.addEventListener('click', (e) => {
  e.currentTarget?.blur?.();
  toggleGameMute();
});
document.getElementById('hud-btn-photo')?.addEventListener('click', (e) => {
  e.currentTarget?.blur?.();
  captureGameScreenshot();
});
document.getElementById('hud-btn-fs')?.addEventListener('click', (e) => {
  e.currentTarget?.blur?.();
  if (!document.fullscreenElement) {
    document.documentElement.requestFullscreen?.().catch(() => {});
  } else {
    document.exitFullscreen?.().catch(() => {});
  }
});

function unlockGameAudio() {
  try {
    if (window.__sampAudio && window.__sampAudio.paused) {
      window.__sampAudio.volume = Math.max(0, Math.min(1, musicVolumePct / 100));
      window.__sampAudio.play().catch(() => {});
    }
  } catch {}
  try {
    const ctx = window.__gtasaModule?.SDL2?.audioContext;
    if (ctx && ctx.state === 'suspended') {
      ctx.resume().catch(() => {});
    }
  } catch {}
}

window.addEventListener('pointerdown', unlockGameAudio, { passive: true });

function requestGamePointerLock() {
  if (launcherOpen || ingameMenuOpen || !engineStarted || workerCrashed || touchControls.isEnabled()) return;
  if (document.activeElement && document.activeElement !== canvas && typeof document.activeElement.blur === 'function') {
    document.activeElement.blur();
  }
  canvas.focus();
  const st = window.__sampStatus;
  const wantsLock = !st?.enabled || (st.spawned && !st.uiInteractive);
  if (wantsLock && !document.pointerLockElement && typeof canvas.requestPointerLock === 'function') {
    try {
      const p = canvas.requestPointerLock();
      if (p && typeof p.catch === 'function') p.catch(() => {});
    } catch {}
  }
}

canvas.addEventListener('mousedown', (e) => {
  if (e.button === 0) requestGamePointerLock();
});
canvas.addEventListener('click', requestGamePointerLock);

// ---- Input Isolation while Web Modals Are Open ----
function setGameInputPaused(paused) {
  const mod = window.__gtasaModule;
  if (!mod || typeof mod.ccall !== 'function') return;
  try {
    mod.ccall('Samp_WebSetInputPaused', null, ['number'], [paused ? 1 : 0]);
  } catch {}
}

for (const evtName of ['keydown', 'keyup', 'keypress']) {
  window.addEventListener(
    evtName,
    (e) => {
      if (evtName === 'keydown') unlockGameAudio();
      if (launcherOpen) {
        if (evtName === 'keydown' && e.key === 'Escape' && engineStarted) {
          e.preventDefault();
          e.stopImmediatePropagation();
          closeLauncherModal();
          return;
        }
        e.stopImmediatePropagation();
        return;
      }
      if (ingameMenuOpen) {
        if (evtName === 'keydown' && (e.key === 'Escape' || e.key === 'F9')) {
          e.preventDefault();
          e.stopImmediatePropagation();
          closeIngameMenu();
          return;
        }
        e.stopImmediatePropagation();
        return;
      }
      if (touchControls.isOverlayCapturingKeys()) {
        if (evtName === 'keydown') touchControls.handleOverlayKeydown(e);
        e.stopImmediatePropagation();
        return;
      }
      if (engineStarted && evtName === 'keydown') {
        const k = e.key;
        if (
          k === 't' || k === 'T' || k === 'е' || k === 'Е' ||
          k === 'y' || k === 'Y' || k === 'н' || k === 'Н' ||
          k === 'F6' || k === 'Tab' || k === 'Alt' || k === 'F1' || k === 'F4' || k === 'F5'
        ) {
          lastUiHotkeyTs = Date.now();
        }
        if (k === 'Escape') {
          const st = window.__sampStatus;
          const sampHandlesEsc = Boolean(st?.chatOpen || st?.dialogActive || st?.scoreboardOpen);
          if (!sampHandlesEsc) {
            e.preventDefault();
            e.stopImmediatePropagation();
            openIngameMenu('game');
            return;
          }
        }
        if (k === 'F8') {
          e.preventDefault();
          e.stopImmediatePropagation();
          captureGameScreenshot();
          return;
        }
        if (k === 'F9') {
          e.preventDefault();
          e.stopImmediatePropagation();
          openIngameMenu('game');
          return;
        }
        if (k === 'F11') {
          e.preventDefault();
          e.stopImmediatePropagation();
          toggleS0beitMenu();
          return;
        }
        if (k === 'F12') {
          e.preventDefault();
          e.stopImmediatePropagation();
          toggleS0beitPanic();
          return;
        }
        // Classic ananay/mod-s0beit-sa dumb_menu.cpp keyboard navigation when menu is open
        if (s0beitOpen) {
          if (k === 'ArrowUp' || k === 'ArrowDown' || k === 'ArrowLeft' || k === 'ArrowRight' ||
              k === 'Enter' || k === 'Backspace' || k === '+' || k === '=' || k === '-' || k === '_' ||
              e.code === 'NumpadAdd' || e.code === 'NumpadSubtract') {
            e.preventDefault();
            e.stopImmediatePropagation();
            handleS0beitMenuKey(k, e.code);
            return;
          }
        }
        // Classic mod_sa.ini quick hotkeys (when chat/input is NOT open)
        if (!window.__sampStatus?.uiInteractive && !ingameMenuOpen) {
          if (k === 'Insert') {
            e.preventDefault();
            e.stopImmediatePropagation();
            toggleS0beitBit(1, 'Invulnerable');
            return;
          }
          if (e.code === 'ShiftRight') {
            e.preventDefault();
            toggleS0beitBit(2, 'Airbreak');
            return;
          }
          if (k === 'Delete') {
            e.preventDefault();
            s0bAction(4, 0, 0, 0);
            showUiToast('m0d_s0beit_sa: Vehicle Unflipped & Repaired', 1400, 'success');
            return;
          }
          if (e.code === 'Numpad5') {
            e.preventDefault();
            toggleS0beitBit(1048576, 'SpiderWheels');
            return;
          }
        }
        if ((k === 'h' || k === 'H' || k === 'р' || k === 'Р') && !window.__sampStatus?.uiInteractive && (trainerFlagsMask & 2048)) {
          toggleBttfHoverMode();
        }
        if ((k === 'g' || k === 'G' || k === 'п' || k === 'П') && !window.__sampStatus?.uiInteractive && (trainerFlagsMask & 16384)) {
          try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [9, 0, 0, 0]); } catch {}
        }
        if (k === 'F10') {
          e.preventDefault();
          e.stopImmediatePropagation();
          openLauncherModal(true);
          return;
        }
        const uiTyping = Boolean(window.__sampStatus?.uiInteractive);
        if (
          k === 'Tab' || k === 'Alt' || k === 'Backspace' ||
          k === 'ArrowUp' || k === 'ArrowDown' || k === 'ArrowLeft' || k === 'ArrowRight' ||
          k === 'F1' || k === 'F2' || k === 'F3' || k === 'F4' || k === 'F5' ||
          k === 'F6' || k === 'F7' || k === 'F8' || k === 'F9' || k === 'F10' ||
          (!uiTyping && (k === ' ' || e.code === 'Space'))
        ) {
          e.preventDefault();
        }
      }
    },
    true
  );
}

// Native Ctrl+V / Cmd+V clipboard paste into SA-MP chat & dialogs
window.addEventListener('paste', (e) => {
  if (launcherOpen || ingameMenuOpen || !engineStarted || touchControls.isOverlayCapturingKeys()) return;
  const mod = window.__gtasaModule;
  if (!mod || typeof mod.ccall !== 'function') return;
  if (!window.__sampStatus?.enabled) return;
  const text = e.clipboardData?.getData('text/plain');
  if (text) {
    e.preventDefault();
    try {
      mod.ccall('Samp_WebInjectText', null, ['string'], [text]);
    } catch {}
  }
});

// ---- AAA In-Game Menu Controller ----
const IG_TAB_TITLES = {
  game: 'Меню игры',
  map: 'Зимняя карта San Andreas',
  actions: 'Быстрые действия',
  mods: 'Моды, BTTF и Читы (F11)',
  settings: 'Настройки',
  controls: 'Управление',
};

function showIngameToast(msg) {
  if (!igActionsToast) return;
  igActionsToast.textContent = msg;
  clearTimeout(showIngameToast._t);
  showIngameToast._t = setTimeout(() => {
    if (igActionsToast) igActionsToast.textContent = '';
  }, 2400);
}

function switchIngameTab(tab) {
  activeIngameTab = tab;
  if (igMainTitle) igMainTitle.textContent = IG_TAB_TITLES[tab] || 'Меню игры';
  document.querySelectorAll('[data-ig-tab]').forEach((btn) => {
    btn.classList.toggle('active', btn.getAttribute('data-ig-tab') === tab);
  });
  for (const key of ['game', 'map', 'actions', 'mods', 'settings', 'controls']) {
    const pane = document.getElementById(`ig-pane-${key}`);
    if (pane) pane.classList.toggle('active', key === tab);
  }
  if (tab === 'map') {
    requestAnimationFrame(renderSanAndreasMap);
  }
}

function refreshIngameMenuTelemetry(fpsNum, mbStr) {
  const st = window.__sampStatus;
  const sampOn = Boolean(st?.enabled);
  const coopOn = Boolean(coopState.active);
  if (igSideFps) igSideFps.textContent = `${fpsNum} FPS`;
  if (igSideMb) igSideMb.textContent = `${mbStr} MB`;
  if (igValFps) igValFps.textContent = String(fpsNum);
  if (igValMb) igValMb.textContent = `${mbStr} MB`;

  if (btnUnlockAudio) {
    const actx = window.__gtasaModule?.SDL2?.audioContext;
    btnUnlockAudio.style.display = actx && actx.state === 'suspended' ? 'inline-flex' : 'none';
  }

  if (igModePill) {
    igModePill.textContent = sampOn ? 'SA-MP' : (coopOn ? `CO-OP ${coopState.room}` : 'Одиночная');
    igModePill.classList.toggle('sp', !sampOn && !coopOn);
  }
  if (igChipPlayers) igChipPlayers.style.display = (sampOn || coopOn) ? 'block' : 'none';
  if (igActInvite) igActInvite.style.display = ((sampOn && st.host && st.port) || coopOn) ? 'flex' : 'none';
  if (igActCoopTp) igActCoopTp.style.display = (coopOn && coopState.role === 'guest') ? 'flex' : 'none';
  if (igActReconnect) igActReconnect.style.display = sampOn && st.host && st.port ? 'flex' : 'none';
  if (igActDisconnect) igActDisconnect.style.display = sampOn ? 'flex' : 'none';
  if (igActionsSamp) igActionsSamp.style.display = sampOn ? 'block' : 'none';
  if (igActionsCoop) igActionsCoop.style.display = coopOn ? 'block' : 'none';
  if (igActionsSp) igActionsSp.style.display = sampOn ? 'none' : 'block';

  if (sampOn) {
    if (igValPlayers) igValPlayers.textContent = String(st.players || 0);
    if (st.connected) {
      if (igHeroStatus) igHeroStatus.className = 'ig-hero-status';
      if (igHeroStatusText) igHeroStatusText.textContent = 'Подключено к SA-MP';
      if (igHeroName) igHeroName.textContent = st.hostname || `${st.host}:${st.port}`;
    } else if (st.manualDisconnect) {
      if (igHeroStatus) igHeroStatus.className = 'ig-hero-status off';
      if (igHeroStatusText) igHeroStatusText.textContent = 'Отключено';
      if (igHeroName) igHeroName.textContent = st.host ? `${st.host}:${st.port}` : 'SA-MP';
    } else {
      if (igHeroStatus) igHeroStatus.className = 'ig-hero-status connecting';
      if (igHeroStatusText) igHeroStatusText.textContent = 'Подключение…';
      if (igHeroName) igHeroName.textContent = `${st.host}:${st.port}`;
    }
    if (igHeroMeta) {
      const nick = st.nickname || inpNick.value || 'Player';
      const vehs = st.vehicles ? ` • Авто: ${st.vehicles}` : '';
      igHeroMeta.textContent = `${st.host}:${st.port} • Ник: ${nick}${vehs}`;
    }
  } else if (coopOn) {
    const peerCount = 1 + coopState.peers.size;
    if (igValPlayers) igValPlayers.textContent = String(peerCount);
    const wsOpen = coopState.ws && coopState.ws.readyState === 1;
    if (igHeroStatus) igHeroStatus.className = wsOpen ? 'ig-hero-status' : 'ig-hero-status connecting';
    if (igHeroStatusText) igHeroStatusText.textContent = wsOpen ? `Co-op активен (${coopState.role === 'host' ? 'Хост CJ' : 'Напарник'})` : 'Переподключение Co-op…';
    if (igHeroName) igHeroName.textContent = `Комната ${coopState.room}`;
    if (igHeroMeta) igHeroMeta.textContent = `Ник: ${coopState.name} • Игроков в отряде: ${peerCount}`;
  } else {
    if (igHeroStatus) igHeroStatus.className = 'ig-hero-status sp';
    if (igHeroStatusText) igHeroStatusText.textContent = 'Одиночная игра';
    if (igHeroName) igHeroName.textContent = 'GTA: San Andreas';
    if (igHeroMeta) igHeroMeta.textContent = 'WebAssembly + WebGL2 • Сохранения в IndexedDB';
  }
}

function syncIngameSettingsUI() {
  if (igSetTouch) igSetTouch.checked = touchControls.isEnabled();
  const ds = touchControls.getDriveStyle ? touchControls.getDriveStyle() : 'buttons';
  igSetDriveBtns?.classList.toggle('active', ds === 'buttons');
  igSetDriveStick?.classList.toggle('active', ds === 'stick');
  const op = Math.round((touchControls.getOpacity ? touchControls.getOpacity() : 1) * 100);
  if (igSetOpacity) igSetOpacity.value = String(op);
  if (igValOpacity) igValOpacity.textContent = `${op}%`;
  const sens = touchControls.getCamSens ? touchControls.getCamSens() : 1;
  if (igSetCamSens) igSetCamSens.value = String(Math.round(sens * 100));
  if (igValCamSens) igValCamSens.textContent = `${sens.toFixed(1)}×`;
  if (igSetSfx) igSetSfx.value = String(sfxVolumePct);
  if (igValSfx) igValSfx.textContent = `${sfxVolumePct}%`;
  if (igSetMusic) igSetMusic.value = String(musicVolumePct);
  if (igValMusic) igValMusic.textContent = `${musicVolumePct}%`;
  if (igSetShowHud) igSetShowHud.checked = hudPillVisible;
  document.querySelectorAll('[data-res-preset]').forEach((b) => {
    b.classList.toggle('active', b.getAttribute('data-res-preset') === resPreset);
  });
  refreshCacheSizeUI();
  if (igSetFullscreen) {
    igSetFullscreen.textContent = document.fullscreenElement ? '⛶ Выйти из экрана' : '⛶ На весь экран';
  }
}

function openIngameMenu(tab = 'game') {
  if (!engineStarted || workerCrashed) return;
  if (launcherOpen) closeLauncherModal();
  ingameMenuOpen = true;
  ingameMenu?.classList.add('open');
  switchIngameTab(tab);
  setGameInputPaused(true);
  releasePointerLockSafely();
  touchControls.releaseAllInputs();
  touchControls.syncVisibility();
  updatePointerHint();
  syncIngameSettingsUI();
  const s = window.__gtasaStreamStats;
  const mb = (s.bytesFetched / 1048576).toFixed(1);
  refreshIngameMenuTelemetry(window.__gtasaFps || 0, mb);
}

function closeIngameMenu() {
  if (!ingameMenuOpen) return;
  ingameMenuOpen = false;
  ingameMenu?.classList.remove('open');
  if (engineStarted && !launcherOpen) {
    setGameInputPaused(false);
    setTimeout(() => canvas.focus(), 40);
  }
  touchControls.syncVisibility();
  updatePointerHint();
}

document.querySelectorAll('[data-ig-tab]').forEach((btn) => {
  btn.addEventListener('click', () => switchIngameTab(btn.getAttribute('data-ig-tab')));
});
ingameMenu?.addEventListener('click', (e) => {
  if (e.target === ingameMenu) closeIngameMenu();
});
function resumeGameplayFromMenu() {
  const wasGtaPaused = Boolean(window.__sampStatus?.gtaMenuOpen);
  closeIngameMenu();
  if (wasGtaPaused) setTimeout(toggleNativeGtaMenu, 40);
}
document.getElementById('ig-btn-resume')?.addEventListener('click', resumeGameplayFromMenu);
bindReliableTap(document.getElementById('ig-btn-resume-mobile'), resumeGameplayFromMenu);
document.getElementById('ig-btn-close-x')?.addEventListener('click', closeIngameMenu);
document.getElementById('ig-act-resume')?.addEventListener('click', resumeGameplayFromMenu);

function toggleNativeGtaMenu() {
  const mod = window.__gtasaModule;
  if (mod?.ccall) {
    try {
      mod.ccall('Samp_WebToggleGtaMenu', null, [], []);
      return;
    } catch {}
  }
  touchControls.tapKey?.(touchControls.SC.ESC, 90);
}

document.getElementById('ig-act-open-map')?.addEventListener('click', () => {
  switchIngameTab('map');
});
document.getElementById('ig-map-tp-tree')?.addEventListener('click', () => {
  sendIngameSampCmd('/tree');
});

// ---- Interactive Winter San Andreas Map (Browser ESC Menu) ----
const igMapCanvas = document.getElementById('ig-map-canvas');
const igMapCoords = document.getElementById('ig-map-coords');
let igMapSelectedPt = null;
let igMapZoom = 1.0;
let igMapPanX = 0.0;
let igMapPanY = 0.0;
let igMapDrag = null;
let igMapDragged = false;

const SA_MAP_LANDMARKS = [
  { name: '🎄 Ёлка (LS)', x: 1481, y: -1742, color: '#fde047', featured: true },
  { name: 'Grove St', x: 2495, y: -1678, color: '#34d399' },
  { name: 'LSIA', x: 1685, y: -2334, color: '#38bdf8' },
  { name: 'Santa Maria', x: 365, y: -1870, color: '#38bdf8' },
  { name: 'Vinewood', x: 1415, y: -810, color: '#fbbf24' },
  { name: 'San Fierro', x: -1980, y: 140, color: '#60a5fa' },
  { name: 'Las Venturas', x: 2024, y: 1343, color: '#c084fc' },
  { name: 'Чилиад', x: -2322, y: -1622, color: '#f8fafc' },
  { name: 'Зона 51', x: 213, y: 1910, color: '#fb7185' },
];

function clampMapPan(size) {
  const maxPan = ((igMapZoom - 1) * size) / 2;
  igMapPanX = Math.max(-maxPan, Math.min(maxPan, igMapPanX));
  igMapPanY = Math.max(-maxPan, Math.min(maxPan, igMapPanY));
}

function worldToMapPx(wx, wy, size) {
  const bx = ((wx + 3000) / 6000) * size;
  const by = ((3000 - wy) / 6000) * size;
  return {
    px: (bx - size / 2) * igMapZoom + size / 2 + igMapPanX,
    py: (by - size / 2) * igMapZoom + size / 2 + igMapPanY,
  };
}
function mapPxToWorld(px, py, size) {
  const bx = (px - size / 2 - igMapPanX) / igMapZoom + size / 2;
  const by = (py - size / 2 - igMapPanY) / igMapZoom + size / 2;
  return {
    wx: Math.max(-3000, Math.min(3000, Math.round((bx / size) * 6000 - 3000))),
    wy: Math.max(-3000, Math.min(3000, Math.round(3000 - (by / size) * 6000))),
  };
}

function renderSanAndreasMap() {
  if (!igMapCanvas) return;
  const ctx = igMapCanvas.getContext('2d');
  if (!ctx) return;
  const W = igMapCanvas.width;
  const H = igMapCanvas.height;
  clampMapPan(W);

  // Deep winter ocean background
  const ocean = ctx.createRadialGradient(W * 0.5, H * 0.5, 40, W * 0.5, H * 0.5, W * 0.65);
  ocean.addColorStop(0, '#0f2744');
  ocean.addColorStop(1, '#071324');
  ctx.fillStyle = ocean;
  ctx.fillRect(0, 0, W, H);

  // World coordinate grid
  ctx.strokeStyle = 'rgba(148, 163, 184, 0.11)';
  ctx.lineWidth = 1;
  for (let gx = -2000; gx <= 2000; gx += 1000) {
    const a = worldToMapPx(gx, 3000, W);
    const b = worldToMapPx(gx, -3000, W);
    ctx.beginPath(); ctx.moveTo(a.px, a.py); ctx.lineTo(b.px, b.py); ctx.stroke();
  }
  for (let gy = -2000; gy <= 2000; gy += 1000) {
    const a = worldToMapPx(-3000, gy, W);
    const b = worldToMapPx(3000, gy, W);
    ctx.beginPath(); ctx.moveTo(a.px, a.py); ctx.lineTo(b.px, b.py); ctx.stroke();
  }

  // Stylized snow-dusted San Andreas landmass regions
  const drawPoly = (pts, fill, stroke) => {
    ctx.beginPath();
    pts.forEach(([wx, wy], idx) => {
      const { px, py } = worldToMapPx(wx, wy, W);
      if (idx === 0) ctx.moveTo(px, py);
      else ctx.lineTo(px, py);
    });
    ctx.closePath();
    ctx.fillStyle = fill;
    ctx.fill();
    if (stroke) {
      ctx.strokeStyle = stroke;
      ctx.lineWidth = 1.5;
      ctx.stroke();
    }
  };

  drawPoly([
    [150, -2550], [2850, -2550], [2900, -1100], [2500, -150],
    [1200, 200], [100, -100], [-300, -900], [-100, -1900]
  ], 'rgba(219, 234, 254, 0.22)', 'rgba(186, 230, 253, 0.48)');

  drawPoly([
    [-2800, -2650], [-450, -2650], [-250, -1150], [-1450, -650], [-2750, -950]
  ], 'rgba(226, 232, 240, 0.26)', 'rgba(186, 230, 253, 0.48)');

  drawPoly([
    [-2850, -850], [-1500, -550], [-1250, 1200], [-2750, 1450]
  ], 'rgba(203, 213, 225, 0.24)', 'rgba(147, 197, 253, 0.50)');

  drawPoly([
    [-2650, 1600], [-950, 1300], [750, 500], [2750, 650],
    [2850, 2750], [650, 2800], [-1400, 2750], [-2650, 2450]
  ], 'rgba(224, 231, 255, 0.22)', 'rgba(196, 181, 253, 0.46)');

  // Main winter highway network
  const drawRoad = (pts, color = 'rgba(251, 191, 36, 0.38)', w = 2) => {
    ctx.beginPath();
    pts.forEach(([wx, wy], idx) => {
      const { px, py } = worldToMapPx(wx, wy, W);
      if (idx === 0) ctx.moveTo(px, py);
      else ctx.lineTo(px, py);
    });
    ctx.strokeStyle = color;
    ctx.lineWidth = w;
    ctx.stroke();
  };
  drawRoad([[1481, -1742], [2495, -1678], [2100, -100], [2024, 1343], [213, 1910], [-1980, 140], [-2322, -1622], [365, -1870], [1481, -1742]]);
  drawRoad([[1481, -1742], [1415, -810], [213, 1910]], 'rgba(148, 163, 184, 0.28)', 1.5);

  // Landmarks
  for (const lm of SA_MAP_LANDMARKS) {
    const { px, py } = worldToMapPx(lm.x, lm.y, W);
    if (lm.featured) {
      ctx.beginPath();
      ctx.arc(px, py, 11, 0, Math.PI * 2);
      ctx.fillStyle = 'rgba(253, 224, 71, 0.24)';
      ctx.fill();
    }
    ctx.beginPath();
    ctx.arc(px, py, lm.featured ? 5.5 : 4, 0, Math.PI * 2);
    ctx.fillStyle = lm.color;
    ctx.fill();
    ctx.strokeStyle = '#07090e';
    ctx.lineWidth = 1.5;
    ctx.stroke();

    ctx.font = lm.featured ? '700 12px -apple-system, sans-serif' : '600 11px -apple-system, sans-serif';
    ctx.fillStyle = lm.featured ? '#fef08a' : '#e2e8f0';
    ctx.fillText(lm.name, px + 8, py + 4);
  }

  // Last clicked waypoint
  if (igMapSelectedPt) {
    const { px, py } = worldToMapPx(igMapSelectedPt.wx, igMapSelectedPt.wy, W);
    ctx.beginPath();
    ctx.arc(px, py, 9, 0, Math.PI * 2);
    ctx.strokeStyle = '#fb7185';
    ctx.lineWidth = 2;
    ctx.stroke();
    ctx.beginPath();
    ctx.arc(px, py, 3.5, 0, Math.PI * 2);
    ctx.fillStyle = '#fb7185';
    ctx.fill();
  }

  // Live Player Position Arrow from C++ window.__playerTelemetry
  const tel = window.__playerTelemetry;
  if (tel && Number.isFinite(tel.x) && Number.isFinite(tel.y)) {
    const { px, py } = worldToMapPx(tel.x, tel.y, W);
    ctx.save();
    ctx.translate(px, py);
    ctx.rotate(-tel.heading);
    ctx.beginPath();
    ctx.arc(0, 0, 12, 0, Math.PI * 2);
    ctx.fillStyle = 'rgba(52, 211, 153, 0.22)';
    ctx.fill();
    ctx.beginPath();
    ctx.moveTo(0, -9);
    ctx.lineTo(6.5, 7);
    ctx.lineTo(0, 3.5);
    ctx.lineTo(-6.5, 7);
    ctx.closePath();
    ctx.fillStyle = '#34d399';
    ctx.fill();
    ctx.strokeStyle = '#052e16';
    ctx.lineWidth = 1.6;
    ctx.stroke();
    ctx.restore();

    // Live telemetry badge top-left
    ctx.fillStyle = 'rgba(7, 11, 20, 0.78)';
    ctx.fillRect(10, 10, 205, 26);
    ctx.strokeStyle = 'rgba(52, 211, 153, 0.45)';
    ctx.lineWidth = 1;
    ctx.strokeRect(10, 10, 205, 26);
    ctx.font = '700 11px ui-monospace, monospace';
    ctx.fillStyle = '#86efac';
    ctx.fillText(`X:${Math.round(tel.x)} Y:${Math.round(tel.y)} • ${tel.speedKmh} км/ч`, 18, 27);
  }
}

document.getElementById('ig-map-zoom-in')?.addEventListener('click', () => {
  igMapZoom = Math.min(4.0, +(igMapZoom * 1.35).toFixed(2));
  renderSanAndreasMap();
});
document.getElementById('ig-map-zoom-out')?.addEventListener('click', () => {
  igMapZoom = Math.max(1.0, +(igMapZoom / 1.35).toFixed(2));
  renderSanAndreasMap();
});
document.getElementById('ig-map-center-me')?.addEventListener('click', () => {
  const tel = window.__playerTelemetry;
  if (tel && igMapCanvas) {
    igMapZoom = Math.max(2.0, igMapZoom);
    const W = igMapCanvas.width;
    const bx = ((tel.x + 3000) / 6000) * W;
    const by = ((3000 - tel.y) / 6000) * W;
    igMapPanX = -(bx - W / 2) * igMapZoom;
    igMapPanY = -(by - W / 2) * igMapZoom;
    renderSanAndreasMap();
  }
});

igMapCanvas?.addEventListener('wheel', (e) => {
  e.preventDefault();
  igMapZoom = Math.max(1.0, Math.min(4.0, igMapZoom * (e.deltaY < 0 ? 1.18 : 0.85)));
  renderSanAndreasMap();
}, { passive: false });

igMapCanvas?.addEventListener('pointerdown', (e) => {
  igMapDrag = { x: e.clientX, y: e.clientY, panX: igMapPanX, panY: igMapPanY };
  igMapDragged = false;
});
window.addEventListener('pointermove', (e) => {
  if (!igMapDrag || !igMapCanvas) return;
  const dx = e.clientX - igMapDrag.x;
  const dy = e.clientY - igMapDrag.y;
  if (Math.abs(dx) > 4 || Math.abs(dy) > 4) igMapDragged = true;
  if (igMapDragged && igMapZoom > 1.01) {
    const rect = igMapCanvas.getBoundingClientRect();
    const scale = igMapCanvas.width / Math.max(1, rect.width);
    igMapPanX = igMapDrag.panX + dx * scale;
    igMapPanY = igMapDrag.panY + dy * scale;
    renderSanAndreasMap();
  }
});
window.addEventListener('pointerup', () => { igMapDrag = null; });

igMapCanvas?.addEventListener('mousemove', (e) => {
  const rect = igMapCanvas.getBoundingClientRect();
  const sx = ((e.clientX - rect.left) / rect.width) * igMapCanvas.width;
  const sy = ((e.clientY - rect.top) / rect.height) * igMapCanvas.height;
  const { wx, wy } = mapPxToWorld(sx, sy, igMapCanvas.width);
  const isSandbox = Boolean(window.__sampStatus?.enabled && String(window.__sampStatus?.host || '').includes('sa.lakomoor.com'));
  if (igMapCoords) {
    igMapCoords.textContent = `X ${wx}, Y ${wy} — клик: ${isSandbox ? 'телепорт в точку' : 'установить GPS-метку'}`;
  }
});

igMapCanvas?.addEventListener('click', (e) => {
  if (igMapDragged) return;
  const rect = igMapCanvas.getBoundingClientRect();
  const sx = ((e.clientX - rect.left) / rect.width) * igMapCanvas.width;
  const sy = ((e.clientY - rect.top) / rect.height) * igMapCanvas.height;
  const { wx, wy } = mapPxToWorld(sx, sy, igMapCanvas.width);
  igMapSelectedPt = { wx, wy };
  renderSanAndreasMap();
  const mod = window.__gtasaModule;
  try { mod?.ccall?.('Samp_WebSetWaypoint', null, ['number', 'number'], [wx, wy]); } catch {}
  const isSandbox = Boolean(window.__sampStatus?.enabled && String(window.__sampStatus?.host || '').includes('sa.lakomoor.com'));
  if (trainerClickTpEnabled) {
    try { mod?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [1, wx, wy, 25]); } catch {}
    showUiToast(`⚡ Click-TP: X ${wx}, Y ${wy}`, 2000, 'info');
  } else if (isSandbox) {
    sendIngameSampCmd(`/tpc ${wx} ${wy} 25`);
    showUiToast(`Телепорт на карту: X ${wx}, Y ${wy}`, 2200, 'info');
  } else {
    showUiToast(`GPS-метка установлена: X ${wx}, Y ${wy}`, 2200, 'info');
  }
});

// ---- Back to the Future (BTTF) Time Machine & SA-MP Trainer (s0beit-style) ----
const BTTF_ERA_LABELS = {
  1955: 'NOV 05 1955',
  1985: 'OCT 26 1985',
  2015: 'OCT 21 2015',
  2027: 'DEC 31 2027',
};
let trainerFlagsMask = 0;
let trainerClickTpEnabled = false;
let bttfDestEra = 2015;
let bttfPresEra = 2027;
let bttfLastEra = 1985;
let skyGfxMode = 0;

const bttfHudEl = document.getElementById('bttf-hud');
const bttfFlashEl = document.getElementById('bttf-flash');
const bttfValDest = document.getElementById('bttf-val-dest');
const bttfValPres = document.getElementById('bttf-val-pres');
const bttfValLast = document.getElementById('bttf-val-last');
const bttfMphVal = document.getElementById('bttf-mph-val');
const bttfMphBox = document.getElementById('bttf-mph-box');
const btnBttfHover = document.getElementById('btn-bttf-hover');
const bttfHudHover = document.getElementById('bttf-hud-hover');
const modBttfOn = document.getElementById('mod-bttf-on');

function syncTrainerToWasm() {
  try {
    window.__gtasaModule?.ccall?.('Samp_WebSetTrainerFlags', null, ['number'], [trainerFlagsMask]);
    window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [7, bttfDestEra, 0, 0]);
    window.__gtasaModule?.ccall?.('Samp_WebSetSkyGfxMode', null, ['number'], [skyGfxMode]);
  } catch {}
  const bttfActive = Boolean(trainerFlagsMask & 2048);
  const hoverActive = Boolean(trainerFlagsMask & 4096);
  const ironManActive = Boolean(trainerFlagsMask & 8192);
  if (bttfHudEl) bttfHudEl.classList.toggle('visible', bttfActive && engineStarted && !launcherOpen);
  const jarvisEl = document.getElementById('jarvis-hud');
  if (jarvisEl) jarvisEl.classList.toggle('visible', ironManActive && engineStarted && !launcherOpen);
  if (modBttfOn) modBttfOn.checked = bttfActive;
  if (btnBttfHover) btnBttfHover.textContent = `🛸 Hover Mode (Полёт): ${hoverActive ? 'ВКЛ' : 'ВЫКЛ'}`;
  if (bttfHudHover) bttfHudHover.classList.toggle('active', hoverActive);
}

function setBttfDestEra(era) {
  bttfDestEra = era;
  if (bttfValDest) bttfValDest.textContent = BTTF_ERA_LABELS[era] || String(era);
  document.querySelectorAll('.bttf-era-btn').forEach((b) => {
    b.classList.toggle('active', Number(b.getAttribute('data-bttf-era')) === era);
  });
  syncTrainerToWasm();
}

function toggleBttfHoverMode() {
  trainerFlagsMask ^= 4096;
  syncTrainerToWasm();
  showUiToast((trainerFlagsMask & 4096) ? '🛸 BTTF Hover Mode ВКЛ (Space/Shift — высота)' : '🛸 BTTF Hover Mode ВЫКЛ', 2000, 'info');
}

function playBttfJumpSound() {
  try {
    const AudioCtx = window.AudioContext || window.webkitAudioContext;
    if (!AudioCtx) return;
    const ctx = window.__gtasaAudioCtx || new AudioCtx();
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();
    osc.type = 'sawtooth';
    osc.frequency.setValueAtTime(140, ctx.currentTime);
    osc.frequency.exponentialRampToValueAtTime(1280, ctx.currentTime + 0.35);
    osc.frequency.exponentialRampToValueAtTime(70, ctx.currentTime + 0.85);
    gain.gain.setValueAtTime(0.18, ctx.currentTime);
    gain.gain.exponentialRampToValueAtTime(0.001, ctx.currentTime + 0.85);
    osc.connect(gain);
    gain.connect(ctx.destination);
    osc.start();
    osc.stop(ctx.currentTime + 0.86);
  } catch {}
}

window.__onBttfTimeJump = (epoch) => {
  bttfLastEra = bttfPresEra;
  bttfPresEra = epoch;
  if (bttfValLast) bttfValLast.textContent = BTTF_ERA_LABELS[bttfLastEra] || String(bttfLastEra);
  if (bttfValPres) bttfValPres.textContent = BTTF_ERA_LABELS[bttfPresEra] || String(bttfPresEra);
  if (bttfFlashEl) {
    bttfFlashEl.classList.add('bang');
    setTimeout(() => bttfFlashEl.classList.remove('bang'), 180);
  }
  playBttfJumpSound();
  showUiToast(`⚡ 88 MPH! Прыжок во времени → ${BTTF_ERA_LABELS[epoch] || epoch}!`, 3200, 'success');
};

modBttfOn?.addEventListener('change', () => {
  if (modBttfOn.checked) trainerFlagsMask |= 2048;
  else trainerFlagsMask &= ~(2048 | 4096);
  syncTrainerToWasm();
  showUiToast(modBttfOn.checked ? '⚡ Мод Back to the Future ВКЛ! Разгонитесь до 88 MPH!' : 'Мод BTTF выключен', 2400, 'info');
});
document.querySelectorAll('.bttf-era-btn').forEach((btn) => {
  btn.addEventListener('click', () => setBttfDestEra(Number(btn.getAttribute('data-bttf-era')) || 2015));
});
document.getElementById('bttf-led-dest')?.addEventListener('click', () => {
  const eras = [1955, 1985, 2015, 2027];
  const next = eras[(eras.indexOf(bttfDestEra) + 1) % eras.length];
  setBttfDestEra(next);
});
document.getElementById('btn-bttf-spawn')?.addEventListener('click', () => {
  trainerFlagsMask |= 2048;
  syncTrainerToWasm();
  sendIngameSampCmd('/bttf');
  closeIngameMenu();
});
const triggerTurbo88 = () => {
  trainerFlagsMask |= 2048;
  syncTrainerToWasm();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [5, 0, 0, 0]); } catch {}
  showUiToast('⚡ Flux Capacitor: разгон до 88 MPH!', 1800, 'info');
};
document.getElementById('btn-bttf-turbo88')?.addEventListener('click', () => { closeIngameMenu(); triggerTurbo88(); });
document.getElementById('bttf-hud-88')?.addEventListener('click', triggerTurbo88);
document.getElementById('btn-bttf-jumpnow')?.addEventListener('click', () => {
  trainerFlagsMask |= 2048;
  syncTrainerToWasm();
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [6, bttfDestEra, 0, 0]); } catch {}
});
btnBttfHover?.addEventListener('click', toggleBttfHoverMode);
bttfHudHover?.addEventListener('click', toggleBttfHoverMode);

document.querySelectorAll('[data-tr-bit]').forEach((cb) => {
  cb.addEventListener('change', () => {
    const bit = Number(cb.getAttribute('data-tr-bit')) || 0;
    if (cb.checked) trainerFlagsMask |= bit;
    else trainerFlagsMask &= ~bit;
    // Keep both ESC Mods tab and floating s0beit menu checkboxes synced
    document.querySelectorAll(`[data-tr-bit="${bit}"]`).forEach((el) => {
      if (el !== cb) el.checked = cb.checked;
    });
    syncTrainerToWasm();
  });
});

// ---- Authentic ananay/mod-s0beit-sa v4.3.1.2 dumb_menu.cpp & renderHandler() ----
const s0beitMenu = document.getElementById('s0beit-menu');
const s0beitHud = document.getElementById('s0beit-hud');
const s0Breadcrumb = document.getElementById('s0-breadcrumb');
const s0ListEl = document.getElementById('s0-list');
let s0beitOpen = false;
let s0beitHudEnabled = false;
let s0beitLbBarsEnabled = true;
let s0beitPanic = false;
let s0SavedPos = null;

// Authentic s0beit adjustable state
const s0State = {
  gravity: 0.0080,
  gameSpeed: 100,
  vehColor1: 0,
  vehColor2: 0,
  skinId: 0,
  freezeWeather: -1,
  snowPct: 0,
};

function s0bAction(aid, p1 = 0, p2 = 0, p3 = 0) {
  try {
    window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [aid, p1, p2, p3]);
  } catch {}
}

function toggleS0beitBit(bit, label) {
  if (trainerFlagsMask & bit) trainerFlagsMask &= ~bit;
  else trainerFlagsMask |= bit;
  document.querySelectorAll(`[data-tr-bit="${bit}"]`).forEach((cb) => {
    cb.checked = Boolean(trainerFlagsMask & bit);
  });
  syncTrainerToWasm();
  if (s0beitOpen) renderS0beitMenu();
  if (label) {
    const on = Boolean(trainerFlagsMask & bit);
    showUiToast(`m0d_s0beit_sa: ${label} ${on ? 'ON' : 'OFF'}`, 1200, on ? 'success' : 'info');
  }
}

function s0bSpawnVehicle(id, name) {
  if (window.__sampStatus?.enabled && String(window.__sampStatus?.host || '').includes('sa.lakomoor.com')) {
    sendIngameSampCmd(`/v ${id}`);
  } else {
    s0bAction(12, id, 0, 0);
  }
  showUiToast(`m0d_s0beit_sa: Spawned ${name} (#${id})`, 1500, 'success');
}

function s0bGiveWeapon(wid, name) {
  s0bAction(13, wid, 9999, 0);
  showUiToast(`m0d_s0beit_sa: Weapon ${name}`, 1400, 'success');
}

function s0bTeleport(x, y, z, name) {
  s0bAction(1, x, y, z);
  showUiToast(`m0d_s0beit_sa: TP → ${name}`, 1500, 'info');
}

// Exact ananay/mod-s0beit-sa dumb_menu.cpp hierarchical menu definition
const S0_MENUS = {
  main: {
    title: 'm0d_s0beit_sa v4.3.1.2',
    parent: null,
    items: [
      { sep: true, label: 'GTA' },
      { label: 'Cheats', sub: 'cheats' },
      { label: 'Weapons', sub: 'weapons' },
      { label: 'Vehicles', sub: 'vehicles' },
      { label: 'Teleports', sub: 'teleports' },
      { label: 'Skin Changer (Story)', sub: 'skins' },
      { label: 'Misc.', sub: 'misc' },
      { sep: true, label: 'BTTF & Mods' },
      { label: 'BTTF Time Machine (88 MPH)', bit: 2048 },
      { label: 'BTTF Hover Mode [H]', bit: 4096 },
      { label: 'BTTF Turbo → 88 MPH', run: () => { s0bAction(5, 0, 0, 0); showUiToast('⚡ 88 MPH Turbo!', 1400, 'info'); } },
      { label: 'Iron Man + J.A.R.V.I.S.', bit: 8192 },
      { label: 'Grappling Hook [G]', bit: 16384 },
      { label: 'Gravity Gun (Lift Car)', bit: 32768 },
      { label: 'First Person View', bit: 1024 },
      { label: 'CamHunt FreeCam', bit: 65536 },
    ],
  },
  cheats: {
    title: 'Cheats',
    parent: 'main',
    items: [
      { label: 'Vehicle upgrades', sub: 'veh_mods' },
      { label: 'Money', sub: 'money' },
      { label: 'Invulnerable', sub: 'invuln' },
      { label: 'Restore health', run: () => { s0bAction(14, 6, 0, 0); showUiToast('Health restored (100)', 1200, 'success'); } },
      { label: 'Restore armor', run: () => { s0bAction(14, 7, 0, 0); showUiToast('Armor restored (100)', 1200, 'success'); } },
      { label: 'Freeze weather', sub: 'weather' },
      { label: 'Freeze time', sub: 'time' },
      {
        label: () => `Gravity: ${s0State.gravity.toFixed(4)}`,
        step: (dir) => {
          s0State.gravity = Math.max(0, Math.min(0.03, +(s0State.gravity + dir * 0.001).toFixed(4)));
          s0bAction(15, s0State.gravity, 0, 0);
        },
        run: () => {
          s0State.gravity = 0.0080;
          s0bAction(15, 0.0080, 0, 0);
          showUiToast('Gravity reset to 0.0080', 1200, 'info');
        },
        enabled: () => Math.abs(s0State.gravity - 0.0080) > 0.0001,
      },
      {
        label: () => `Game speed: ${s0State.gameSpeed}%`,
        step: (dir) => {
          s0State.gameSpeed = Math.max(20, Math.min(250, s0State.gameSpeed + dir * 10));
          s0bAction(16, s0State.gameSpeed / 100, 0, 0);
        },
        run: () => {
          s0State.gameSpeed = 100;
          s0bAction(16, 1.0, 0, 0);
          showUiToast('Game speed reset to 100%', 1200, 'info');
        },
        enabled: () => s0State.gameSpeed !== 100,
      },
      { label: 'Airbreak [RShift]', bit: 2 },
      { label: 'Vehicle Fly', bit: 4 },
      { label: 'SpiderWheels [Num5]', bit: 1048576 },
      { label: 'SpeedHack (Turbo)', bit: 8 },
      { label: 'Super Jump + Inf. Sprint', bit: 64 },
      { label: 'Drift Handling Boost', bit: 512 },
      { label: 'Freeze nearby vehicles', bit: 2097152 },
      { label: 'Go to nearest empty car', run: () => { s0bAction(19, 0, 0, 0); showUiToast('Warped to nearest empty car', 1300, 'info'); } },
      { label: 'Give Jetpack', run: () => { s0bAction(14, 4, 0, 0); showUiToast('Jetpack equipped!', 1300, 'success'); } },
      { label: 'Suicide', run: () => { s0bAction(14, 8, 0, 0); } },
    ],
  },
  invuln: {
    title: 'Invulnerable',
    parent: 'cheats',
    items: [
      { label: 'Actor & Vehicle Invulnerability [Ins]', bit: 1 },
      { label: 'Auto-Repair Vehicle', bit: 128 },
      { label: 'No Bike Fall', bit: 32 },
      { label: 'Never Wanted (0 Stars)', bit: 131072 },
      { label: 'Clear Wanted Level Now', run: () => { s0bAction(14, 2, 0, 0); showUiToast('Wanted level cleared', 1200, 'success'); } },
      { label: 'Set 6 Wanted Stars', run: () => { s0bAction(14, 3, 0, 0); showUiToast('6 Stars Wanted!', 1200, 'warn'); } },
    ],
  },
  money: {
    title: 'Money',
    parent: 'cheats',
    items: [
      { label: 'Auto-Money Generator', bit: 4194304 },
      { label: 'Give $500', run: () => { s0bAction(14, 5, 500, 0); showUiToast('+$500', 1100, 'success'); } },
      { label: 'Give $1,000', run: () => { s0bAction(14, 5, 1000, 0); showUiToast('+$1,000', 1100, 'success'); } },
      { label: 'Give $5,000', run: () => { s0bAction(14, 5, 5000, 0); showUiToast('+$5,000', 1100, 'success'); } },
      { label: 'Give $10,000', run: () => { s0bAction(14, 5, 10000, 0); showUiToast('+$10,000', 1100, 'success'); } },
      { label: 'Give $100,000', run: () => { s0bAction(14, 1, 0, 0); showUiToast('+$100,000', 1100, 'success'); } },
      { label: 'Give $99,999,999', run: () => { s0bAction(14, 5, 99999999, 0); showUiToast('+$99,999,999', 1200, 'success'); } },
    ],
  },
  veh_mods: {
    title: 'Vehicle upgrades',
    parent: 'cheats',
    items: [
      {
        label: () => `Color 1: ${s0State.vehColor1}`,
        step: (dir) => {
          s0State.vehColor1 = (s0State.vehColor1 + dir + 127) % 127;
          s0bAction(17, s0State.vehColor1, s0State.vehColor2, 0);
        },
        run: () => { s0bAction(17, s0State.vehColor1, s0State.vehColor2, 0); },
      },
      {
        label: () => `Color 2: ${s0State.vehColor2}`,
        step: (dir) => {
          s0State.vehColor2 = (s0State.vehColor2 + dir + 127) % 127;
          s0bAction(17, s0State.vehColor1, s0State.vehColor2, 0);
        },
        run: () => { s0bAction(17, s0State.vehColor1, s0State.vehColor2, 0); },
      },
      { label: 'Unflip & Repair [Delete]', run: () => { s0bAction(4, 0, 0, 0); showUiToast('Vehicle Unflipped & Repaired', 1200, 'success'); } },
      { label: 'Vehicle Hop', run: () => { s0bAction(3, 0, 0, 0); } },
      { label: 'Instant Brake (Stop Dead)', run: () => { s0bAction(18, 0, 0, 0); } },
    ],
  },
  weather: {
    title: 'Freeze weather',
    parent: 'cheats',
    items: [
      { label: 'Disable weather freeze', enabled: () => s0State.freezeWeather === -1, run: () => { s0State.freezeWeather = -1; s0bAction(21, -1, 0, 0); } },
      { label: 'Extra Sunny LA (0)', enabled: () => s0State.freezeWeather === 0, run: () => { s0State.freezeWeather = 0; s0bAction(21, 0, 0, 0); } },
      { label: 'Sunny LA (1)', enabled: () => s0State.freezeWeather === 1, run: () => { s0State.freezeWeather = 1; s0bAction(21, 1, 0, 0); } },
      { label: 'Cloudy LA (4)', enabled: () => s0State.freezeWeather === 4, run: () => { s0State.freezeWeather = 4; s0bAction(21, 4, 0, 0); } },
      { label: 'Rainy / Storm (8)', enabled: () => s0State.freezeWeather === 8, run: () => { s0State.freezeWeather = 8; s0bAction(21, 8, 0, 0); } },
      { label: 'Foggy SF (9)', enabled: () => s0State.freezeWeather === 9, run: () => { s0State.freezeWeather = 9; s0bAction(21, 9, 0, 0); } },
      { label: 'Dull / Overcast (12)', enabled: () => s0State.freezeWeather === 12, run: () => { s0State.freezeWeather = 12; s0bAction(21, 12, 0, 0); } },
      { label: 'Sandstorm (19)', enabled: () => s0State.freezeWeather === 19, run: () => { s0State.freezeWeather = 19; s0bAction(21, 19, 0, 0); } },
    ],
  },
  time: {
    title: 'Freeze time',
    parent: 'cheats',
    items: [
      { label: 'Freeze Clock Toggle', bit: 524288 },
      { label: '00:00 Midnight', run: () => s0bAction(11, 0, -1, 0) },
      { label: '06:00 Sunrise', run: () => s0bAction(11, 6, -1, 0) },
      { label: '12:00 Noon', run: () => s0bAction(11, 12, -1, 0) },
      { label: '18:00 Sunset', run: () => s0bAction(11, 18, -1, 0) },
      { label: '21:00 Night', run: () => s0bAction(11, 21, -1, 0) },
    ],
  },
  weapons: {
    title: 'Weapons',
    parent: 'main',
    items: [
      { label: 'Infinite Ammo / No Reload', bit: 16 },
      { sep: true, label: 'Weapon List (9999 ammo)' },
      ...[
        [1, 'Brass Knuckles'], [8, 'Katana'], [9, 'Chainsaw'],
        [22, 'Colt 45 (9mm)'], [23, 'Silenced 9mm'], [24, 'Desert Eagle'],
        [25, 'Shotgun'], [26, 'Sawn-Off Shotgun'], [27, 'Combat Shotgun'],
        [28, 'Micro SMG'], [29, 'MP5'], [32, 'Tec-9'],
        [30, 'AK-47'], [31, 'M4 Carbine'], [33, 'Country Rifle'], [34, 'Sniper Rifle'],
        [35, 'RPG Launcher'], [36, 'HS Rocket'], [37, 'Flamethrower'], [38, 'Minigun'],
        [16, 'Grenade'], [39, 'Satchel Charge'], [46, 'Parachute'],
      ].map(([wid, name]) => ({ label: `${name} (#${wid})`, run: () => s0bGiveWeapon(wid, name) })),
    ],
  },
  vehicles: {
    title: 'Vehicles',
    parent: 'main',
    items: [
      { label: 'Sports & Super', sub: 'veh_sports' },
      { label: 'Motorcycles & Bikes', sub: 'veh_bikes' },
      { label: 'Off-Road & Muscle', sub: 'veh_offroad' },
      { label: 'Helicopters & Planes', sub: 'veh_air' },
      { label: 'Military & Emergency', sub: 'veh_mil' },
      { label: 'Boats & Hovercraft', sub: 'veh_boats' },
    ],
  },
  veh_sports: {
    title: 'Sports & Super',
    parent: 'vehicles',
    items: [
      [411, 'Infernus'], [451, 'Turismo'], [541, 'Bullet'], [415, 'Cheetah'],
      [429, 'Banshee'], [506, 'Super GT'], [560, 'Sultan'], [562, 'Elegy'],
      [559, 'Jester'], [558, 'Uranus'], [402, 'Buffalo'], [477, 'ZR-350'],
    ].map(([id, n]) => ({ label: `${n} (${id})`, run: () => s0bSpawnVehicle(id, n) })),
  },
  veh_bikes: {
    title: 'Motorcycles & Bikes',
    parent: 'vehicles',
    items: [
      [522, 'NRG-500'], [521, 'FCR-900'], [461, 'PCJ-600'], [468, 'Sanchez'],
      [463, 'Freeway'], [586, 'Wayfarer'], [471, 'Quadbike'], [481, 'BMX'], [510, 'Mountain Bike'],
    ].map(([id, n]) => ({ label: `${n} (${id})`, run: () => s0bSpawnVehicle(id, n) })),
  },
  veh_offroad: {
    title: 'Off-Road & Muscle',
    parent: 'vehicles',
    items: [
      [444, 'Monster'], [556, 'Monster A'], [495, 'Sandking'], [568, 'Bandito'],
      [424, 'BF Injection'], [475, 'Sabre'], [534, 'Remington'], [567, 'Savanna'], [536, 'Blade'],
    ].map(([id, n]) => ({ label: `${n} (${id})`, run: () => s0bSpawnVehicle(id, n) })),
  },
  veh_air: {
    title: 'Helicopters & Planes',
    parent: 'vehicles',
    items: [
      [520, 'Hydra Jet'], [425, 'Hunter'], [487, 'Maverick'], [447, 'Seasparrow'],
      [513, 'Stuntplane'], [519, 'Shamal'], [577, 'AT-400'], [592, 'Andromada'], [460, 'Skimmer'],
    ].map(([id, n]) => ({ label: `${n} (${id})`, run: () => s0bSpawnVehicle(id, n) })),
  },
  veh_mil: {
    title: 'Military & Emergency',
    parent: 'vehicles',
    items: [
      [432, 'Rhino Tank'], [470, 'Patriot'], [433, 'Barracks'], [596, 'Police LS'],
      [599, 'Police Ranger'], [490, 'FBI Rancher'], [528, 'FBI Truck'], [601, 'S.W.A.T.'], [416, 'Ambulance'],
    ].map(([id, n]) => ({ label: `${n} (${id})`, run: () => s0bSpawnVehicle(id, n) })),
  },
  veh_boats: {
    title: 'Boats & Hovercraft',
    parent: 'vehicles',
    items: [
      [539, 'Vortex Hovercraft'], [452, 'Speeder'], [493, 'Jetmax'], [446, 'Squalo'], [473, 'Dinghy'],
    ].map(([id, n]) => ({ label: `${n} (${id})`, run: () => s0bSpawnVehicle(id, n) })),
  },
  teleports: {
    title: 'Teleports',
    parent: 'main',
    items: [
      {
        label: 'Save current position',
        run: () => {
          const tel = window.__playerTelemetry;
          if (tel) {
            s0SavedPos = { x: tel.x, y: tel.y, z: tel.z };
            showUiToast(`Pos saved (${tel.x.toFixed(1)}, ${tel.y.toFixed(1)}, ${tel.z.toFixed(1)})`, 1600, 'success');
          }
        },
      },
      {
        label: 'Load saved position',
        run: () => {
          if (!s0SavedPos) { showUiToast('No saved position yet!', 1400, 'warn'); return; }
          s0bTeleport(s0SavedPos.x, s0SavedPos.y, s0SavedPos.z, 'Saved Pos');
        },
      },
      { label: 'FastWarp +16m forward', run: () => { s0bAction(2, 0, 0, 0); showUiToast('FastWarp +16m', 1100, 'info'); } },
      {
        label: 'Click-TP on ESC Map',
        enabled: () => trainerClickTpEnabled,
        run: () => {
          trainerClickTpEnabled = !trainerClickTpEnabled;
          const b = document.getElementById('btn-tr-clicktp');
          if (b) {
            b.textContent = trainerClickTpEnabled ? '📍 Click-TP по карте: ВКЛ' : '📍 Click-TP по карте: ВЫКЛ';
            b.classList.toggle('ny-chip', trainerClickTpEnabled);
          }
        },
      },
      { sep: true, label: 'mod_sa.ini Static Teleports' },
      ...[
        ['Grove Street (Home)', 2495.0, -1678.0, 14.0],
        ['Pershing Square (New Year Tree)', 1481.0, -1750.0, 15.5],
        ['Los Santos Airport', 1685.0, -2334.0, 14.0],
        ['Santa Maria Beach', 365.0, -1870.0, 8.0],
        ['Transfender Doherty (SF)', -1935.77, 228.79, 34.16],
        ['Wheel Archangels (SF)', -2707.48, 218.65, 4.93],
        ['LowRider Garage Willowfield', 2645.61, -2029.15, 14.28],
        ['San Fierro Airport', -1648.0, -280.0, 15.0],
        ['Las Venturas Strip', 2024.0, 1343.0, 12.0],
        ['Mount Chiliad Summit', -2322.0, -1622.0, 485.0],
        ['Area 69 (Military Base)', 213.0, 1910.0, 18.0],
        ['Verdant Meadows Garage', 403.58, 2486.33, 17.23],
        ["Pay 'n' Spray Idlewood", 2078.44, -1831.44, 14.13],
        ["Pay 'n' Spray Temple", 1025.08, -1037.28, 32.28],
      ].map(([name, x, y, z]) => ({ label: name, run: () => s0bTeleport(x, y, z, name) })),
    ],
  },
  skins: {
    title: 'Skin Changer (Story)',
    parent: 'main',
    items: [
      {
        label: () => `Custom Skin ID: ${s0State.skinId}`,
        step: (dir) => { s0State.skinId = (s0State.skinId + dir + 300) % 300; },
        run: () => { s0bAction(20, s0State.skinId, 0, 0); showUiToast(`Skin changed → #${s0State.skinId}`, 1400, 'success'); },
      },
      { sep: true, label: 'Popular Skins' },
      ...[
        [0, 'CJ (Default)'], [270, 'Sweet'], [271, 'Ryder'], [269, 'Big Smoke'],
        [292, 'Cesar Vialpando'], [294, 'Woozie'], [265, 'Officer Tenpenny'],
        [102, 'Ballas'], [105, 'Grove Street'], [108, 'Vagos'],
        [280, 'LSPD Cop'], [285, 'S.W.A.T.'], [287, 'Army'], [82, 'Elvis'], [264, 'Clown'],
      ].map(([id, name]) => ({
        label: `${name} (#${id})`,
        run: () => { s0State.skinId = id; s0bAction(20, id, 0, 0); showUiToast(`Skin → ${name} (#${id})`, 1400, 'success'); },
      })),
    ],
  },
  misc: {
    title: 'Misc.',
    parent: 'main',
    items: [
      {
        label: 'Draw bottom HUD bar',
        enabled: () => s0beitHudEnabled,
        run: () => { s0beitHudEnabled = !s0beitHudEnabled; updateS0beitHudVisibility(); },
      },
      {
        label: 'Left-bottom HP/Armor bars',
        enabled: () => s0beitLbBarsEnabled,
        run: () => { s0beitLbBarsEnabled = !s0beitLbBarsEnabled; updateS0beitHudVisibility(); },
      },
      {
        label: 'Panic Mode [F12]',
        enabled: () => s0beitPanic,
        run: () => toggleS0beitPanic(),
      },
      {
        label: () => `Winter Snow Shader: ${s0State.snowPct}%`,
        step: (dir) => {
          s0State.snowPct = Math.max(0, Math.min(100, s0State.snowPct + dir * 10));
          try { window.__gtasaModule?.ccall?.('Samp_WebSetSnowMode', null, ['number'], [s0State.snowPct]); } catch {}
        },
        run: () => {
          s0State.snowPct = s0State.snowPct > 0 ? 0 : 75;
          try { window.__gtasaModule?.ccall?.('Samp_WebSetSnowMode', null, ['number'], [s0State.snowPct]); } catch {}
        },
        enabled: () => s0State.snowPct > 0,
      },
      { label: 'SkyGFX Color Preset', sub: 'skygfx' },
    ],
  },
  skygfx: {
    title: 'SkyGFX Color Preset',
    parent: 'misc',
    items: [
      [0, 'Default PC'], [5, 'Remastered HDR'], [1, 'PS2 Warm Sunset'],
      [6, 'GTA IV Liberty'], [2, '1955 Retro Sepia'],
      [3, '2015 Cyberpunk Neon'], [4, 'Winter Frost'],
    ].map(([m, name]) => ({
      label: name,
      enabled: () => skyGfxMode === m,
      run: () => {
        skyGfxMode = m;
        syncTrainerToWasm();
        showUiToast(`SkyGFX: ${name}`, 1400, 'info');
      },
    })),
  },
};

let s0CurrentMenuId = 'main';
const s0MenuPos = {}; // remembers cursor index per submenu just like dumb_menu.cpp

function getS0MenuPos(menuId) {
  const m = S0_MENUS[menuId];
  if (!m) return 0;
  let pos = s0MenuPos[menuId] ?? 0;
  if (pos < 0 || pos >= m.items.length || m.items[pos]?.sep) {
    pos = m.items.findIndex((it) => !it.sep);
    if (pos < 0) pos = 0;
  }
  s0MenuPos[menuId] = pos;
  return pos;
}

function getS0Breadcrumb(menuId) {
  const chain = [];
  let cur = menuId;
  while (cur && S0_MENUS[cur]) {
    chain.unshift(S0_MENUS[cur].title);
    cur = S0_MENUS[cur].parent;
  }
  return chain.join(' > ');
}

function renderS0beitMenu() {
  if (!s0ListEl || !s0Breadcrumb) return;
  const menu = S0_MENUS[s0CurrentMenuId];
  if (!menu) return;
  const pos = getS0MenuPos(s0CurrentMenuId);
  s0Breadcrumb.textContent = getS0Breadcrumb(s0CurrentMenuId);
  const backBtn = document.getElementById('s0-btn-back');
  if (backBtn) backBtn.style.display = menu.parent ? '' : 'none';

  s0ListEl.innerHTML = '';
  menu.items.forEach((item, idx) => {
    const row = document.createElement('div');
    row.className = 's0-row';
    if (item.sep) {
      row.classList.add('sep');
      row.innerHTML = `<span>${item.label}</span>`;
      s0ListEl.appendChild(row);
      return;
    }
    const isEnabled = item.bit ? Boolean(trainerFlagsMask & item.bit) : (typeof item.enabled === 'function' ? item.enabled() : false);
    if (idx === pos) row.classList.add('selected');
    if (isEnabled) row.classList.add('enabled');

    const labelText = typeof item.label === 'function' ? item.label() : item.label;
    const left = document.createElement('span');
    left.textContent = labelText;
    row.appendChild(left);

    const right = document.createElement('span');
    right.className = 's0-row-right';
    if (item.sub) {
      right.textContent = '»';
    } else if (item.step) {
      const btnDec = document.createElement('button');
      btnDec.type = 'button';
      btnDec.className = 's0-step-btn';
      btnDec.textContent = '-';
      btnDec.addEventListener('click', (ev) => {
        ev.stopPropagation();
        s0MenuPos[s0CurrentMenuId] = idx;
        item.step(-1);
        renderS0beitMenu();
      });
      const btnInc = document.createElement('button');
      btnInc.type = 'button';
      btnInc.className = 's0-step-btn';
      btnInc.textContent = '+';
      btnInc.addEventListener('click', (ev) => {
        ev.stopPropagation();
        s0MenuPos[s0CurrentMenuId] = idx;
        item.step(1);
        renderS0beitMenu();
      });
      right.appendChild(btnDec);
      right.appendChild(btnInc);
    } else if (item.bit || typeof item.enabled === 'function') {
      right.textContent = isEnabled ? 'ON' : '';
    }
    row.appendChild(right);

    row.addEventListener('mouseenter', () => {
      if (s0MenuPos[s0CurrentMenuId] !== idx) {
        s0MenuPos[s0CurrentMenuId] = idx;
        s0ListEl.querySelectorAll('.s0-row.selected').forEach((r) => r.classList.remove('selected'));
        row.classList.add('selected');
      }
    });
    row.addEventListener('click', () => {
      s0MenuPos[s0CurrentMenuId] = idx;
      activateS0beitItem(item);
    });
    s0ListEl.appendChild(row);
  });

  const sel = s0ListEl.querySelector('.s0-row.selected');
  if (sel) sel.scrollIntoView({ block: 'nearest' });
}

function activateS0beitItem(item) {
  if (!item || item.sep) return;
  if (item.sub && S0_MENUS[item.sub]) {
    s0CurrentMenuId = item.sub;
    renderS0beitMenu();
    return;
  }
  if (item.bit) {
    toggleS0beitBit(item.bit);
    return;
  }
  if (typeof item.run === 'function') {
    item.run();
    renderS0beitMenu();
  }
}

function handleS0beitMenuKey(key, code) {
  const menu = S0_MENUS[s0CurrentMenuId];
  if (!menu) return;
  const items = menu.items;
  let pos = getS0MenuPos(s0CurrentMenuId);
  const item = items[pos];

  if (key === 'ArrowUp' || key === 'ArrowDown') {
    const dir = key === 'ArrowUp' ? -1 : 1;
    let tries = items.length;
    do {
      pos = (pos + dir + items.length) % items.length;
      tries--;
    } while (items[pos]?.sep && tries > 0);
    s0MenuPos[s0CurrentMenuId] = pos;
    renderS0beitMenu();
  } else if (key === 'Enter') {
    activateS0beitItem(item);
  } else if (key === 'ArrowRight' || key === '+' || key === '=' || code === 'NumpadAdd') {
    if (item?.step) {
      item.step(1);
      renderS0beitMenu();
    } else if (key === 'ArrowRight' && item?.sub) {
      activateS0beitItem(item);
    }
  } else if (key === 'ArrowLeft' || key === '-' || key === '_' || code === 'NumpadSubtract') {
    if (item?.step) {
      item.step(-1);
      renderS0beitMenu();
    } else if (key === 'ArrowLeft') {
      if (menu.parent) {
        s0CurrentMenuId = menu.parent;
        renderS0beitMenu();
      } else {
        toggleS0beitMenu(false);
      }
    }
  } else if (key === 'Backspace') {
    if (menu.parent) {
      s0CurrentMenuId = menu.parent;
      renderS0beitMenu();
    } else {
      toggleS0beitMenu(false);
    }
  }
}

function updateS0beitHudVisibility() {
  if (!s0beitHud) return;
  const show = Boolean(engineStarted && !launcherOpen && s0beitHudEnabled);
  s0beitHud.classList.toggle('visible', show);
  s0beitHud.classList.toggle('panic', s0beitPanic);
  s0beitHud.classList.toggle('no-lb', !s0beitLbBarsEnabled);
}

function toggleS0beitMenu(forceState) {
  if (!engineStarted || launcherOpen) return;
  s0beitOpen = typeof forceState === 'boolean' ? forceState : !s0beitOpen;
  if (s0beitOpen) {
    s0beitHudEnabled = true;
    s0beitPanic = false;
    updateS0beitHudVisibility();
  }
  s0beitMenu?.classList.toggle('open', s0beitOpen);
  if (s0beitOpen) {
    renderS0beitMenu();
    releasePointerLockSafely();
  }
}

function toggleS0beitPanic() {
  if (!engineStarted) return;
  if (!s0beitHudEnabled) {
    s0beitHudEnabled = true;
    s0beitPanic = false;
  } else {
    s0beitPanic = !s0beitPanic;
  }
  if (s0beitPanic && s0beitOpen) toggleS0beitMenu(false);
  updateS0beitHudVisibility();
}

bindReliableTap(document.getElementById('hud-btn-s0beit'), () => {
  toggleS0beitMenu();
});
document.getElementById('s0-close')?.addEventListener('click', () => toggleS0beitMenu(false));
document.getElementById('s0-btn-back')?.addEventListener('click', () => {
  const menu = S0_MENUS[s0CurrentMenuId];
  if (menu?.parent) {
    s0CurrentMenuId = menu.parent;
    renderS0beitMenu();
  }
});

// Clickable HUD bottom bar indicators (Inv, Weapon, Money, Freeze, AirBrk, Spider, Fly, NoFall)
const S0_IND_BITS = {
  inv: 1,
  weap: 16,
  money: 4194304,
  freeze: 2097152,
  airbrk: 2,
  spider: 1048576,
  fly: 4,
  nofall: 32,
};
document.querySelectorAll('.s0-ind[data-s0-ind]').forEach((el) => {
  el.addEventListener('click', () => {
    const key = el.getAttribute('data-s0-ind');
    if (S0_IND_BITS[key]) toggleS0beitBit(S0_IND_BITS[key], el.textContent);
  });
});
document.getElementById('btn-tr-fastwarp')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [2, 0, 0, 0]); } catch {}
  showUiToast('⚡ FastWarp +16м', 1400, 'info');
});
document.getElementById('btn-tr-carjump')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [3, 0, 0, 0]); } catch {}
});
document.getElementById('btn-tr-flipfix')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [4, 0, 0, 0]); } catch {}
  showUiToast('🔧 Авто перевёрнуто и починено', 1600, 'success');
});
const btnTrClickTp = document.getElementById('btn-tr-clicktp');
btnTrClickTp?.addEventListener('click', () => {
  trainerClickTpEnabled = !trainerClickTpEnabled;
  btnTrClickTp.textContent = trainerClickTpEnabled ? '📍 Click-TP по карте: ВКЛ' : '📍 Click-TP по карте: ВЫКЛ';
  btnTrClickTp.classList.toggle('ny-chip', trainerClickTpEnabled);
  showUiToast(trainerClickTpEnabled ? 'Click-TP включён: кликайте по карте в ESC!' : 'Click-TP выключен', 2000, 'info');
});
document.querySelectorAll('[data-skygfx]').forEach((btn) => {
  btn.addEventListener('click', () => {
    skyGfxMode = Number(btn.getAttribute('data-skygfx')) || 0;
    document.querySelectorAll('[data-skygfx]').forEach((b) => b.classList.toggle('active', b === btn));
    syncTrainerToWasm();
    showUiToast(`🎨 SkyGFX: ${btn.textContent}`, 1800, 'info');
  });
});

document.getElementById('btn-mod-repulsor')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [8, 0, 0, 0]); } catch {}
});
document.getElementById('jarvis-blast-btn')?.addEventListener('click', () => {
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [8, 0, 0, 0]); } catch {}
});
document.getElementById('btn-mod-grapple')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [9, 0, 0, 0]); } catch {}
});
document.getElementById('btn-mod-gravthrow')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [10, 0, 0, 0]); } catch {}
  showUiToast('🧲 Авто запущено в полёт!', 1600, 'info');
});
document.getElementById('btn-mod-screenshot')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => {
    try {
      const a = document.createElement('a');
      a.download = `opensamp_${Date.now()}.png`;
      a.href = canvas.toDataURL('image/png');
      a.click();
      showUiToast('📸 Скриншот сохранён!', 2000, 'success');
    } catch {
      showUiToast('Скриншот доступен в браузере (Cmd+Shift+4 / PrtSc)', 2200, 'info');
    }
  }, 150);
});
document.querySelectorAll('[data-cl-tw]').forEach((btn) => {
  btn.addEventListener('click', () => {
    const [h, w] = (btn.getAttribute('data-cl-tw') || '12:1').split(':').map(Number);
    try { window.__gtasaModule?.ccall?.('Samp_WebTrainerAction', null, ['number', 'number', 'number', 'number'], [11, h, w, 0]); } catch {}
    showUiToast(`🌤 Установлено: ${btn.textContent}`, 1800, 'info');
  });
});

// Live BTTF MPH & J.A.R.V.I.S. HUD update
setInterval(() => {
  if (!engineStarted) return;
  const tel = window.__playerTelemetry;
  const kmh = tel ? (tel.speedKmh || 0) : 0;
  const mph = Math.round(kmh * 0.621371);

  if (trainerFlagsMask & 2048) {
    if (bttfMphVal) bttfMphVal.textContent = String(mph).padStart(2, '0');
    if (bttfMphBox) bttfMphBox.classList.toggle('hot', mph >= 70);
  }
  if (trainerFlagsMask & 8192) {
    const altEl = document.getElementById('jarvis-alt');
    const machEl = document.getElementById('jarvis-mach');
    if (altEl && tel) altEl.textContent = `${Math.max(0, Math.round(tel.z))}m`;
    if (machEl) machEl.textContent = `${(kmh / 123.0).toFixed(1)} M`;
  }
  // Authentic m0d_s0beit_sa RenderPedHPBar() / RenderVehicleHPBar() / renderHandler() live update
  updateS0beitHudVisibility();
  if (s0beitHudEnabled && !s0beitPanic && !launcherOpen && tel) {
    const topFill = document.getElementById('s0-bar-top-fill');
    const topTxt = document.getElementById('s0-bar-top-txt');
    const botFill = document.getElementById('s0-bar-bot-fill');
    const botTxt = document.getElementById('s0-bar-bot-txt');
    const hp = Math.max(0, Math.min(100, Math.round(tel.health || 0)));
    const ar = Math.max(0, Math.min(100, Math.round(tel.armour || 0)));
    if (tel.inVehicle) {
      if (topFill) { topFill.className = 's0-mini-fill red'; topFill.style.width = `${hp}%`; }
      if (topTxt) topTxt.textContent = `Health: ${hp}`;
      if (botFill) { botFill.className = 's0-mini-fill red'; botFill.style.width = '100%'; }
      if (botTxt) botTxt.textContent = `Speed: ${kmh} km/h`;
    } else {
      if (topFill) { topFill.className = 's0-mini-fill white'; topFill.style.width = `${ar}%`; }
      if (topTxt) topTxt.textContent = ar > 0 ? `Armor: ${ar}` : 'No armor';
      if (botFill) { botFill.className = 's0-mini-fill red'; botFill.style.width = `${hp}%`; }
      if (botTxt) botTxt.textContent = `Health: ${hp}`;
    }
    document.querySelectorAll('.s0-ind[data-s0-ind]').forEach((el) => {
      const k = el.getAttribute('data-s0-ind');
      el.classList.toggle('on', Boolean(trainerFlagsMask & (S0_IND_BITS[k] || 0)));
    });
    const elCoords = document.getElementById('s0-bar-coords');
    if (elCoords) elCoords.textContent = `${tel.x.toFixed(2)}, ${tel.y.toFixed(2)}, ${tel.z.toFixed(2)}  0`;
    const elFps = document.getElementById('s0-bar-fps');
    if (elFps) {
      const fpsNum = parseInt(document.getElementById('hud-fps')?.textContent || '60', 10) || 60;
      elFps.textContent = String(fpsNum);
      elFps.style.color = fpsNum >= 23 ? '#00c800' : (fpsNum >= 13 ? '#c8c800' : '#c80000');
    }
  }
}, 180);

// ---- Graphics Presets, Resolution Scale & Map Quick-TP ----
const igSetResScale = document.getElementById('ig-set-resscale');
const igValResScale = document.getElementById('ig-val-resscale');
const igPerfDiag = document.getElementById('ig-perf-diag');
let enginePerfTier = AUTO_ENGINE_TIER; // 0=PC, 1=Turbo, 2=Ultra-Low (Max FPS)

function applyEnginePerfTier(tier, notify = false) {
  enginePerfTier = Math.max(0, Math.min(2, tier | 0));
  document.querySelectorAll('#ig-engine-tier-seg button').forEach((b) => {
    b.classList.toggle('active', Number(b.getAttribute('data-engine-tier')) === enginePerfTier);
  });
  try { window.__gtasaModule?.ccall?.('Samp_WebSetMobileFastMode', null, ['number'], [enginePerfTier]); } catch {}
  if (notify) {
    const names = ['✨ Полная графика ПК (Lv.0)', '🚀 Турбо-режим (Lv.1)', '🥔 Супер-Лёгкий / Макс. FPS (Lv.2)'];
    showUiToast(names[enginePerfTier], 1700, 'success');
  }
}

document.querySelectorAll('#ig-engine-tier-seg button').forEach((btn) => {
  btn.classList.toggle('active', Number(btn.getAttribute('data-engine-tier')) === enginePerfTier);
  btn.addEventListener('click', () => {
    applyEnginePerfTier(Number(btn.getAttribute('data-engine-tier')) || 0, true);
  });
});

// Auto-FPS Watchdog: if FPS stays < 22 for 6s straight during gameplay, step up to Lv.2 & reduce render scale on the fly
let lowFpsStreak = 0;
let autoFpsStep = 0;
setInterval(() => {
  const fps = window.__gtasaFps || 0;
  const mb = window.__gtasaHeapMB || 0;
  if (ingameMenuOpen && igPerfDiag) {
    const tLbl = enginePerfTier >= 2 ? 'Супер-Лёгкий (Lv.2)' : (enginePerfTier === 1 ? 'Турбо (Lv.1)' : 'ПК (Lv.0)');
    const rw = window.__gtasaTargetW || canvas.width;
    const rh = window.__gtasaTargetH || canvas.height;
    igPerfDiag.textContent = `${rw}×${rh} (${resolutionScalePct}%) • ${fps} FPS • ${mb} MB • ${tLbl}`;
  }
  if (engineStarted && !launcherOpen && !ingameMenuOpen && fps > 0 && fps < 22) {
    lowFpsStreak++;
    if (lowFpsStreak >= 10) { // ~6 seconds
      lowFpsStreak = 0;
      if (enginePerfTier < 2) {
        applyEnginePerfTier(2, false);
        showUiToast('⚡ Авто-FPS: включён Супер-Лёгкий режим (Lv.2)', 2600, 'info');
      } else if (autoFpsStep < 2 && resolutionScalePct > 45) {
        autoFpsStep++;
        resolutionScalePct = Math.max(45, resolutionScalePct - 15);
        localStorage.setItem('opensamp_resscale', String(resolutionScalePct));
        if (igSetResScale) igSetResScale.value = String(resolutionScalePct);
        if (igValResScale) igValResScale.textContent = `${resolutionScalePct}%`;
        syncCanvasSize();
        showUiToast(`⚡ Авто-FPS: масштаб рендера снижен до ${resolutionScalePct}%`, 2600, 'info');
      }
    }
  } else {
    lowFpsStreak = 0;
  }
}, 600);
if (igSetResScale) {
  igSetResScale.value = String(resolutionScalePct);
  if (igValResScale) igValResScale.textContent = `${resolutionScalePct}%`;
  igSetResScale.addEventListener('input', () => {
    resolutionScalePct = Math.max(40, Math.min(100, parseInt(igSetResScale.value, 10) || 100));
    localStorage.setItem('opensamp_resscale', String(resolutionScalePct));
    if (igValResScale) igValResScale.textContent = `${resolutionScalePct}%`;
    scheduleCanvasResize();
  });
}

document.querySelectorAll('[data-gfx-preset]').forEach((btn) => {
  btn.addEventListener('click', () => {
    const preset = btn.getAttribute('data-gfx-preset');
    document.querySelectorAll('[data-gfx-preset]').forEach((b) => b.classList.toggle('active', b === btn));
    const map = {
      ultra:    { res: 100, dist: 100, sky: 5, fl: false, mobFast: 0, label: '✨ Ультра HDR' },
      high:     { res: 85,  dist: 80,  sky: 0, fl: false, mobFast: 0, label: '🔥 Высокая' },
      balanced: { res: 75,  dist: 55,  sky: 0, fl: false, mobFast: 1, label: '⚖ Сбалансированная' },
      mobile:   { res: 65,  dist: 35,  sky: 0, fl: false, mobFast: 1, label: '📱 Мобильная (Lv.1)' },
      potato:   { res: 45,  dist: 20,  sky: 0, fl: IS_MOBILE_DEVICE, mobFast: 2, label: '🥔 Слабое устройство (Lv.2)' },
    };
    const cfg = map[preset] || map.high;
    applyEnginePerfTier(cfg.mobFast, false);
    if (typeof cfg.fl === 'boolean' && igSetFrameLimit) {
      igSetFrameLimit.checked = cfg.fl;
      gameSettings.frameLimit = cfg.fl;
      saveGameSettings();
      applyExtendedGameSettingsToWasm();
    }
    resolutionScalePct = cfg.res;
    localStorage.setItem('opensamp_resscale', String(resolutionScalePct));
    if (igSetResScale) igSetResScale.value = String(cfg.res);
    if (igValResScale) igValResScale.textContent = `${cfg.res}%`;
    syncCanvasSize();
    const ddEl = document.getElementById('ig-set-drawdist');
    const ddVal = document.getElementById('ig-val-drawdist');
    if (ddEl) { ddEl.value = String(cfg.dist); ddEl.dispatchEvent(new Event('input')); }
    if (ddVal) ddVal.textContent = `${cfg.dist}%`;
    skyGfxMode = cfg.sky;
    document.querySelectorAll('[data-skygfx]').forEach((b) => b.classList.toggle('active', Number(b.getAttribute('data-skygfx')) === skyGfxMode));
    syncTrainerToWasm();
    showUiToast(`Графика: ${cfg.label} (${cfg.res}% масштаб, ${cfg.dist}% дальность)`, 2000, 'success');
  });
});

// Make Map Quick-TP city buttons work in Story Mode & Co-op too (not just Sandbox /tp)!
document.querySelectorAll('#ig-pane-map [data-map-tp]').forEach((btn) => {
  btn.addEventListener('click', (e) => {
    const st = window.__sampStatus;
    const isSandbox = Boolean(st?.enabled && String(st?.host || '').includes('sa.lakomoor.com'));
    if (!isSandbox) {
      e.stopImmediatePropagation();
      const [x, y, z] = (btn.getAttribute('data-map-tp') || '0,0,15').split(',').map(Number);
      closeIngameMenu();
      s0bAction(1, x, y, z);
      showUiToast(`📍 Телепорт → ${btn.textContent}`, 1800, 'info');
    }
  }, true);
});

// Auto-hide bottom pointer hint after 8 seconds of gameplay so screen stays clean
setTimeout(() => {
  const hint = document.getElementById('pointer-hint');
  if (hint && engineStarted && !launcherOpen) hint.classList.add('auto-hidden');
}, 12000);

document.getElementById('ig-map-clear-wp')?.addEventListener('click', () => {
  igMapSelectedPt = null;
  renderSanAndreasMap();
  try { window.__gtasaModule?.ccall?.('Samp_WebClearWaypoint', null, [], []); } catch {}
  showUiToast('GPS-метка очищена', 1600, 'info');
});
let cached100PctSaveBuf = null;
async function fetch100PctSaveBuf() {
  if (cached100PctSaveBuf) return cached100PctSaveBuf;
  const resp = await fetch('/saves/GTASAsf8_100pct.b');
  if (!resp.ok) throw new Error(`HTTP ${resp.status}`);
  cached100PctSaveBuf = new Uint8Array(await resp.arrayBuffer());
  return cached100PctSaveBuf;
}

async function ensure100PctSaveInstalled(FS, forceOverwrite = false) {
  if (!FS) return false;
  try { FS.mkdir('/user'); } catch {}
  const target = '/user/GTASAsf8.b';
  let exists = false;
  try {
    const st = FS.stat(target);
    exists = Boolean(st && st.size === 202752);
  } catch {}
  if (!exists || forceOverwrite) {
    const buf = await fetch100PctSaveBuf();
    FS.writeFile(target, buf);
    try { FS.syncfs(false, () => {}); } catch {}
  }
  return true;
}

async function load100PctSaveNow() {
  const mod = window.__gtasaModule;
  if (!mod?.FS || typeof mod.ccall !== 'function') {
    showUiToast('Сначала запустите игру', 2200, 'warn');
    return;
  }
  try {
    showUiToast('🏆 Загрузка 100% сохранения (Слот 8)…', 2800, 'info');
    await ensure100PctSaveInstalled(mod.FS, true);
    mod.ccall('Samp_WebLoadSaveSlot', null, ['number'], [8]);
  } catch (e) {
    showUiToast(`Ошибка загрузки 100% сейва: ${e.message}`, 2800, 'error');
  }
}

document.getElementById('ig-act-sp-load100')?.addEventListener('click', () => {
  closeIngameMenu();
  load100PctSaveNow();
});
document.getElementById('ig-act-sp-load1')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebLoadSaveSlot', null, ['number'], [1]); } catch {}
  showUiToast('Загрузка сохранения (Слот 1)…', 2400, 'info');
});
document.getElementById('ig-act-sp-newgame')?.addEventListener('click', () => {
  closeIngameMenu();
  try { window.__gtasaModule?.ccall?.('Samp_WebNewGame', null, [], []); } catch {}
  showUiToast('Запуск новой игры…', 2400, 'info');
});

// ---- Extended Browser Game Settings (WebGL2 Snow, LOD, Mouse, Subtitles, FPS, Saves) ----
const LS_GAME_SETTINGS = 'opensamp_game_settings_v1';
const igSetWinterSnow = document.getElementById('ig-set-winter-snow');
const igValWinterSnow = document.getElementById('ig-val-winter-snow');
const igSetDrawDist = document.getElementById('ig-set-drawdist');
const igValDrawDist = document.getElementById('ig-val-drawdist');
const igSetMouseSens = document.getElementById('ig-set-mousesens');
const igValMouseSens = document.getElementById('ig-val-mousesens');
const igSetSubtitles = document.getElementById('ig-set-subtitles');
const igSetFrameLimit = document.getElementById('ig-set-framelimit');

function loadGameSettings() {
  try {
    const raw = JSON.parse(localStorage.getItem(LS_GAME_SETTINGS) || '{}');
    let snowPct = null;
    if (typeof raw.winterSnowPct === 'number') snowPct = raw.winterSnowPct;
    else if (typeof raw.winterSnow === 'boolean') snowPct = raw.winterSnow ? 80 : 0;
    return {
      winterSnowPct: snowPct,
      drawDist: Number.isFinite(raw.drawDist) ? raw.drawDist : 60,
      mouseSens: Number.isFinite(raw.mouseSens) ? raw.mouseSens : 100,
      subtitles: typeof raw.subtitles === 'boolean' ? raw.subtitles : true,
      frameLimit: typeof raw.frameLimit === 'boolean' ? raw.frameLimit : false,
    };
  } catch {
    return { winterSnowPct: null, drawDist: 60, mouseSens: 100, subtitles: true, frameLimit: false };
  }
}
let gameSettings = loadGameSettings();
function saveGameSettings() {
  try { localStorage.setItem(LS_GAME_SETTINGS, JSON.stringify(gameSettings)); } catch {}
}
function applyExtendedGameSettingsToWasm() {
  const mod = window.__gtasaModule;
  const st = window.__sampStatus;
  const isSp = Boolean(engineStarted && !st?.enabled && !coopState.active);
  const elLoad100 = document.getElementById('ig-act-sp-load100');
  const elLoad1 = document.getElementById('ig-act-sp-load1');
  const elNewGame = document.getElementById('ig-act-sp-newgame');
  if (elLoad100) elLoad100.style.display = isSp ? 'flex' : 'none';
  if (elLoad1) elLoad1.style.display = isSp ? 'flex' : 'none';
  if (elNewGame) elNewGame.style.display = isSp ? 'flex' : 'none';

  if (!mod || typeof mod.ccall !== 'function') return;
  const isSandbox = Boolean(st?.enabled && String(st?.host || '').includes('sa.lakomoor.com'));
  const snowPct = gameSettings.winterSnowPct !== null ? gameSettings.winterSnowPct : (isSandbox && !IS_MOBILE_DEVICE ? 80 : 0);
  const effDrawDist = IS_MOBILE_DEVICE ? Math.min(gameSettings.drawDist, 45) : gameSettings.drawDist;
  try {
    mod.ccall('Samp_WebSetSnowMode', null, ['number'], [snowPct]);
    mod.ccall('Samp_WebSetGameSettings', null, ['number', 'number', 'number', 'number'], [
      effDrawDist,
      gameSettings.mouseSens,
      gameSettings.frameLimit ? 1 : 0,
      gameSettings.subtitles ? 1 : 0,
    ]);
  } catch {}
  if (igSetWinterSnow) igSetWinterSnow.value = String(snowPct);
  if (igValWinterSnow) igValWinterSnow.textContent = `${snowPct}%`;
  if (igSetDrawDist) igSetDrawDist.value = String(gameSettings.drawDist);
  if (igValDrawDist) igValDrawDist.textContent = `${gameSettings.drawDist}%`;
  if (igSetMouseSens) igSetMouseSens.value = String(gameSettings.mouseSens);
  if (igValMouseSens) igValMouseSens.textContent = `${(gameSettings.mouseSens / 100).toFixed(1)}×`;
  if (igSetSubtitles) igSetSubtitles.checked = gameSettings.subtitles;
  if (igSetFrameLimit) igSetFrameLimit.checked = gameSettings.frameLimit;
}

igSetWinterSnow?.addEventListener('input', () => {
  gameSettings.winterSnowPct = parseInt(igSetWinterSnow.value, 10) || 0;
  if (igValWinterSnow) igValWinterSnow.textContent = `${gameSettings.winterSnowPct}%`;
  saveGameSettings();
  applyExtendedGameSettingsToWasm();
});
igSetDrawDist?.addEventListener('input', () => {
  gameSettings.drawDist = parseInt(igSetDrawDist.value, 10) || 60;
  if (igValDrawDist) igValDrawDist.textContent = `${gameSettings.drawDist}%`;
  saveGameSettings();
  applyExtendedGameSettingsToWasm();
});
igSetMouseSens?.addEventListener('input', () => {
  gameSettings.mouseSens = parseInt(igSetMouseSens.value, 10) || 100;
  if (igValMouseSens) igValMouseSens.textContent = `${(gameSettings.mouseSens / 100).toFixed(1)}×`;
  saveGameSettings();
  applyExtendedGameSettingsToWasm();
});
igSetSubtitles?.addEventListener('change', () => {
  gameSettings.subtitles = Boolean(igSetSubtitles.checked);
  saveGameSettings();
  applyExtendedGameSettingsToWasm();
});
igSetFrameLimit?.addEventListener('change', () => {
  gameSettings.frameLimit = Boolean(igSetFrameLimit.checked);
  saveGameSettings();
  applyExtendedGameSettingsToWasm();
});

// Export / Import GTA:SA Story Save Files (.b) from Emscripten IDBFS
document.getElementById('ig-btn-export-save')?.addEventListener('click', () => {
  const FS = window.__gtasaModule?.FS;
  if (!FS) {
    showUiToast('Сначала запустите игру для доступа к сохранениям', 2400, 'warn');
    return;
  }
  try {
    const dirs = ['/user', '/saves', '/root/.local/share/gtasa'];
    let foundPath = null;
    let foundName = 'GTASAsf1.b';
    for (const dir of dirs) {
      try {
        const files = FS.readdir(dir).filter((f) => /\.b$/i.test(f));
        if (files.length > 0) {
          foundName = files[0];
          foundPath = `${dir}/${foundName}`;
          break;
        }
      } catch {}
    }
    if (!foundPath) {
      showUiToast('Сохранения (.b) пока не найдены — сохранитесь в доме CJ!', 2800, 'warn');
      return;
    }
    const bytes = FS.readFile(foundPath);
    const blob = new Blob([bytes], { type: 'application/octet-stream' });
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = foundName;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 5000);
    showUiToast(`Скачано сохранение ${foundName} (${(bytes.length / 1024).toFixed(0)} KB)`, 2400, 'success');
  } catch (e) {
    showUiToast(`Ошибка экспорта: ${e.message}`, 2600, 'error');
  }
});

const igInpImportSave = document.getElementById('ig-inp-import-save');
document.getElementById('ig-btn-import-save')?.addEventListener('click', () => igInpImportSave?.click());
igInpImportSave?.addEventListener('change', async () => {
  const file = igInpImportSave.files?.[0];
  igInpImportSave.value = '';
  if (!file) return;
  const FS = window.__gtasaModule?.FS;
  if (!FS) {
    showUiToast('Сначала запустите игру, затем импортируйте сейв', 2400, 'warn');
    return;
  }
  try {
    const buf = new Uint8Array(await file.arrayBuffer());
    const safeName = /^GTASAsf[1-8]\.b$/i.test(file.name) ? file.name : 'GTASAsf1.b';
    try { FS.mkdir('/user'); } catch {}
    FS.writeFile(`/user/${safeName}`, buf);
    FS.syncfs(false, () => {
      showUiToast(`Сохранение ${safeName} загружено! Откройте «Загрузить игру» в сюжетке.`, 3200, 'success');
    });
  } catch (e) {
    showUiToast(`Ошибка импорта: ${e.message}`, 2600, 'error');
  }
});

// Keep live player arrow & WebGL2 snow state synced when engine is running
setInterval(() => {
  if (engineStarted) {
    applyExtendedGameSettingsToWasm();
    if (ingameMenuOpen && activeIngameTab === 'map') renderSanAndreasMap();
  }
}, 900);

document.getElementById('ig-act-gtamenu')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(toggleNativeGtaMenu, 40);
});
document.getElementById('ig-act-servers')?.addEventListener('click', () => {
  closeIngameMenu();
  openLauncherModal(true);
});
igActInvite?.addEventListener('click', () => {
  let inviteUrl = '';
  if (coopState.active && coopState.room) {
    inviteUrl = `${location.origin}/?coop=${encodeURIComponent(coopState.room)}`;
  } else {
    const st = window.__sampStatus;
    if (!st?.host || !st?.port) return;
    inviteUrl = `${location.origin}/?samp=${encodeURIComponent(st.host + ':' + st.port)}`;
  }
  copyTextToClipboard(inviteUrl).then(() => {
    if (igActInviteTitle) {
      igActInviteTitle.textContent = '✓ Ссылка скопирована!';
      setTimeout(() => { if (igActInviteTitle) igActInviteTitle.textContent = 'Пригласить друга'; }, 1800);
    }
    showUiToast(`Ссылка скопирована: ${inviteUrl}`, 2200);
  });
});
igActCoopTp?.addEventListener('click', () => {
  try { window.__gtasaModule?.ccall('Coop_WebTeleportToHost', null, [], []); } catch {}
  closeIngameMenu();
  showUiToast('Телепортация к Хосту (CJ)…', 1800);
});
igCoopTpBtn?.addEventListener('click', () => {
  try { window.__gtasaModule?.ccall('Coop_WebTeleportToHost', null, [], []); } catch {}
  closeIngameMenu();
  showUiToast('Телепортация к Хосту (CJ)…', 1800);
});
igCoopInviteBtn?.addEventListener('click', () => {
  if (!coopState.room) return;
  const inviteUrl = `${location.origin}/?coop=${encodeURIComponent(coopState.room)}`;
  copyTextToClipboard(inviteUrl).then(() => showUiToast(`Ссылка Co-op скопирована: ${inviteUrl}`, 2200));
});
btnUnlockAudio?.addEventListener('click', () => {
  const actx = window.__gtasaModule?.SDL2?.audioContext;
  if (actx && actx.resume) {
    actx.resume().then(() => {
      btnUnlockAudio.style.display = 'none';
      showUiToast('Звук включён!', 1500);
    }).catch(() => {});
  }
});
igActReconnect?.addEventListener('click', () => {
  const st = window.__sampStatus;
  const mod = window.__gtasaModule;
  if (!st?.host || !st?.port || !mod?.ccall) return;
  const nick = sanitizeNickname(st.nickname || inpNick.value);
  closeIngameMenu();
  try {
    mod.ccall('Samp_WebConnect', null, ['string', 'number', 'string', 'string'], [st.host, st.port, nick, inpPass.value || '']);
  } catch {}
});
igActDisconnect?.addEventListener('click', () => {
  const mod = window.__gtasaModule;
  if (mod?.ccall) {
    try { mod.ccall('Samp_WebDisconnect', null, [], []); } catch {}
  }
  closeIngameMenu();
  openLauncherModal(true);
  queryPreview.textContent = 'Отключено от сервера. Выберите новый сервер или создайте Sandbox-комнату.';
});

// Quick SA-MP UI Actions
document.getElementById('ig-qa-chat')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => {
    if (touchControls.isEnabled()) touchControls.openChatKbd?.();
    else touchControls.tapKey?.(touchControls.SC.T, 65);
  }, 60);
});
document.getElementById('ig-qa-tab')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.toggleScoreboard?.(), 60);
});
document.getElementById('ig-qa-alt')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.tapKey?.(touchControls.SC.LALT, 85), 60);
});
document.getElementById('ig-qa-f7')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.tapKey?.(touchControls.SC.F7, 70), 60);
});
document.getElementById('ig-qa-f5')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.tapKey?.(touchControls.SC.F5, 70), 60);
});
document.getElementById('ig-qa-f1')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.tapKey?.(touchControls.SC.F1, 70), 60);
});
document.getElementById('ig-qa-f4')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.tapKey?.(touchControls.SC.F4, 70), 60);
});

function sendIngameSampCmd(cmd) {
  const txt = (cmd || '').trim();
  if (!txt) return;
  const mod = window.__gtasaModule;
  if (mod?.ccall) {
    try { mod.ccall('Samp_WebSendChat', null, ['string'], [txt]); } catch {}
  }
  closeIngameMenu();
}

document.querySelectorAll('[data-ig-cmd]').forEach((btn) => {
  btn.addEventListener('click', () => sendIngameSampCmd(btn.getAttribute('data-ig-cmd')));
});
igCmdSend?.addEventListener('click', () => {
  const v = igCmdInput?.value || '';
  if (!v.trim()) return;
  if (igCmdInput) igCmdInput.value = '';
  sendIngameSampCmd(v);
});
igCmdInput?.addEventListener('keydown', (e) => {
  if (e.key === 'Enter') {
    e.preventDefault();
    igCmdSend?.click();
  }
});

// Single Player Quick Actions
document.getElementById('ig-sp-cheats')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.openCheats?.(), 50);
});
document.getElementById('ig-sp-cam')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(() => touchControls.tapKey?.(touchControls.SC.V, 70), 50);
});
document.getElementById('ig-sp-save')?.addEventListener('click', () => {
  window.__gtasaSyncSaves?.();
  showIngameToast('✓ Сохранения синхронизированы в IndexedDB браузера');
});
document.getElementById('ig-sp-map')?.addEventListener('click', () => {
  closeIngameMenu();
  setTimeout(toggleNativeGtaMenu, 40);
});

// Settings Handlers
igSetTouch?.addEventListener('change', () => {
  touchControls.setEnabled(igSetTouch.checked);
});
igSetDriveBtns?.addEventListener('click', () => {
  touchControls.setDriveStyle?.('buttons');
  igSetDriveBtns.classList.add('active');
  igSetDriveStick?.classList.remove('active');
});
igSetDriveStick?.addEventListener('click', () => {
  touchControls.setDriveStyle?.('stick');
  igSetDriveStick.classList.add('active');
  igSetDriveBtns?.classList.remove('active');
});
igSetOpacity?.addEventListener('input', () => {
  const pct = parseInt(igSetOpacity.value, 10) || 100;
  if (igValOpacity) igValOpacity.textContent = `${pct}%`;
  touchControls.setOpacity?.(pct / 100);
});
igSetCamSens?.addEventListener('input', () => {
  const pct = parseInt(igSetCamSens.value, 10) || 100;
  if (igValCamSens) igValCamSens.textContent = `${(pct / 100).toFixed(1)}×`;
  touchControls.setCamSens?.(pct / 100);
});
igSetSfx?.addEventListener('input', () => {
  sfxVolumePct = Math.max(0, Math.min(100, parseInt(igSetSfx.value, 10) || 0));
  if (igValSfx) igValSfx.textContent = `${sfxVolumePct}%`;
  try { localStorage.setItem(LS_SFX_VOL, String(sfxVolumePct)); } catch {}
  applyAudioVolumes();
});
igSetMusic?.addEventListener('input', () => {
  musicVolumePct = Math.max(0, Math.min(100, parseInt(igSetMusic.value, 10) || 0));
  if (igValMusic) igValMusic.textContent = `${musicVolumePct}%`;
  try { localStorage.setItem(LS_MUSIC_VOL, String(musicVolumePct)); } catch {}
  applyAudioVolumes();
});
igSetShowHud?.addEventListener('change', () => {
  hudPillVisible = igSetShowHud.checked;
  try { localStorage.setItem(LS_HUD_VISIBLE, hudPillVisible ? '1' : '0'); } catch {}
  syncHudPillVisibility();
});

document.querySelectorAll('[data-res-preset]').forEach((btn) => {
  btn.addEventListener('click', () => {
    const p = btn.getAttribute('data-res-preset') || 'med';
    if (!RES_PRESETS[p]) return;
    resPreset = p;
    window.__gtasaResCap = RES_PRESETS[p];
    try { localStorage.setItem(LS_RES_PRESET, p); } catch {}
    document.querySelectorAll('[data-res-preset]').forEach((b) => b.classList.toggle('active', b === btn));
    showUiToast(`Качество графики: ${btn.textContent} (применится после перезапуска)`, 2400);
  });
});

async function refreshCacheSizeUI() {
  const el = document.getElementById('ig-cache-size');
  if (!el) return;
  try {
    if (!('caches' in window)) {
      el.textContent = 'Кэш браузера недоступен';
      return;
    }
    const cache = await caches.open('gtasa-tier1-v1');
    const keys = await cache.keys();
    el.textContent = keys.length > 0
      ? `Кэшировано файлов ядра: ${keys.length} • Сейвы IndexedDB в безопасности`
      : 'Кэш ядра пуст • Сейвы IndexedDB не затрагиваются';
  } catch {
    el.textContent = 'Сохранения в IndexedDB не затрагиваются';
  }
}

document.getElementById('ig-btn-clear-cache')?.addEventListener('click', async (e) => {
  const btn = e.currentTarget;
  btn.disabled = true;
  try {
    if ('caches' in window) await caches.delete('gtasa-tier1-v1');
    await refreshCacheSizeUI();
    showUiToast('Кэш игровых файлов очищен (сейвы сохранены)', 2400);
  } catch {}
  btn.disabled = false;
});
igSetFullscreen?.addEventListener('click', () => {
  if (!document.fullscreenElement) {
    document.documentElement.requestFullscreen?.().catch(() => {});
  } else {
    document.exitFullscreen?.().catch(() => {});
  }
  setTimeout(syncIngameSettingsUI, 150);
});
document.addEventListener('fullscreenchange', () => {
  if (ingameMenuOpen) syncIngameSettingsUI();
});

// ---- Launcher Modal Open / Close ----
function openLauncherModal(defaultToSamp = true) {
  if (ingameMenuOpen) closeIngameMenu();
  launcherOpen = true;
  launcherOverlay.classList.remove('hidden');
  launcherOverlay.style.display = 'flex';
  if (engineStarted) {
    btnResumeGame.style.display = 'inline-flex';
    setGameInputPaused(true);
    if (document.pointerLockElement) {
      document.exitPointerLock?.();
    }
  } else {
    btnResumeGame.style.display = 'none';
  }
  updatePointerHint();
  touchControls.releaseAllInputs();
  touchControls.syncVisibility();
  if (defaultToSamp) switchMode('samp');
  if (internetServers.length === 0) fetchMasterlist();
  if (sandboxRoomsList.length === 0) fetchSandboxRooms();
  if (activeSubtab === 'favorites') refreshFavorites();
}

function closeLauncherModal() {
  launcherOpen = false;
  launcherOverlay.classList.add('hidden');
  launcherOverlay.style.display = 'none';
  // Arm back-swipe guard synchronously inside the launch button click gesture!
  ensureMobileBackGuard(true);
  if (engineStarted && !ingameMenuOpen) {
    setGameInputPaused(false);
    setTimeout(() => canvas.focus(), 50);
  }
  updatePointerHint();
  touchControls.syncVisibility();
}

const modeTabsNav = document.getElementById('mode-tabs-nav');
const modeTabsIndicator = document.getElementById('mode-tabs-indicator');

function updateModeTabsIndicator(immediate = false) {
  if (!modeTabsNav || !modeTabsIndicator) return;
  const activeTab = modeTabsNav.querySelector('.mode-tab.active');
  if (!activeTab) return;
  const left = activeTab.offsetLeft;
  const width = activeTab.offsetWidth;
  if (!width) return;
  if (immediate) modeTabsIndicator.style.transition = 'none';
  modeTabsIndicator.style.width = `${width}px`;
  modeTabsIndicator.style.transform = `translate3d(${left}px, 0, 0)`;
  modeTabsIndicator.classList.add('ready');
  modeTabsNav.classList.add('has-indicator');
  if (immediate) {
    void modeTabsIndicator.offsetWidth;
    modeTabsIndicator.style.transition = '';
  }
}

function triggerPaneReveal(el) {
  if (!el) return;
  el.classList.remove('ou-pane-enter');
  void el.offsetWidth;
  el.classList.add('ou-pane-enter');
}

function switchMode(mode) {
  activeMode = mode;
  if (launcherOverlay) launcherOverlay.dataset.activeMode = mode;
  tabModeSamp.classList.toggle('active', mode === 'samp');
  tabModeSandbox?.classList.toggle('active', mode === 'sandbox');
  tabModeSp.classList.toggle('active', mode === 'sp');
  tabModeCoop?.classList.toggle('active', mode === 'coop');
  paneSamp.style.display = mode === 'samp' ? 'flex' : 'none';
  if (paneSandbox) paneSandbox.style.display = mode === 'sandbox' ? 'flex' : 'none';
  paneSp.style.display = mode === 'sp' ? 'flex' : 'none';
  if (paneCoop) paneCoop.classList.toggle('active', mode === 'coop');
  const activePane = mode === 'samp' ? paneSamp : mode === 'sandbox' ? paneSandbox : mode === 'sp' ? paneSp : paneCoop;
  triggerPaneReveal(activePane);
  requestAnimationFrame(() => updateModeTabsIndicator(false));
  if (mode === 'sandbox') fetchSandboxRooms();
  if (mode === 'coop') fetchCoopRooms();
}

window.addEventListener('resize', () => updateModeTabsIndicator(true));
if (document.fonts && document.fonts.ready) {
  document.fonts.ready.then(() => updateModeTabsIndicator(true));
}
if (launcherOverlay) launcherOverlay.dataset.activeMode = 'samp';
requestAnimationFrame(() => updateModeTabsIndicator(true));

// Open UI cursor spotlight glow on interactive cards (desktop pointer only)
launcherOverlay?.addEventListener('pointermove', (e) => {
  if (e.pointerType !== 'mouse') return;
  const card = e.target.closest('.sb-room-card, .sb-city-card, .ny-sandbox-banner, .sb-studio-card, .coop-section-card, .coop-create-card');
  if (!card) return;
  if (!card.classList.contains('ou-spotlight')) card.classList.add('ou-spotlight');
  const rect = card.getBoundingClientRect();
  card.style.setProperty('--mx', `${e.clientX - rect.left}px`);
  card.style.setProperty('--my', `${e.clientY - rect.top}px`);
}, { passive: true });

tabModeSamp.addEventListener('click', () => switchMode('samp'));
tabModeSandbox?.addEventListener('click', () => switchMode('sandbox'));
tabModeSp.addEventListener('click', () => switchMode('sp'));
tabModeCoop?.addEventListener('click', () => switchMode('coop'));
btnResumeGame.addEventListener('click', closeLauncherModal);

btnToggleDirect?.addEventListener('click', () => {
  if (!sampConnectBar) return;
  const open = sampConnectBar.classList.toggle('drawer-open');
  btnToggleDirect.classList.toggle('active', open);
  btnToggleDirect.innerHTML = open ? '<span>Скрыть ввод IP</span><span>▴</span>' : '<span>Подключиться по IP:Port</span><span>▾</span>';
  if (open) setTimeout(() => inpAddr.focus(), 40);
});

btnToggleSbCreate?.addEventListener('click', () => {
  if (!sbCreateBar) return;
  const open = sbCreateBar.classList.toggle('drawer-open');
  btnToggleSbCreate.textContent = open ? '✕ Скрыть форму' : '+ Создать комнату';
  if (open) {
    sbCreateBar.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
    setTimeout(() => sbName?.focus(), 60);
  }
});

// Visual 5-City Picker synced to #sb-city
document.querySelectorAll('#sb-city-grid .sb-city-card').forEach((card) => {
  card.addEventListener('click', () => {
    const val = card.getAttribute('data-sb-city') || '0';
    if (sbCity) sbCity.value = val;
    document.querySelectorAll('#sb-city-grid .sb-city-card').forEach((c) => c.classList.toggle('active', c === card));
  });
});

// Segmented Living World control synced to #sb-living
document.querySelectorAll('#sb-living-seg .sb-seg-btn').forEach((btn) => {
  btn.addEventListener('click', () => {
    const val = btn.getAttribute('data-sb-living') || '1:85:0';
    if (sbLiving) sbLiving.value = val;
    document.querySelectorAll('#sb-living-seg .sb-seg-btn').forEach((b) => b.classList.toggle('active', b === btn));
  });
});

// Quick 1-click Sandbox 24/7 entry from SA-MP bar
btnQuickSandbox?.addEventListener('click', async () => {
  if (!sandboxRoomsList.length) await fetchSandboxRooms();
  const target = sandboxRoomsList.find((r) => r.permanent) || sandboxRoomsList[0];
  if (target) {
    connectToRoom(target.host, target.port, '');
  } else {
    switchMode('sandbox');
  }
});

// SA-MP Category Quick Chips
document.querySelectorAll('#samp-cat-chips .cat-chip').forEach((chip) => {
  chip.addEventListener('click', () => {
    activeCategory = chip.getAttribute('data-cat') || 'all';
    document.querySelectorAll('#samp-cat-chips .cat-chip').forEach((c) => c.classList.toggle('active', c === chip));
    if (activeSubtab !== 'internet') {
      activeSubtab = 'internet';
      subtabInternet.classList.add('active');
      subtabFavorites.classList.remove('active');
    }
    renderServerTable();
    scheduleAutoPingVisible();
  });
});

bindReliableTap(btnOpenMenu, () => {
  if (ingameMenuOpen) closeIngameMenu();
  else openIngameMenu('game');
});
bindReliableTap(hudRestore, () => {
  openIngameMenu('game');
});

btnDisconnect.addEventListener('click', () => {
  const mod = window.__gtasaModule;
  if (mod && typeof mod.ccall === 'function') {
    try {
      mod.ccall('Samp_WebDisconnect', null, [], []);
    } catch {}
  }
  queryPreview.textContent = 'Отключено от сервера. Выберите новый сервер или закройте окно.';
});

// ---- Server List Data & Query ----
function isFavorite(ip) {
  return favorites.some((f) => f.ip.toLowerCase() === ip.toLowerCase());
}

function toggleFavorite(srv) {
  const idx = favorites.findIndex((f) => f.ip.toLowerCase() === srv.ip.toLowerCase());
  if (idx >= 0) {
    favorites.splice(idx, 1);
  } else {
    favorites.push({
      ip: srv.ip,
      host: srv.host,
      port: srv.port,
      hostname: srv.hostname || srv.ip,
      gamemode: srv.gamemode || '',
      language: srv.language || '',
      players: srv.players || 0,
      maxPlayers: srv.maxPlayers || 0,
      passworded: Boolean(srv.passworded),
      version: srv.version || '0.3.7',
      omp: Boolean(srv.omp),
    });
  }
  saveFavorites(favorites);
  updateCounts();
  renderServerTable();
}

function updateCounts() {
  cntInternet.textContent = internetServers.length ? `(${internetServers.length})` : '';
  cntFavorites.textContent = `(${favorites.length})`;
  if (cntRecent) cntRecent.textContent = `(${recentServers.length})`;
}

async function fetchMasterlist() {
  srvTbody.innerHTML = '<tr><td colspan="8" class="empty-state">Загрузка живого списка серверов SA-MP 0.3.7 / open.mp…</td></tr>';
  try {
    const resp = await fetch('/api/samp-masterlist', { cache: 'no-store' });
    const data = await resp.json();
    internetServers = Array.isArray(data.servers) ? data.servers : [];
    updateCounts();
    renderServerTable();
    scheduleAutoPingVisible();
    if (globalOnlineText) {
      const totalSrv = data.total || internetServers.length;
      const totalPly = typeof data.totalPlayers === 'number'
        ? data.totalPlayers
        : internetServers.reduce((acc, s) => acc + (s.players || 0), 0);
      const fmt = (n) => Number(n || 0).toLocaleString('ru-RU');
      globalOnlineText.textContent = `${fmt(totalSrv)} серверов • ${fmt(totalPly)} онлайн`;
    }
    if (internetServers.length > 0 && !inpAddr.value.trim()) {
      const firstOpen = internetServers.find((s) => !s.passworded) || internetServers[0];
      inpAddr.value = firstOpen.ip;
    }
    const isCompact = window.innerWidth <= 768;
    queryPreview.textContent = isCompact
      ? `Серверов: ${internetServers.length} (в сети: ${data.total || internetServers.length}) • тап по серверу для пинга`
      : `Загружено ${internetServers.length} серверов (всего в сети: ${data.total || internetServers.length}) — клик для пинга, двойной клик для входа`;
  } catch (err) {
    srvTbody.innerHTML = `<tr><td colspan="8" class="empty-state">Не удалось загрузить список серверов: ${escapeHtml(String(err))}</td></tr>`;
  }
}

let autoPingTimer = null;
let autoPingSeq = 0;

function scheduleAutoPingVisible() {
  if (autoPingTimer) clearTimeout(autoPingTimer);
  autoPingTimer = setTimeout(async () => {
    const mySeq = ++autoPingSeq;
    const visible = getFilteredServers().slice(0, 15);
    const toPing = visible
      .filter((s) => !pingCache.has(s.ip))
      .map((s) => s.ip);
    if (!toPing.length) return;
    try {
      const resp = await fetch('/api/samp-ping-batch', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ servers: toPing }),
      });
      if (!resp.ok || mySeq !== autoPingSeq) return;
      const data = await resp.json();
      const res = data?.results || {};
      let updated = false;
      for (const [ip, info] of Object.entries(res)) {
        if (!pingCache.has(ip)) {
          pingCache.set(ip, info);
          updated = true;
        }
      }
      if (updated && mySeq === autoPingSeq) renderServerTable();
    } catch {}
  }, 350);
}

// Auto-refresh active Sandbox rooms every 15s while Sandbox tab is open
setInterval(() => {
  if (launcherOpen && activeMode === 'sandbox') {
    fetchSandboxRooms().catch(() => {});
  }
}, 15000);

async function queryServerInfo(host, port) {
  const ip = `${host}:${port}`;
  try {
    const resp = await fetch(`/api/samp-query?host=${encodeURIComponent(host)}&port=${port}`, { cache: 'no-store' });
    const info = await resp.json();
    pingCache.set(ip, info);
    // Update matching favorite entry if present
    const fav = favorites.find((f) => f.ip.toLowerCase() === ip.toLowerCase());
    if (fav && info.online) {
      fav.hostname = info.hostname || fav.hostname;
      fav.gamemode = info.gamemode || fav.gamemode;
      fav.language = info.language || fav.language;
      fav.players = info.players ?? fav.players;
      fav.maxPlayers = info.maxPlayers ?? fav.maxPlayers;
      fav.passworded = Boolean(info.passworded);
      saveFavorites(favorites);
    }
    return info;
  } catch {
    return { online: false, host, port };
  }
}

async function refreshFavorites() {
  renderServerTable();
  if (favorites.length === 0) return;
  await Promise.all(favorites.map((f) => queryServerInfo(f.host, f.port)));
  renderServerTable();
}

function escapeHtml(s) {
  return String(s ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

function getFilteredServers() {
  const base = activeSubtab === 'favorites' ? favorites : (activeSubtab === 'recent' ? recentServers : internetServers);
  const q = inpSearch.value.trim().toLowerCase();
  const hidePass = activeSubtab === 'internet' && chkNoPass.checked;
  const onlyNonEmpty = activeSubtab === 'internet' && chkNonEmpty.checked;

  const list = base
    .map((s) => {
      const live = pingCache.get(s.ip);
      return {
        ...s,
        hostname: live?.online && live.hostname ? live.hostname : s.hostname,
        gamemode: live?.online && live.gamemode ? live.gamemode : s.gamemode,
        language: live?.online && live.language ? live.language : s.language,
        players: live?.online ? live.players : s.players,
        maxPlayers: live?.online ? live.maxPlayers : s.maxPlayers,
        ping: live ? (live.online ? live.ping : -1) : null,
      };
    })
    .filter((s) => {
      if (hidePass && s.passworded) return false;
      if (onlyNonEmpty && (s.players || 0) <= 0) return false;
      if (activeSubtab === 'internet' && activeCategory !== 'all') {
        const hay = `${s.hostname || ''} ${s.gamemode || ''} ${s.language || ''}`;
        if (activeCategory === 'ru') {
          const isRu = /(rus|ru\b|укра|ua\b|бел|by\b|снг|cis|казах|kz\b)/i.test(s.language || '') || /[А-Яа-яЁё]/.test(hay);
          if (!isRu) return false;
        } else if (activeCategory === 'rp') {
          if (!/(\brp\b|role\s*play|crmp|ролев|аризон|radmir|amazing|diamond|advance|evolve|trinity|samp-rp|black\s*russia|arizona)/i.test(hay)) return false;
        } else if (activeCategory === 'drift') {
          if (!/(drift|дрифт|\brds\b|touge|jdm)/i.test(hay)) return false;
        } else if (activeCategory === 'dm') {
          if (!/(\bdm\b|freeroam|stunt|gang|pvp|sandbox|выжив|dayz|zombie|зомби|war|arena|арена|tdm)/i.test(hay)) return false;
        } else if (activeCategory === 'omp') {
          if (!s.omp) return false;
        }
      }
      if (!q) return true;
      return (
        (s.hostname || '').toLowerCase().includes(q) ||
        (s.gamemode || '').toLowerCase().includes(q) ||
        (s.language || '').toLowerCase().includes(q) ||
        (s.ip || '').toLowerCase().includes(q)
      );
    });

  list.sort((a, b) => {
    let va = a[sortKey];
    let vb = b[sortKey];
    if (sortKey === 'players') {
      return ((va || 0) - (vb || 0)) * sortDir;
    }
    if (sortKey === 'ping') {
      const pa = va == null || va < 0 ? 99999 : va;
      const pb = vb == null || vb < 0 ? 99999 : vb;
      return (pa - pb) * sortDir;
    }
    return String(va || '').localeCompare(String(vb || '')) * sortDir;
  });
  return list;
}

// ---- Bento Quick-Start Hero Strip & Loading Tips ----
let bentoTopServer = null;
document.getElementById('bento-sandbox')?.addEventListener('click', () => {
  document.getElementById('btn-quick-sandbox')?.click();
});
document.getElementById('bento-sp')?.addEventListener('click', () => {
  closeLauncherModal();
  bootEngine({ spQuick: true });
});
document.getElementById('bento-coop')?.addEventListener('click', () => {
  switchMode('coop');
});
document.getElementById('bento-top-samp')?.addEventListener('click', () => {
  if (bentoTopServer && bentoTopServer.ip) {
    inpAddr.value = bentoTopServer.ip;
    inpPass.value = '';
    document.getElementById('btn-connect')?.click();
  } else {
    document.getElementById('btn-quick-sandbox')?.click();
  }
});

const BOOT_TIPS = [
  '💡 Нажмите F11 для открытия оригинального m0d_s0beit_sa v4.3.1.2 (работает и в Сюжете!)',
  '💡 Нажмите ESC для интерактивной карты San Andreas, пресетов графики и BTTF Time Machine',
  '💡 Нажмите F8 (или 📸 вверху), чтобы сделать чистый скриншот без интерфейса',
  '💡 В Co-op Сюжете: Y — позвать всех напарников к Хосту, G — сесть пассажиром к Хосту',
  '💡 В Песочнице 24/7: ЛКМ с кулаками кидает снежки, /bttf — машина времени DeLorean',
];
let bootTipIdx = 0;
setInterval(() => {
  const tipEl = document.getElementById('boot-tip');
  if (!tipEl || bootOverlay?.classList.contains('hidden')) return;
  bootTipIdx = (bootTipIdx + 1) % BOOT_TIPS.length;
  tipEl.textContent = BOOT_TIPS[bootTipIdx];
}, 3200);

function renderServerTable() {
  document.querySelectorAll('.srv-table thead th[data-sort]').forEach((th) => {
    th.classList.toggle('sorted', th.getAttribute('data-sort') === sortKey);
  });
  const list = getFilteredServers();
  if (list.length > 0 && activeSubtab === 'internet') {
    const top = list.find((s) => !s.password && (s.players || 0) > 0) || list[0];
    if (top) {
      bentoTopServer = top;
      const tEl = document.getElementById('bento-top-title');
      const sEl = document.getElementById('bento-top-sub');
      const bEl = document.getElementById('bento-top-badge');
      if (tEl) tEl.textContent = (top.hostname || top.ip || 'Топ SA-MP').slice(0, 28);
      if (sEl) sEl.textContent = `${top.players || 0}/${top.maxplayers || 1000} игроков • ${top.ip}`;
      if (bEl) bEl.textContent = `⚡ ${top.players || 0} ОНЛАЙН`;
    }
  }
  if (list.length === 0) {
    srvTbody.innerHTML =
      activeSubtab === 'favorites'
        ? '<tr><td colspan="8" class="empty-state">Список избранного пуст. Нажмите ★ на любом сервере или введите IP:Port выше.</td></tr>'
        : activeSubtab === 'recent'
          ? '<tr><td colspan="8" class="empty-state">Вы ещё не заходили ни на один сервер. История последних 10 серверов появится здесь.</td></tr>'
          : '<tr><td colspan="8" class="empty-state">По заданному фильтру серверы не найдены. Попробуйте сбросить категорию или поиск.</td></tr>';
    return;
  }

  const lockSvg = '<span class="srv-lock" title="Требуется пароль"><svg width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="11" width="16" height="10" rx="2"/><path d="M8 11V7a4 4 0 0 1 8 0v4"/></svg></span>';

  const rowsHtml = list.slice(0, 150).map((s) => {
    const fav = isFavorite(s.ip);
    const sel = s.ip === selectedIp ? ' selected' : '';
    const lock = s.passworded ? lockSvg : '';
    const curP = s.players || 0;
    const maxP = s.maxPlayers || 0;
    const fillPct = maxP > 0 ? Math.min(100, Math.round((curP / maxP) * 100)) : 0;
    const fillCls = fillPct >= 92 ? 'srv-cap-fill full' : fillPct >= 70 ? 'srv-cap-fill warm' : 'srv-cap-fill';
    const playersCls = curP === 0 ? 'srv-players zero' : 'srv-players';
    let pingHtml = '<span class="srv-ping" title="Нажмите на строку для замера пинга">—</span>';
    if (s.ping === -1) {
      pingHtml = '<span class="srv-ping bad">off</span>';
    } else if (typeof s.ping === 'number') {
      const cls = s.ping < 80 ? 'good' : s.ping < 160 ? 'mid' : 'bad';
      pingHtml = `<span class="srv-ping ${cls}">${s.ping} ms</span>`;
    }
    const verCls = s.omp ? 'pill-ver omp' : 'pill-ver';
    const mobileParts = [];
    if (s.gamemode) mobileParts.push(s.gamemode);
    if (s.language) mobileParts.push(s.language);
    if (typeof s.ping === 'number' && s.ping >= 0) mobileParts.push(`${s.ping} ms`);
    else if (s.version) mobileParts.push(s.version);
    const mobileMeta = mobileParts.join(' • ');
    return (
      `<tr class="${sel}" data-ip="${escapeHtml(s.ip)}" data-host="${escapeHtml(s.host)}" data-port="${s.port}">` +
      `<td class="col-fav"><button class="fav-star${fav ? ' active' : ''}" data-fav="${escapeHtml(s.ip)}" title="Избранное">★</button></td>` +
      `<td class="col-info"><div class="srv-name" title="${escapeHtml(s.hostname)}">${lock}<span>${escapeHtml(s.hostname)}</span></div><div class="srv-subline"><span class="srv-addr">${escapeHtml(s.ip)}</span><button class="srv-copy-ip" type="button" data-copy-ip="${escapeHtml(s.ip)}" title="Скопировать IP">копировать</button></div>${mobileMeta ? `<div class="srv-mobile-gm">${escapeHtml(mobileMeta)}</div>` : ''}</td>` +
      `<td class="col-players"><div class="srv-players-wrap"><div class="${playersCls}">${curP}<span class="max">/${maxP}</span></div><div class="srv-cap-bar"><div class="${fillCls}" style="width:${fillPct}%"></div></div></div></td>` +
      `<td class="col-ping">${pingHtml}</td>` +
      `<td class="col-gm srv-gm" title="${escapeHtml(s.gamemode)}">${escapeHtml(s.gamemode || '—')}</td>` +
      `<td class="col-lang srv-lang" title="${escapeHtml(s.language)}">${escapeHtml(s.language || '—')}</td>` +
      `<td class="col-ver"><span class="${verCls}">${escapeHtml(s.version || '0.3.7')}</span></td>` +
      `<td class="col-play"><button class="btn btn-primary btn-sm" data-play="${escapeHtml(s.ip)}">Играть</button></td>` +
      `</tr>`
    );
  });
  srvTbody.innerHTML = rowsHtml.join('');
}

srvTbody.addEventListener('click', async (e) => {
  const copyIpBtn = e.target.closest('[data-copy-ip]');
  if (copyIpBtn) {
    e.stopPropagation();
    const ip = copyIpBtn.getAttribute('data-copy-ip');
    await copyTextToClipboard(ip);
    showUiToast(`IP скопирован: ${ip}`, 1800);
    return;
  }
  const favBtn = e.target.closest('[data-fav]');
  if (favBtn) {
    e.stopPropagation();
    const ip = favBtn.getAttribute('data-fav');
    const srv = internetServers.find((s) => s.ip === ip) || favorites.find((s) => s.ip === ip) || parseAddress(ip);
    if (srv) toggleFavorite(srv);
    return;
  }
  const playBtn = e.target.closest('[data-play]');
  if (playBtn) {
    e.stopPropagation();
    const ip = playBtn.getAttribute('data-play');
    inpAddr.value = ip;
    connectFromInputs();
    return;
  }
  const tr = e.target.closest('tr[data-ip]');
  if (!tr) return;
  const ip = tr.getAttribute('data-ip');
  const host = tr.getAttribute('data-host');
  const port = parseInt(tr.getAttribute('data-port'), 10) || 7777;
  selectedIp = ip;
  inpAddr.value = ip;
  renderServerTable();
  queryPreview.textContent = `Опрос сервера ${ip}…`;
  const info = await queryServerInfo(host, port);
  renderServerTable();
  if (info.online) {
    queryPreview.textContent = `Онлайн: ${info.hostname} • ${info.players}/${info.maxPlayers} игроков • ${info.ping} ms • ${info.gamemode}`;
  } else {
    queryPreview.textContent = `Сервер ${ip} не ответил на UDP Query (таймаут 1.5 сек — подключение всё равно можно попробовать)`;
  }
});

srvTbody.addEventListener('dblclick', (e) => {
  const tr = e.target.closest('tr[data-ip]');
  if (!tr) return;
  inpAddr.value = tr.getAttribute('data-ip');
  connectFromInputs();
});

document.querySelectorAll('.srv-table thead th[data-sort]').forEach((th) => {
  th.addEventListener('click', () => {
    const key = th.getAttribute('data-sort');
    if (sortKey === key) sortDir = -sortDir;
    else {
      sortKey = key;
      sortDir = key === 'players' ? -1 : 1;
    }
    renderServerTable();
    scheduleAutoPingVisible();
  });
});

subtabInternet.addEventListener('click', () => {
  activeSubtab = 'internet';
  subtabInternet.classList.add('active');
  subtabFavorites.classList.remove('active');
  subtabRecent?.classList.remove('active');
  renderServerTable();
  scheduleAutoPingVisible();
});
subtabFavorites.addEventListener('click', () => {
  activeSubtab = 'favorites';
  subtabFavorites.classList.add('active');
  subtabInternet.classList.remove('active');
  subtabRecent?.classList.remove('active');
  refreshFavorites();
});
subtabRecent?.addEventListener('click', () => {
  activeSubtab = 'recent';
  subtabRecent.classList.add('active');
  subtabInternet.classList.remove('active');
  subtabFavorites.classList.remove('active');
  renderServerTable();
  scheduleAutoPingVisible();
});
inpSearch.addEventListener('input', () => { renderServerTable(); scheduleAutoPingVisible(); });
chkNoPass.addEventListener('change', () => { renderServerTable(); scheduleAutoPingVisible(); });
chkNonEmpty.addEventListener('change', () => { renderServerTable(); scheduleAutoPingVisible(); });
btnRefreshList.addEventListener('click', () => {
  if (activeSubtab === 'favorites') refreshFavorites();
  else fetchMasterlist();
});

btnPingAddr.addEventListener('click', async () => {
  const parsed = parseAddress(inpAddr.value);
  if (!parsed) {
    queryPreview.textContent = 'Введите корректный адрес вида IP:Port (например 185.169.134.67:7777)';
    return;
  }
  queryPreview.textContent = `Опрос ${parsed.ip}…`;
  const info = await queryServerInfo(parsed.host, parsed.port);
  renderServerTable();
  if (info.online) {
    queryPreview.textContent = `Онлайн: ${info.hostname} • ${info.players}/${info.maxPlayers} • ${info.ping} ms • ${info.gamemode}`;
  } else {
    queryPreview.textContent = `Сервер ${parsed.ip} не ответил на UDP Query`;
  }
});

btnAddFav.addEventListener('click', async () => {
  const parsed = parseAddress(inpAddr.value);
  if (!parsed) {
    queryPreview.textContent = 'Сначала введите IP:Port для добавления в избранное';
    return;
  }
  if (!isFavorite(parsed.ip)) {
    const info = await queryServerInfo(parsed.host, parsed.port);
    toggleFavorite({
      ip: parsed.ip,
      host: parsed.host,
      port: parsed.port,
      hostname: info.online && info.hostname ? info.hostname : parsed.ip,
      gamemode: info.gamemode || '',
      language: info.language || '',
      players: info.players || 0,
      maxPlayers: info.maxPlayers || 0,
      passworded: Boolean(info.passworded),
      version: '0.3.7',
    });
    queryPreview.textContent = `Добавлено в избранное: ${parsed.ip}`;
  } else {
    queryPreview.textContent = `${parsed.ip} уже есть в избранном`;
  }
});

function connectFromInputs() {
  const parsed = parseAddress(inpAddr.value);
  if (!parsed) {
    queryPreview.textContent = 'Укажите адрес SA-MP сервера (например, 185.169.134.67:7777)';
    inpAddr.focus();
    return;
  }
  const nick = sanitizeNickname(inpNick.value);
  inpNick.value = nick;
  const pass = inpPass.value || '';
  localStorage.setItem(LS_NICK, nick);
  localStorage.setItem(LS_ADDR, parsed.ip);
  recordRecentServer(parsed);

  if (engineStarted && window.__gtasaModule) {
    closeLauncherModal();
    try {
      window.__gtasaModule.ccall(
        'Samp_WebConnect',
        null,
        ['string', 'number', 'string', 'string'],
        [parsed.host, parsed.port, nick, pass]
      );
    } catch (err) {
      console.error('[openSAMP] Samp_WebConnect error:', err);
    }
    return;
  }

  closeLauncherModal();
  bootEngine({
    samp: parsed.ip,
    name: nick,
    password: pass,
  });
}

btnConnect.addEventListener('click', connectFromInputs);
inpAddr.addEventListener('keydown', (e) => {
  if (e.key === 'Enter') connectFromInputs();
});

btnStartSp.addEventListener('click', () => {
  closeLauncherModal();
  if (!engineStarted) bootEngine({ spQuick: false });
});
btnStartSpQuick.addEventListener('click', () => {
  closeLauncherModal();
  if (!engineStarted) bootEngine({ spQuick: true });
});
document.getElementById('btn-start-sp-100pct')?.addEventListener('click', async () => {
  closeLauncherModal();
  if (!engineStarted) {
    try { await fetch100PctSaveBuf(); } catch {}
    bootEngine({ spQuick: true, autoLoadSlot: 8 });
  } else {
    load100PctSaveNow();
  }
});

// ---- On-Demand Sandbox Rooms UI ----
const LS_SB_TOKENS = 'opensamp_sandbox_tokens_v1';
let sandboxRoomsList = [];

function loadSandboxTokens() {
  try {
    const raw = localStorage.getItem(LS_SB_TOKENS);
    const parsed = raw ? JSON.parse(raw) : {};
    return parsed && typeof parsed === 'object' ? parsed : {};
  } catch {
    return {};
  }
}

function saveSandboxToken(port, token) {
  const map = loadSandboxTokens();
  if (token) map[String(port)] = token;
  else delete map[String(port)];
  try { localStorage.setItem(LS_SB_TOKENS, JSON.stringify(map)); } catch {}
}

async function copyTextToClipboard(text) {
  try {
    if (navigator.clipboard && navigator.clipboard.writeText) {
      await navigator.clipboard.writeText(text);
      return true;
    }
  } catch {}
  const ta = document.createElement('textarea');
  ta.value = text;
  ta.style.position = 'fixed';
  ta.style.opacity = '0';
  document.body.appendChild(ta);
  ta.select();
  try { document.execCommand('copy'); } catch {}
  document.body.removeChild(ta);
  return true;
}

function connectToRoom(host, port, password = '') {
  inpAddr.value = `${host}:${port}`;
  inpPass.value = password || '';
  connectFromInputs();
}

function setSandboxStatus(fullText, shortText = null) {
  if (sbStatusText) sbStatusText.textContent = fullText;
  if (sbStatusMobile) sbStatusMobile.textContent = shortText || fullText;
}

function renderSandboxRooms() {
  if (!sbRoomsTbody) return;
  if (cntSandbox) {
    cntSandbox.textContent = String(sandboxRoomsList.length);
    cntSandbox.style.display = sandboxRoomsList.length > 0 ? 'inline-block' : 'none';
  }
  if (!sandboxRoomsList.length) {
    sbRoomsTbody.innerHTML = '<div class="sb-rooms-empty">Нет активных Sandbox-комнат. Создайте свой выделенный сервер ниже!</div>';
    return;
  }
  const tokens = loadSandboxTokens();
  sbRoomsTbody.innerHTML = sandboxRoomsList
    .map((r) => {
      const canStop = !r.permanent && Boolean(tokens[String(r.port)]);
      const art = CITY_ART[r.city] || CITY_ART[0];
      const statusBadge = r.online
        ? '<span class="sb-badge sb-badge-live">● Онлайн</span>'
        : '<span class="sb-badge sb-badge-boot">Запуск…</span>';
      const badge247 = r.permanent ? '<span class="sb-badge sb-badge-247">24/7</span>' : '';
      const badgeLiving = r.livingWorld !== 0 ? '<span class="sb-badge sb-badge-living">Живой мир</span>' : '';
      const badgePolice = (r.police || 0) > 0 ? '<span class="sb-badge sb-badge-police">Полиция</span>' : '';
      const lockBadge = r.passworded ? '<span class="sb-badge sb-badge-lock" title="Комната с паролем">🔒 Пароль</span>' : '';
      const inviteUrl = `${location.origin}/?samp=${encodeURIComponent(r.ip)}`;
      const curP = r.players || 0;
      const maxP = r.maxPlayers || 32;
      const pct = Math.min(100, Math.round((curP / Math.max(1, maxP)) * 100));
      const playersCls = curP === 0 ? 'sb-card-players zero' : 'sb-card-players';
      return `<article class="sb-room-card${r.permanent ? ' permanent' : ''}" data-sb-port="${r.port}">
        <div class="sb-card-banner" style="background-image:url('${art}')">
          <div class="sb-card-badges">${statusBadge}${badge247}${badgeLiving}${badgePolice}${lockBadge}</div>
          <div class="sb-card-banner-bottom">
            <div class="sb-card-name" title="${escapeHtml(r.name)}">${escapeHtml(r.name)}</div>
            <div class="sb-card-city">${escapeHtml(r.cityName)}</div>
          </div>
        </div>
        <div class="sb-card-body">
          <div class="sb-card-meta-row">
            <button type="button" class="sb-card-addr-btn" data-sb-copy-ip="${escapeHtml(r.ip)}" title="Скопировать IP для SA-MP клиента на ПК">
              <span class="sb-card-addr-tag">PC + Web</span>
              <span>${escapeHtml(r.ip)}</span>
            </button>
            <div class="${playersCls}">${curP} / ${maxP}</div>
          </div>
          <div class="sb-card-bar"><div class="sb-card-bar-fill" style="width:${pct}%"></div></div>
          <div class="sb-card-actions">
            <button type="button" class="btn btn-primary btn-sm" data-sb-join="${escapeHtml(r.host)}" data-sb-port="${r.port}" data-sb-pass="${r.passworded ? '1' : '0'}">▶ Играть</button>
            <button type="button" class="btn btn-sm" data-sb-copy="${escapeHtml(inviteUrl)}" title="Скопировать ссылку для друзей">Ссылка</button>
            ${canStop ? `<button type="button" class="btn btn-danger btn-sm" data-sb-stop="${r.port}" title="Остановить комнату">Стоп</button>` : ''}
          </div>
        </div>
      </article>`;
    })
    .join('');
}

async function fetchSandboxRooms() {
  if (!sbStatusText && !sbStatusMobile) return;
  setSandboxStatus('Обновление комнат…', 'Обновление…');
  try {
    const resp = await fetch('/api/sandbox/rooms', { cache: 'no-store' });
    const data = await resp.json();
    if (!data.enabled) {
      setSandboxStatus('Sandbox-сервер не настроен на этом хосте', 'Недоступно');
      if (btnSbCreate) btnSbCreate.disabled = true;
      sandboxRoomsList = [];
      renderSandboxRooms();
      return;
    }
    if (btnSbCreate) btnSbCreate.disabled = false;
    sandboxRoomsList = Array.isArray(data.rooms) ? data.rooms : [];
    const maxR = data.maxRooms || 10;
    setSandboxStatus(`Активно комнат: ${sandboxRoomsList.length} / ${maxR}`, `Комнат: ${sandboxRoomsList.length} / ${maxR}`);
    renderSandboxRooms();
  } catch (err) {
    setSandboxStatus(`Ошибка загрузки комнат: ${err.message}`, 'Ошибка загрузки');
  }
}

btnSbRefresh?.addEventListener('click', fetchSandboxRooms);
btnSbRefreshMobile?.addEventListener('click', fetchSandboxRooms);

btnSbCreate?.addEventListener('click', async () => {
  const nick = sanitizeNickname(inpNick.value);
  inpNick.value = nick;
  localStorage.setItem(LS_NICK, nick);
  const roomName = (sbName?.value || '').trim() || `Песочница ${nick}`;
  const [wStr, tStr] = String(sbPreset?.value || '10:12').split(':');
  const [lwStr, densStr, polStr] = String(sbLiving?.value || '1:85:0').split(':');
  const maxPlayers = Math.max(2, Math.min(32, parseInt(sbMaxPlayers?.value || '16', 10) || 16));
  const password = (sbPass?.value || '').trim();
  const city = parseInt(sbCity?.value || '0', 10) || 0;

  btnSbCreate.disabled = true;
  const origLabel = btnSbCreate.textContent;
  btnSbCreate.textContent = 'Запуск сервера…';
  setSandboxStatus('Запускаем выделенный open.mp сервер…', 'Запуск…');

  try {
    const resp = await fetch('/api/sandbox/rooms', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        name: roomName,
        maxPlayers,
        password,
        city,
        weather: parseInt(wStr, 10) || 10,
        time: parseInt(tStr, 10) || 12,
        livingWorld: parseInt(lwStr, 10) ? 1 : 0,
        density: parseInt(densStr, 10) || 85,
        police: parseInt(polStr, 10) || 0,
      }),
    });
    const data = await resp.json();
    if (!resp.ok || !data.ok || !data.room) {
      throw new Error(data.error || `HTTP ${resp.status}`);
    }
    if (data.adminToken) saveSandboxToken(data.room.port, data.adminToken);
    const inviteUrl = `${location.origin}/?samp=${encodeURIComponent(data.room.ip)}`;
    copyTextToClipboard(inviteUrl).catch(() => {});
    queryPreview.textContent = `Комната "${data.room.name}" запущена (${data.room.ip})! Ссылка для друзей скопирована.`;
    await fetchSandboxRooms();
    connectToRoom(data.room.host, data.room.port, password);
  } catch (err) {
    setSandboxStatus(`Ошибка: ${err.message}`, 'Ошибка');
    queryPreview.textContent = `Не удалось создать комнату: ${err.message}`;
  } finally {
    btnSbCreate.disabled = false;
    btnSbCreate.textContent = origLabel;
  }
});

sbRoomsTbody?.addEventListener('click', async (e) => {
  const copyIpBtn = e.target.closest('button[data-sb-copy-ip]');
  if (copyIpBtn) {
    const ip = copyIpBtn.getAttribute('data-sb-copy-ip');
    await copyTextToClipboard(ip);
    showUiToast(`Адрес комнаты скопирован: ${ip}`, 2000);
    return;
  }
  const copyBtn = e.target.closest('button[data-sb-copy]');
  if (copyBtn) {
    const url = copyBtn.getAttribute('data-sb-copy');
    await copyTextToClipboard(url);
    const prev = copyBtn.textContent;
    copyBtn.textContent = '✓ Скопировано';
    queryPreview.textContent = `Ссылка для друзей скопирована: ${url}`;
    showUiToast('Ссылка для друзей скопирована! Отправьте её в чат', 2200);
    setTimeout(() => { copyBtn.textContent = prev; }, 1600);
    return;
  }
  const stopBtn = e.target.closest('button[data-sb-stop]');
  if (stopBtn) {
    const port = parseInt(stopBtn.getAttribute('data-sb-stop'), 10);
    const tokens = loadSandboxTokens();
    const token = tokens[String(port)] || '';
    stopBtn.disabled = true;
    try {
      const resp = await fetch(`/api/sandbox/rooms/${port}`, {
        method: 'DELETE',
        headers: { 'X-Sandbox-Token': token },
      });
      const data = await resp.json();
      if (data.ok) {
        saveSandboxToken(port, null);
        await fetchSandboxRooms();
      } else {
        queryPreview.textContent = data.error || 'Не удалось остановить комнату';
      }
    } catch {}
    return;
  }
  const joinBtn = e.target.closest('button[data-sb-join]');
  if (joinBtn) {
    const host = joinBtn.getAttribute('data-sb-join');
    const port = parseInt(joinBtn.getAttribute('data-sb-port'), 10);
    const needsPass = joinBtn.getAttribute('data-sb-pass') === '1';
    let pass = '';
    if (needsPass) {
      pass = window.prompt('Введите пароль комнаты:', '') || '';
      if (!pass) return;
    }
    connectToRoom(host, port, pass);
  }
});

// ---- Boot Progress Helpers ----
function setProgress(pct, statusText, metaText) {
  const clamped = Math.max(0, Math.min(100, pct));
  bootBar.style.width = `${clamped.toFixed(1)}%`;
  bootPct.textContent = `${Math.round(clamped)}%`;
  if (statusText) bootStatus.textContent = statusText;
  if (metaText) bootMeta.textContent = metaText;
  if (bootSampBar) bootSampBar.style.width = `${clamped.toFixed(1)}%`;
  if (bootSampStatus && statusText) bootSampStatus.textContent = statusText;
}

function showError(msg) {
  bootOverlay.classList.add('visible');
  bootOverlay.classList.remove('hidden');
  const box = bootOverlay.classList.contains('samp-boot') && bootSampError ? bootSampError : bootError;
  box.style.display = 'block';
  box.textContent = msg;
  console.error('[GTASA-Web]', msg);
}

function ensureDirs(FS, filePath) {
  const parts = filePath.split('/');
  let cur = '';
  for (let i = 1; i < parts.length - 1; i++) {
    cur += '/' + parts[i];
    try { FS.mkdir(cur); } catch {}
  }
}

async function fetchCachedBytes(cache, url, rangeHeader = null) {
  if (rangeHeader === 'bytes=0--1') return { buf: new Uint8Array(0), cached: true };
  const cacheKey = rangeHeader ? `${url}#${rangeHeader}` : url;
  if (cache) {
    const hit = await cache.match(cacheKey);
    if (hit) return { buf: new Uint8Array(await hit.arrayBuffer()), cached: true };
  }
  const headers = rangeHeader ? { Range: rangeHeader } : {};
  let lastErr = null;
  for (let attempt = 0; attempt < 4; attempt++) {
    try {
      const resp = await fetch(url, { headers });
      if (resp.ok || resp.status === 206) {
        const arr = await resp.arrayBuffer();
        if (cache) {
          try {
            await cache.put(cacheKey, new Response(arr, { status: 200 }));
          } catch {}
        }
        return { buf: new Uint8Array(arr), cached: false };
      }
      lastErr = new Error(`HTTP ${resp.status} for ${url}`);
      if (resp.status >= 400 && resp.status < 500 && resp.status !== 408 && resp.status !== 429) {
        break;
      }
    } catch (err) {
      lastErr = err;
    }
    await new Promise((r) => setTimeout(r, 250 * (attempt + 1)));
  }
  throw lastErr || new Error(`Fetch failed for ${url}`);
}

async function bootEngine(opts = {}) {
  if (engineBooting || engineStarted) return;
  engineBooting = true;

  const isSampBoot = Boolean(opts.samp);
  window.__sampEngineLoadPct = 0;
  bootOverlay.classList.toggle('samp-boot', isSampBoot);
  bootOverlay.classList.add('visible');
  bootOverlay.classList.remove('hidden');
  bootOverlay.style.display = 'flex';
  if (bootError) bootError.style.display = 'none';
  if (bootSampError) bootSampError.style.display = 'none';

  if (isSampBoot) {
    if (bootSampTitle) bootSampTitle.textContent = `openSAMP 0.3.7-R5 • ${opts.samp}`;
    if (bootSampStatus) bootSampStatus.textContent = `Подготовка к подключению (${opts.name || 'Player'})…`;
  } else {
    bootTitle.textContent = 'GTA: San Andreas';
    bootSubtitle.textContent = 'WebAssembly + WebGL2 • Потоковая загрузка мира';
  }

  if (!window.crossOriginIsolated) {
    showError(
      'SharedArrayBuffer недоступен (страница не в режиме crossOriginIsolated).\n' +
      'Откройте игру через http://localhost:8080 (web/server.mjs с COOP/COEP заголовками).'
    );
    return;
  }

  try {
    setProgress(3, 'Загрузка манифеста ресурсов…');
    const manifestResp = await fetch('/manifest.json');
    if (!manifestResp.ok) throw new Error(`Failed to fetch /manifest.json (HTTP ${manifestResp.status})`);
    const manifest = await manifestResp.json();

    setProgress(7, 'Загрузка WebAssembly движка…');
    const modFactory = await new Promise((resolve, reject) => {
      if (typeof window.createGTASA === 'function') {
        resolve(window.createGTASA);
        return;
      }
      const script = document.createElement('script');
      script.src = '/dist/gta_sa.js';
      script.onload = () => {
        if (typeof window.createGTASA === 'function') resolve(window.createGTASA);
        else reject(new Error('createGTASA not exported by /dist/gta_sa.js'));
      };
      script.onerror = () => reject(new Error('Не удалось загрузить /dist/gta_sa.js — сначала соберите build/web!'));
      document.head.appendChild(script);
    });

    const jobs = [];
    for (const f of manifest.tier1) {
      jobs.push({
        vfsPath: `/data/${f.lower}`,
        url: `/assets/${f.path.split('/').map(encodeURIComponent).join('/')}`,
        size: f.size,
        range: null,
      });
    }
    for (const [lower, info] of Object.entries(manifest.tier2)) {
      jobs.push({
        vfsPath: `/data/${lower}`,
        url: `/assets/${info.path.split('/').map(encodeURIComponent).join('/')}`,
        size: info.headerBytes,
        range: `bytes=0-${info.headerBytes - 1}`,
      });
    }

    const totalBytes = jobs.reduce((acc, j) => acc + j.size, 0);
    let doneBytes = 0;
    let cachedCount = 0;
    const tStart = performance.now();

    let cache = null;
    try {
      cache = await caches.open('gtasa-tier1-v1');
    } catch {}

    const fetchedFiles = new Array(jobs.length);
    let nextIdx = 0;
    const CONCURRENCY = 8;
    const dlStartPct = isSampBoot ? 10 : 10;
    const dlSpanPct = isSampBoot ? 58 : 78;

    async function worker() {
      while (true) {
        const idx = nextIdx++;
        if (idx >= jobs.length) break;
        const job = jobs[idx];
        const { buf, cached } = await fetchCachedBytes(cache, job.url, job.range);
        fetchedFiles[idx] = { vfsPath: job.vfsPath, buf };
        doneBytes += job.size;
        if (cached) cachedCount++;
        const elapsed = Math.max(0.1, (performance.now() - tStart) / 1000);
        const speedMBs = (doneBytes / 1048576) / elapsed;
        const pct = dlStartPct + (doneBytes / Math.max(1, totalBytes)) * dlSpanPct;
        setProgress(
          pct,
          `Загрузка ядра (${(doneBytes / 1048576).toFixed(1)} / ${(totalBytes / 1048576).toFixed(1)} MB)…`,
          `${speedMBs.toFixed(1)} MB/s • ${cachedCount}/${jobs.length} из кэша • ${(manifest.tier2Bytes / 1048576).toFixed(0)} MB мира стримятся на лету`
        );
      }
    }

    await Promise.all(Array.from({ length: CONCURRENCY }, () => worker()));

    setProgress(isSampBoot ? 72 : 90, 'Монтирование виртуальной ФС и IndexedDB…');

    const tier2Lines = Object.entries(manifest.tier2)
      .map(([lower, info]) => `${lower} ${info.size}`)
      .join('\n') + '\n';

    const launchArgs = ['--data', '/data'];
    if (isSampBoot) {
      launchArgs.push('--samp', opts.samp);
      if (opts.name) launchArgs.push('--samp-name', opts.name);
      if (opts.password) launchArgs.push('--samp-password', opts.password);
    }

    canvasTransferred = true;
    const Module = await modFactory({
      canvas,
      locateFile: (p) => `/dist/${p}`,
      arguments: launchArgs,
      print: (txt) => console.log('[gtasa]', txt),
      printErr: (txt) => {
        console.warn('[gtasa]', txt);
        if (typeof txt === 'string' && /worker sent an error|Uncaught RuntimeError|Aborted\(/i.test(txt)) {
          handleFatalEngineError(txt);
        }
      },
      onAbort: (what) => handleFatalEngineError(`WASM Abort: ${what}`),
      preRun: [
        (mod) => {
          const FS = mod.FS;
          const envParam = new URLSearchParams(location.search).get('env');
          if (envParam && mod.ENV) {
            for (const pair of envParam.split(',')) {
              const eq = pair.indexOf('=');
              if (eq > 0) mod.ENV[pair.slice(0, eq)] = pair.slice(eq + 1);
            }
          }
          if (opts.spQuick && mod.ENV) {
            mod.ENV.GTASA_PORT_PLAY = '1';
          }
          try { FS.mkdir('/data'); } catch {}
          try { FS.mkdir('/user'); } catch {}

          const ensurePcMenuStyle = () => {
            try {
              const iniPath = '/user/sa.ini';
              let exists = false;
              try { exists = Boolean(FS.analyzePath(iniPath).exists); } catch {}
              const migrated = (() => {
                try { return localStorage.getItem('opensamp_pc_menu_v1') === '1'; } catch { return false; }
              })();
              if (!exists) {
                FS.writeFile(iniPath, new TextEncoder().encode('[Display]\nMenuStyle=0\n'));
                try { localStorage.setItem('opensamp_pc_menu_v1', '1'); } catch {}
                return true;
              }
              if (!migrated) {
                const raw = FS.readFile(iniPath, { encoding: 'utf8' });
                let updated = raw;
                if (/^\s*MenuStyle\s*=/im.test(raw)) {
                  updated = raw.replace(/^(\s*MenuStyle\s*=\s*).*$/im, '$10');
                } else if (/^\s*\[Display\]\s*$/im.test(raw)) {
                  updated = raw.replace(/^(\s*\[Display\]\s*)$/im, '$1\nMenuStyle=0');
                } else {
                  updated = raw.trimEnd() + '\n\n[Display]\nMenuStyle=0\n';
                }
                if (updated !== raw) {
                  FS.writeFile(iniPath, new TextEncoder().encode(updated));
                }
                try { localStorage.setItem('opensamp_pc_menu_v1', '1'); } catch {}
                return updated !== raw;
              }
            } catch (e) {
              console.warn('[GTASA-Web] sa.ini MenuStyle setup skipped:', e);
            }
            return false;
          };

          try {
            FS.mount(mod.IDBFS, {}, '/user');
            mod.addRunDependency('idbfs-sync');
            FS.syncfs(true, (err) => {
              if (err) console.warn('[GTASA-Web] IDBFS syncfs read error:', err);
              const changed = ensurePcMenuStyle();
              let seeded100 = false;
              if (cached100PctSaveBuf) {
                try {
                  let hasSlot8 = false;
                  try { hasSlot8 = FS.stat('/user/GTASAsf8.b').size === 202752; } catch {}
                  if (!hasSlot8 || opts.autoLoadSlot === 8) {
                    FS.writeFile('/user/GTASAsf8.b', cached100PctSaveBuf);
                    seeded100 = true;
                  }
                } catch {}
              }
              if (changed || seeded100) {
                try { FS.syncfs(false, () => {}); } catch {}
              }
              mod.removeRunDependency('idbfs-sync');
              // Pre-seed 100% save in Slot 8 asynchronously for Single Player
              if (!isSampBoot && !seeded100) {
                ensure100PctSaveInstalled(FS, false).catch(() => {});
              }
              // Auto-load requested save slot (e.g. Slot 8 = 100% Save) once gameplay starts
              if (opts.autoLoadSlot >= 1 && opts.autoLoadSlot <= 8) {
                const slotToLoad = opts.autoLoadSlot;
                let attempts = 0;
                const pollLoad = setInterval(() => {
                  attempts++;
                  const ps = window.__gtasaPlayState;
                  if ((ps && ps.playing) || attempts >= 40) {
                    clearInterval(pollLoad);
                    setTimeout(() => {
                      try {
                        window.__gtasaModule?.ccall?.('Samp_WebLoadSaveSlot', null, ['number'], [slotToLoad]);
                        showUiToast('🏆 Загружено 100% сохранение (Всё открыто)!', 3000, 'success');
                      } catch {}
                    }, 350);
                  }
                }, 300);
              }
            });
          } catch (e) {
            console.warn('[GTASA-Web] IDBFS unavailable:', e);
            ensurePcMenuStyle();
          }

          for (let i = 0; i < fetchedFiles.length; i++) {
            const item = fetchedFiles[i];
            if (!item) continue;
            ensureDirs(FS, item.vfsPath);
            FS.writeFile(item.vfsPath, item.buf);
            fetchedFiles[i] = null;
          }
          fetchedFiles.length = 0;

          FS.writeFile('/data/.web_tier2.txt', new TextEncoder().encode(tier2Lines));

          window.__gtasaSyncSaves = () => {
            try { FS.syncfs(false, () => {}); } catch {}
          };
        },
      ],
    });

    window.__gtasaModule = Module;
    engineStarted = true;
    ensureMobileBackGuard();
    engineBooting = false;
    setTimeout(applyAudioVolumes, 300);
    if (enginePerfTier > 0) {
      setTimeout(() => {
        try {
          Module.ccall('Samp_WebSetMobileFastMode', null, ['number'], [enginePerfTier]);
          if (IS_MOBILE_DEVICE || enginePerfTier >= 2) {
            Module.ccall('Samp_WebSetSnowMode', null, ['number'], [0]);
            Module.ccall('Samp_WebSetGameSettings', null, ['number', 'number', 'number', 'number'], [enginePerfTier >= 2 ? 25 : 35, 100, 0, 1]);
          }
        } catch {}
      }, 600);
    }

    if (opts.coop) {
      applyCoopToModule(Module, opts.coop);
      connectCoopWs();
    }

    const revealGame = () => {
      if (workerCrashed) return;
      bootOverlay.classList.add('hidden');
      setTimeout(() => {
        if (!workerCrashed) bootOverlay.style.display = 'none';
      }, 340);
      syncHudPillVisibility();
      touchControls.syncVisibility();
      updatePointerHint();
      canvas.focus();
      setTimeout(() => {
        document.getElementById('pointer-hint')?.classList.add('auto-hidden');
      }, 8000);
    };

    if (isSampBoot) {
      // Keep the authentic black SA-MP loading screen seamlessly up while GTA:SA initializes the world
      // (progress bar tracks real CLoadingScreen chunks 74% -> 98% -> 100%) until Samp_OnGameInit() finishes!
      setProgress(75, 'Инициализация игрового мира…');
      const waitStart = performance.now();
      let shownPct = 75;
      await new Promise((resolve) => {
        const timer = setInterval(() => {
          if (workerCrashed) {
            clearInterval(timer);
            resolve();
            return;
          }
          const st = window.__sampStatus;
          const engPct = Number(window.__sampEngineLoadPct) || 0;
          const targetPct = Math.min(98, 75 + engPct * 0.23);
          if (targetPct > shownPct) shownPct = targetPct;
          else if (shownPct < 94) shownPct += 0.45;

          const ready = Boolean(st && (st.initialised || st.connected || st.inClassSelection || st.spawned));
          const timedOut = (performance.now() - waitStart) > 15000;
          if (ready || timedOut) {
            clearInterval(timer);
            setProgress(100, `Подключение к ${opts.samp}…`);
            setTimeout(resolve, 180);
          } else {
            setProgress(shownPct, engPct > 5 ? `Загрузка San Andreas (${Math.round(engPct)}%)…` : 'Инициализация San Andreas…');
          }
        }, 80);
      });
      revealGame();
    } else {
      setProgress(100, 'Запуск GTA: San Andreas…');
      setTimeout(revealGame, 320);
    }
  } catch (err) {
    engineBooting = false;
    showError(err?.stack || String(err));
  }
}

// ---- Story Co-op Engine (2-4 Players, Host-Authoritative over /coop-ws) ----
const coopState = {
  active: false,
  role: null, // 'host' | 'guest'
  room: '',
  name: '',
  skin: 270,
  pass: '',
  ws: null,
  peerId: 0,
  peers: new Map(),
  reconnectTimer: null,
  lastMissionPeds: new Set(),
  lastMissionVehs: new Set(),
  lastMissionObjs: new Set(),
  lastBlipsCount: 0,
  lastCpsCount: 0,
  hostVehModel: 0,
  autoCompanionModel: 0,
};
let selectedCoopSkin = 270;

const coopHudOverlay = document.getElementById('coop-hud-overlay');
const coopHudRole = document.getElementById('coop-hud-role');
const coopHudMission = document.getElementById('coop-hud-mission');
const coopHudTimer = document.getElementById('coop-hud-timer');
const coopHudSquad = document.getElementById('coop-hud-squad');
const coopHudChat = document.getElementById('coop-hud-chat');
const btnCoopHudInvite = document.getElementById('btn-coop-hud-invite');
const btnCoopHudSummon = document.getElementById('btn-coop-hud-summon');
const btnCoopHudTp = document.getElementById('btn-coop-hud-tp');
const btnCoopHudBoard = document.getElementById('btn-coop-hud-board');
const btnCoopHudVeh = document.getElementById('btn-coop-hud-veh');
const coopQuickChatWrap = document.getElementById('coop-quick-chat-wrap');
const inpCoopQuickChat = document.getElementById('inp-coop-quick-chat');
let coopQuickChatOpen = false;
let coopLocalPos = null;

function pushCoopHudChat(sender, text) {
  if (!coopHudChat || !text) return;
  const line = document.createElement('div');
  line.className = 'coop-hud-line';
  line.innerHTML = `<b>${escapeHtml(sender)}:</b> ${escapeHtml(text)}`;
  coopHudChat.appendChild(line);
  while (coopHudChat.children.length > 6) coopHudChat.removeChild(coopHudChat.firstChild);
  setTimeout(() => { if (line.parentNode) line.parentNode.removeChild(line); }, 14000);
}

function renderCoopSquadRoster() {
  if (!coopHudSquad || !coopState.active) return;
  if (coopState.peers.size === 0) {
    coopHudSquad.innerHTML = '';
    return;
  }
  const rows = [];
  for (const p of coopState.peers.values()) {
    const hp = Math.max(0, Math.min(100, Math.round(p.hp ?? 100)));
    let distStr = '';
    if (coopLocalPos && typeof p.x === 'number' && typeof p.y === 'number') {
      const d = Math.round(Math.hypot(p.x - coopLocalPos.x, p.y - coopLocalPos.y));
      distStr = `${d} м`;
    }
    rows.push(
      `<div class="coop-squad-row">` +
      `<span class="coop-squad-name">${escapeHtml(p.name || 'Friend')}</span>` +
      `<div class="coop-squad-hp-bar"><div class="coop-squad-hp-fill" style="width:${hp}%"></div></div>` +
      `<span class="coop-squad-dist">${hp} HP${distStr ? ' • ' + distStr : ''}</span>` +
      `</div>`
    );
  }
  coopHudSquad.innerHTML = rows.join('');
}
setInterval(renderCoopSquadRoster, 600);

function openCoopQuickChat() {
  if (!coopQuickChatWrap || !inpCoopQuickChat || coopQuickChatOpen) return;
  lastUiHotkeyTs = performance.now();
  coopQuickChatOpen = true;
  coopQuickChatWrap.style.display = 'block';
  setGameInputPaused(true);
  releasePointerLockSafely();
  setTimeout(() => inpCoopQuickChat.focus(), 10);
}

function closeCoopQuickChat() {
  if (!coopQuickChatWrap || !coopQuickChatOpen) return;
  lastUiHotkeyTs = performance.now();
  coopQuickChatOpen = false;
  coopQuickChatWrap.style.display = 'none';
  if (inpCoopQuickChat) inpCoopQuickChat.value = '';
  if (!launcherOpen && !ingameMenuOpen) {
    setGameInputPaused(false);
    setTimeout(() => canvas.focus(), 20);
  }
}

inpCoopQuickChat?.addEventListener('keydown', (e) => {
  e.stopPropagation();
  if (e.key === 'Enter') {
    e.preventDefault();
    const txt = (inpCoopQuickChat.value || '').trim();
    closeCoopQuickChat();
    if (txt) {
      window.__coopSendJson(JSON.stringify({ t: 'chat', text: txt }));
      pushCoopHudChat(coopState.name || 'Я', txt);
    }
  } else if (e.key === 'Escape') {
    e.preventDefault();
    closeCoopQuickChat();
  }
});

function updateCoopHudOverlay() {
  if (!coopHudOverlay) return;
  const show = Boolean(coopState.active && engineStarted && !launcherOpen);
  coopHudOverlay.style.display = show ? 'flex' : 'none';
  if (!show) return;
  if (coopHudRole) {
    const cnt = 1 + coopState.peers.size;
    coopHudRole.textContent = `${coopState.role === 'host' ? 'Хост CJ' : 'Напарник'} • ${coopState.room} (${cnt})`;
  }
  if (btnCoopHudSummon) btnCoopHudSummon.style.display = coopState.role === 'host' ? 'inline-flex' : 'none';
  if (btnCoopHudTp) btnCoopHudTp.style.display = coopState.role === 'guest' ? 'inline-flex' : 'none';
  if (btnCoopHudBoard) btnCoopHudBoard.style.display = (coopState.role === 'guest' && coopState.hostVehModel >= 400) ? 'inline-flex' : 'none';
  if (btnCoopHudVeh) btnCoopHudVeh.style.display = (coopState.role === 'guest' && coopState.hostVehModel >= 400) ? 'inline-flex' : 'none';
}

btnCoopHudInvite?.addEventListener('click', (e) => {
  e.currentTarget?.blur?.();
  if (!coopState.room) return;
  const inviteUrl = `${location.origin}/?coop=${encodeURIComponent(coopState.room)}`;
  copyTextToClipboard(inviteUrl).catch(() => {});
  showUiToast(`Ссылка на комнату ${coopState.room} скопирована!`, 2200, 'success');
});
btnCoopHudTp?.addEventListener('click', (e) => {
  e.currentTarget?.blur?.();
  try { window.__gtasaModule?.ccall('Coop_WebTeleportToHost', null, [], []); } catch {}
  pushCoopHudChat('Co-op', 'Телепортация к Хосту…');
});
btnCoopHudSummon?.addEventListener('click', (e) => {
  e.currentTarget?.blur?.();
  try { window.__gtasaModule?.ccall('Coop_WebSummonGuests', null, [], []); } catch {}
  pushCoopHudChat('Co-op', 'Вы позвали всех напарников к себе!');
});
btnCoopHudBoard?.addEventListener('click', () => {
  try { window.__gtasaModule?.ccall('Coop_WebBoardHostVehicle', null, [], []); } catch {}
  pushCoopHudChat('Co-op', 'Садимся пассажиром к Хосту…');
});
btnCoopHudVeh?.addEventListener('click', () => {
  if (coopState.hostVehModel >= 400) {
    try { window.__gtasaModule?.ccall('Coop_WebSpawnCompanionVeh', null, ['number'], [coopState.hostVehModel]); } catch {}
    pushCoopHudChat('Co-op', `Выдана парная техника (модель ${coopState.hostVehModel})!`);
  }
});
document.getElementById('ig-actions-coop')?.addEventListener('click', (e) => {
  const btn = e.target.closest('button[data-coop-emote]');
  if (!btn) return;
  const id = parseInt(btn.getAttribute('data-coop-emote'), 10) || 1;
  try { window.__gtasaModule?.ccall('Coop_WebPlayEmote', null, ['number'], [id]); } catch {}
  closeIngameMenu();
});
window.addEventListener('keydown', (e) => {
  if (!coopState.active || launcherOpen || ingameMenuOpen || coopQuickChatOpen) return;
  if (document.activeElement && /^(INPUT|TEXTAREA|SELECT)$/.test(document.activeElement.tagName)) return;
  if (e.code === 'KeyT' && !e.ctrlKey && !e.metaKey && !e.altKey) {
    e.preventDefault();
    openCoopQuickChat();
    return;
  }
  if (coopState.role === 'host' && e.code === 'KeyY' && !e.ctrlKey && !e.metaKey && !e.altKey) {
    try { window.__gtasaModule?.ccall('Coop_WebSummonGuests', null, [], []); } catch {}
    pushCoopHudChat('Co-op', 'Призыв отряда (Y): напарники телепортированы к вам!');
  } else if (coopState.role === 'guest' && e.code === 'KeyG' && coopState.hostVehModel >= 400 && !e.ctrlKey && !e.metaKey && !e.altKey) {
    try { window.__gtasaModule?.ccall('Coop_WebBoardHostVehicle', null, [], []); } catch {}
    pushCoopHudChat('Co-op', 'Посадка пассажиром в машину Хоста (G)…');
  }
});

document.getElementById('coop-skin-grid')?.addEventListener('click', (e) => {
  const btn = e.target.closest('button[data-coop-skin]');
  if (!btn) return;
  selectedCoopSkin = parseInt(btn.getAttribute('data-coop-skin'), 10) || 270;
  document.querySelectorAll('#coop-skin-grid .coop-skin-card').forEach((b) => {
    b.classList.toggle('active', b === btn);
  });
});

window.__coopSendJson = (jsonStr) => {
  if (jsonStr && jsonStr.startsWith('{"t":"state"')) {
    try {
      const s = JSON.parse(jsonStr);
      coopLocalPos = { x: s.x, y: s.y, z: s.z };
    } catch {}
  } else if (jsonStr && jsonStr.startsWith('{"t":"world"')) {
    try {
      const w = JSON.parse(jsonStr);
      if (coopHudMission) coopHudMission.style.display = w.om ? 'inline-flex' : 'none';
    } catch {}
  }
  if (coopState.ws && coopState.ws.readyState === 1) {
    try { coopState.ws.send(jsonStr); } catch {}
  }
};

function applyCoopToModule(mod, cfg) {
  if (!mod || !mod.ccall) return;
  const roleInt = cfg.role === 'host' ? 1 : 2;
  try {
    mod.ccall('Coop_WebConfigure', null, ['number', 'string', 'string', 'number'], [
      roleInt,
      cfg.room || '',
      cfg.name || 'Player',
      cfg.skin || 270,
    ]);
    pushCoopHudChat(
      'Co-op',
      cfg.role === 'host'
        ? `Комната ${cfg.room} создана! Отправьте ссылку другу. Нажмите Y, чтобы призвать отряд.`
        : `Подключение к комнате ${cfg.room}…`
    );
    updateCoopHudOverlay();
  } catch (e) {
    console.warn('[coop] Coop_WebConfigure failed:', e);
  }
}

function disconnectCoopWs() {
  if (coopState.reconnectTimer) {
    clearTimeout(coopState.reconnectTimer);
    coopState.reconnectTimer = null;
  }
  if (coopState.ws) {
    try { coopState.ws.onclose = null; coopState.ws.close(); } catch {}
    coopState.ws = null;
  }
}

function handleCoopMessage(msg) {
  const mod = window.__gtasaModule;
  if (!msg || typeof msg.t !== 'string') return;

  if (msg.t === 'welcome') {
    coopState.peerId = msg.peerId || 0;
    coopState.peers.clear();
    if (Array.isArray(msg.peers)) {
      for (const p of msg.peers) coopState.peers.set(p.peerId, p);
    }
    updateCoopHudOverlay();
    renderCoopSquadRoster();
    showUiToast(`Co-op: комната ${coopState.room} подключена (${1 + coopState.peers.size} игр.)`, 2400);
    return;
  }

  if (msg.t === 'join') {
    coopState.peers.set(msg.peerId, { peerId: msg.peerId, role: msg.role, name: msg.name, skin: msg.skin });
    updateCoopHudOverlay();
    renderCoopSquadRoster();
    showUiToast(`${msg.name} присоединился к Co-op!`, 2400);
    pushCoopHudChat('Co-op', `${msg.name} вошёл в сюжет!`);
    return;
  }

  if (msg.t === 'leave') {
    coopState.peers.delete(msg.peerId);
    updateCoopHudOverlay();
    renderCoopSquadRoster();
    try { mod?.ccall('Coop_WebRemovePeer', null, ['number'], [msg.peerId]); } catch {}
    pushCoopHudChat('Co-op', `${msg.name || 'Игрок'} вышел.`);
    return;
  }

  if (!mod || !mod.ccall) return;

  if (msg.t === 'state') {
    const existing = coopState.peers.get(msg.from) || { peerId: msg.from, role: msg.role, name: msg.name, skin: msg.sk };
    existing.x = Number(msg.x) || 0;
    existing.y = Number(msg.y) || 0;
    existing.hp = Number(msg.hp) || 100;
    if (msg.name) existing.name = msg.name;
    coopState.peers.set(msg.from, existing);
    try {
      mod.ccall(
        'Coop_WebPushPeerState', null,
        ['number', 'string', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
        [
          msg.from | 0, String(msg.name || 'Friend'), msg.sk | 0,
          Number(msg.x) || 0, Number(msg.y) || 0, Number(msg.z) || 0, Number(msg.hdg) || 0,
          Number(msg.vx) || 0, Number(msg.vy) || 0, Number(msg.vz) || 0,
          Number(msg.hp) || 100, Number(msg.ar) || 0, msg.w | 0, msg.i | 0,
          msg.vm | 0, msg.st | 0, msg.fl | 0,
        ]
      );
    } catch {}
    return;
  }

  if (msg.t === 'world' && coopState.role === 'guest') {
    try {
      mod.ccall(
        'Coop_WebPushWorldState', null,
        ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
        [
          msg.h | 0, msg.m | 0, msg.w | 0, msg.i | 0, msg.wl | 0, msg.om | 0,
          Number(msg.hx) || 0, Number(msg.hy) || 0, Number(msg.hz) || 0,
        ]
      );
      const seenPeds = new Set();
      if (Array.isArray(msg.mp)) {
        for (const row of msg.mp) {
          const id = row[0] | 0;
          seenPeds.add(id);
          mod.ccall(
            'Coop_WebPushMissionPed', null,
            ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
            [id, row[1] | 0, row[2], row[3], row[4], row[5], row[6], row[7] | 0, 1]
          );
        }
      }
      for (const oldId of coopState.lastMissionPeds) {
        if (!seenPeds.has(oldId)) {
          mod.ccall('Coop_WebPushMissionPed', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'], [oldId, 0, 0, 0, 0, 0, 0, 0, 0]);
        }
      }
      coopState.lastMissionPeds = seenPeds;

      const seenVehs = new Set();
      if (Array.isArray(msg.mv)) {
        for (const row of msg.mv) {
          const id = row[0] | 0;
          seenVehs.add(id);
          mod.ccall(
            'Coop_WebPushMissionVeh', null,
            ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
            [id, row[1] | 0, row[2], row[3], row[4], row[5], row[6], row[7] | 0, row[8] | 0, 1]
          );
        }
      }
      for (const oldId of coopState.lastMissionVehs) {
        if (!seenVehs.has(oldId)) {
          mod.ccall('Coop_WebPushMissionVeh', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'], [oldId, 0, 0, 0, 0, 0, 0, 0, 0, 0]);
        }
      }
      coopState.lastMissionVehs = seenVehs;

      const blips = Array.isArray(msg.bl) ? msg.bl : [];
      for (let i = 0; i < blips.length; i++) {
        const b = blips[i];
        mod.ccall('Coop_WebPushBlip', null, ['number', 'number', 'number', 'number', 'number', 'number'], [i, b[0], b[1], b[2], b[3] | 0, 1]);
      }
      for (let i = blips.length; i < coopState.lastBlipsCount; i++) {
        mod.ccall('Coop_WebPushBlip', null, ['number', 'number', 'number', 'number', 'number', 'number'], [i, 0, 0, 0, 0, 0]);
      }
      coopState.lastBlipsCount = blips.length;

      // Mission Checkpoints (sa-coop G_CHECKPOINTS)
      const cps = Array.isArray(msg.cp) ? msg.cp : [];
      for (let i = 0; i < cps.length; i++) {
        const c = cps[i];
        mod.ccall(
          'Coop_WebPushCheckpoint', null,
          ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
          [i, c[0] | 0, c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8] | 0, c[9] | 0, c[10] | 0, 1]
        );
      }
      for (let i = cps.length; i < coopState.lastCpsCount; i++) {
        mod.ccall('Coop_WebPushCheckpoint', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'], [i, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]);
      }
      coopState.lastCpsCount = cps.length;

      // Mission Objects (sa-coop G_OBJ_SYNC)
      const seenObjs = new Set();
      if (Array.isArray(msg.mo)) {
        for (const row of msg.mo) {
          const id = row[0] | 0;
          seenObjs.add(id);
          mod.ccall('Coop_WebPushMissionObj', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number'], [id, row[1] | 0, row[2], row[3], row[4], row[5], 1]);
        }
      }
      for (const oldId of coopState.lastMissionObjs) {
        if (!seenObjs.has(oldId)) {
          mod.ccall('Coop_WebPushMissionObj', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number'], [oldId, 0, 0, 0, 0, 0, 0]);
        }
      }
      coopState.lastMissionObjs = seenObjs;

      // Onscreen mission timer HUD + mission badge + Aboard companion vehicle check
      if (coopHudMission) {
        coopHudMission.style.display = msg.om ? 'inline-flex' : 'none';
      }
      if (coopHudTimer) {
        if (msg.tm) {
          coopHudTimer.textContent = `⏱ ${msg.tm}`;
          coopHudTimer.style.display = 'inline-flex';
        } else {
          coopHudTimer.style.display = 'none';
        }
      }
      const hvm = msg.hvm | 0;
      const hmp = msg.hmp | 0;
      coopState.hostVehModel = hvm;
      if (msg.om && hvm >= 400 && hmp === 0 && hvm !== coopState.autoCompanionModel) {
        coopState.autoCompanionModel = hvm;
        mod.ccall('Coop_WebSpawnCompanionVeh', null, ['number'], [hvm]);
        pushCoopHudChat('Co-op', `Хост взял 1-местный транспорт — вам выдана парная техника!`);
      } else if (hvm === 0) {
        coopState.autoCompanionModel = 0;
      }
      updateCoopHudOverlay();
    } catch {}
    return;
  }

  if (msg.t === 'text' && coopState.role === 'guest') {
    try {
      mod.ccall('Coop_WebPushText', null, ['number', 'string', 'number', 'number'], [msg.k | 0, String(msg.s || ''), msg.d | 0, msg.st | 0]);
    } catch {}
    return;
  }

  if (msg.t === 'mweap' && coopState.role === 'guest') {
    try {
      mod.ccall('Coop_WebPushMissionWeapon', null, ['number', 'number'], [msg.w | 0, msg.a | 0]);
      pushCoopHudChat('Миссия', `Выдано миссионное оружие (ID ${msg.w | 0})`);
    } catch {}
    return;
  }

  if (msg.t === 'mreward' && coopState.role === 'guest') {
    try {
      mod.ccall('Coop_WebPushMissionReward', null, ['number'], [msg.d | 0]);
      pushCoopHudChat('Миссия', `Награда за миссию: +$${msg.d | 0}`);
    } catch {}
    return;
  }

  if (msg.t === 'summon' && coopState.role === 'guest') {
    try {
      mod.ccall('Coop_WebTeleportToHost', null, [], []);
      pushCoopHudChat('Co-op', 'Хост переместил вас к себе!');
    } catch {}
    return;
  }

  if (msg.t === 'expl') {
    try {
      mod.ccall('Coop_WebPushExplosion', null, ['number', 'number', 'number', 'number'], [msg.et | 0, msg.x, msg.y, msg.z]);
    } catch {}
    return;
  }

  if (msg.t === 'wp') {
    try {
      mod.ccall('Coop_WebPushWaypoint', null, ['number', 'number', 'number', 'number'], [msg.x || 0, msg.y || 0, msg.z || 0, msg.a ? 1 : 0]);
      if (msg.a) pushCoopHudChat('GPS', 'Напарник поставил общую метку на карте!');
    } catch {}
    return;
  }

  if (msg.t === 'emote') {
    try {
      mod.ccall('Coop_WebPushPeerEmote', null, ['number', 'number'], [msg.from | 0, msg.e | 0]);
    } catch {}
    return;
  }

  if (msg.t === 'shot') {
    try {
      mod.ccall(
        'Coop_WebPushRemoteShot', null,
        ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number'],
        [msg.from | 0, msg.w | 0, msg.ox, msg.oy, msg.oz, msg.hx, msg.hy, msg.hz]
      );
    } catch {}
    return;
  }

  if (msg.t === 'dmg_ped' && coopState.role === 'host') {
    try {
      mod.ccall('Coop_WebApplyPedDamage', null, ['number', 'number', 'number'], [msg.id | 0, Number(msg.d) || 15, msg.w | 0]);
    } catch {}
    return;
  }

  if (msg.t === 'chat') {
    pushCoopHudChat(String(msg.name || 'Friend'), String(msg.text || ''));
  }
}

function connectCoopWs() {
  disconnectCoopWs();
  if (!coopState.active || !coopState.room) return;
  const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
  const qs = new URLSearchParams({
    room: coopState.room,
    role: coopState.role || 'guest',
    name: coopState.name || 'Player',
    skin: String(coopState.skin || 270),
  });
  if (coopState.pass) qs.set('pass', coopState.pass);
  const ws = new WebSocket(`${proto}//${location.host}/coop-ws?${qs.toString()}`);
  coopState.ws = ws;
  ws.onmessage = (ev) => {
    try { handleCoopMessage(JSON.parse(ev.data)); } catch {}
  };
  ws.onclose = () => {
    if (!coopState.active) return;
    coopState.reconnectTimer = setTimeout(connectCoopWs, 2500);
  };
  ws.onerror = () => {};
}

function sendCoopChatFromInput() {
  const txt = (inpCoopChat?.value || '').trim();
  if (!txt || !coopState.active) return;
  inpCoopChat.value = '';
  window.__coopSendJson(JSON.stringify({ t: 'chat', text: txt }));
  pushCoopHudChat(coopState.name || 'Я', txt);
}
btnCoopChatSend?.addEventListener('click', sendCoopChatFromInput);
inpCoopChat?.addEventListener('keydown', (e) => {
  if (e.key === 'Enter') { e.preventDefault(); sendCoopChatFromInput(); }
});

async function startCoopSession({ role, room, name, skin, pass, spQuick }) {
  const cleanRoom = String(room || '').toUpperCase().replace(/[^A-Z0-9-]/g, '').slice(0, 12);
  if (!cleanRoom) {
    showUiToast('Введите корректный код комнаты (например SA-4821)', 2200);
    return;
  }
  const nick = sanitizeNickname(name || inpNick.value);
  inpNick.value = nick;
  localStorage.setItem(LS_NICK, nick);

  coopState.active = true;
  coopState.role = role === 'host' ? 'host' : 'guest';
  coopState.room = cleanRoom;
  coopState.name = nick;
  coopState.skin = coopState.role === 'host' ? 0 : (skin || selectedCoopSkin || 270);
  coopState.pass = pass || '';
  coopState.peers.clear();

  closeLauncherModal();
  if (engineStarted && window.__gtasaModule) {
    applyCoopToModule(window.__gtasaModule, coopState);
    connectCoopWs();
  } else {
    bootEngine({ spQuick: Boolean(spQuick), coop: { ...coopState } });
  }
}

async function fetchCoopRooms() {
  try {
    const resp = await fetch('/api/coop/rooms', { cache: 'no-store' });
    const data = await resp.json();
    const rooms = Array.isArray(data.rooms) ? data.rooms : [];
    if (cntCoop) {
      cntCoop.textContent = String(rooms.length);
      cntCoop.style.display = rooms.length > 0 ? 'inline-flex' : 'none';
    }
    if (!coopRoomsList) return;
    if (rooms.length === 0) {
      coopRoomsList.innerHTML = '<div class="sb-empty">Пока нет активных Co-op комнат. Создайте свою справа и отправьте ссылку другу!</div>';
      return;
    }
    coopRoomsList.innerHTML = rooms.map((r) => {
      const lock = r.hasPassword ? '🔒 ' : '';
      const mission = r.onMission ? '<span class="coop-mission-tag">★ В миссии</span>' : '<span>Свободный режим</span>';
      return (
        `<div class="coop-room-card">` +
        `<div class="coop-room-info">` +
        `<div class="coop-room-top"><span class="coop-room-code">${escapeHtml(r.code)}</span><span class="coop-room-name">${lock}${escapeHtml(r.name)}</span></div>` +
        `<div class="coop-room-meta"><span>Хост: ${escapeHtml(r.hostName)}</span><span>Игроков: ${r.players}/${r.maxPlayers}</span>${mission}</div>` +
        `</div>` +
        `<button class="btn btn-grove btn-sm" data-coop-join="${escapeHtml(r.code)}" data-coop-pass="${r.hasPassword ? '1' : '0'}" type="button">Подключиться</button>` +
        `</div>`
      );
    }).join('');
  } catch {}
}

btnCoopRefresh?.addEventListener('click', fetchCoopRooms);

btnCoopCreate?.addEventListener('click', async () => {
  const nick = sanitizeNickname(inpNick.value);
  inpNick.value = nick;
  localStorage.setItem(LS_NICK, nick);
  const name = (inpCoopName?.value || '').trim() || `Кампания ${nick}`;
  const maxPlayers = parseInt(selCoopMax?.value || '4', 10) || 4;
  const password = (inpCoopPass?.value || '').trim();
  const startMode = selCoopStart?.value || 'new';
  const spQuick = true;

  btnCoopCreate.disabled = true;
  try {
    const resp = await fetch('/api/coop/rooms', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ name, hostName: nick, maxPlayers, password }),
    });
    const data = await resp.json();
    if (!resp.ok || !data.ok || !data.room) throw new Error(data.error || `HTTP ${resp.status}`);
    const inviteUrl = `${location.origin}/?coop=${encodeURIComponent(data.room.code)}`;
    copyTextToClipboard(inviteUrl).catch(() => {});
    showUiToast(`Co-op комната ${data.room.code} создана! Ссылка скопирована.`, 3000);
    await startCoopSession({ role: 'host', room: data.room.code, name: nick, skin: 0, pass: password, spQuick });
    if (startMode === 'slot1') {
      setTimeout(() => {
        try { window.__gtasaModule?.ccall?.('Samp_WebLoadSaveSlot', null, ['number'], [1]); } catch {}
      }, 3500);
    }
  } catch (err) {
    showUiToast(`Ошибка создания Co-op: ${err.message}`, 3000);
  } finally {
    btnCoopCreate.disabled = false;
  }
});

btnCoopJoinCode?.addEventListener('click', () => {
  const code = (inpCoopCode?.value || '').trim();
  const pass = (inpCoopJoinPass?.value || '').trim();
  startCoopSession({ role: 'guest', room: code, name: inpNick.value, skin: selectedCoopSkin, pass, spQuick: true });
});

coopRoomsList?.addEventListener('click', (e) => {
  const btn = e.target.closest('button[data-coop-join]');
  if (!btn) return;
  const code = btn.getAttribute('data-coop-join');
  const needsPass = btn.getAttribute('data-coop-pass') === '1';
  let pass = '';
  if (needsPass) {
    pass = window.prompt('Введите пароль Co-op комнаты:', '') || '';
    if (!pass) return;
  }
  startCoopSession({ role: 'guest', room: code, name: inpNick.value, skin: selectedCoopSkin, pass, spQuick: true });
});

// ---- Entry Point ----
function init() {
  updateCounts();
  const qs = new URLSearchParams(window.location.search);
  const sampParam = qs.get('samp');
  const coopParam = qs.get('coop');
  const modeParam = qs.get('mode');
  const envParam = qs.get('env');

  if (coopParam) {
    const cleanCode = coopParam.toUpperCase().replace(/[^A-Z0-9-]/g, '').slice(0, 12);
    const nick = sanitizeNickname(qs.get('name') || localStorage.getItem(LS_NICK) || defaultNickname());
    inpNick.value = nick;
    if (qs.get('auto') === '1') {
      const sk = parseInt(qs.get('skin') || '270', 10) || 270;
      startCoopSession({ role: 'guest', room: cleanCode, name: nick, skin: sk, pass: qs.get('pass') || '', spQuick: true });
      return;
    }
    openLauncherModal(false);
    switchMode('coop');
    if (inpCoopCode) inpCoopCode.value = cleanCode;
    showUiToast(`Приглашение в Co-op комнату ${cleanCode}! Выберите персонажа и нажмите «Войти».`, 4000);
    return;
  }

  if (sampParam) {
    const nick = sanitizeNickname(qs.get('name') || localStorage.getItem(LS_NICK) || defaultNickname());
    const pass = qs.get('password') || '';
    inpNick.value = nick;
    inpAddr.value = sampParam;
    closeLauncherModal();
    bootEngine({ samp: sampParam, name: nick, password: pass });
    return;
  }

  if (modeParam === 'sp' || envParam) {
    closeLauncherModal();
    bootEngine({ spQuick: false });
    return;
  }

  // Default: show the openSAMP Web Launcher & Server Browser
  const tabParam = qs.get('tab');
  if (tabParam === 'sandbox' || tabParam === 'sp' || tabParam === 'coop' || tabParam === 'samp') {
    openLauncherModal(false);
    switchMode(tabParam);
  } else {
    openLauncherModal(true);
  }
}

// ---- PWA Service Worker & Install Prompt ----
let deferredPwaPrompt = null;
if ('serviceWorker' in navigator && location.protocol === 'https:') {
  navigator.serviceWorker.register('/sw.js').catch(() => {});
}
window.addEventListener('beforeinstallprompt', (e) => {
  e.preventDefault();
  deferredPwaPrompt = e;
  if (btnInstallPwa) btnInstallPwa.style.display = 'inline-flex';
});
btnInstallPwa?.addEventListener('click', async () => {
  if (!deferredPwaPrompt) return;
  deferredPwaPrompt.prompt();
  try { await deferredPwaPrompt.userChoice; } catch {}
  deferredPwaPrompt = null;
  btnInstallPwa.style.display = 'none';
});
window.addEventListener('appinstalled', () => {
  if (btnInstallPwa) btnInstallPwa.style.display = 'none';
  showUiToast('openSAMP установлен как приложение!', 2400);
});

init();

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

const hud = document.getElementById('hud');
const hudDot = document.getElementById('hud-dot');
const hudSampLabel = document.getElementById('hud-samp-label');
const hudStream = document.getElementById('hud-stream');
const hudRestore = document.getElementById('hud-restore');
const pointerHint = document.getElementById('pointer-hint');

const paneSamp = document.getElementById('pane-samp');
const paneSandbox = document.getElementById('pane-sandbox');
const paneSp = document.getElementById('pane-sp');
const tabModeSamp = document.getElementById('tab-mode-samp');
const tabModeSandbox = document.getElementById('tab-mode-sandbox');
const tabModeSp = document.getElementById('tab-mode-sp');
const btnDisconnect = document.getElementById('btn-disconnect');
const btnResumeGame = document.getElementById('btn-resume-game');
const btnCopyInvite = document.getElementById('btn-copy-invite');

const sbName = document.getElementById('sb-name');
const sbCity = document.getElementById('sb-city');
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
const cntInternet = document.getElementById('cnt-internet');
const cntFavorites = document.getElementById('cnt-favorites');
const srvTbody = document.getElementById('srv-tbody');
const queryPreview = document.getElementById('query-preview');

// ---- Persistent User Settings ----
const LS_NICK = 'opensamp_nick';
const LS_ADDR = 'opensamp_last_addr';
const LS_FAVS = 'opensamp_favorites_v1';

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
let activeMode = 'samp';
let activeSubtab = 'internet';
let internetServers = [];
let favorites = loadFavorites(); // array of { ip, host, port, hostname, gamemode, language, players, maxPlayers, passworded, ping, version, omp }
let pingCache = new Map(); // ip -> { ping, players, maxPlayers, hostname, gamemode, language, online }
let selectedIp = '';
let sortKey = 'players';
let sortDir = -1; // -1 desc, +1 asc

inpNick.value = localStorage.getItem(LS_NICK) || defaultNickname();
inpAddr.value = localStorage.getItem(LS_ADDR) || '';
inpNick.addEventListener('change', () => {
  localStorage.setItem(LS_NICK, sanitizeNickname(inpNick.value));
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
  if (document.pointerLockElement) {
    try { document.exitPointerLock(); } catch {}
  }
  const msg = String(detail || 'Неизвестная ошибка WebAssembly движка');
  bootOverlay.classList.add('visible');
  bootOverlay.classList.remove('hidden');
  bootOverlay.style.display = 'flex';
  bootTitle.textContent = 'Движок остановлен';
  bootSubtitle.textContent = 'Произошла ошибка WebAssembly. Нажмите «Перезагрузить» чтобы вернуться в игру.';
  bootError.style.display = 'block';
  bootError.innerHTML = '';
  const pre = document.createElement('div');
  pre.textContent = msg;
  bootError.appendChild(pre);
  const btn = document.createElement('button');
  btn.textContent = 'Перезагрузить страницу';
  btn.className = 'btn btn-primary';
  btn.style.marginTop = '12px';
  btn.onclick = () => window.location.reload();
  bootError.appendChild(btn);
}

window.addEventListener('error', (e) => {
  if (!engineStarted) return;
  const msg = e?.error?.stack || e?.message || '';
  if (/RuntimeError|table index|out of bounds|memory access|unreachable|Aborted/i.test(msg)) {
    handleFatalEngineError(msg);
  }
});

setInterval(() => {
  const s = window.__gtasaStreamStats;
  const mb = (s.bytesFetched / 1048576).toFixed(1);
  const ageMs = window.__gtasaFpsAt ? (Date.now() - window.__gtasaFpsAt) : 999999;
  const fpsFresh = ageMs < 2500;
  const compactHud = window.innerWidth <= 520;
  if (workerCrashed) {
    hudStream.textContent = compactHud ? 'Ошибка' : `Ошибка | ${mb} MB`;
  } else if (fpsFresh) {
    hudStream.textContent = compactHud ? `${window.__gtasaFps || 0} FPS` : `FPS: ${window.__gtasaFps || 0} | ${mb} MB`;
  } else if (engineStarted && ageMs < 8000) {
    hudStream.textContent = compactHud ? 'Загрузка…' : `Загрузка… | ${mb} MB`;
  } else {
    hudStream.textContent = compactHud ? '0 FPS' : `FPS: 0 | ${mb} MB`;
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
      const title = st.hostname ? st.hostname.slice(0, 22) : `${st.host}:${st.port}`;
      hudSampLabel.textContent = `SA-MP • ${title}`;
    } else if (st.manualDisconnect) {
      hudDot.className = 'dot sp';
      hudSampLabel.textContent = 'SA-MP • Откл.';
    } else {
      hudDot.className = 'dot connecting';
      hudSampLabel.textContent = `SA-MP • ${st.host}:${st.port}…`;
    }
    btnDisconnect.style.display = engineStarted ? 'inline-flex' : 'none';
    if (btnCopyInvite) {
      btnCopyInvite.style.display = engineStarted && st.host && st.port ? 'inline-flex' : 'none';
    }
  } else if (engineStarted) {
    hudDot.className = 'dot sp';
    hudSampLabel.textContent = 'GTA:SA • Одиночная игра';
    btnDisconnect.style.display = 'none';
    if (btnCopyInvite) btnCopyInvite.style.display = 'none';
  }
}, 500);

// ---- Canvas Sizing (matches GetEmscriptenTargetSize in window_sdl2.cpp) ----
let canvasTransferred = false;
function syncCanvasSize() {
  if (canvasTransferred) return;
  const vw = Math.max(320, window.innerWidth || 1280);
  const vh = Math.max(240, window.innerHeight || 720);
  const dpr = Math.min(2, window.devicePixelRatio || 1);
  const tw = Math.round(vw * dpr);
  const th = Math.round(vh * dpr);
  const scale = Math.min(1, 1280 / tw, 800 / th);
  let w = Math.round(tw * scale);
  let h = Math.round(th * scale);
  if (vw >= vh && h < 480 && w < 1280) {
    const up = Math.min(480 / h, 1280 / w);
    w = Math.round(w * up);
    h = Math.round(h * up);
  }
  w = Math.max(360, (w + 1) & ~1);
  h = Math.max(320, (h + 1) & ~1);
  try {
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }
  } catch {
    canvasTransferred = true;
  }
}
syncCanvasSize();
window.addEventListener('resize', syncCanvasSize);

const touchControls = initTouchControls({
  canvas,
  isEngineActive: () => engineStarted && !workerCrashed,
  isLauncherOpen: () => launcherOpen,
  onToggle: () => updatePointerHint(),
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
    engineStarted && !launcherOpen && !workerCrashed && wantsLock && document.pointerLockElement !== canvas
  );
  pointerHint.style.display = show ? 'block' : 'none';
}

document.addEventListener('pointerlockchange', () => {
  syncPointerLockToWasm();
  updatePointerHint();
});

function unlockGameAudio() {
  try {
    if (window.__sampAudio && window.__sampAudio.paused) {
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
  if (launcherOpen || !engineStarted || workerCrashed || touchControls.isEnabled()) return;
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

// ---- Input Isolation while Web Server Browser Modal is Open ----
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
        // Keep events inside the launcher DOM and prevent Emscripten/SDL2 listeners from receiving them
        e.stopImmediatePropagation();
        return;
      }
      if (touchControls.isOverlayCapturingKeys()) {
        if (evtName === 'keydown') touchControls.handleOverlayKeydown(e);
        e.stopImmediatePropagation();
        return;
      }
      // When in-game, prevent browser defaults (Alt menu/accents, Tab focus traversal, F1-F10,
      // Backspace navigation, Arrow scrolling, and Space when not typing in chat/dialogs)
      // while letting events propagate normally to Emscripten SDL2!
      if (engineStarted && evtName === 'keydown') {
        const k = e.key;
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
  if (launcherOpen || !engineStarted || touchControls.isOverlayCapturingKeys()) return;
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

// ---- Launcher Modal Open / Close ----
function openLauncherModal(defaultToSamp = true) {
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
  if (activeSubtab === 'favorites') refreshFavorites();
}

function closeLauncherModal() {
  launcherOpen = false;
  launcherOverlay.classList.add('hidden');
  launcherOverlay.style.display = 'none';
  if (engineStarted) {
    setGameInputPaused(false);
    setTimeout(() => canvas.focus(), 50);
  }
  updatePointerHint();
  touchControls.syncVisibility();
}

function switchMode(mode) {
  activeMode = mode;
  tabModeSamp.classList.toggle('active', mode === 'samp');
  tabModeSandbox?.classList.toggle('active', mode === 'sandbox');
  tabModeSp.classList.toggle('active', mode === 'sp');
  paneSamp.style.display = mode === 'samp' ? 'flex' : 'none';
  if (paneSandbox) paneSandbox.style.display = mode === 'sandbox' ? 'flex' : 'none';
  paneSp.style.display = mode === 'sp' ? 'flex' : 'none';
  if (mode === 'sandbox') fetchSandboxRooms();
}

tabModeSamp.addEventListener('click', () => switchMode('samp'));
tabModeSandbox?.addEventListener('click', () => switchMode('sandbox'));
tabModeSp.addEventListener('click', () => switchMode('sp'));
btnResumeGame.addEventListener('click', closeLauncherModal);

btnCopyInvite?.addEventListener('click', (e) => {
  e.currentTarget.blur();
  const st = window.__sampStatus;
  if (!st?.host || !st?.port) return;
  const inviteUrl = `${location.origin}/?samp=${encodeURIComponent(st.host + ':' + st.port)}`;
  copyTextToClipboard(inviteUrl).then(() => {
    const prevHtml = btnCopyInvite.innerHTML;
    btnCopyInvite.textContent = window.innerWidth <= 520 ? '✓' : 'Скопировано!';
    setTimeout(() => { btnCopyInvite.innerHTML = prevHtml; }, 1600);
  });
  canvas.focus();
});

btnToggleDirect?.addEventListener('click', () => {
  if (!sampConnectBar) return;
  const open = sampConnectBar.classList.toggle('drawer-open');
  btnToggleDirect.classList.toggle('active', open);
  btnToggleDirect.textContent = open ? 'По IP ▴' : 'По IP ▾';
  if (open) setTimeout(() => inpAddr.focus(), 40);
});

btnToggleSbCreate?.addEventListener('click', () => {
  if (!sbCreateBar) return;
  const open = sbCreateBar.classList.toggle('drawer-open');
  btnToggleSbCreate.textContent = open ? '✕ Скрыть форму' : '+ Создать комнату';
  if (open) setTimeout(() => sbName?.focus(), 40);
});

document.getElementById('btn-open-servers').addEventListener('click', (e) => {
  e.currentTarget.blur();
  openLauncherModal(true);
});
document.getElementById('btn-fullscreen').addEventListener('click', (e) => {
  e.currentTarget.blur();
  if (!document.fullscreenElement) document.documentElement.requestFullscreen?.().catch(() => {});
  else document.exitFullscreen?.().catch(() => {});
  canvas.focus();
});
document.getElementById('btn-hide-hud').addEventListener('click', (e) => {
  e.currentTarget.blur();
  hud.style.display = 'none';
  hudRestore.style.display = 'block';
  canvas.focus();
});
hudRestore.addEventListener('click', (e) => {
  e.currentTarget.blur();
  hudRestore.style.display = 'none';
  hud.style.display = 'flex';
  canvas.focus();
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
}

async function fetchMasterlist() {
  srvTbody.innerHTML = '<tr><td colspan="8" class="empty-state">Загрузка живого списка серверов SA-MP 0.3.7 / open.mp…</td></tr>';
  try {
    const resp = await fetch('/api/samp-masterlist', { cache: 'no-store' });
    const data = await resp.json();
    internetServers = Array.isArray(data.servers) ? data.servers : [];
    updateCounts();
    renderServerTable();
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
  const base = activeSubtab === 'favorites' ? favorites : internetServers;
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

function renderServerTable() {
  const list = getFilteredServers();
  if (list.length === 0) {
    srvTbody.innerHTML =
      activeSubtab === 'favorites'
        ? '<tr><td colspan="8" class="empty-state">Список избранного пуст. Нажмите ★ на любом сервере или введите IP:Port выше.</td></tr>'
        : '<tr><td colspan="8" class="empty-state">По заданному фильтру серверы не найдены.</td></tr>';
    return;
  }

  const rowsHtml = list.slice(0, 150).map((s) => {
    const fav = isFavorite(s.ip);
    const sel = s.ip === selectedIp ? ' selected' : '';
    const lock = s.passworded ? '🔒 ' : '';
    const playersCls = (s.players || 0) === 0 ? 'srv-players zero' : 'srv-players';
    let pingHtml = '<span class="srv-ping">—</span>';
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
      `<td class="col-info"><div class="srv-name" title="${escapeHtml(s.hostname)}">${lock}${escapeHtml(s.hostname)}</div><div class="srv-addr">${escapeHtml(s.ip)}</div>${mobileMeta ? `<div class="srv-mobile-gm">${escapeHtml(mobileMeta)}</div>` : ''}</td>` +
      `<td class="col-players ${playersCls}">${s.players || 0}/${s.maxPlayers || 0}</td>` +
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
  });
});

subtabInternet.addEventListener('click', () => {
  activeSubtab = 'internet';
  subtabInternet.classList.add('active');
  subtabFavorites.classList.remove('active');
  renderServerTable();
});
subtabFavorites.addEventListener('click', () => {
  activeSubtab = 'favorites';
  subtabFavorites.classList.add('active');
  subtabInternet.classList.remove('active');
  refreshFavorites();
});
inpSearch.addEventListener('input', renderServerTable);
chkNoPass.addEventListener('change', renderServerTable);
chkNonEmpty.addEventListener('change', renderServerTable);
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
  if (!sandboxRoomsList.length) {
    sbRoomsTbody.innerHTML = '<tr><td colspan="5" class="empty-state">Нет активных Sandbox-комнат. Создайте свою выше!</td></tr>';
    return;
  }
  const tokens = loadSandboxTokens();
  sbRoomsTbody.innerHTML = sandboxRoomsList
    .map((r) => {
      const canStop = !r.permanent && Boolean(tokens[String(r.port)]);
      const badge247 = r.permanent ? '<span class="sb-badge-247">24/7</span>' : '';
      const lockBadge = r.passworded ? '<span class="sb-badge-lock" title="Комната с паролем">🔒</span>' : '';
      const inviteUrl = `${location.origin}/?samp=${encodeURIComponent(r.ip)}`;
      const playersCls = (r.players || 0) === 0 ? 'srv-players zero' : 'srv-players';
      return `<tr data-sb-port="${r.port}">
        <td class="sb-col-name">
          <div class="srv-name">${escapeHtml(r.name)}${badge247}${lockBadge}</div>
          <div class="srv-addr">${r.online ? 'Онлайн' : 'Запуск…'}<span class="sb-mobile-meta"> • ${escapeHtml(r.ip)}</span></div>
        </td>
        <td class="sb-col-city">${escapeHtml(r.cityName)}</td>
        <td class="sb-col-players ${playersCls}">${r.players}/${r.maxPlayers}</td>
        <td class="sb-col-addr srv-addr">${escapeHtml(r.ip)}</td>
        <td class="sb-col-actions sb-actions-cell">
          <button class="btn btn-sm" data-sb-copy="${escapeHtml(inviteUrl)}" title="Скопировать ссылку для друзей">Ссылка</button>
          <button class="btn btn-primary btn-sm" data-sb-join="${escapeHtml(r.host)}" data-sb-port="${r.port}" data-sb-pass="${r.passworded ? '1' : '0'}">Играть</button>
          ${canStop ? `<button class="btn btn-danger btn-sm" data-sb-stop="${r.port}" title="Остановить комнату">Стоп</button>` : ''}
        </td>
      </tr>`;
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
  const copyBtn = e.target.closest('button[data-sb-copy]');
  if (copyBtn) {
    const url = copyBtn.getAttribute('data-sb-copy');
    await copyTextToClipboard(url);
    const prev = copyBtn.textContent;
    copyBtn.textContent = 'Скопировано!';
    queryPreview.textContent = `Ссылка для друзей скопирована: ${url}`;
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
}

function showError(msg) {
  bootOverlay.classList.add('visible');
  bootOverlay.classList.remove('hidden');
  bootError.style.display = 'block';
  bootError.textContent = msg;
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

  bootOverlay.classList.add('visible');
  bootOverlay.classList.remove('hidden');
  if (opts.samp) {
    bootTitle.textContent = 'openSAMP 0.3.7';
    bootSubtitle.textContent = `Подключение к ${opts.samp} под ником ${opts.name || 'Player'}`;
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
    setProgress(2, 'Загрузка manifest.json…');
    const manifestResp = await fetch('/manifest.json');
    if (!manifestResp.ok) throw new Error(`Failed to fetch /manifest.json (HTTP ${manifestResp.status})`);
    const manifest = await manifestResp.json();

    setProgress(6, 'Загрузка WebAssembly движка GTA:SA + SA-MP…');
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
    const CONCURRENCY = 4;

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
        const pct = 10 + (doneBytes / Math.max(1, totalBytes)) * 78;
        setProgress(
          pct,
          `Загрузка ядра (${(doneBytes / 1048576).toFixed(1)} / ${(totalBytes / 1048576).toFixed(1)} MB)…`,
          `${speedMBs.toFixed(1)} MB/s • ${cachedCount}/${jobs.length} из кэша • ${(manifest.tier2Bytes / 1048576).toFixed(0)} MB мира стримятся на лету`
        );
      }
    }

    await Promise.all(Array.from({ length: CONCURRENCY }, () => worker()));

    setProgress(90, 'Монтирование виртуальной ФС и IndexedDB…');

    const tier2Lines = Object.entries(manifest.tier2)
      .map(([lower, info]) => `${lower} ${info.size}`)
      .join('\n') + '\n';

    const launchArgs = ['--data', '/data'];
    if (opts.samp) {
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

          try {
            FS.mount(mod.IDBFS, {}, '/user');
            mod.addRunDependency('idbfs-sync');
            FS.syncfs(true, (err) => {
              if (err) console.warn('[GTASA-Web] IDBFS syncfs read error:', err);
              mod.removeRunDependency('idbfs-sync');
            });
          } catch (e) {
            console.warn('[GTASA-Web] IDBFS unavailable:', e);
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
    engineBooting = false;
    setProgress(100, opts.samp ? `Запуск SA-MP (${opts.samp})…` : 'Запуск GTA: San Andreas…');
    setTimeout(() => {
      bootOverlay.classList.add('hidden');
      setTimeout(() => { bootOverlay.style.display = 'none'; }, 380);
      hud.style.display = 'flex';
      touchControls.syncVisibility();
      updatePointerHint();
      canvas.focus();
    }, 350);
  } catch (err) {
    engineBooting = false;
    showError(err?.stack || String(err));
  }
}

// ---- Entry Point ----
function init() {
  updateCounts();
  const qs = new URLSearchParams(window.location.search);
  const sampParam = qs.get('samp');
  const modeParam = qs.get('mode');
  const envParam = qs.get('env');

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
  openLauncherModal(true);
}

init();

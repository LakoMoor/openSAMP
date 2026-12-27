// openSAMP / GTA:SA Mobile Touch Controls (GTA:SA Mobile layout + Yexclsv25 drag camera & cheats + SA-MP mobile bar)

const LS_TOUCH_MODE = 'opensamp_touch_mode';
const LS_DRIVE_STYLE = 'opensamp_touch_drive_style'; // 'buttons' | 'stick'
const LS_TOUCH_OPACITY = 'opensamp_touch_opacity';
const LS_TOUCH_CAM_SENS = 'opensamp_touch_cam_sens';

// SDL2 Scancodes (SDL_scancode.h)
const SC = {
  A: 4, C: 6, D: 7, E: 8, F: 9, G: 10, H: 11, N: 17, Q: 20, S: 22, V: 25, W: 26, Y: 28,
  NUM2: 31, ENTER: 40, ESC: 41, TAB: 43, SPACE: 44,
  F1: 58, F4: 61, F5: 62, F7: 64,
  RIGHT: 79, LEFT: 80, DOWN: 81, UP: 82,
  LCTRL: 224, LSHIFT: 225, LALT: 226,
};

const CHEAT_GROUPS = [
  {
    title: 'Игрок и здоровье',
    items: [
      { label: 'HP + Броня + $250k', code: 'HESOYAM' },
      { label: 'Бессмертие (пули)', code: 'BAGUVIX' },
      { label: 'Беск. патроны', code: 'FULLCLIP' },
      { label: 'Убрать розыск', code: 'ASNAEB' },
      { label: 'Без полиции', code: 'AEZAKMI' },
      { label: 'Мега-прыжок', code: 'KANGAROO' },
    ],
  },
  {
    title: 'Оружие',
    items: [
      { label: 'Набор оружия 1', code: 'LXGIWYL' },
      { label: 'Набор оружия 2', code: 'PROFESSIONALSKIT' },
      { label: 'Набор оружия 3', code: 'UZUMYMW' },
      { label: 'Хитман (все навыки)', code: 'NCSGDAG' },
    ],
  },
  {
    title: 'Транспорт',
    items: [
      { label: 'Джетпак', code: 'ROCKETMAN' },
      { label: 'Истребитель Hydra', code: 'JUMPJET' },
      { label: 'Танк Rhino', code: 'AIWPRTON' },
      { label: 'Вертолёт Hunter', code: 'OHDUDE' },
      { label: 'Гоночная Hotring', code: 'PDNEJOH' },
      { label: 'Нитро на все авто', code: 'SPEEDFREAK' },
    ],
  },
  {
    title: 'Мир и погода',
    items: [
      { label: 'Солнечная погода', code: 'PLEASANTLYWARM' },
      { label: 'Ясный день', code: 'TOODAMNHOT' },
      { label: 'Дождь / Гроза', code: 'SCOTTISHSUMMER' },
      { label: 'Полночь', code: 'NIGHTPROWLER' },
    ],
  },
];

function isCoarseTouchDevice() {
  try {
    if (new URLSearchParams(location.search).get('touch') === '1') return true;
    if (new URLSearchParams(location.search).get('touch') === '0') return false;
    const coarse = window.matchMedia && window.matchMedia('(pointer: coarse)').matches;
    const touchPts = (navigator.maxTouchPoints || 0) > 0;
    const mobileUa = /Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent || '');
    return Boolean(coarse || (touchPts && mobileUa));
  } catch {
    return false;
  }
}

export function initTouchControls({ canvas, isEngineActive, isLauncherOpen, onToggle, onOpenMenu }) {
  const layer = document.getElementById('touch-layer');
  const btnToggle = document.getElementById('btn-touch-toggle');
  if (!layer) return { setEnabled() {}, isEnabled: () => false };

  const stickZone = document.getElementById('touch-stick-zone');
  const stickBase = document.getElementById('touch-stick-base');
  const stickKnob = document.getElementById('touch-stick-knob');
  const driveBtnsZone = document.getElementById('touch-drive-left');
  const btnDriveMode = document.getElementById('touch-btn-drive-mode');

  const footRight = document.getElementById('touch-foot-right');
  const vehRight = document.getElementById('touch-veh-right');
  const btnEnterVeh = document.getElementById('tbtn-enter');
  const btnPassVeh = document.getElementById('tbtn-pass');
  const sampBar = document.getElementById('touch-samp-bar');
  const btnTab = document.getElementById('tbtn-samp-tab');

  const kbdBar = document.getElementById('mobile-kbd-bar');
  const kbdInput = document.getElementById('mobile-kbd-input');
  const kbdSend = document.getElementById('mobile-kbd-send');
  const kbdCancel = document.getElementById('mobile-kbd-cancel');
  const kbdLabel = document.getElementById('mobile-kbd-label');
  const listNavBar = document.getElementById('mobile-list-nav');

  const cheatModal = document.getElementById('touch-cheat-modal');
  const cheatGrid = document.getElementById('touch-cheat-grid');
  const cheatCustomInp = document.getElementById('touch-cheat-custom');
  const cheatCustomBtn = document.getElementById('touch-cheat-custom-btn');
  const cheatCloseBtn = document.getElementById('touch-cheat-close');
  const btnOpenCheats = document.getElementById('tbtn-cheats');

  let enabled = false;
  let driveStyle = localStorage.getItem(LS_DRIVE_STYLE) || 'buttons'; // 'buttons' or 'stick'
  let touchOpacity = Math.max(0.3, Math.min(1, parseFloat(localStorage.getItem(LS_TOUCH_OPACITY) || '0.9') || 0.9));
  let camSens = Math.max(0.5, Math.min(2.5, parseFloat(localStorage.getItem(LS_TOUCH_CAM_SENS) || '1.0') || 1.0));
  let kbdBarMode = null; // null | 'chat' | 'dialog'
  let cheatModalOpen = false;
  let scoreboardToggled = false;
  let lastDialogAutoKey = null;

  layer.style.opacity = String(touchOpacity);

  const heldKeys = new Set();
  const heldMouseBtns = new Set();

  // ---- WASM Bridge Helpers ----
  function mod() {
    return window.__gtasaModule || null;
  }
  function sendStick(x, y) {
    const m = mod();
    if (!m || typeof m.ccall !== 'function') return;
    try { m.ccall('PortWindowWebTouchStick', null, ['number', 'number'], [x | 0, y | 0]); } catch {}
  }
  function sendCamDelta(dx, dy) {
    const m = mod();
    if (!m || typeof m.ccall !== 'function') return;
    try { m.ccall('PortWindowWebTouchCamera', null, ['number', 'number'], [Math.round(dx), Math.round(dy)]); } catch {}
  }
  function sendMouseBtn(idx, down) {
    const m = mod();
    if (down) heldMouseBtns.add(idx);
    else heldMouseBtns.delete(idx);
    if (!m || typeof m.ccall !== 'function') return;
    try { m.ccall('PortWindowWebTouchMouseBtn', null, ['number', 'number'], [idx | 0, down ? 1 : 0]); } catch {}
  }
  function sendKey(scancode, down) {
    const m = mod();
    if (down) heldKeys.add(scancode);
    else heldKeys.delete(scancode);
    if (!m || typeof m.ccall !== 'function') return;
    try { m.ccall('PortWindowWebTouchKey', null, ['number', 'number'], [scancode | 0, down ? 1 : 0]); } catch {}
  }
  function tapKey(scancode, ms = 70) {
    sendKey(scancode, true);
    setTimeout(() => sendKey(scancode, false), ms);
  }
  function sendCheat(code) {
    const m = mod();
    if (!m || typeof m.ccall !== 'function') return;
    try { m.ccall('PortWindowWebTouchCheat', null, ['string'], [String(code || '')]); } catch {}
  }

  function releaseAllInputs() {
    sendStick(0, 0);
    for (const sc of Array.from(heldKeys)) sendKey(sc, false);
    for (const mb of Array.from(heldMouseBtns)) sendMouseBtn(mb, false);
    if (stickKnob) stickKnob.style.transform = 'translate(-50%, -50%)';
    if (stickBase) stickBase.classList.remove('active', 'sprint');
    layer.querySelectorAll('.tbtn.pressed').forEach((el) => el.classList.remove('pressed'));
  }

  // ---- Determine initial touch enabled state ----
  const urlTouch = new URLSearchParams(location.search).get('touch');
  const savedTouch = localStorage.getItem(LS_TOUCH_MODE);
  if (urlTouch === '1') enabled = true;
  else if (urlTouch === '0') enabled = false;
  else if (savedTouch === '1') enabled = true;
  else if (savedTouch === '0') enabled = false;
  else enabled = isCoarseTouchDevice();

  function updateToggleVisual() {
    if (btnToggle) {
      btnToggle.classList.toggle('active', enabled);
      btnToggle.title = enabled ? 'Выключить сенсорное управление' : 'Включить сенсорное управление (как на телефоне)';
    }
    window.__touchControlsEnabled = enabled;
  }

  function setEnabled(val, persist = true) {
    enabled = Boolean(val);
    if (persist) localStorage.setItem(LS_TOUCH_MODE, enabled ? '1' : '0');
    if (!enabled) {
      releaseAllInputs();
      closeMobileKbd();
      closeCheatModal();
    }
    updateToggleVisual();
    syncVisibility();
    onToggle?.(enabled);
  }

  if (btnToggle) {
    btnToggle.addEventListener('click', (e) => {
      e.currentTarget.blur();
      setEnabled(!enabled, true);
      canvas.focus();
    });
  }

  function setDriveStyle(style) {
    driveStyle = style === 'stick' ? 'stick' : 'buttons';
    localStorage.setItem(LS_DRIVE_STYLE, driveStyle);
    if (btnDriveMode) btnDriveMode.textContent = driveStyle === 'buttons' ? 'Стик' : 'Кнопки';
    releaseAllInputs();
    syncVisibility();
  }
  function setOpacity(val) {
    touchOpacity = Math.max(0.3, Math.min(1, Number(val) || 0.9));
    localStorage.setItem(LS_TOUCH_OPACITY, touchOpacity.toFixed(2));
    layer.style.opacity = String(touchOpacity);
  }
  function setCamSens(val) {
    camSens = Math.max(0.5, Math.min(2.5, Number(val) || 1.0));
    localStorage.setItem(LS_TOUCH_CAM_SENS, camSens.toFixed(2));
  }
  function toggleScoreboard() {
    scoreboardToggled = !scoreboardToggled;
    if (btnTab) btnTab.classList.toggle('pressed', scoreboardToggled);
    sendKey(SC.TAB, scoreboardToggled);
    return scoreboardToggled;
  }

  if (btnDriveMode) {
    btnDriveMode.textContent = driveStyle === 'buttons' ? 'Стик' : 'Кнопки';
    btnDriveMode.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      setDriveStyle(driveStyle === 'buttons' ? 'stick' : 'buttons');
    });
  }

  // ---- Virtual 360° Analog Joystick ----
  let stickPointerId = null;
  let stickOriginX = 0;
  let stickOriginY = 0;
  const STICK_RADIUS = 54;

  function updateStickFromPoint(clientX, clientY) {
    let dx = clientX - stickOriginX;
    let dy = clientY - stickOriginY;
    const dist = Math.hypot(dx, dy);
    if (dist > STICK_RADIUS) {
      dx = (dx / dist) * STICK_RADIUS;
      dy = (dy / dist) * STICK_RADIUS;
    }
    stickKnob.style.transform = `translate(calc(-50% + ${dx.toFixed(1)}px), calc(-50% + ${dy.toFixed(1)}px))`;
    const normX = dx / STICK_RADIUS;
    const normY = dy / STICK_RADIUS;
    const mag = Math.hypot(normX, normY);
    stickBase.classList.toggle('sprint', mag > 0.86);
    if (mag < 0.08) {
      sendStick(0, 0);
    } else {
      sendStick(Math.round(normX * 127), Math.round(normY * 127));
    }
  }

  if (stickZone) {
    stickZone.addEventListener('pointerdown', (e) => {
      if (!enabled || stickPointerId !== null) return;
      e.preventDefault();
      e.stopPropagation();
      stickPointerId = e.pointerId;
      stickZone.setPointerCapture?.(e.pointerId);
      const rect = stickBase.getBoundingClientRect();
      stickOriginX = rect.left + rect.width * 0.5;
      stickOriginY = rect.top + rect.height * 0.5;
      stickBase.classList.add('active');
      updateStickFromPoint(e.clientX, e.clientY);
    });
    stickZone.addEventListener('pointermove', (e) => {
      if (e.pointerId !== stickPointerId) return;
      e.preventDefault();
      e.stopPropagation();
      updateStickFromPoint(e.clientX, e.clientY);
    });
    const endStick = (e) => {
      if (e.pointerId !== stickPointerId) return;
      e.preventDefault();
      e.stopPropagation();
      stickPointerId = null;
      stickBase.classList.remove('active', 'sprint');
      stickKnob.style.transform = 'translate(-50%, -50%)';
      sendStick(0, 0);
    };
    stickZone.addEventListener('pointerup', endStick);
    stickZone.addEventListener('pointercancel', endStick);
  }

  // ---- Helper: Bind Multi-Touch Hold / Tap Buttons ----
  function bindHoldButton(id, onDown, onUp, opts = {}) {
    const el = document.getElementById(id);
    if (!el) return;
    let activePtr = null;
    let lastX = 0;
    let lastY = 0;

    el.addEventListener('pointerdown', (e) => {
      if (!enabled) return;
      e.preventDefault();
      e.stopPropagation();
      if (activePtr !== null) return;
      activePtr = e.pointerId;
      lastX = e.clientX;
      lastY = e.clientY;
      el.setPointerCapture?.(e.pointerId);
      el.classList.add('pressed');
      onDown();
    });

    if (opts.dragCamera) {
      el.addEventListener('pointermove', (e) => {
        if (e.pointerId !== activePtr) return;
        e.preventDefault();
        e.stopPropagation();
        const dx = (e.clientX - lastX) * 1.5 * camSens;
        const dy = (e.clientY - lastY) * 1.5 * camSens;
        lastX = e.clientX;
        lastY = e.clientY;
        if (Math.abs(dx) > 0.2 || Math.abs(dy) > 0.2) sendCamDelta(dx, dy);
      });
    }

    const end = (e) => {
      if (e.pointerId !== activePtr) return;
      e.preventDefault();
      e.stopPropagation();
      activePtr = null;
      el.classList.remove('pressed');
      onUp();
    };
    el.addEventListener('pointerup', end);
    el.addEventListener('pointercancel', end);
  }

  // On-foot buttons (GTA:SA Mobile layout)
  bindHoldButton('tbtn-attack', () => sendMouseBtn(0, true), () => sendMouseBtn(0, false), { dragCamera: true });
  bindHoldButton('tbtn-aim', () => sendMouseBtn(1, true), () => sendMouseBtn(1, false), { dragCamera: true });
  bindHoldButton('tbtn-sprint', () => sendKey(SC.SPACE, true), () => sendKey(SC.SPACE, false));
  bindHoldButton('tbtn-jump', () => sendKey(SC.LSHIFT, true), () => sendKey(SC.LSHIFT, false));
  bindHoldButton('tbtn-crouch', () => sendKey(SC.C, true), () => sendKey(SC.C, false));
  bindHoldButton('tbtn-enter', () => sendKey(SC.F, true), () => sendKey(SC.F, false));
  bindHoldButton('tbtn-pass', () => sendKey(SC.G, true), () => sendKey(SC.G, false));
  bindHoldButton('tbtn-wep-prev', () => sendKey(SC.Q, true), () => sendKey(SC.Q, false));
  bindHoldButton('tbtn-wep-next', () => sendKey(SC.E, true), () => sendKey(SC.E, false));

  // In-vehicle buttons (GTA:SA Mobile driving layout)
  bindHoldButton(
    'tbtn-steer-left',
    () => { sendKey(SC.A, true); sendStick(-127, 0); },
    () => { sendKey(SC.A, false); sendStick(0, 0); }
  );
  bindHoldButton(
    'tbtn-steer-right',
    () => { sendKey(SC.D, true); sendStick(127, 0); },
    () => { sendKey(SC.D, false); sendStick(0, 0); }
  );
  bindHoldButton('tbtn-gas', () => sendKey(SC.W, true), () => sendKey(SC.W, false));
  bindHoldButton('tbtn-brake', () => sendKey(SC.S, true), () => sendKey(SC.S, false));
  bindHoldButton('tbtn-handbrake', () => sendKey(SC.SPACE, true), () => sendKey(SC.SPACE, false));
  bindHoldButton('tbtn-exit-veh', () => sendKey(SC.F, true), () => sendKey(SC.F, false));
  bindHoldButton('tbtn-horn', () => sendKey(SC.H, true), () => sendKey(SC.H, false));
  bindHoldButton(
    'tbtn-nitro',
    () => { sendKey(SC.LCTRL, true); sendMouseBtn(0, true); },
    () => { sendKey(SC.LCTRL, false); sendMouseBtn(0, false); }
  );
  bindHoldButton('tbtn-veh-cam', () => sendKey(SC.V, true), () => sendKey(SC.V, false));
  bindHoldButton('tbtn-veh-sub', () => sendKey(SC.NUM2, true), () => sendKey(SC.NUM2, false));

  // SA-MP Quick Utility Buttons
  bindHoldButton('tbtn-samp-alt', () => sendKey(SC.LALT, true), () => sendKey(SC.LALT, false));
  bindHoldButton('tbtn-samp-y', () => sendKey(SC.Y, true), () => sendKey(SC.Y, false));
  bindHoldButton('tbtn-samp-n', () => sendKey(SC.N, true), () => sendKey(SC.N, false));
  bindHoldButton('tbtn-foot-cam', () => sendKey(SC.V, true), () => sendKey(SC.V, false));

  // TAB toggle for phones (holding TAB while scrolling is awkward on a touchscreen)
  if (btnTab) {
    btnTab.addEventListener('pointerdown', (e) => {
      if (!enabled) return;
      e.preventDefault();
      e.stopPropagation();
      toggleScoreboard();
    });
  }

  // List Dialog Mobile Navigation Buttons
  const bindTap = (id, fn) => {
    const el = document.getElementById(id);
    if (!el) return;
    el.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      el.classList.add('pressed');
      fn();
      setTimeout(() => el.classList.remove('pressed'), 120);
    });
  };
  bindTap('mlist-up', () => tapKey(SC.UP));
  bindTap('mlist-down', () => tapKey(SC.DOWN));
  bindTap('mlist-ok', () => tapKey(SC.ENTER));
  bindTap('mlist-back', () => tapKey(SC.ESC));

  // ---- Native Mobile Keyboard Input Bar (for SA-MP Chat & Input/Password Dialogs) ----
  function openMobileKbd(mode) {
    kbdBarMode = mode;
    if (!kbdBar || !kbdInput) return;
    const st = window.__sampStatus;
    const isPass = mode === 'dialog' && st?.dialogStyle === 3;
    kbdInput.type = isPass ? 'password' : 'text';
    kbdInput.value = '';
    if (kbdLabel) {
      kbdLabel.textContent = mode === 'dialog' ? (isPass ? 'Пароль' : 'Ввод') : 'Чат';
    }
    kbdInput.placeholder =
      mode === 'dialog'
        ? (isPass ? 'Введите пароль для сервера…' : 'Введите ответ для диалога…')
        : 'Сообщение или команда (/mm, /car)…';
    kbdBar.style.display = 'flex';
    window.__mobileKbdOpen = true;
    setTimeout(() => kbdInput.focus(), 40);
  }

  function closeMobileKbd() {
    kbdBarMode = null;
    window.__mobileKbdOpen = false;
    if (kbdBar) kbdBar.style.display = 'none';
    if (kbdInput) kbdInput.blur();
  }

  function submitMobileKbd() {
    const text = kbdInput?.value || '';
    const m = mod();
    if (kbdBarMode === 'chat') {
      if (text.trim() && m && typeof m.ccall === 'function') {
        try { m.ccall('Samp_WebSendChat', null, ['string'], [text]); } catch {}
      }
      closeMobileKbd();
    } else if (kbdBarMode === 'dialog') {
      if (text && m && typeof m.ccall === 'function') {
        try { m.ccall('Samp_WebInjectText', null, ['string'], [text]); } catch {}
      }
      closeMobileKbd();
      setTimeout(() => tapKey(SC.ENTER), 80);
    }
    canvas.focus();
  }

  const btnChat = document.getElementById('tbtn-samp-chat');
  if (btnChat) {
    btnChat.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      if (kbdBarMode === 'chat') closeMobileKbd();
      else openMobileKbd('chat');
    });
  }
  if (kbdSend) kbdSend.addEventListener('click', (e) => { e.preventDefault(); submitMobileKbd(); });
  if (kbdCancel) {
    kbdCancel.addEventListener('click', (e) => {
      e.preventDefault();
      const wasDialog = kbdBarMode === 'dialog';
      closeMobileKbd();
      if (wasDialog) tapKey(SC.ESC);
      canvas.focus();
    });
  }
  if (kbdInput) {
    kbdInput.addEventListener('keydown', (e) => {
      e.stopPropagation();
      if (e.key === 'Enter') {
        e.preventDefault();
        submitMobileKbd();
      } else if (e.key === 'Escape') {
        e.preventDefault();
        closeMobileKbd();
        canvas.focus();
      }
    });
    kbdInput.addEventListener('keyup', (e) => e.stopPropagation());
    kbdInput.addEventListener('keypress', (e) => e.stopPropagation());
  }

  // ---- Yexclsv25 v1.0.6 Touch Cheats Panel (Single Player Only) ----
  if (cheatGrid) {
    cheatGrid.innerHTML = '';
    for (const grp of CHEAT_GROUPS) {
      const sec = document.createElement('div');
      sec.className = 'cheat-group';
      const h = document.createElement('div');
      h.className = 'cheat-group-title';
      h.textContent = grp.title;
      sec.appendChild(h);
      const wrap = document.createElement('div');
      wrap.className = 'cheat-btn-wrap';
      for (const item of grp.items) {
        const b = document.createElement('button');
        b.className = 'cheat-chip';
        b.textContent = item.label;
        b.addEventListener('click', () => {
          sendCheat(item.code);
          closeCheatModal();
        });
        wrap.appendChild(b);
      }
      sec.appendChild(wrap);
      cheatGrid.appendChild(sec);
    }
  }

  function openCheatModal() {
    if (!cheatModal) return;
    releaseAllInputs();
    cheatModalOpen = true;
    cheatModal.style.display = 'flex';
  }
  function closeCheatModal() {
    cheatModalOpen = false;
    if (cheatModal) cheatModal.style.display = 'none';
  }
  if (btnOpenCheats) {
    btnOpenCheats.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      e.stopPropagation();
      openCheatModal();
    });
  }
  if (cheatCloseBtn) cheatCloseBtn.addEventListener('click', closeCheatModal);
  if (cheatModal) {
    cheatModal.addEventListener('click', (e) => {
      if (e.target === cheatModal) closeCheatModal();
    });
  }
  if (cheatCustomBtn && cheatCustomInp) {
    const runCustom = () => {
      const code = cheatCustomInp.value.trim();
      if (code) {
        sendCheat(code);
        cheatCustomInp.value = '';
        closeCheatModal();
      }
    };
    cheatCustomBtn.addEventListener('click', runCustom);
    cheatCustomInp.addEventListener('keydown', (e) => {
      e.stopPropagation();
      if (e.key === 'Enter') { e.preventDefault(); runCustom(); }
    });
    cheatCustomInp.addEventListener('keyup', (e) => e.stopPropagation());
    cheatCustomInp.addEventListener('keypress', (e) => e.stopPropagation());
  }

  // ---- Full-Screen Touch Drag Camera (Yexclsv25 mouse-based drag camera) ----
  let camTouchId = null;
  let camLastX = 0;
  let camLastY = 0;
  let camMoved = false;

  function canDragCamera() {
    if (!enabled || !isEngineActive() || isLauncherOpen() || cheatModalOpen || kbdBarMode) return false;
    const st = window.__sampStatus;
    const ps = window.__gtasaPlayState;
    if (st?.enabled) {
      return Boolean(st.spawned && !st.uiInteractive);
    }
    return Boolean(!ps || (ps.playing && !ps.paused));
  }

  // Intercept touch events on canvas in CAPTURE phase and stopImmediatePropagation()
  // so Emscripten's SDL2 never receives raw touchstart/touchend and never synthesizes
  // a fake Left-Click (punch/fire) when the user touches or drags the screen to look around.
  let lastCanvasTouchTs = 0;

  canvas.addEventListener('touchstart', (e) => {
    if (!canDragCamera()) return;
    lastCanvasTouchTs = performance.now();
    e.preventDefault();
    e.stopImmediatePropagation();
    if (camTouchId !== null) return;
    const t = e.changedTouches[0];
    if (!t) return;
    camTouchId = t.identifier;
    camLastX = t.clientX;
    camLastY = t.clientY;
    camMoved = false;
  }, { passive: false, capture: true });

  canvas.addEventListener('touchmove', (e) => {
    if (!canDragCamera() && camTouchId === null) return;
    lastCanvasTouchTs = performance.now();
    e.preventDefault();
    e.stopImmediatePropagation();
    if (camTouchId === null) return;
    for (const t of e.changedTouches) {
      if (t.identifier === camTouchId) {
        const dx = t.clientX - camLastX;
        const dy = t.clientY - camLastY;
        camLastX = t.clientX;
        camLastY = t.clientY;
        if (Math.abs(dx) > 0.3 || Math.abs(dy) > 0.3) {
          camMoved = true;
          // Smooth responsive mobile camera sensitivity (matches Yexclsv25 mouse-based drag camera)
          sendCamDelta(dx * 1.65 * camSens, dy * 1.45 * camSens);
        }
        break;
      }
    }
  }, { passive: false, capture: true });

  const endCamTouch = (e) => {
    if (!canDragCamera() && camTouchId === null) return;
    lastCanvasTouchTs = performance.now();
    e.preventDefault();
    e.stopImmediatePropagation();
    if (camTouchId === null) return;
    for (const t of e.changedTouches) {
      if (t.identifier === camTouchId) {
        camTouchId = null;
        break;
      }
    }
  };
  canvas.addEventListener('touchend', endCamTouch, { passive: false, capture: true });
  canvas.addEventListener('touchcancel', endCamTouch, { passive: false, capture: true });

  // Also swallow any browser-synthesized mouse/pointer events on canvas from touch input
  // so SDL2 never triggers LMB attack/punch during camera drag on mobile browsers.
  const blockCanvasTouchMouse = (e) => {
    if (!canDragCamera()) return;
    const isTouchPointer = e.pointerType === 'touch' || e.pointerType === 'pen';
    const isRecentTouch = (performance.now() - lastCanvasTouchTs) < 600;
    if (isTouchPointer || isRecentTouch || isCoarseTouchDevice()) {
      e.preventDefault();
      e.stopImmediatePropagation();
    }
  };
  ['mousedown', 'mouseup', 'click', 'pointerdown', 'pointerup'].forEach((evName) => {
    canvas.addEventListener(evName, blockCanvasTouchMouse, { passive: false, capture: true });
  });

  // ---- Dynamic Context-Sensitive Visibility Sync ----
  function syncVisibility() {
    const active = Boolean(enabled && isEngineActive() && !isLauncherOpen());
    if (!active) {
      layer.style.display = 'none';
      if (listNavBar) listNavBar.style.display = 'none';
      if (kbdBarMode && !active) closeMobileKbd();
      return;
    }

    const st = window.__sampStatus;
    const ps = window.__gtasaPlayState;
    const sampOn = Boolean(st?.enabled);
    const inVeh = Boolean(ps?.inVehicle);
    const nearVeh = Boolean(ps?.nearVehicle);
    const paused = Boolean(ps?.paused);
    const uiBlocksPads = sampOn ? (!st.spawned || Boolean(st.uiInteractive)) : paused;

    layer.style.display = 'block';

    // Show gameplay pads only when actively playing (hidden cleanly over dialogs/class selection/TextDraws!)
    const showPads = !uiBlocksPads && !cheatModalOpen;
    const showStick = showPads && (!inVeh || driveStyle === 'stick');
    const showDriveBtns = showPads && inVeh && driveStyle === 'buttons';

    if (stickZone) stickZone.style.display = showStick ? 'flex' : 'none';
    if (driveBtnsZone) driveBtnsZone.style.display = showDriveBtns ? 'flex' : 'none';
    if (btnDriveMode) btnDriveMode.style.display = (showPads && inVeh) ? 'inline-flex' : 'none';

    if (footRight) footRight.style.display = (showPads && !inVeh) ? 'block' : 'none';
    if (vehRight) vehRight.style.display = (showPads && inVeh) ? 'block' : 'none';

    if (btnEnterVeh) btnEnterVeh.classList.toggle('highlight', nearVeh);
    if (btnPassVeh) {
      btnPassVeh.style.display = sampOn ? 'flex' : 'none';
      btnPassVeh.classList.toggle('highlight', nearVeh);
    }

    if (sampBar) sampBar.style.display = (sampOn && st.connected && !cheatModalOpen && !st.dialogActive) ? 'flex' : 'none';

    if (!showPads && (heldKeys.size > 0 || heldMouseBtns.size > 0)) {
      // Keep TAB if user toggled scoreboard open
      if (!scoreboardToggled) releaseAllInputs();
    }

    // Mobile SA-MP Dialog Assistant (Input/Password Keyboard Bar + List Navigation Bar)
    const isInputDialog = Boolean(sampOn && st.dialogActive && (st.dialogStyle === 1 || st.dialogStyle === 3));
    const isListDialog = Boolean(sampOn && st.dialogActive && (st.dialogStyle === 2 || st.dialogStyle === 4 || st.dialogStyle === 5));
    const dialogKey = isInputDialog ? `${st.dialogId ?? 0}:${st.dialogStyle}` : null;

    if (isInputDialog && dialogKey !== lastDialogAutoKey) {
      lastDialogAutoKey = dialogKey;
      openMobileKbd('dialog');
    } else if (!isInputDialog) {
      lastDialogAutoKey = null;
      if (kbdBarMode === 'dialog') closeMobileKbd();
    }

    if (listNavBar) {
      listNavBar.style.display = isListDialog ? 'flex' : 'none';
    }
  }

  window.addEventListener('blur', releaseAllInputs);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) releaseAllInputs();
  });

  updateToggleVisual();
  setInterval(syncVisibility, 180);

  function handleOverlayKeydown(e) {
    if (kbdBarMode && e.target === kbdInput) {
      if (e.key === 'Enter') {
        e.preventDefault();
        submitMobileKbd();
      } else if (e.key === 'Escape') {
        e.preventDefault();
        const wasDialog = kbdBarMode === 'dialog';
        closeMobileKbd();
        if (wasDialog) tapKey(SC.ESC);
        canvas.focus();
      }
      return true;
    }
    if (cheatModalOpen) {
      if (e.key === 'Escape') {
        e.preventDefault();
        closeCheatModal();
        canvas.focus();
      } else if (e.key === 'Enter' && e.target === cheatCustomInp) {
        e.preventDefault();
        const code = cheatCustomInp.value.trim();
        if (code) {
          sendCheat(code);
          cheatCustomInp.value = '';
          closeCheatModal();
        }
      }
      return true;
    }
    return false;
  }

  return {
    SC,
    setEnabled,
    isEnabled: () => enabled,
    setDriveStyle,
    getDriveStyle: () => driveStyle,
    setOpacity,
    getOpacity: () => touchOpacity,
    setCamSens,
    getCamSens: () => camSens,
    tapKey,
    toggleScoreboard,
    openChatKbd: () => openMobileKbd('chat'),
    openCheats: () => openCheatModal(),
    isOverlayCapturingKeys: () => Boolean(kbdBarMode || cheatModalOpen),
    handleOverlayKeydown,
    syncVisibility,
    releaseAllInputs,
  };
}

// GTA: San Andreas Browser Loader + Progressive Two-Tier Streaming Shell

const canvas = document.getElementById('canvas');
const overlay = document.getElementById('boot-overlay');
const bootStatus = document.getElementById('boot-status');
const bootPct = document.getElementById('boot-pct');
const bootBar = document.getElementById('boot-bar');
const bootMeta = document.getElementById('boot-meta');
const bootError = document.getElementById('boot-error');
const hud = document.getElementById('hud');
const hudStream = document.getElementById('hud-stream');
const hudCache = document.getElementById('hud-cache');

function setProgress(pct, statusText, metaText) {
  const clamped = Math.max(0, Math.min(100, pct));
  bootBar.style.width = `${clamped.toFixed(1)}%`;
  bootPct.textContent = `${Math.round(clamped)}%`;
  if (statusText) bootStatus.textContent = statusText;
  if (metaText) bootMeta.textContent = metaText;
}

function showError(msg) {
  bootError.style.display = 'block';
  bootError.textContent = msg;
  console.error('[GTASA-Web]', msg);
}

// Live streaming & FPS telemetry
window.__gtasaStreamStats = { bytesFetched: 0, requests: 0, cacheHits: 0, cacheMisses: 0 };
let framesShownInWindow = 0;
let currentFps = 0;
let lastFpsTs = performance.now();
setInterval(() => {
  const now = performance.now();
  const dt = (now - lastFpsTs) / 1000;
  if (dt > 0.1) {
    currentFps = Math.round(framesShownInWindow / dt);
    framesShownInWindow = 0;
    lastFpsTs = now;
  }
  const s = window.__gtasaStreamStats;
  const mb = (s.bytesFetched / 1048576).toFixed(1);
  hudStream.textContent = `FPS: ${currentFps} | Streamed: ${mb} MB (${s.requests} req)`;
  const total = s.cacheHits + s.cacheMisses;
  hudCache.textContent = total > 0 ? `Cache: ${Math.round((s.cacheHits / total) * 100)}%` : 'Cache: ready';
}, 500);

// Zero-copy ImageBitmap frame receiver: intercepts transferred { __gtasaFrame } messages from the
// PROXY_TO_PTHREAD game worker before Emscripten's own message handler sees them.
const present = document.getElementById('present');
const presentCtx = present.getContext('bitmaprenderer');
let pendingFrame = null;
const _OrigWorker = window.Worker;
window.Worker = function (...args) {
  const w = new _OrigWorker(...args);
  w.addEventListener(
    'message',
    (e) => {
      if (e.data && e.data.__gtasaFrame) {
        e.stopImmediatePropagation();
        if (pendingFrame) pendingFrame.close();
        pendingFrame = e.data.__gtasaFrame;
        framesShownInWindow++;
      }
    },
    true
  );
  return w;
};
window.Worker.prototype = _OrigWorker.prototype;

(function showFrames() {
  if (pendingFrame) {
    presentCtx.transferFromImageBitmap(pendingFrame);
    pendingFrame = null;
  }
  requestAnimationFrame(showFrames);
})();

document.getElementById('btn-fullscreen').addEventListener('click', () => {
  if (!document.fullscreenElement) {
    // the page's, not #canvas's: #present is over it
    document.documentElement.requestFullscreen?.().catch(() => {});
  } else {
    document.exitFullscreen?.().catch(() => {});
  }
});

document.getElementById('btn-hide-hud').addEventListener('click', () => {
  hud.style.display = 'none';
});

canvas.addEventListener('click', () => {
  canvas.focus();
});

function syncCanvasSize() {
  // Keep WebGL backing buffer at 1x CSS pixels (capped at 1280x720) to avoid 4x Retina overdraw
  const aspect = Math.max(0.5, window.innerWidth / Math.max(1, window.innerHeight));
  let w = Math.min(1280, Math.max(640, Math.round(window.innerWidth)));
  let h = Math.min(720, Math.max(360, Math.round(window.innerHeight)));
  if (w / h > aspect) w = Math.round(h * aspect);
  else h = Math.round(w / aspect);
  if (canvas.width !== w || canvas.height !== h) {
    canvas.width = w;
    canvas.height = h;
  }
}
syncCanvasSize();
window.addEventListener('resize', syncCanvasSize);

function ensureDirs(FS, filePath) {
  const parts = filePath.split('/');
  let cur = '';
  for (let i = 1; i < parts.length - 1; i++) {
    cur += '/' + parts[i];
    try {
      FS.mkdir(cur);
    } catch {
      // already exists
    }
  }
}

async function fetchCachedBytes(cache, url, rangeHeader = null) {
  // a streamed file with no header to load (the audio's): an empty placeholder
  if (rangeHeader === 'bytes=0--1') return { buf: new Uint8Array(0), cached: true };
  const cacheKey = rangeHeader ? `${url}#${rangeHeader}` : url;
  if (cache) {
    const hit = await cache.match(cacheKey);
    if (hit) {
      return { buf: new Uint8Array(await hit.arrayBuffer()), cached: true };
    }
  }
  const headers = rangeHeader ? { Range: rangeHeader } : {};
  const resp = await fetch(url, { headers });
  if (!resp.ok && resp.status !== 206) {
    throw new Error(`HTTP ${resp.status} for ${url}`);
  }
  const arr = await resp.arrayBuffer();
  if (cache) {
    try {
      await cache.put(cacheKey, new Response(arr.slice(0), { status: 200 }));
    } catch {
      // quota exceeded, continue without caching
    }
  }
  return { buf: new Uint8Array(arr), cached: false };
}

async function boot() {
  if (!window.crossOriginIsolated) {
    showError(
      'SharedArrayBuffer is unavailable (page is not crossOriginIsolated).\n' +
      'Make sure you opened this page via http://localhost:8080 from web/server.mjs (with COOP/COEP headers).'
    );
    return;
  }

  try {
    setProgress(2, 'Fetching manifest.json…');
    const manifestResp = await fetch('/manifest.json');
    if (!manifestResp.ok) throw new Error(`Failed to fetch /manifest.json (HTTP ${manifestResp.status})`);
    const manifest = await manifestResp.json();

    // Load Emscripten module script dynamically
    setProgress(6, 'Loading GTA:SA WebAssembly engine…');
    const modFactory = await new Promise((resolve, reject) => {
      const script = document.createElement('script');
      script.src = '/dist/gta_sa.js';
      script.onload = () => {
        if (typeof window.createGTASA === 'function') resolve(window.createGTASA);
        else reject(new Error('createGTASA not exported by /dist/gta_sa.js'));
      };
      script.onerror = () => reject(new Error('Failed to load /dist/gta_sa.js — build web target first!'));
      document.head.appendChild(script);
    });

    // Build download queue: Tier 1 boot files + Tier 2 .img VER2 directory headers ONLY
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
    } catch {
      cache = null;
    }

    // Download all Tier 1 files in parallel (8 concurrent connections) before launching WASM main()
    const fetchedFiles = new Array(jobs.length);
    let nextIdx = 0;
    const CONCURRENCY = 8;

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
          `Loading boot core (${(doneBytes / 1048576).toFixed(1)} / ${(totalBytes / 1048576).toFixed(1)} MB)…`,
          `${speedMBs.toFixed(1)} MB/s • ${cachedCount}/${jobs.length} from browser cache • ${(manifest.tier2Bytes / 1048576).toFixed(0)} MB world will stream live on demand`
        );
      }
    }

    await Promise.all(Array.from({ length: CONCURRENCY }, () => worker()));

    setProgress(90, 'Mounting virtual filesystem & IndexedDB saves…');

    // Prepare Tier 2 size table for C++ cdstream_linux.cpp
    const tier2Lines = Object.entries(manifest.tier2)
      .map(([lower, info]) => `${lower} ${info.size}`)
      .join('\n') + '\n';

    const launchArgs = ['--data', '/data'];
    const qs = new URLSearchParams(window.location.search);
    if (qs.get('samp')) {
      launchArgs.push('--samp', qs.get('samp'));
    }
    if (qs.get('name')) {
      launchArgs.push('--samp-name', qs.get('name'));
    }
    if (qs.get('password')) {
      launchArgs.push('--samp-password', qs.get('password'));
    }

    const Module = await modFactory({
      canvas,
      locateFile: (p) => `/dist/${p}`,
      arguments: launchArgs,
      print: (txt) => console.log('[gtasa]', txt),
      printErr: (txt) => console.warn('[gtasa]', txt),
      preRun: [
        (mod) => {
          const FS = mod.FS;
          // ?env=NAME=VALUE,NAME2=VALUE2: the game's environment (its GTASA_PORT_* switches, e.g. GTASA_PORT_TRACE=1)
          const envParam = new URLSearchParams(location.search).get('env');
          if (envParam && mod.ENV) {
            for (const pair of envParam.split(',')) {
              const eq = pair.indexOf('=');
              if (eq > 0) mod.ENV[pair.slice(0, eq)] = pair.slice(eq + 1);
            }
          }
          try { FS.mkdir('/data'); } catch {}
          try { FS.mkdir('/user'); } catch {}

          // Mount persistent IndexedDB saves at /user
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

          // Populate Tier 1 files + .img headers into MEMFS
          for (const item of fetchedFiles) {
            if (!item) continue;
            ensureDirs(FS, item.vfsPath);
            FS.writeFile(item.vfsPath, item.buf);
          }

          // Write Tier 2 archive manifest for cdstream_linux.cpp HTTP Range streaming
          FS.writeFile('/data/.web_tier2.txt', new TextEncoder().encode(tier2Lines));

          window.__gtasaSyncSaves = () => {
            try {
              FS.syncfs(false, () => {});
            } catch {}
          };
        },
      ],
    });

    window.__gtasaModule = Module;
    setProgress(100, 'Starting GTA: San Andreas…');
    setTimeout(() => {
      overlay.classList.add('hidden');
      hud.style.display = 'flex';
    }, 350);
  } catch (err) {
    showError(err?.stack || String(err));
  }
}

boot();

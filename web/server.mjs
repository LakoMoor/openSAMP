#!/usr/bin/env node
// GTA: San Andreas Browser Streaming Server
// Serves WASM/JS with COOP/COEP headers (for SharedArrayBuffer) and streams
// GTA_SA_1.0 assets directly from disk with HTTP 206 Partial Content (Range).

import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import crypto from 'node:crypto';
import dgram from 'node:dgram';
import dns from 'node:dns';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const PORT = parseInt(process.env.PORT || '8080', 10);
const HOST = process.env.HOST || '0.0.0.0';
const PUBLIC_MODE = process.env.PUBLIC_MODE === '1';
const DATA_DIR = path.resolve(process.env.GTASA_DATA || path.join(__dirname, '..', 'GTA_SA_1.0'));
const BUILD_DIR = path.resolve(process.env.GTASA_WEB_BUILD || path.join(__dirname, '..', 'sa_modern', 'build', 'web'));

function isBlockedPublicTarget(a, b, c, d, port) {
  if (!PUBLIC_MODE) return false;
  if (port < 1024 || port > 65535) return true;
  if (a === 0 || a === 10 || a === 127 || a >= 224) return true;
  if (a === 169 && b === 254) return true;
  if (a === 172 && b >= 16 && b <= 31) return true;
  if (a === 192 && b === 168) return true;
  if (a === 100 && b >= 64 && b <= 127) return true;
  return false;
}

const MIME_TYPES = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'application/javascript; charset=utf-8',
  '.mjs': 'application/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.wasm': 'application/wasm',
  '.png': 'image/png',
  '.jpg': 'image/jpeg',
  '.jpeg': 'image/jpeg',
  '.webp': 'image/webp',
  '.svg': 'image/svg+xml',
  '.ico': 'image/x-icon',
  '.woff2': 'font/woff2',
  '.webmanifest': 'application/manifest+json; charset=utf-8',
};

// Build case-insensitive index of GTA_SA_1.0 once at startup
const assetIndex = new Map(); // lowercase relpath -> { fullPath, relPath, size }

function scanDir(dir, prefix = '') {
  if (!fs.existsSync(dir)) return;
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    if (entry.name.startsWith('.')) continue;
    const fullPath = path.join(dir, entry.name);
    const relPath = prefix ? `${prefix}/${entry.name}` : entry.name;
    if (entry.isDirectory()) {
      scanDir(fullPath, relPath);
    } else if (entry.isFile()) {
      const st = fs.statSync(fullPath);
      assetIndex.set(relPath.toLowerCase(), { fullPath, relPath, size: st.size });
    }
  }
}

console.log(`[web-server] Scanning assets in ${DATA_DIR} ...`);
const t0 = Date.now();
scanDir(DATA_DIR);
console.log(`[web-server] Indexed ${assetIndex.size} files in ${Date.now() - t0} ms`);

// Read VER2 .img directory header size (8 + numEntries * 32)
function getImgHeaderBytes(fullPath, fileSize) {
  try {
    const fd = fs.openSync(fullPath, 'r');
    const hdr = Buffer.alloc(8);
    fs.readSync(fd, hdr, 0, 8, 0);
    fs.closeSync(fd);
    if (hdr.toString('ascii', 0, 4) === 'VER2') {
      const numEntries = hdr.readUInt32LE(4);
      const bytes = Math.min(fileSize, 8 + numEntries * 32);
      return Math.ceil(bytes / 2048) * 2048;
    }
  } catch {
    // ignore
  }
  return Math.min(fileSize, 65536);
}

function buildManifest() {
  const tier1 = [];
  const tier2 = {};
  let tier1Bytes = 0;
  let tier2Bytes = 0;

  for (const [lower, info] of assetIndex.entries()) {
    // Skip Windows executables/DLLs, movies, unused fonts/saa, and huge audio banks for fast initial boot
    if (
      lower.endsWith('.exe') ||
      lower.endsWith('.dll') ||
      lower.endsWith('.ttf') ||
      lower === 'samp.saa' ||
      lower.startsWith('movies/') ||
      lower.startsWith('readme/') ||
      lower.startsWith('sa-port/')
    ) {
      continue;
    }

    // The audio's banks and streams (3 GB): no bytes at boot, only an empty placeholder each; the game reads them
    // over HTTP Range when it opens them (win32.cpp's RemoteOpen, CreateFileA)
    if (lower.startsWith('audio/sfx/') || lower.startsWith('audio/streams/')) {
      tier2[lower] = { path: info.relPath, lower, size: info.size, headerBytes: 0 };
      tier2Bytes += info.size;
      continue;
    }

    // Large .img archives -> Tier 2 (HTTP Range streamed on demand; only VER2 directory header in Tier 1!)
    if (lower.endsWith('.img') && !lower.startsWith('data/script/')) {
      const headerBytes = getImgHeaderBytes(info.fullPath, info.size);
      tier2[lower] = {
        path: info.relPath,
        lower,
        size: info.size,
        headerBytes,
      };
      tier1Bytes += headerBytes;
      tier2Bytes += info.size;
      continue;
    }

    // Load american.gxt and russian.gxt from text/ (other languages optional)
    if (lower.startsWith('text/') && lower !== 'text/american.gxt' && lower !== 'text/russian.gxt') {
      continue;
    }

    // Tier 1 boot core
    if (
      lower.startsWith('data/') ||
      lower.startsWith('models/') ||
      lower.startsWith('samp/') ||
      lower.startsWith('text/') ||
      lower.startsWith('audio/config/') ||
      lower === 'anim/ped.ifp' ||
      // the install's own top-level files the game opens by a bare name (stream.ini, mouse.png, sampgui.png)
      (!lower.includes('/') && lower !== 'desktop.ini')
    ) {
      tier1.push({ path: info.relPath, lower, size: info.size });
      tier1Bytes += info.size;
    }
  }

  tier1.sort((a, b) => a.lower.localeCompare(b.lower));
  return {
    generatedAt: new Date().toISOString(),
    tier1Count: tier1.length,
    tier1Bytes,
    tier2Bytes,
    tier1,
    tier2,
  };
}

const manifest = buildManifest();
const manifestJson = JSON.stringify(manifest);
console.log(
  `[web-server] Manifest ready: Tier 1 = ${manifest.tier1Count} files (${(manifest.tier1Bytes / 1048576).toFixed(1)} MB), ` +
  `Tier 2 streamed = ${Object.keys(manifest.tier2).length} .img archives (${(manifest.tier2Bytes / 1048576).toFixed(1)} MB)`
);

function setIsolationHeaders(res) {
  res.setHeader('Cross-Origin-Opener-Policy', 'same-origin');
  res.setHeader('Cross-Origin-Embedder-Policy', 'require-corp');
  res.setHeader('Cross-Origin-Resource-Policy', 'same-origin');
}

const compressedCache = new Map(); // key: `${enc}:${filePath}` -> { etag, buf }

function getCachedCompressed(filePath, etag, encoding) {
  const key = `${encoding}:${filePath}`;
  const hit = compressedCache.get(key);
  if (hit && hit.etag === etag) return hit.buf;
  const raw = fs.readFileSync(filePath);
  const buf = encoding === 'br'
    ? zlib.brotliCompressSync(raw, { params: { [zlib.constants.BROTLI_PARAM_QUALITY]: 5 } })
    : zlib.gzipSync(raw, { level: 6 });
  if (compressedCache.size > 40) compressedCache.clear();
  compressedCache.set(key, { etag, buf });
  return buf;
}

function serveFileWithRange(req, res, filePath, contentType, allowCompress = false) {
  let stat;
  try {
    stat = fs.statSync(filePath);
  } catch {
    res.writeHead(404);
    res.end('Not found');
    return;
  }

  const total = stat.size;
  const etag = `W/"${total}-${Math.trunc(stat.mtimeMs)}"`;
  setIsolationHeaders(res);
  res.setHeader('Accept-Ranges', 'bytes');
  res.setHeader('ETag', etag);
  res.setHeader('Last-Modified', stat.mtime.toUTCString());
  // Engine/UI code (html/js/wasm) uses no-cache + ETag: always revalidates on F5 so new builds
  // apply immediately, while unchanged builds return 304 Not Modified (0 bytes downloaded).
  // Immutable game assets (Tier 1 & Tier 2 .img Range chunks) are cached persistently on disk.
  const isCode = /\.(html|css|m?js|wasm)$/i.test(filePath);
  const range = req.headers.range;
  res.setHeader('Cache-Control', isCode ? 'no-cache' : 'public, max-age=604800, immutable');
  res.setHeader('Content-Type', contentType);
  if (!range && req.headers['if-none-match'] === etag) {
    res.writeHead(304);
    res.end();
    return;
  }
  if (range) {
    const m = /^bytes=(\d*)-(\d*)$/.exec(range.trim());
    if (!m) {
      res.writeHead(416, { 'Content-Range': `bytes */${total}` });
      res.end();
      return;
    }
    let start = m[1] ? parseInt(m[1], 10) : 0;
    let end = m[2] ? parseInt(m[2], 10) : total - 1;
    if (start >= total) {
      res.writeHead(416, { 'Content-Range': `bytes */${total}` });
      res.end();
      return;
    }
    if (end >= total) end = total - 1;
    const chunkLen = end - start + 1;
    res.writeHead(206, {
      'Content-Range': `bytes ${start}-${end}/${total}`,
      'Content-Length': chunkLen,
    });
    if (req.method === 'HEAD') {
      res.end();
      return;
    }
    fs.createReadStream(filePath, { start, end }).pipe(res);
    return;
  }

  // Cached Brotli / Gzip for full non-Range downloads (WASM, JS, CSS, HTML & Tier 1)
  const acceptEncoding = req.headers['accept-encoding'] || '';
  if (allowCompress && total > 1024 && total <= 12 * 1024 * 1024) {
    const enc = acceptEncoding.includes('br') ? 'br' : (acceptEncoding.includes('gzip') ? 'gzip' : null);
    if (enc) {
      res.setHeader('Vary', 'Accept-Encoding');
      const isCacheableStatic = /\.(wasm|m?js|css|html|svg|webmanifest)$/i.test(filePath);
      if (isCacheableStatic) {
        const buf = getCachedCompressed(filePath, etag, enc);
        res.writeHead(200, { 'Content-Encoding': enc, 'Content-Length': buf.length });
        if (req.method === 'HEAD') { res.end(); return; }
        res.end(buf);
        return;
      }
      if (enc === 'gzip') {
        res.writeHead(200, { 'Content-Encoding': 'gzip' });
        if (req.method === 'HEAD') { res.end(); return; }
        fs.createReadStream(filePath).pipe(zlib.createGzip({ level: 4 })).pipe(res);
        return;
      }
    }
  }

  res.writeHead(200, { 'Content-Length': total });
  if (req.method === 'HEAD') {
    res.end();
    return;
  }
  fs.createReadStream(filePath).pipe(res);
}

const server = http.createServer((req, res) => {
  let urlObj;
  let pathname;
  try {
    urlObj = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
    pathname = decodeURIComponent(urlObj.pathname);
  } catch {
    res.writeHead(400, { 'Content-Type': 'text/plain' });
    res.end('Bad Request');
    return;
  }

  if (pathname === '/manifest.json') {
    setIsolationHeaders(res);
    res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-cache' });
    res.end(manifestJson);
    return;
  }

  // DNS IPv4 lookup for in-browser SA-MP clients (no getaddrinfo in WASM)
  if (pathname === '/api/samp-resolve') {
    setIsolationHeaders(res);
    const host = (urlObj.searchParams.get('host') || '').trim();
    if (!host) {
      res.writeHead(400, { 'Content-Type': 'text/plain' });
      res.end('');
      return;
    }
    dns.lookup(host, { family: 4 }, (err, address) => {
      if (err || !address) {
        res.writeHead(404, { 'Content-Type': 'text/plain' });
        res.end('');
        return;
      }
      res.writeHead(200, { 'Content-Type': 'text/plain', 'Cache-Control': 'no-cache' });
      res.end(address);
    });
    return;
  }

  // Real UDP4 SA-MP Query ('i' info + 'p' ping) with CP1251 -> UTF-8 decoding
  if (pathname === '/api/samp-query') {
    setIsolationHeaders(res);
    const host = (urlObj.searchParams.get('host') || '').trim();
    const port = parseInt(urlObj.searchParams.get('port') || '7777', 10);
    if (!host || !Number.isInteger(port) || port < 1 || port > 65535) {
      res.writeHead(400, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify({ online: false, error: 'Invalid host or port' }));
      return;
    }
    querySampServer(host, port).then((info) => {
      res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify(info));
    }).catch((err) => {
      res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify({ online: false, host, port, error: String(err?.message || err) }));
    });
    return;
  }

  // Batch UDP4 SA-MP ping/info for live Server Browser ping column (cached 30s per server)
  if (pathname === '/api/samp-ping-batch' && req.method === 'POST') {
    setIsolationHeaders(res);
    readJsonBody(req, 4096).then(async (body) => {
      const list = Array.isArray(body?.servers) ? body.servers.slice(0, 16) : [];
      const now = Date.now();
      const results = {};
      await Promise.all(list.map(async (raw) => {
        const s = String(raw || '').trim();
        const colon = s.lastIndexOf(':');
        if (colon <= 0) return;
        const host = s.slice(0, colon);
        const port = parseInt(s.slice(colon + 1), 10);
        if (!host || !Number.isInteger(port) || port < 1 || port > 65535) return;
        const key = `${host}:${port}`;
        const cached = pingBatchCache.get(key);
        if (cached && (now - cached.at) < 30_000) {
          results[key] = cached.info;
          return;
        }
        const info = await querySampServer(host, port, false, 900);
        const compact = {
          online: Boolean(info.online),
          ping: info.online ? (info.ping ?? 1) : -1,
          players: info.online ? (info.players ?? 0) : undefined,
          maxPlayers: info.online ? (info.maxPlayers ?? 0) : undefined,
        };
        if (pingBatchCache.size > 500) pingBatchCache.clear();
        pingBatchCache.set(key, { at: now, info: compact });
        results[key] = compact;
      }));
      res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify({ results }));
    }).catch((err) => {
      res.writeHead(400, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify({ results: {}, error: String(err?.message || err) }));
    });
    return;
  }

  // Cached public SA-MP 0.3.7 / open.mp master server list
  if (pathname === '/api/samp-masterlist') {
    setIsolationHeaders(res);
    getSampMasterlist().then((payload) => {
      res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-cache' });
      res.end(JSON.stringify(payload));
    }).catch((err) => {
      res.writeHead(502, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify({ servers: [], error: String(err?.message || err) }));
    });
    return;
  }

  // On-demand Sandbox Room Manager API (/api/sandbox/rooms)
  if (pathname === '/api/sandbox/rooms' || pathname.startsWith('/api/sandbox/rooms/')) {
    handleSandboxApi(req, res, pathname).catch((err) => {
      setIsolationHeaders(res);
      res.writeHead(500, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify({ ok: false, error: String(err?.message || err) }));
    });
    return;
  }

  // Story Co-op Room Manager API (/api/coop/rooms)
  if (pathname === '/api/coop/rooms' || pathname.startsWith('/api/coop/rooms/')) {
    handleCoopApi(req, res, pathname).catch((err) => {
      setIsolationHeaders(res);
      res.writeHead(500, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      res.end(JSON.stringify({ ok: false, error: String(err?.message || err) }));
    });
    return;
  }

  // /assets/* -> GTA_SA_1.0 with case-insensitive lookup and HTTP 206 Range streaming
  if (pathname.startsWith('/assets/')) {
    const rel = pathname.slice('/assets/'.length).replace(/\\/g, '/').replace(/^\/+/, '').toLowerCase();
    const info = assetIndex.get(rel);
    // GTASA_WEB_LOG=1: each asset request, to see what the game streams
    if (process.env.GTASA_WEB_LOG) console.log(`[web-server] ${info ? 'GET' : '404'} ${rel} ${req.headers.range || ''}`);
    if (!info) {
      setIsolationHeaders(res);
      res.writeHead(404);
      res.end(`Asset not found: ${rel}`);
      return;
    }
    const isRange = Boolean(req.headers.range);
    const assetExt = path.extname(info.fullPath).toLowerCase();
    const assetMime = assetExt === '.png' ? 'image/png' : 'application/octet-stream';
    serveFileWithRange(req, res, info.fullPath, assetMime, !isRange);
    return;
  }

  // /dist/* -> Emscripten build output (gta_sa.js, gta_sa.wasm, gta_sa.worker.js)
  if (pathname.startsWith('/dist/')) {
    const rel = path.normalize(pathname.slice('/dist/'.length)).replace(/^(\.\.[/\\])+/, '');
    const fullPath = path.join(BUILD_DIR, rel);
    if (!fullPath.startsWith(BUILD_DIR)) {
      res.writeHead(403);
      res.end('Forbidden');
      return;
    }
    const ext = path.extname(fullPath).toLowerCase();
    serveFileWithRange(req, res, fullPath, MIME_TYPES[ext] || 'application/octet-stream', ext === '.wasm' || ext === '.js');
    return;
  }

  // Static web UI files from web/
  if (pathname === '/') pathname = '/index.html';
  const rel = path.normalize(pathname.slice(1)).replace(/^(\.\.[/\\])+/, '');
  const fullPath = path.join(__dirname, rel);
  if (!fullPath.startsWith(__dirname)) {
    res.writeHead(403);
    res.end('Forbidden');
    return;
  }
  const ext = path.extname(fullPath).toLowerCase();
  const compressUi = ext === '.html' || ext === '.js' || ext === '.mjs' || ext === '.css' || ext === '.svg' || ext === '.webmanifest';
  serveFileWithRange(req, res, fullPath, MIME_TYPES[ext] || 'application/octet-stream', compressUi);
});

// ---- SA-MP 0.3.7 UDP Query ('i' info + 'p' ping) & Masterlist API ----
const cp1251Decoder = new TextDecoder('windows-1251');

// Repair CP1251 Russian/CIS strings mis-decoded as Latin-1 (ISO-8859-1 / CP1254) by public masterlists
function fixCp1251Mojibake(str, langHint = '') {
  if (!str || /[\u0400-\u04FF]/.test(str)) return str;
  const isSlavicLang = /(rus|ru\b|укра|ua\b|бел|by\b|снг|cis|казах|kz\b)/i.test(langHint || '');
  const isNonSlavicLang = /(portugu|brasil|españ|span|fran|deut|germ|ital|turk|indo|thai|viet|chin|arab|polsk|roman)/i.test(langHint || '');
  const hasCluster = /[\u00C0-\u00FF\u00A8\u00B8\u011F]{3,}/.test(str);
  const hasAnyHigh = /[\u00C0-\u00FF\u00A8\u00B8\u011F]/.test(str);
  if (!isSlavicLang && (!hasCluster || isNonSlavicLang)) return str;
  if (isSlavicLang && !hasAnyHigh) return str;

  // Map Latin-1 code points (plus occasional CP1254 'ğ' U+011F -> 0xF0) back to raw bytes
  const out = [];
  let i = 0;
  while (i < str.length) {
    const c = str.charCodeAt(i);
    if (c <= 0xff || c === 0x011f) {
      let j = i;
      const bytes = [];
      while (j < str.length) {
        const ch = str.charCodeAt(j);
        if (ch <= 0xff) bytes.push(ch);
        else if (ch === 0x011f) bytes.push(0xf0);
        else break;
        j++;
      }
      const seg = str.slice(i, j);
      if (/[\u00C0-\u00FF\u00A8\u00B8\u011F]/.test(seg)) {
        const decoded = cp1251Decoder.decode(Uint8Array.from(bytes));
        const cyrCount = (decoded.match(/[А-Яа-яЁё]/g) || []).length;
        const vowelCount = (decoded.match(/[АЕЁИОУЫЭЮЯаеёиоуыэюя]/g) || []).length;
        // Accept decoded Cyrillic if language is Slavic OR if it has natural Russian vowel distribution
        if (cyrCount >= 2 && (isSlavicLang || (vowelCount >= 1 && vowelCount / cyrCount >= 0.18))) {
          out.push(decoded);
        } else {
          out.push(seg);
        }
      } else {
        out.push(seg);
      }
      i = j;
    } else {
      out.push(str[i]);
      i++;
    }
  }
  return out.join('');
}

function decodeSampString(buf, offset, len) {
  if (len <= 0 || offset + len > buf.length) return '';
  const slice = buf.subarray(offset, offset + len);
  // Check if valid UTF-8 first; SA-MP 0.3.7 servers are usually CP1251, open.mp may send UTF-8
  try {
    const utf8 = new TextDecoder('utf-8', { fatal: true }).decode(slice);
    return utf8;
  } catch {
    return cp1251Decoder.decode(slice);
  }
}

function buildSampQueryPacket(ipParts, port, opcode, extra = null) {
  const extraLen = extra ? extra.length : 0;
  const pkt = Buffer.allocUnsafe(11 + extraLen);
  pkt.write('SAMP', 0, 'ascii');
  pkt[4] = ipParts[0];
  pkt[5] = ipParts[1];
  pkt[6] = ipParts[2];
  pkt[7] = ipParts[3];
  pkt[8] = port & 0xff;
  pkt[9] = (port >> 8) & 0xff;
  pkt[10] = opcode.charCodeAt(0);
  if (extra) extra.copy(pkt, 11);
  return pkt;
}

const pingBatchCache = new Map();

function querySampServer(host, port, allowInternal = false, timeoutMs = 1500) {
  return new Promise((resolve) => {
    dns.lookup(host, { family: 4 }, (dnsErr, ip) => {
      if (dnsErr || !ip) {
        resolve({ online: false, host, port, error: 'DNS lookup failed' });
        return;
      }
      const parts = ip.split('.').map((x) => parseInt(x, 10) & 0xff);
      if (parts.length !== 4) {
        resolve({ online: false, host, port, error: 'Invalid IPv4' });
        return;
      }
      if (!allowInternal && isBlockedPublicTarget(parts[0], parts[1], parts[2], parts[3], port)) {
        resolve({ online: false, host, port, error: 'Blocked target' });
        return;
      }

      const sock = dgram.createSocket('udp4');
      let finished = false;
      let infoData = null;
      let pingMs = null;
      const pingCookie = crypto.randomBytes(4);
      const tSent = Date.now();

      const done = () => {
        if (finished) return;
        finished = true;
        clearTimeout(timer);
        try { sock.close(); } catch {}
        if (!infoData && pingMs === null) {
          resolve({ online: false, host, ip, port });
          return;
        }
        resolve({
          online: true,
          host,
          ip,
          port,
          hostname: infoData?.hostname ?? `${host}:${port}`,
          gamemode: infoData?.gamemode ?? '',
          language: infoData?.language ?? '',
          players: infoData?.players ?? 0,
          maxPlayers: infoData?.maxPlayers ?? 0,
          passworded: infoData?.passworded ?? false,
          ping: pingMs ?? (Date.now() - tSent),
        });
      };

      const timer = setTimeout(done, timeoutMs);
      sock.on('error', done);
      sock.on('message', (msg) => {
        if (msg.length < 11 || msg.toString('ascii', 0, 4) !== 'SAMP') return;
        const op = String.fromCharCode(msg[10]);
        if (op === 'p' && msg.length >= 15 && msg.subarray(11, 15).equals(pingCookie)) {
          pingMs = Math.max(1, Date.now() - tSent);
          if (infoData) done();
        } else if (op === 'i' && msg.length >= 16) {
          let off = 11;
          const passworded = msg[off] !== 0; off += 1;
          const players = msg.readUInt16LE(off); off += 2;
          const maxPlayers = msg.readUInt16LE(off); off += 2;
          const readStr = () => {
            if (off + 4 > msg.length) return '';
            const n = msg.readUInt32LE(off); off += 4;
            if (n > 256 || off + n > msg.length) return '';
            const s = decodeSampString(msg, off, n);
            off += n;
            return s;
          };
          const hostname = readStr();
          const gamemode = readStr();
          const language = readStr();
          infoData = { passworded, players, maxPlayers, hostname, gamemode, language };
          if (pingMs === null) pingMs = Math.max(1, Date.now() - tSent);
          done();
        }
      });

      sock.bind(0, () => {
        const pktInfo = buildSampQueryPacket(parts, port, 'i');
        const pktPing = buildSampQueryPacket(parts, port, 'p', pingCookie);
        sock.send(pktInfo, port, ip);
        sock.send(pktPing, port, ip);
      });
    });
  });
}

let masterlistCache = { fetchedAt: 0, data: null };
const FALLBACK_SERVERS = [
  { ip: '127.0.0.1:7777', host: '127.0.0.1', port: 7777, hostname: 'Localhost SA-MP / open.mp Server', gamemode: 'Local', language: 'Any', players: 0, maxPlayers: 50, passworded: false, version: '0.3.7', omp: false },
];

async function getSampMasterlist() {
  const now = Date.now();
  if (masterlistCache.data && now - masterlistCache.fetchedAt < 60_000) {
    return masterlistCache.data;
  }
  try {
    const ac = new AbortController();
    const t = setTimeout(() => ac.abort(), 5000);
    const resp = await fetch('https://api.open.mp/servers', {
      signal: ac.signal,
      headers: { 'User-Agent': 'openSAMP-Web/0.3.7-R5' },
    });
    clearTimeout(t);
    if (!resp.ok) throw new Error(`HTTP ${resp.status}`);
    const raw = await resp.json();
    const servers = [];
    if (Array.isArray(raw)) {
      for (const s of raw) {
        const addr = String(s.ip || '').trim();
        const colon = addr.lastIndexOf(':');
        if (colon <= 0) continue;
        const host = addr.slice(0, colon);
        const port = parseInt(addr.slice(colon + 1), 10);
        if (!host || !Number.isInteger(port) || port < 1 || port > 65535) continue;
        const vn = String(s.vn || '');
        // Skip 0.3.DL-only servers (different custom-model protocol)
        if (/0\.3\.dl/i.test(vn)) continue;
        const rawLang = String(s.la || '');
        const cleanLang = fixCp1251Mojibake(rawLang, rawLang);
        servers.push({
          ip: addr,
          host,
          port,
          hostname: fixCp1251Mojibake(String(s.hn || addr), cleanLang),
          gamemode: fixCp1251Mojibake(String(s.gm || ''), cleanLang),
          language: cleanLang,
          players: Number(s.pc) || 0,
          maxPlayers: Number(s.pm) || 0,
          passworded: Boolean(s.pa),
          version: vn || '0.3.7',
          omp: Boolean(s.omp),
        });
      }
    }
    servers.sort((a, b) => b.players - a.players);
    const totalPlayers = servers.reduce((acc, s) => acc + (s.players || 0), 0);
    const payload = {
      source: 'api.open.mp',
      updatedAt: new Date().toISOString(),
      total: servers.length,
      totalPlayers,
      servers: servers.slice(0, 300),
    };
    masterlistCache = { fetchedAt: now, data: payload };
    return payload;
  } catch (err) {
    if (masterlistCache.data) return masterlistCache.data;
    return {
      source: 'fallback',
      updatedAt: new Date().toISOString(),
      total: FALLBACK_SERVERS.length,
      error: String(err?.message || err),
      servers: FALLBACK_SERVERS,
    };
  }
}

// ---- Zero-dependency RFC 6455 WebSocket <-> UDP4 relay for in-browser SA-MP 0.3.7 ----
const SAMP_WS_LOG = process.env.SAMP_WS_LOG === '1';

function wsEncodeFrame(opcode, payloadBuf) {
  const len = payloadBuf.length;
  let hdr;
  if (len < 126) {
    hdr = Buffer.allocUnsafe(2);
    hdr[0] = 0x80 | (opcode & 0x0f);
    hdr[1] = len;
  } else if (len < 65536) {
    hdr = Buffer.allocUnsafe(4);
    hdr[0] = 0x80 | (opcode & 0x0f);
    hdr[1] = 126;
    hdr.writeUInt16BE(len, 2);
  } else {
    hdr = Buffer.allocUnsafe(10);
    hdr[0] = 0x80 | (opcode & 0x0f);
    hdr[1] = 127;
    hdr.writeBigUInt64BE(BigInt(len), 2);
  }
  return Buffer.concat([hdr, payloadBuf]);
}

server.on('upgrade', (req, socket) => {
  const urlObj = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
  if (urlObj.pathname === '/coop-ws') {
    handleCoopWsUpgrade(req, socket, urlObj);
    return;
  }
  if (urlObj.pathname !== '/samp-ws') {
    socket.destroy();
    return;
  }
  const key = req.headers['sec-websocket-key'];
  if (!key) {
    socket.destroy();
    return;
  }
  const accept = crypto
    .createHash('sha1')
    .update(key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11')
    .digest('base64');

  socket.write(
    'HTTP/1.1 101 Switching Protocols\r\n' +
    'Upgrade: websocket\r\n' +
    'Connection: Upgrade\r\n' +
    `Sec-WebSocket-Accept: ${accept}\r\n\r\n`
  );
  socket.setNoDelay(true);

  const udp = dgram.createSocket('udp4');
  let closed = false;
  let txCount = 0;
  let rxCount = 0;
  let lastPeer = '';
  const cleanup = () => {
    if (closed) return;
    closed = true;
    clearInterval(pingTimer);
    if (SAMP_WS_LOG) {
      console.log(`[samp-ws] closed peer=${lastPeer || 'none'} tx=${txCount} rx=${rxCount}`);
    }
    try { udp.close(); } catch {}
    try { socket.destroy(); } catch {}
  };
  const pingTimer = setInterval(() => {
    if (closed) return;
    try { socket.write(wsEncodeFrame(0x09, Buffer.alloc(0))); } catch { cleanup(); }
  }, 25000);

  if (SAMP_WS_LOG) console.log('[samp-ws] client connected');

  udp.on('error', (err) => {
    if (SAMP_WS_LOG) console.warn('[samp-ws] udp error:', err.message);
  });
  udp.on('message', (msg, rinfo) => {
    if (closed) return;
    const parts = rinfo.address.split('.');
    if (parts.length !== 4) return;
    rxCount++;
    if (SAMP_WS_LOG && (rxCount <= 5 || rxCount % 100 === 0)) {
      console.log(`[samp-ws] UDP->WS #${rxCount} from ${rinfo.address}:${rinfo.port} (${msg.length} B)`);
    }
    const pkt = Buffer.allocUnsafe(6 + msg.length);
    pkt[0] = parseInt(parts[0], 10) & 0xff;
    pkt[1] = parseInt(parts[1], 10) & 0xff;
    pkt[2] = parseInt(parts[2], 10) & 0xff;
    pkt[3] = parseInt(parts[3], 10) & 0xff;
    pkt.writeUInt16BE(rinfo.port, 4);
    msg.copy(pkt, 6);
    try { socket.write(wsEncodeFrame(0x02, pkt)); } catch { cleanup(); }
  });
  udp.bind(0);

  let rxBuf = Buffer.alloc(0);
  let fragOpcode = 0;
  let fragChunks = [];
  let fragTotalLen = 0;
  const MAX_WS_PAYLOAD = 65536;

  const dispatchBinaryDatagram = (payload) => {
    if (payload.length <= 6) return;
    const a = payload[0], b = payload[1], c = payload[2], d = payload[3];
    const port = payload.readUInt16BE(4);
    const body = payload.subarray(6);
    if (body.length > 1500) return;
    if (isBlockedPublicTarget(a, b, c, d, port)) return;
    const ip = `${a}.${b}.${c}.${d}`;
    if (port > 0 && port <= 65535) {
      txCount++;
      lastPeer = `${ip}:${port}`;
      if (SAMP_WS_LOG && (txCount <= 5 || txCount % 100 === 0)) {
        console.log(`[samp-ws] WS->UDP #${txCount} to ${ip}:${port} (${body.length} B)`);
      }
      udp.send(body, port, ip);
    }
  };

  socket.on('data', (chunk) => {
    rxBuf = rxBuf.length ? Buffer.concat([rxBuf, chunk]) : chunk;
    while (rxBuf.length >= 2) {
      const b0 = rxBuf[0];
      const b1 = rxBuf[1];
      const fin = (b0 & 0x80) !== 0;
      const opcode = b0 & 0x0f;
      const masked = (b1 & 0x80) !== 0;
      let payloadLen = b1 & 0x7f;
      let off = 2;
      if (payloadLen === 126) {
        if (rxBuf.length < 4) return;
        payloadLen = rxBuf.readUInt16BE(2);
        off = 4;
      } else if (payloadLen === 127) {
        if (rxBuf.length < 10) return;
        payloadLen = Number(rxBuf.readBigUInt64BE(2));
        off = 10;
      }
      if (payloadLen > MAX_WS_PAYLOAD) {
        cleanup();
        return;
      }
      const maskOff = off;
      if (masked) off += 4;
      if (rxBuf.length < off + payloadLen) return;

      const payload = Buffer.allocUnsafe(payloadLen);
      rxBuf.copy(payload, 0, off, off + payloadLen);
      if (masked) {
        for (let i = 0; i < payloadLen; i++) {
          payload[i] ^= rxBuf[maskOff + (i & 3)];
        }
      }
      rxBuf = rxBuf.subarray(off + payloadLen);

      if (opcode === 0x08) {
        try { socket.write(wsEncodeFrame(0x08, Buffer.alloc(0))); } catch {}
        cleanup();
        return;
      } else if (opcode === 0x09) {
        try { socket.write(wsEncodeFrame(0x0a, payload)); } catch { cleanup(); }
      } else if (opcode === 0x0a) {
        // Pong — ignore
      } else if (opcode === 0x02 || opcode === 0x01) {
        if (fin) {
          fragOpcode = 0;
          fragChunks = [];
          fragTotalLen = 0;
          if (opcode === 0x02) dispatchBinaryDatagram(payload);
        } else {
          fragOpcode = opcode;
          fragChunks = [payload];
          fragTotalLen = payload.length;
        }
      } else if (opcode === 0x00 && fragOpcode) {
        fragTotalLen += payload.length;
        if (fragTotalLen > MAX_WS_PAYLOAD) {
          cleanup();
          return;
        }
        fragChunks.push(payload);
        if (fin) {
          const full = Buffer.concat(fragChunks, fragTotalLen);
          const op = fragOpcode;
          fragOpcode = 0;
          fragChunks = [];
          fragTotalLen = 0;
          if (op === 0x02) dispatchBinaryDatagram(full);
        }
      }
    }
  });
  socket.on('close', cleanup);
  socket.on('error', cleanup);
});

// ---- On-Demand Sandbox Server Manager (open.mp isolated rooms on UDP 7780..7789) ----
const SANDBOX_OMP_DIR = path.resolve(process.env.SANDBOX_OMP_DIR || path.join(__dirname, '..', 'sandbox', 'omp'));
const SANDBOX_ROOMS_DIR = path.resolve(process.env.SANDBOX_ROOMS_DIR || path.join(__dirname, '..', 'sandbox', 'rooms'));
const SANDBOX_PUBLIC_HOST = (process.env.SANDBOX_PUBLIC_HOST || (PUBLIC_MODE ? 'sa.lakomoor.com' : '127.0.0.1')).trim();
const SANDBOX_PORT_MIN = parseInt(process.env.SANDBOX_PORT_MIN || '7780', 10);
const SANDBOX_PORT_MAX = parseInt(process.env.SANDBOX_PORT_MAX || '7789', 10);
const SANDBOX_IDLE_REAP_MS = 10 * 60 * 1000;       // 10 min empty after someone played
const SANDBOX_NEVER_JOINED_REAP_MS = 5 * 60 * 1000; // 5 min if nobody ever joined

const SANDBOX_CITY_NAMES = [
  'Новогодняя площадь LS (Ёлка)',
  'San Fierro (Аэропорт)',
  'Las Venturas (Стрип)',
  'Гора Чилиад',
  'Los Santos (Grove Street)',
];

const sandboxEnabled =
  fs.existsSync(path.join(SANDBOX_OMP_DIR, 'omp-server')) &&
  fs.existsSync(path.join(SANDBOX_OMP_DIR, 'gamemodes', 'sandbox.amx'));

const sandboxRooms = new Map(); // port -> room state
const sandboxLastCreateByIp = new Map(); // ip -> timestamp

function getClientIp(req) {
  const xff = req.headers['x-forwarded-for'];
  if (typeof xff === 'string' && xff.trim()) {
    return xff.split(',')[0].trim();
  }
  return req.socket?.remoteAddress || 'unknown';
}

function readJsonBody(req, maxBytes = 8192) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let total = 0;
    req.on('data', (chunk) => {
      total += chunk.length;
      if (total > maxBytes) {
        reject(new Error('Body too large'));
        req.destroy();
        return;
      }
      chunks.push(chunk);
    });
    req.on('end', () => {
      try {
        const raw = Buffer.concat(chunks).toString('utf8').trim();
        resolve(raw ? JSON.parse(raw) : {});
      } catch {
        reject(new Error('Invalid JSON'));
      }
    });
    req.on('error', reject);
  });
}

function serializeSandboxRoom(r) {
  const now = Date.now();
  return {
    port: r.port,
    host: SANDBOX_PUBLIC_HOST,
    ip: `${SANDBOX_PUBLIC_HOST}:${r.port}`,
    name: r.name,
    city: r.city,
    cityName: SANDBOX_CITY_NAMES[r.city] || SANDBOX_CITY_NAMES[0],
    weather: r.weather,
    time: r.time,
    livingWorld: r.livingWorld ?? 1,
    density: r.density ?? 85,
    police: r.police ?? 0,
    players: r.players,
    maxPlayers: r.maxPlayers,
    passworded: Boolean(r.password),
    permanent: Boolean(r.permanent),
    online: Boolean(r.online),
    uptimeSec: Math.max(0, Math.floor((now - r.createdAt) / 1000)),
    idleSec: r.players > 0 ? 0 : Math.max(0, Math.floor((now - r.lastNonEmptyAt) / 1000)),
    joinUrl: `${PUBLIC_MODE ? 'https' : 'http'}://${SANDBOX_PUBLIC_HOST}${PUBLIC_MODE ? '' : ':' + PORT}/?samp=${encodeURIComponent(SANDBOX_PUBLIC_HOST + ':' + r.port)}`,
  };
}

function stopSandboxRoom(port, reason = 'stopped') {
  const room = sandboxRooms.get(port);
  if (!room) return false;
  sandboxRooms.delete(port);
  console.log(`[sandbox] Stopping room port=${port} name="${room.name}" reason=${reason}`);
  try {
    if (room.proc && !room.proc.killed) {
      room.proc.kill('SIGTERM');
      setTimeout(() => {
        try { if (room.proc && room.proc.exitCode === null) room.proc.kill('SIGKILL'); } catch {}
      }, 2000);
    }
  } catch {}
  setTimeout(() => {
    try { fs.rmSync(room.dir, { recursive: true, force: true }); } catch {}
  }, 2500);
  return true;
}

function allocateSandboxPort() {
  for (let p = SANDBOX_PORT_MIN + 1; p <= SANDBOX_PORT_MAX; p++) {
    if (!sandboxRooms.has(p)) return p;
  }
  return -1;
}

async function startSandboxRoom({
  port,
  name,
  maxPlayers = 16,
  password = '',
  city = 0,
  weather = 10,
  time = 12,
  livingWorld = 1,
  density = 85,
  police = 0,
  permanent = false,
  ownerIp = 'server',
}) {
  if (!sandboxEnabled) throw new Error('Sandbox server engine is not installed');
  if (sandboxRooms.has(port)) throw new Error(`Port ${port} already in use`);

  const cleanName = String(name || 'openSAMP Sandbox')
    .replace(/[\r\n\t\0]/g, ' ')
    .trim()
    .slice(0, 48) || 'openSAMP Sandbox';
  const cleanPass = String(password || '')
    .replace(/[\r\n\t\0]/g, '')
    .trim()
    .slice(0, 24);
  const clampedMax = Math.max(2, Math.min(32, parseInt(maxPlayers, 10) || 16));
  const clampedCity = Math.max(0, Math.min(SANDBOX_CITY_NAMES.length - 1, parseInt(city, 10) || 0));
  const clampedWeather = Math.max(0, Math.min(45, Number.isFinite(Number(weather)) ? parseInt(weather, 10) : 10));
  const clampedTime = ((parseInt(time, 10) || 12) % 24 + 24) % 24;
  const clampedLiving = Number(livingWorld) ? 1 : 0;
  const clampedDensity = Math.max(0, Math.min(150, Number.isFinite(Number(density)) ? parseInt(density, 10) : 85));
  const clampedPolice = Math.max(0, Math.min(6, Number.isFinite(Number(police)) ? parseInt(police, 10) : 0));

  fs.mkdirSync(SANDBOX_ROOMS_DIR, { recursive: true });
  const roomDir = path.join(SANDBOX_ROOMS_DIR, `room_${port}`);
  fs.rmSync(roomDir, { recursive: true, force: true });
  fs.mkdirSync(path.join(roomDir, 'scriptfiles'), { recursive: true });

  // Symlink shared read-only open.mp assets into isolated room working directory
  for (const sub of ['components', 'gamemodes', 'filterscripts', 'models', 'npcmodes', 'omp-server']) {
    const src = path.join(SANDBOX_OMP_DIR, sub);
    if (fs.existsSync(src)) {
      fs.symlinkSync(src, path.join(roomDir, sub));
    }
  }
  fs.writeFileSync(path.join(roomDir, 'bans.json'), '[]');
  fs.writeFileSync(
    path.join(roomDir, 'scriptfiles', 'sandbox.cfg'),
    `city=${clampedCity}\nweather=${clampedWeather}\ntime=${clampedTime}\ngravity=0.008\nliving_world=${clampedLiving}\ndensity=${clampedDensity}\npolice=${clampedPolice}\n`
  );

  // Build isolated open.mp config.json from template
  const baseCfg = JSON.parse(fs.readFileSync(path.join(SANDBOX_OMP_DIR, 'config.json'), 'utf8'));
  baseCfg.name = cleanName;
  baseCfg.max_players = clampedMax;
  baseCfg.max_bots = 0;
  baseCfg.password = cleanPass;
  baseCfg.announce = false;
  baseCfg.enable_query = true;
  baseCfg.language = 'Russian / EN';
  baseCfg.website = SANDBOX_PUBLIC_HOST;
  baseCfg.artwork = { ...(baseCfg.artwork || {}), enable: false };
  baseCfg.rcon = { ...(baseCfg.rcon || {}), enable: false, password: crypto.randomBytes(12).toString('hex') };
  baseCfg.pawn = { legacy_plugins: [], main_scripts: ['sandbox 1'], side_scripts: [] };
  baseCfg.game = { ...(baseCfg.game || {}), weather: clampedWeather, time: clampedTime, mode: 'openSAMP Sandbox' };
  baseCfg.network = {
    ...(baseCfg.network || {}),
    port,
    bind: '',
    allow_037_clients: true,
    use_omp_encryption: false,
    http_threads: 2,
  };
  fs.writeFileSync(path.join(roomDir, 'config.json'), JSON.stringify(baseCfg, null, 2));

  const proc = spawn(path.join(roomDir, 'omp-server'), [], {
    cwd: roomDir,
    stdio: 'ignore',
  });

  const now = Date.now();
  const room = {
    port,
    name: cleanName,
    maxPlayers: clampedMax,
    password: cleanPass,
    city: clampedCity,
    weather: clampedWeather,
    time: clampedTime,
    livingWorld: clampedLiving,
    density: clampedDensity,
    police: clampedPolice,
    permanent,
    ownerIp,
    adminToken: crypto.randomBytes(16).toString('hex'),
    dir: roomDir,
    proc,
    createdAt: now,
    lastNonEmptyAt: now,
    everJoined: false,
    players: 0,
    online: false,
  };
  sandboxRooms.set(port, room);

  proc.on('exit', (code, signal) => {
    const stillTracked = sandboxRooms.get(port) === room;
    if (stillTracked) {
      sandboxRooms.delete(port);
      console.log(`[sandbox] Room port=${port} exited code=${code} sig=${signal}`);
      try { fs.rmSync(roomDir, { recursive: true, force: true }); } catch {}
      if (permanent && !serverShuttingDown) {
        setTimeout(() => {
          if (!sandboxRooms.has(port) && !serverShuttingDown) {
            startSandboxRoom({
              port,
              name: cleanName,
              maxPlayers: clampedMax,
              city: clampedCity,
              weather: clampedWeather,
              time: clampedTime,
              livingWorld: clampedLiving,
              density: clampedDensity,
              police: clampedPolice,
              permanent: true,
            }).catch((e) => console.error('[sandbox] Permanent room restart failed:', e.message));
          }
        }, 3000);
      }
    }
  });

  // Wait up to 4s until UDP query responds online
  for (let i = 0; i < 16; i++) {
    await new Promise((r) => setTimeout(r, 250));
    if (!sandboxRooms.has(port)) {
      throw new Error('Sandbox process exited during startup');
    }
    const q = await querySampServer('127.0.0.1', port, true);
    if (q.online) {
      room.online = true;
      room.players = q.players || 0;
      break;
    }
  }
  console.log(`[sandbox] Room READY port=${port} name="${cleanName}" max=${clampedMax} city=${clampedCity} online=${room.online}`);
  return room;
}

async function refreshSandboxRooms() {
  const now = Date.now();
  for (const [port, room] of Array.from(sandboxRooms.entries())) {
    const q = await querySampServer('127.0.0.1', port, true);
    if (!sandboxRooms.has(port)) continue;
    room.online = Boolean(q.online);
    if (q.online) {
      room.players = q.players || 0;
      if (room.players > 0) {
        room.everJoined = true;
        room.lastNonEmptyAt = now;
      }
    }
    if (!room.permanent && room.players === 0) {
      const idleMs = now - room.lastNonEmptyAt;
      const limitMs = room.everJoined ? SANDBOX_IDLE_REAP_MS : SANDBOX_NEVER_JOINED_REAP_MS;
      if (idleMs >= limitMs) {
        stopSandboxRoom(port, room.everJoined ? 'idle-10m' : 'unjoined-5m');
      }
    }
  }
}

async function handleSandboxApi(req, res, pathname) {
  setIsolationHeaders(res);
  const sendJson = (status, obj) => {
    res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
    res.end(JSON.stringify(obj));
  };

  if (req.method === 'GET' && pathname === '/api/sandbox/rooms') {
    if (sandboxEnabled) {
      await refreshSandboxRooms();
    }
    const rooms = Array.from(sandboxRooms.values())
      .sort((a, b) => (b.permanent ? 1 : 0) - (a.permanent ? 1 : 0) || b.players - a.players || a.port - b.port)
      .map(serializeSandboxRoom);
    sendJson(200, {
      enabled: sandboxEnabled,
      publicHost: SANDBOX_PUBLIC_HOST,
      maxRooms: SANDBOX_PORT_MAX - SANDBOX_PORT_MIN + 1,
      rooms,
    });
    return;
  }

  if (!sandboxEnabled) {
    sendJson(503, { ok: false, error: 'Sandbox mode is not configured on this host' });
    return;
  }

  if (req.method === 'POST' && pathname === '/api/sandbox/rooms') {
    const ip = getClientIp(req);
    const now = Date.now();
    const lastTs = sandboxLastCreateByIp.get(ip) || 0;
    if (PUBLIC_MODE && now - lastTs < 10_000) {
      sendJson(429, { ok: false, error: 'Подождите 10 секунд перед созданием следующей комнаты' });
      return;
    }
    let ownedCount = 0;
    for (const r of sandboxRooms.values()) {
      if (!r.permanent && r.ownerIp === ip) ownedCount++;
    }
    if (PUBLIC_MODE && ownedCount >= 2) {
      sendJson(429, { ok: false, error: 'У вас уже запущено максимум 2 комнаты. Остановите одну или зайдите в существующую.' });
      return;
    }
    const port = allocateSandboxPort();
    if (port < 0) {
      sendJson(503, { ok: false, error: 'Все слоты Sandbox-комнат сейчас заняты. Зайдите в одну из активных!' });
      return;
    }
    const body = await readJsonBody(req);
    sandboxLastCreateByIp.set(ip, now);
    const room = await startSandboxRoom({
      port,
      name: body.name || 'Песочница друзей',
      maxPlayers: body.maxPlayers ?? 16,
      password: body.password || '',
      city: body.city ?? 0,
      weather: body.weather ?? 10,
      time: body.time ?? 12,
      livingWorld: body.livingWorld ?? 1,
      density: body.density ?? 85,
      police: body.police ?? 0,
      permanent: false,
      ownerIp: ip,
    });
    sendJson(200, {
      ok: true,
      room: serializeSandboxRoom(room),
      adminToken: room.adminToken,
    });
    return;
  }

  if (req.method === 'DELETE' && pathname.startsWith('/api/sandbox/rooms/')) {
    const port = parseInt(pathname.slice('/api/sandbox/rooms/'.length), 10);
    const room = sandboxRooms.get(port);
    if (!room || room.permanent) {
      sendJson(404, { ok: false, error: 'Комната не найдена' });
      return;
    }
    const token = String(req.headers['x-sandbox-token'] || '');
    if (!token || token !== room.adminToken) {
      sendJson(403, { ok: false, error: 'Нет прав для остановки этой комнаты' });
      return;
    }
    stopSandboxRoom(port, 'owner-stop');
    sendJson(200, { ok: true, port });
    return;
  }

  sendJson(405, { ok: false, error: 'Method not allowed' });
}

// ---- Story Co-op Room Manager & /coop-ws Relay (Host-Authoritative 2-4 Players) ----
const coopRooms = new Map(); // code -> room
const COOP_MAX_ROOMS = 64;
const COOP_EMPTY_REAP_MS = 2 * 60 * 1000;

function generateCoopCode() {
  const chars = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
  for (let attempt = 0; attempt < 32; attempt++) {
    let suffix = '';
    const rnd = crypto.randomBytes(4);
    for (let i = 0; i < 4; i++) suffix += chars[rnd[i] % chars.length];
    const code = `SA-${suffix}`;
    if (!coopRooms.has(code)) return code;
  }
  return `SA-${Date.now().toString(36).slice(-4).toUpperCase()}`;
}

function serializeCoopRoom(room) {
  let hostOnline = false;
  for (const c of room.clients.values()) {
    if (c.role === 'host') { hostOnline = true; break; }
  }
  return {
    code: room.code,
    name: room.name,
    hostName: room.hostName,
    players: room.clients.size,
    maxPlayers: room.maxPlayers,
    hasPassword: Boolean(room.password),
    onMission: Boolean(room.onMission),
    hostOnline,
    createdAt: room.createdAt,
  };
}

function createCoopRoom({ code, name, hostName, maxPlayers, password }) {
  const cleanCode = (code || generateCoopCode()).toUpperCase().replace(/[^A-Z0-9-]/g, '').slice(0, 12) || generateCoopCode();
  const cleanName = String(name || 'Сюжетный Co-op').replace(/[\r\n<>]/g, '').trim().slice(0, 48) || 'Сюжетный Co-op';
  const cleanHost = String(hostName || 'CJ_Host').replace(/[\r\n<>]/g, '').trim().slice(0, 24) || 'CJ_Host';
  const clampedMax = Math.max(2, Math.min(4, parseInt(maxPlayers, 10) || 4));
  const cleanPass = String(password || '').replace(/[\r\n]/g, '').trim().slice(0, 24);
  const now = Date.now();
  const room = {
    code: cleanCode,
    name: cleanName,
    hostName: cleanHost,
    maxPlayers: clampedMax,
    password: cleanPass,
    onMission: false,
    createdAt: now,
    lastActiveAt: now,
    nextPeerId: 2,
    clients: new Map(), // peerId -> { peerId, role, name, skin, sendJson, close }
    lastWorldMsg: null, // cached latest host world snapshot for instant guest sync
    lastPeerStates: new Map(), // peerId -> latest state message
  };
  coopRooms.set(cleanCode, room);
  return room;
}

function reapIdleCoopRooms() {
  const now = Date.now();
  for (const [code, room] of coopRooms.entries()) {
    if (room.clients.size === 0 && (now - room.lastActiveAt) > COOP_EMPTY_REAP_MS) {
      coopRooms.delete(code);
    }
  }
}
setInterval(reapIdleCoopRooms, 30_000).unref();

async function handleCoopApi(req, res, pathname) {
  setIsolationHeaders(res);
  const sendJson = (status, obj) => {
    res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
    res.end(JSON.stringify(obj));
  };

  if (req.method === 'GET' && pathname === '/api/coop/rooms') {
    reapIdleCoopRooms();
    const rooms = Array.from(coopRooms.values())
      .sort((a, b) => b.clients.size - a.clients.size || b.createdAt - a.createdAt)
      .map(serializeCoopRoom);
    sendJson(200, { ok: true, rooms });
    return;
  }

  if (req.method === 'POST' && pathname === '/api/coop/rooms') {
    reapIdleCoopRooms();
    if (coopRooms.size >= COOP_MAX_ROOMS) {
      sendJson(503, { ok: false, error: 'Достигнут лимит активных Co-op комнат. Подключитесь к существующей!' });
      return;
    }
    const body = await readJsonBody(req, 4096);
    const room = createCoopRoom({
      name: body.name,
      hostName: body.hostName,
      maxPlayers: body.maxPlayers,
      password: body.password,
    });
    console.log(`[coop] Created room ${room.code} "${room.name}" (max=${room.maxPlayers})`);
    sendJson(200, { ok: true, room: serializeCoopRoom(room) });
    return;
  }

  sendJson(405, { ok: false, error: 'Method not allowed' });
}

function handleCoopWsUpgrade(req, socket, urlObj) {
  const key = req.headers['sec-websocket-key'];
  if (!key) { socket.destroy(); return; }
  const code = (urlObj.searchParams.get('room') || '').toUpperCase().replace(/[^A-Z0-9-]/g, '').slice(0, 12);
  const roleParam = (urlObj.searchParams.get('role') || 'guest').toLowerCase();
  const role = roleParam === 'host' ? 'host' : 'guest';
  const name = (urlObj.searchParams.get('name') || (role === 'host' ? 'CJ_Host' : 'Partner')).replace(/[\r\n<>]/g, '').trim().slice(0, 24) || 'Player';
  const skin = Math.max(0, Math.min(311, parseInt(urlObj.searchParams.get('skin') || '270', 10) || 270));
  const pass = (urlObj.searchParams.get('pass') || '').trim();

  if (!code) { socket.destroy(); return; }

  let room = coopRooms.get(code);
  if (!room && role === 'host') {
    room = createCoopRoom({ code, name: `Co-op ${name}`, hostName: name, maxPlayers: 4, password: pass });
  }
  if (!room) {
    socket.write('HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n');
    socket.destroy();
    return;
  }
  if (role === 'guest' && room.password && room.password !== pass) {
    socket.write('HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n');
    socket.destroy();
    return;
  }
  if (room.clients.size >= room.maxPlayers) {
    socket.write('HTTP/1.1 409 Conflict\r\nConnection: close\r\n\r\n');
    socket.destroy();
    return;
  }

  const accept = crypto
    .createHash('sha1')
    .update(key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11')
    .digest('base64');
  socket.write(
    'HTTP/1.1 101 Switching Protocols\r\n' +
    'Upgrade: websocket\r\n' +
    'Connection: Upgrade\r\n' +
    `Sec-WebSocket-Accept: ${accept}\r\n\r\n`
  );
  socket.setNoDelay(true);

  // If host is reconnecting, cleanly replace any stale host socket (peerId 1)
  if (role === 'host' && room.clients.has(1)) {
    try { room.clients.get(1)?.close?.(); } catch {}
    room.clients.delete(1);
    room.lastPeerStates.delete(1);
  }
  const peerId = role === 'host' ? 1 : room.nextPeerId++;
  let closed = false;
  const sendJson = (obj) => {
    if (closed) return;
    try {
      const buf = Buffer.from(JSON.stringify(obj), 'utf8');
      socket.write(wsEncodeFrame(0x01, buf));
    } catch {
      cleanup();
    }
  };
  const closeSock = () => {
    if (closed) return;
    closed = true;
    try { socket.destroy(); } catch {}
  };
  const client = { peerId, role, name, skin: role === 'host' ? 0 : skin, sendJson, close: closeSock };
  room.clients.set(peerId, client);
  room.lastActiveAt = Date.now();
  if (role === 'host') room.hostName = name;

  const existingPeers = [];
  for (const other of room.clients.values()) {
    if (other.peerId !== peerId) {
      existingPeers.push({ peerId: other.peerId, role: other.role, name: other.name, skin: other.skin });
      other.sendJson({ t: 'join', peerId, role, name, skin: client.skin });
    }
  }
  sendJson({ t: 'welcome', peerId, role, room: room.code, peers: existingPeers, roomInfo: serializeCoopRoom(room) });

  // Instantly push cached world snapshot & active peer positions to newly joined guest!
  if (role === 'guest' && room.lastWorldMsg) {
    sendJson(room.lastWorldMsg);
  }
  for (const [otherId, stMsg] of room.lastPeerStates.entries()) {
    if (otherId !== peerId && room.clients.has(otherId)) {
      sendJson(stMsg);
    }
  }

  const pingTimer = setInterval(() => {
    if (closed) return;
    try { socket.write(wsEncodeFrame(0x09, Buffer.alloc(0))); } catch { cleanup(); }
  }, 25000);

  const cleanup = () => {
    if (closed) return;
    closed = true;
    clearInterval(pingTimer);
    if (room.clients.get(peerId) === client) {
      room.clients.delete(peerId);
    }
    room.lastPeerStates.delete(peerId);
    room.lastActiveAt = Date.now();
    for (const other of room.clients.values()) {
      other.sendJson({ t: 'leave', peerId, name });
    }
    try { socket.destroy(); } catch {}
  };

  let rxBuf = Buffer.alloc(0);
  let fragOpcode = 0;
  let fragChunks = [];
  let fragTotalLen = 0;
  const MAX_COOP_PAYLOAD = 32768;

  const handleMessage = (rawBuf) => {
    let msg;
    try { msg = JSON.parse(rawBuf.toString('utf8')); } catch { return; }
    if (!msg || typeof msg.t !== 'string') return;
    room.lastActiveAt = Date.now();

    if (msg.t === 'state') {
      msg.from = peerId;
      msg.name = name;
      msg.role = role;
      room.lastPeerStates.set(peerId, msg);
      for (const other of room.clients.values()) {
        if (other.peerId !== peerId) other.sendJson(msg);
      }
    } else if ((msg.t === 'world' || msg.t === 'text' || msg.t === 'mweap' || msg.t === 'mreward' || msg.t === 'summon') && role === 'host') {
      if (msg.t === 'world') {
        room.onMission = Boolean(msg.om);
        room.lastWorldMsg = msg;
      }
      for (const other of room.clients.values()) {
        if (other.peerId !== peerId) other.sendJson(msg);
      }
    } else if (msg.t === 'shot' || msg.t === 'expl' || msg.t === 'wp' || msg.t === 'emote') {
      msg.from = peerId;
      for (const other of room.clients.values()) {
        if (other.peerId !== peerId) other.sendJson(msg);
      }
    } else if (msg.t === 'dmg_ped' && role === 'guest') {
      msg.from = peerId;
      for (const other of room.clients.values()) {
        if (other.role === 'host') other.sendJson(msg);
      }
    } else if (msg.t === 'chat') {
      const text = String(msg.text || '').replace(/[\r\n]/g, ' ').trim().slice(0, 140);
      if (!text) return;
      const out = { t: 'chat', from: peerId, name, text };
      for (const other of room.clients.values()) {
        if (other.peerId !== peerId) other.sendJson(out);
      }
    }
  };

  socket.on('data', (chunk) => {
    rxBuf = rxBuf.length ? Buffer.concat([rxBuf, chunk]) : chunk;
    while (rxBuf.length >= 2) {
      const b0 = rxBuf[0];
      const b1 = rxBuf[1];
      const fin = (b0 & 0x80) !== 0;
      const opcode = b0 & 0x0f;
      const masked = (b1 & 0x80) !== 0;
      let payloadLen = b1 & 0x7f;
      let off = 2;
      if (payloadLen === 126) {
        if (rxBuf.length < 4) return;
        payloadLen = rxBuf.readUInt16BE(2);
        off = 4;
      } else if (payloadLen === 127) {
        if (rxBuf.length < 10) return;
        payloadLen = Number(rxBuf.readBigUInt64BE(2));
        off = 10;
      }
      if (payloadLen > MAX_COOP_PAYLOAD) { cleanup(); return; }
      const maskOff = off;
      if (masked) off += 4;
      if (rxBuf.length < off + payloadLen) return;

      const payload = Buffer.allocUnsafe(payloadLen);
      rxBuf.copy(payload, 0, off, off + payloadLen);
      if (masked) {
        for (let i = 0; i < payloadLen; i++) payload[i] ^= rxBuf[maskOff + (i & 3)];
      }
      rxBuf = rxBuf.subarray(off + payloadLen);

      if (opcode === 0x08) {
        try { socket.write(wsEncodeFrame(0x08, Buffer.alloc(0))); } catch {}
        cleanup();
        return;
      } else if (opcode === 0x09) {
        try { socket.write(wsEncodeFrame(0x0a, payload)); } catch { cleanup(); }
      } else if (opcode === 0x0a) {
        // pong
      } else if (opcode === 0x01 || opcode === 0x02) {
        if (fin) {
          fragOpcode = 0; fragChunks = []; fragTotalLen = 0;
          handleMessage(payload);
        } else {
          fragOpcode = opcode; fragChunks = [payload]; fragTotalLen = payload.length;
        }
      } else if (opcode === 0x00 && fragOpcode) {
        fragTotalLen += payload.length;
        if (fragTotalLen > MAX_COOP_PAYLOAD) { cleanup(); return; }
        fragChunks.push(payload);
        if (fin) {
          const full = Buffer.concat(fragChunks, fragTotalLen);
          fragOpcode = 0; fragChunks = []; fragTotalLen = 0;
          handleMessage(full);
        }
      }
    }
  });
  socket.on('close', cleanup);
  socket.on('error', cleanup);
}

let serverShuttingDown = false;
function shutdownAllSandboxRooms() {
  serverShuttingDown = true;
  for (const port of Array.from(sandboxRooms.keys())) {
    stopSandboxRoom(port, 'server-shutdown');
  }
}
process.on('SIGTERM', () => { shutdownAllSandboxRooms(); setTimeout(() => process.exit(0), 400); });
process.on('SIGINT', () => { shutdownAllSandboxRooms(); setTimeout(() => process.exit(0), 400); });

// Keep HTTP/1.1 keep-alive strictly longer than reverse-proxy pool idle timeout (e.g. Caddy 30s)
// so pooled sockets are never closed mid-reuse (prevents sporadic upstream EOF -> HTTP 502).
server.keepAliveTimeout = 65000;
server.headersTimeout = 66000;
server.maxRequestsPerSocket = 0;

server.listen(PORT, HOST, () => {
  console.log(`[web-server] GTA:SA Browser Server listening on http://${HOST}:${PORT} (publicMode=${PUBLIC_MODE})`);
  console.log(`[web-server] SA-MP WebSocket<->UDP relay active at ws://${HOST}:${PORT}/samp-ws`);
  console.log(`[web-server] Serving WASM from ${BUILD_DIR}`);
  console.log(`[web-server] Streaming assets from ${DATA_DIR}`);
  if (sandboxEnabled) {
    console.log(`[sandbox] Sandbox Room Manager active (host=${SANDBOX_PUBLIC_HOST}, ports=${SANDBOX_PORT_MIN}..${SANDBOX_PORT_MAX})`);
    startSandboxRoom({
      port: SANDBOX_PORT_MIN,
      name: `openSAMP New Year 2027 Sandbox [${SANDBOX_PUBLIC_HOST}]`,
      maxPlayers: 32,
      city: 0,
      weather: 10,
      time: 21,
      livingWorld: 0,
      density: 0,
      police: 0,
      permanent: true,
    }).catch((e) => console.error('[sandbox] Default room failed:', e.message));
    setInterval(() => { refreshSandboxRooms().catch(() => {}); }, 30_000).unref();
  }
});

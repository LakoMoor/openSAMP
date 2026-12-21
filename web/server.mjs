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
  '.svg': 'image/svg+xml',
  '.ico': 'image/x-icon',
};

// Build case-insensitive index of GTA_SA_1.0 once at startup
const assetIndex = new Map(); // lowercase relpath -> { fullPath, relPath, size }

function scanDir(dir, prefix = '') {
  if (!fs.existsSync(dir)) return;
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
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

function serveFileWithRange(req, res, filePath, contentType, allowGzip = false) {
  let stat;
  try {
    stat = fs.statSync(filePath);
  } catch {
    res.writeHead(404);
    res.end('Not found');
    return;
  }

  const total = stat.size;
  setIsolationHeaders(res);
  res.setHeader('Accept-Ranges', 'bytes');
  // the page and the engine (html/js/wasm) change with each build: always fetched fresh, or the browser runs the
  // last hour's gta_sa.js. The game's data doesn't change: cached
  const isCode = /\.(html|m?js|wasm)$/i.test(filePath);
  const range = req.headers.range;
  // Never let Chrome's renderer MemoryCache hoard hundreds of MB of HTTP 206 Range chunks
  // (cdstream_linux.cpp already maintains its own bounded in-WASM LRU cache).
  res.setHeader('Cache-Control', (isCode || range) ? 'no-store' : 'public, max-age=3600');
  res.setHeader('Content-Type', contentType);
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

  // Optional gzip for full non-Range downloads (Tier 1 & .wasm)
  const acceptEncoding = req.headers['accept-encoding'] || '';
  if (allowGzip && acceptEncoding.includes('gzip') && total > 1024) {
    res.writeHead(200, { 'Content-Encoding': 'gzip' });
    if (req.method === 'HEAD') {
      res.end();
      return;
    }
    fs.createReadStream(filePath).pipe(zlib.createGzip({ level: 4 })).pipe(res);
    return;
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
  serveFileWithRange(req, res, fullPath, MIME_TYPES[ext] || 'application/octet-stream', false);
});

// ---- SA-MP 0.3.7 UDP Query ('i' info + 'p' ping) & Masterlist API ----
const cp1251Decoder = new TextDecoder('windows-1251');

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

function querySampServer(host, port) {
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
      if (isBlockedPublicTarget(parts[0], parts[1], parts[2], parts[3], port)) {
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

      const timer = setTimeout(done, 1500);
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
        servers.push({
          ip: addr,
          host,
          port,
          hostname: String(s.hn || addr),
          gamemode: String(s.gm || ''),
          language: String(s.la || ''),
          players: Number(s.pc) || 0,
          maxPlayers: Number(s.pm) || 0,
          passworded: Boolean(s.pa),
          version: vn || '0.3.7',
          omp: Boolean(s.omp),
        });
      }
    }
    servers.sort((a, b) => b.players - a.players);
    const payload = {
      source: 'api.open.mp',
      updatedAt: new Date().toISOString(),
      total: servers.length,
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
});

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
const DATA_DIR = path.resolve(process.env.GTASA_DATA || path.join(__dirname, '..', 'GTA_SA_1.0'));
const BUILD_DIR = path.resolve(process.env.GTASA_WEB_BUILD || path.join(__dirname, '..', 'sa_modern', 'build', 'web'));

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
    // Skip Windows executables/DLLs, movies, and huge audio banks for fast initial boot
    if (
      lower.endsWith('.exe') ||
      lower.endsWith('.dll') ||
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
      lower.startsWith('text/') ||
      lower.startsWith('audio/config/') ||
      lower === 'anim/ped.ifp' ||
      // the install's own top-level files the game opens by a bare name (stream.ini, CStreaming::ReadIniFile)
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
  res.setHeader('Cache-Control', isCode ? 'no-store' : 'public, max-age=3600');
  res.setHeader('Content-Type', contentType);

  const range = req.headers.range;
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
  const urlObj = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
  let pathname = decodeURIComponent(urlObj.pathname);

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
    serveFileWithRange(req, res, info.fullPath, 'application/octet-stream', !isRange);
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

// ---- Zero-dependency RFC 6455 WebSocket <-> UDP4 relay for in-browser SA-MP 0.3.7 ----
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
  const cleanup = () => {
    if (closed) return;
    closed = true;
    try { udp.close(); } catch {}
    try { socket.destroy(); } catch {}
  };

  udp.on('error', () => {});
  udp.on('message', (msg, rinfo) => {
    if (closed) return;
    const parts = rinfo.address.split('.');
    if (parts.length !== 4) return;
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
  socket.on('data', (chunk) => {
    rxBuf = rxBuf.length ? Buffer.concat([rxBuf, chunk]) : chunk;
    while (rxBuf.length >= 2) {
      const b0 = rxBuf[0];
      const b1 = rxBuf[1];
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
        cleanup();
        return;
      } else if (opcode === 0x09) {
        try { socket.write(wsEncodeFrame(0x0a, payload)); } catch { cleanup(); }
      } else if (opcode === 0x02 && payload.length > 6) {
        const ip = `${payload[0]}.${payload[1]}.${payload[2]}.${payload[3]}`;
        const port = payload.readUInt16BE(4);
        const body = payload.subarray(6);
        if (port > 0 && port <= 65535) {
          udp.send(body, port, ip);
        }
      }
    }
  });
  socket.on('close', cleanup);
  socket.on('error', cleanup);
});

server.listen(PORT, '0.0.0.0', () => {
  console.log(`[web-server] GTA:SA Browser Server listening on http://localhost:${PORT}`);
  console.log(`[web-server] SA-MP WebSocket<->UDP relay active at ws://localhost:${PORT}/samp-ws`);
  console.log(`[web-server] Serving WASM from ${BUILD_DIR}`);
  console.log(`[web-server] Streaming assets from ${DATA_DIR}`);
});

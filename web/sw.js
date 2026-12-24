// openSAMP Web — COEP-Safe Lightweight PWA Service Worker
// Caches self-hosted portal artwork & icons only; leaves HTML/WASM/API/Assets untouched so COOP/COEP stay intact.

const STATIC_IMG_CACHE = 'opensamp-img-v1';

self.addEventListener('install', (event) => {
  self.skipWaiting();
});

self.addEventListener('activate', (event) => {
  event.waitUntil(
    caches.keys().then((keys) =>
      Promise.all(
        keys
          .filter((k) => k.startsWith('opensamp-img-') && k !== STATIC_IMG_CACHE)
          .map((k) => caches.delete(k))
      )
    ).then(() => self.clients.claim())
  );
});

self.addEventListener('fetch', (event) => {
  const req = event.request;
  if (req.method !== 'GET') return;
  const url = new URL(req.url);
  if (url.origin !== self.location.origin) return;

  // Cache-first only for immutable self-hosted portal images & PWA icons
  if (url.pathname.startsWith('/img/')) {
    event.respondWith(
      caches.open(STATIC_IMG_CACHE).then(async (cache) => {
        const hit = await cache.match(req);
        if (hit) return hit;
        const resp = await fetch(req);
        if (resp && resp.ok) {
          cache.put(req, resp.clone()).catch(() => {});
        }
        return resp;
      })
    );
  }
});

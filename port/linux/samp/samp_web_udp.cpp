// Emscripten WebSocket <-> UDP4 datagram bridge for SA-MP 0.3.7 in the browser.
// Works safely from both the main thread and RakNet's background pthreads.

#include "samp_web_udp.h"

#ifdef __EMSCRIPTEN__

#include <arpa/inet.h>
#include <emscripten.h>
#include <emscripten/threading.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <deque>
#include <vector>

namespace {

struct WebDatagram {
    uint32_t ipv4Be;
    uint16_t portHost;
    std::vector<uint8_t> data;
};

struct WebUdpSlot {
    bool inUse = false;
    std::deque<WebDatagram> rxQueue;
};

const int kMaxWebSockets = 16;
// Offset virtual handles away from POSIX stdio/file descriptors (0/1/2/...) so a stray close()
// can never touch stdout/stderr.
const int kHandleBase = 10000;
WebUdpSlot g_slots[kMaxWebSockets];
pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;

static inline int HandleToSlot(int handle)
{
    int idx = handle - kHandleBase - 1;
    return (idx >= 0 && idx < kMaxWebSockets) ? idx : -1;
}

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void SampWebUdp_OnJsMessage(int handle, const uint8_t *buf, int len)
{
    int slotIdx = HandleToSlot(handle);
    if (slotIdx < 0 || !buf || len <= 6 || len > 4102)
        return;
    WebDatagram dg;
    memcpy(&dg.ipv4Be, buf, 4);
    dg.portHost = (uint16_t)(((uint16_t)buf[4] << 8) | buf[5]);
    dg.data.assign(buf + 6, buf + len);

    pthread_mutex_lock(&g_mu);
    WebUdpSlot &slot = g_slots[slotIdx];
    if (slot.inUse) {
        if (slot.rxQueue.size() >= 512)
            slot.rxQueue.pop_front();
        slot.rxQueue.push_back(std::move(dg));
    }
    pthread_mutex_unlock(&g_mu);
}

int SampWebUdp_Open(void)
{
    int handle = -1;
    pthread_mutex_lock(&g_mu);
    for (int i = 0; i < kMaxWebSockets; i++) {
        if (!g_slots[i].inUse) {
            g_slots[i].inUse = true;
            g_slots[i].rxQueue.clear();
            handle = kHandleBase + i + 1;
            break;
        }
    }
    pthread_mutex_unlock(&g_mu);
    if (handle < 0)
        return -1;

    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var h = $0;
            if (!window.__sampWsMap) window.__sampWsMap = {};
            if (!window.__sampRelay) {
                var rel = {};
                rel.state = 'connecting';
                rel.txPackets = 0;
                rel.rxPackets = 0;
                rel.reconnects = 0;
                window.__sampRelay = rel;
            }
            var entry = {};
            entry.ws = null;
            entry.pending = [];
            entry.closedByClient = false;
            entry.attempts = 0;
            entry.timer = 0;
            window.__sampWsMap[h] = entry;

            function openSocket() {
                if (entry.closedByClient || !window.__sampWsMap || window.__sampWsMap[h] !== entry) return;
                var proto = (location.protocol === 'https:') ? 'wss://' : 'ws://';
                window.__sampRelay.state = 'connecting';
                var ws = new WebSocket(proto + location.host + '/samp-ws');
                ws.binaryType = 'arraybuffer';
                entry.ws = ws;
                ws.onopen = function() {
                    entry.attempts = 0;
                    window.__sampRelay.state = 'open';
                    while (entry.pending.length > 0 && ws.readyState === 1) {
                        ws.send(entry.pending.shift());
                        window.__sampRelay.txPackets++;
                    }
                };
                ws.onmessage = function(ev) {
                    if (!(ev.data instanceof ArrayBuffer)) return;
                    var arr = new Uint8Array(ev.data);
                    if (arr.byteLength <= 6 || arr.byteLength > 4102) return;
                    window.__sampRelay.rxPackets++;
                    var ptr = _malloc(arr.byteLength);
                    if (!ptr) return;
                    if (typeof growMemViews === 'function') growMemViews();
                    HEAPU8.set(arr, ptr);
                    _SampWebUdp_OnJsMessage(h, ptr, arr.byteLength);
                    _free(ptr);
                };
                ws.onerror = function() {
                    window.__sampRelay.state = 'error';
                };
                ws.onclose = function() {
                    if (entry.closedByClient || !window.__sampWsMap || window.__sampWsMap[h] !== entry) {
                        window.__sampRelay.state = 'closed';
                        return;
                    }
                    window.__sampRelay.state = 'reconnecting';
                    if (entry.attempts < 5) {
                        entry.attempts++;
                        window.__sampRelay.reconnects++;
                        entry.timer = setTimeout(openSocket, 1000 * entry.attempts);
                    } else {
                        window.__sampRelay.state = 'closed';
                    }
                };
            }
            openSocket();
        },
        handle);
    return handle;
}

void SampWebUdp_Close(int handle)
{
    int slotIdx = HandleToSlot(handle);
    if (slotIdx < 0)
        return;
    pthread_mutex_lock(&g_mu);
    g_slots[slotIdx].inUse = false;
    g_slots[slotIdx].rxQueue.clear();
    pthread_mutex_unlock(&g_mu);

    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var h = $0;
            if (window.__sampWsMap && window.__sampWsMap[h]) {
                var entry = window.__sampWsMap[h];
                entry.closedByClient = true;
                if (entry.timer) {
                    clearTimeout(entry.timer);
                    entry.timer = 0;
                }
                try {
                    if (entry.ws) entry.ws.close();
                } catch (e) {}
                delete window.__sampWsMap[h];
            }
        },
        handle);
}

void SampWebUdp_CloseAll(void)
{
    for (int i = 0; i < kMaxWebSockets; i++) {
        SampWebUdp_Close(kHandleBase + i + 1);
    }
}

int SampWebUdp_SendTo(int handle, uint32_t ipv4Be, uint16_t portHost, const void *data, int len)
{
    if (HandleToSlot(handle) < 0 || !data || len <= 0 || len > 4096)
        return -1;

    int total = 6 + len;
    uint8_t *pkt = (uint8_t *)malloc((size_t)total);
    if (!pkt)
        return -1;
    memcpy(pkt, &ipv4Be, 4);
    pkt[4] = (uint8_t)((portHost >> 8) & 0xFF);
    pkt[5] = (uint8_t)(portHost & 0xFF);
    memcpy(pkt + 6, data, (size_t)len);

    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var h = $0;
            var ptr = $1;
            var n = $2;
            if (typeof growMemViews === 'function') growMemViews();
            var copy = HEAPU8.slice(ptr, ptr + n);
            _free(ptr);
            if (!window.__sampWsMap || !window.__sampWsMap[h]) return;
            var entry = window.__sampWsMap[h];
            if (entry.ws && entry.ws.readyState === 1) {
                entry.ws.send(copy.buffer);
                if (window.__sampRelay) window.__sampRelay.txPackets++;
            } else if (entry.pending.length < 64) {
                entry.pending.push(copy.buffer);
            }
        },
        handle, pkt, total);
    return len;
}

int SampWebUdp_RecvFrom(int handle, uint32_t *outIpv4Be, uint16_t *outPortHost, void *dst, int maxLen)
{
    int slotIdx = HandleToSlot(handle);
    if (slotIdx < 0 || !dst || maxLen <= 0)
        return -1;
    pthread_mutex_lock(&g_mu);
    WebUdpSlot &slot = g_slots[slotIdx];
    if (!slot.inUse || slot.rxQueue.empty()) {
        pthread_mutex_unlock(&g_mu);
        return 0;
    }
    WebDatagram dg = std::move(slot.rxQueue.front());
    slot.rxQueue.pop_front();
    pthread_mutex_unlock(&g_mu);

    int n = (int)dg.data.size();
    if (n > maxLen) n = maxLen;
    memcpy(dst, dg.data.data(), (size_t)n);
    if (outIpv4Be) *outIpv4Be = dg.ipv4Be;
    if (outPortHost) *outPortHost = dg.portHost;
    return n;
}

int SampWebUdp_ResolveHost(const char *host, uint32_t *outIpv4Be)
{
    if (!host || !host[0] || !outIpv4Be)
        return -1;
    struct in_addr ia;
    if (inet_pton(AF_INET, host, &ia) == 1) {
        *outIpv4Be = ia.s_addr;
        return 0;
    }
    if (emscripten_is_main_runtime_thread())
        return -1;

    // Heap-allocate state so it stays valid even if futex wait times out.
    struct ResolveState {
        volatile int32_t done;
        volatile int32_t ok;
        char hostCopy[256];
        char ipBuf[64];
    };
    ResolveState *st = (ResolveState *)calloc(1, sizeof(ResolveState));
    if (!st)
        return -1;
    strncpy(st->hostCopy, host, sizeof(st->hostCopy) - 1);

    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var hostPtr = $0;
            var dstPtr = $1;
            var maxLen = $2;
            var donePtr = $3;
            var okPtr = $4;
            var h = UTF8ToString(hostPtr);
            var finish = function(okVal) {
                Atomics.store(HEAP32, okPtr >> 2, okVal);
                Atomics.store(HEAP32, donePtr >> 2, 1);
                Atomics.notify(HEAP32, donePtr >> 2, 1);
            };
            fetch('/api/samp-resolve?host=' + encodeURIComponent(h), { cache: 'no-store' })
                .then(function(resp) {
                    if (!resp.ok) {
                        finish(0);
                        return null;
                    }
                    return resp.text();
                })
                .then(function(txt) {
                    if (txt === null) return;
                    var trimmed = txt.trim();
                    if (!trimmed) {
                        finish(0);
                        return;
                    }
                    stringToUTF8(trimmed, dstPtr, maxLen);
                    finish(1);
                })
                .catch(function() {
                    finish(0);
                });
        },
        st->hostCopy, st->ipBuf, (int)sizeof(st->ipBuf), &st->done, &st->ok);

    // Wait up to 5 seconds for main-thread DNS lookup.
    double deadline = emscripten_get_now() + 5000.0;
    while (__atomic_load_n(&st->done, __ATOMIC_ACQUIRE) == 0) {
        double left = deadline - emscripten_get_now();
        if (left <= 0.0)
            break;
        emscripten_futex_wait((void *)&st->done, 0, left);
    }

    int result = -1;
    if (__atomic_load_n(&st->done, __ATOMIC_ACQUIRE) != 0) {
        if (__atomic_load_n(&st->ok, __ATOMIC_ACQUIRE) == 1 && inet_pton(AF_INET, st->ipBuf, &ia) == 1) {
            *outIpv4Be = ia.s_addr;
            result = 0;
        }
        free(st);
    }
    // If timed out, intentionally leak the tiny 328-byte struct so late fetch callback cannot UAF.
    return result;
}

}  // extern "C"

#endif  // __EMSCRIPTEN__

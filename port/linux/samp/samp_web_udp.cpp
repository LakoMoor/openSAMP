// Emscripten WebSocket <-> UDP4 datagram bridge for SA-MP 0.3.7 in the browser.
// Works safely from both the main thread and RakNet's background pthreads.

#include "samp_web_udp.h"

#ifdef __EMSCRIPTEN__

#include <arpa/inet.h>
#include <emscripten.h>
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
WebUdpSlot g_slots[kMaxWebSockets];
pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void SampWebUdp_OnJsMessage(int handle, const uint8_t *buf, int len)
{
    if (handle < 1 || handle > kMaxWebSockets || !buf || len <= 6)
        return;
    WebDatagram dg;
    memcpy(&dg.ipv4Be, buf, 4);
    dg.portHost = (uint16_t)(((uint16_t)buf[4] << 8) | buf[5]);
    dg.data.assign(buf + 6, buf + len);

    pthread_mutex_lock(&g_mu);
    WebUdpSlot &slot = g_slots[handle - 1];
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
            handle = i + 1;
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
            var proto = (location.protocol === 'https:') ? 'wss://' : 'ws://';
            var ws = new WebSocket(proto + location.host + '/samp-ws');
            ws.binaryType = 'arraybuffer';
            var entry = {};
            entry.ws = ws;
            entry.pending = [];
            ws.onopen = function() {
                while (entry.pending.length > 0) {
                    ws.send(entry.pending.shift());
                }
            };
            ws.onmessage = function(ev) {
                if (!(ev.data instanceof ArrayBuffer)) return;
                var arr = new Uint8Array(ev.data);
                if (arr.byteLength <= 6) return;
                var ptr = _malloc(arr.byteLength);
                if (!ptr) return;
                if (typeof growMemViews === 'function') growMemViews();
                HEAPU8.set(arr, ptr);
                _SampWebUdp_OnJsMessage(h, ptr, arr.byteLength);
                _free(ptr);
            };
            ws.onerror = function() {};
            ws.onclose = function() {};
            window.__sampWsMap[h] = entry;
        },
        handle);
    return handle;
}

void SampWebUdp_Close(int handle)
{
    if (handle < 1 || handle > kMaxWebSockets)
        return;
    pthread_mutex_lock(&g_mu);
    g_slots[handle - 1].inUse = false;
    g_slots[handle - 1].rxQueue.clear();
    pthread_mutex_unlock(&g_mu);

    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var h = $0;
            if (window.__sampWsMap && window.__sampWsMap[h]) {
                try { window.__sampWsMap[h].ws.close(); } catch (e) {}
                delete window.__sampWsMap[h];
            }
        },
        handle);
}

int SampWebUdp_SendTo(int handle, uint32_t ipv4Be, uint16_t portHost, const void *data, int len)
{
    if (handle < 1 || handle > kMaxWebSockets || !data || len <= 0 || len > 4096)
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
            if (entry.ws.readyState === 1) {
                entry.ws.send(copy.buffer);
            } else if (entry.ws.readyState === 0 && entry.pending.length < 64) {
                entry.pending.push(copy.buffer);
            }
        },
        handle, pkt, total);
    return len;
}

int SampWebUdp_RecvFrom(int handle, uint32_t *outIpv4Be, uint16_t *outPortHost, void *dst, int maxLen)
{
    if (handle < 1 || handle > kMaxWebSockets || !dst || maxLen <= 0)
        return -1;
    pthread_mutex_lock(&g_mu);
    WebUdpSlot &slot = g_slots[handle - 1];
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
    char ipBuf[64] = {};
    int ok = EM_ASM_INT(
        {
            var h = UTF8ToString($0);
            var dst = $1;
            var maxLen = $2;
            try {
                var xhr = new XMLHttpRequest();
                xhr.open('GET', '/api/samp-resolve?host=' + encodeURIComponent(h), false);
                xhr.send(null);
                if (xhr.status === 200 && xhr.responseText) {
                    stringToUTF8(xhr.responseText.trim(), dst, maxLen);
                    return 1;
                }
            } catch (e) {}
            return 0;
        },
        host, ipBuf, (int)sizeof(ipBuf));
    if (ok && inet_pton(AF_INET, ipBuf, &ia) == 1) {
        *outIpv4Be = ia.s_addr;
        return 0;
    }
    return -1;
}

}  // extern "C"

#endif  // __EMSCRIPTEN__

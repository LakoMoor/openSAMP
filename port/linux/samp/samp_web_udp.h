#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Virtual UDP-over-WebSocket socket bridge for Emscripten (connects to /samp-ws).
int SampWebUdp_Open(void);
void SampWebUdp_Close(int handle);
void SampWebUdp_CloseAll(void);
int SampWebUdp_SendTo(int handle, uint32_t ipv4Be, uint16_t portHost, const void *data, int len);
// Returns bytes received (>0), 0 if no datagram queued, or -1 on invalid handle.
int SampWebUdp_RecvFrom(int handle, uint32_t *outIpv4Be, uint16_t *outPortHost, void *dst, int maxLen);
// Resolves hostname to IPv4 (network byte order) via /api/samp-resolve. Returns 0 on success.
int SampWebUdp_ResolveHost(const char *host, uint32_t *outIpv4Be);

#ifdef __cplusplus
}
#endif

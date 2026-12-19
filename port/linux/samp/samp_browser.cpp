// Native SA-MP 0.3.7 Server Browser with real UDP Query ('i' info + 'p' ping)
// and persistent favorites (<userDir>/samp_favorites.ini).

#include "samp_browser.h"
#include "samp_client.h"
#if defined(__APPLE__) || defined(__EMSCRIPTEN__)
#include "samp_font_macos.h"
#endif
#ifdef __EMSCRIPTEN__
#include "samp_web_udp.h"
#endif

#include <SDL.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Core/Game.h"
#include "FrontEnd/Frontend.h"
#include "Renderer/sprite2d.h"
#include "skeleton/skeleton.h"
#include "../platform/platform.h"

namespace {

uint32_t NowMs()
{
    return SDL_GetTicks();
}

std::string Cp1251ToUtf8Browser(const std::string &in)
{
    static const uint16_t kCp1251High[128] = {
        0x0402,0x0403,0x201A,0x0453,0x201E,0x2026,0x2020,0x2021,0x20AC,0x2030,0x0409,0x2039,0x040A,0x040C,0x040B,0x040F,
        0x0452,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x0020,0x2122,0x0459,0x203A,0x045A,0x045C,0x045B,0x045F,
        0x00A0,0x040E,0x045E,0x0408,0x00A4,0x0490,0x00A6,0x00A7,0x0401,0x00A9,0x0404,0x00AB,0x00AC,0x00AD,0x00AE,0x0407,
        0x00B0,0x00B1,0x0406,0x0456,0x0491,0x00B5,0x00B6,0x00B7,0x0451,0x2116,0x0454,0x00BB,0x0458,0x0405,0x0455,0x0457,
        0x0410,0x0411,0x0412,0x0413,0x0414,0x0415,0x0416,0x0417,0x0418,0x0419,0x041A,0x041B,0x041C,0x041D,0x041E,0x041F,
        0x0420,0x0421,0x0422,0x0423,0x0424,0x0425,0x0426,0x0427,0x0428,0x0429,0x042A,0x042B,0x042C,0x042D,0x042E,0x042F,
        0x0430,0x0431,0x0432,0x0433,0x0434,0x0435,0x0436,0x0437,0x0438,0x0439,0x043A,0x043B,0x043C,0x043D,0x043E,0x043F,
        0x0440,0x0441,0x0442,0x0443,0x0444,0x0445,0x0446,0x0447,0x0448,0x0449,0x044A,0x044B,0x044C,0x044D,0x044E,0x044F,
    };
    std::string out;
    out.reserve(in.size() * 2);
    for (size_t i = 0; i < in.size(); i++) {
        unsigned char c = (unsigned char)in[i];
        if (c < 0x80) {
            out.push_back((char)c);
        } else {
            uint16_t cp = kCp1251High[c - 0x80];
            if (cp < 0x80) out.push_back((char)cp);
            else if (cp < 0x800) {
                out.push_back((char)(0xC0 | (cp >> 6)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            } else {
                out.push_back((char)(0xE0 | (cp >> 12)));
                out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            }
        }
    }
    return out;
}

void PopUtf8(std::string &s)
{
    while (!s.empty()) {
        unsigned char b = (unsigned char)s.back();
        s.pop_back();
        if ((b & 0xC0) != 0x80) break;
    }
}

void DrawRectRGBA(float x1, float y1, float x2, float y2, uint32_t rgba)
{
    CRGBA col((rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF, rgba & 0xFF);
    CSprite2d::DrawRect(CRect(x1, y1, x2, y2), col);
}

void DrawBorder(float x1, float y1, float x2, float y2, float t, uint32_t rgba)
{
    DrawRectRGBA(x1, y1, x2, y1 + t, rgba);
    DrawRectRGBA(x1, y2 - t, x2, y2, rgba);
    DrawRectRGBA(x1, y1, x1 + t, y2, rgba);
    DrawRectRGBA(x2 - t, y1, x2, y2, rgba);
}

void DrawTextUI(float x, float y, const std::string &text, float sz, uint32_t rgba, bool bold = false, bool centered = false)
{
    (void)bold;
#if defined(__APPLE__) || defined(__EMSCRIPTEN__)
    SampFont_DrawText(x, y, sz, text.c_str(), rgba, centered ? 1 : 0, 0.0f);
#else
    (void)x; (void)y; (void)text; (void)sz; (void)rgba; (void)centered;
#endif
}

struct ServerEntry {
    std::string host;
    uint16_t port = 7777;
    uint32_t resolvedIp = 0;  // network byte order
    bool ipResolved = false;

    bool online = false;
    bool passworded = false;
    uint16_t players = 0;
    uint16_t maxPlayers = 0;
    int pingMs = -1;
    std::string hostname;
    std::string gamemode;
    std::string language;
    uint32_t lastPingSentMs = 0;
    uint32_t pingCookie = 0;
};

enum ActiveField {
    FIELD_NONE = 0,
    FIELD_NICK = 1,
    FIELD_ADDR = 2,
    FIELD_PASS = 3,
};

struct BrowserState {
    bool initialized = false;
    bool open = false;
    int udpSock = -1;
    std::string nickname = "Player";
    std::string addrInput = "127.0.0.1:7777";
    std::string passInput;
    ActiveField activeField = FIELD_NONE;
    std::vector<ServerEntry> servers;
    int selected = 0;
    int scroll = 0;
    uint32_t lastQueryAllMs = 0;
    std::string statusMsg;

    // Cached layout rects for click hit-testing
    float boxX = 0, boxY = 0, boxW = 0, boxH = 0;
    float nickX1 = 0, nickY1 = 0, nickX2 = 0, nickY2 = 0;
    float addrX1 = 0, addrY1 = 0, addrX2 = 0, addrY2 = 0;
    float passX1 = 0, passY1 = 0, passX2 = 0, passY2 = 0;
    float listX1 = 0, listY1 = 0, listX2 = 0, listY2 = 0, rowH = 26.0f;
    float btnRefresh[4] = {};
    float btnConnect[4] = {};
    float btnAdd[4] = {};
    float btnDelete[4] = {};
    float btnClose[4] = {};
};

BrowserState g_br;

std::string FavoritesPath()
{
    std::string dir = PortUserDirectory();
    if (!dir.empty() && dir.back() != '/') dir.push_back('/');
    return dir + "samp_favorites.ini";
}

void SaveFavorites()
{
    FILE *f = fopen(FavoritesPath().c_str(), "w");
    if (!f) return;
    fprintf(f, "nickname=%s\n", g_br.nickname.c_str());
    for (size_t i = 0; i < g_br.servers.size(); i++) {
        fprintf(f, "server=%s:%u\n", g_br.servers[i].host.c_str(), (unsigned)g_br.servers[i].port);
    }
    fclose(f);
}

bool ParseHostPort(const std::string &in, std::string &outHost, uint16_t &outPort)
{
    std::string s = in;
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    if (s.empty()) return false;
    size_t colon = s.rfind(':');
    if (colon != std::string::npos) {
        outHost = s.substr(0, colon);
        int p = atoi(s.substr(colon + 1).c_str());
        outPort = (p > 0 && p <= 65535) ? (uint16_t)p : 7777;
    } else {
        outHost = s;
        outPort = 7777;
    }
    return !outHost.empty();
}

void LoadFavorites()
{
    g_br.servers.clear();
    FILE *f = fopen(FavoritesPath().c_str(), "r");
    if (f) {
        char line[512];
        while (fgets(line, sizeof(line), f)) {
            std::string s(line);
            while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
            if (s.rfind("nickname=", 0) == 0) {
                std::string n = s.substr(9);
                if (!n.empty()) g_br.nickname = n.substr(0, 24);
            } else if (s.rfind("server=", 0) == 0) {
                ServerEntry e;
                if (ParseHostPort(s.substr(7), e.host, e.port)) {
                    e.hostname = e.host + ":" + std::to_string(e.port);
                    g_br.servers.push_back(e);
                }
            }
        }
        fclose(f);
    }
    if (g_br.servers.empty()) {
        ServerEntry local;
        local.host = "127.0.0.1";
        local.port = 7777;
        local.hostname = "Local SA-MP / open.mp Test Server (127.0.0.1:7777)";
        g_br.servers.push_back(local);
        SaveFavorites();
    }
}

void EnsureUdpSocket()
{
    if (g_br.udpSock >= 0) return;
#ifdef __EMSCRIPTEN__
    g_br.udpSock = SampWebUdp_Open();
#else
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return;
    int flags = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, flags | O_NONBLOCK);
    g_br.udpSock = s;
#endif
}

void ResolveServer(ServerEntry &e)
{
    if (e.ipResolved) return;
#ifdef __EMSCRIPTEN__
    if (SampWebUdp_ResolveHost(e.host.c_str(), &e.resolvedIp) == 0) {
        e.ipResolved = true;
    }
    return;
#endif
    struct in_addr ia;
    if (inet_pton(AF_INET, e.host.c_str(), &ia) == 1) {
        e.resolvedIp = ia.s_addr;
        e.ipResolved = true;
        return;
    }
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    struct addrinfo *res = NULL;
    if (getaddrinfo(e.host.c_str(), NULL, &hints, &res) == 0 && res) {
        struct sockaddr_in *sin = (struct sockaddr_in *)res->ai_addr;
        e.resolvedIp = sin->sin_addr.s_addr;
        e.ipResolved = true;
        freeaddrinfo(res);
    }
}

void SendSampQuery(ServerEntry &e)
{
    EnsureUdpSocket();
    if (g_br.udpSock < 0) return;
    ResolveServer(e);
    if (!e.ipResolved) return;

    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_addr.s_addr = e.resolvedIp;
    dst.sin_port = htons(e.port);

    uint8_t ipBytes[4];
    memcpy(ipBytes, &e.resolvedIp, 4);

    // 1. Info query ('i')
    uint8_t pktI[11];
    memcpy(pktI, "SAMP", 4);
    memcpy(pktI + 4, ipBytes, 4);
    pktI[8] = (uint8_t)(e.port & 0xFF);
    pktI[9] = (uint8_t)((e.port >> 8) & 0xFF);
    pktI[10] = 'i';
#ifdef __EMSCRIPTEN__
    SampWebUdp_SendTo(g_br.udpSock, e.resolvedIp, e.port, pktI, sizeof(pktI));
#else
    sendto(g_br.udpSock, pktI, sizeof(pktI), 0, (struct sockaddr *)&dst, sizeof(dst));
#endif

    // 2. Ping query ('p' + 4-byte cookie)
    e.lastPingSentMs = NowMs();
    e.pingCookie = (e.lastPingSentMs ^ ((uint32_t)e.port << 16)) | 1u;
    uint8_t pktP[15];
    memcpy(pktP, pktI, 10);
    pktP[10] = 'p';
    memcpy(pktP + 11, &e.pingCookie, 4);
#ifdef __EMSCRIPTEN__
    SampWebUdp_SendTo(g_br.udpSock, e.resolvedIp, e.port, pktP, sizeof(pktP));
#else
    sendto(g_br.udpSock, pktP, sizeof(pktP), 0, (struct sockaddr *)&dst, sizeof(dst));
#endif
}

void QueryAllServers()
{
    g_br.lastQueryAllMs = NowMs();
    for (size_t i = 0; i < g_br.servers.size(); i++) {
        SendSampQuery(g_br.servers[i]);
    }
}

void PollUdpReplies()
{
    if (g_br.udpSock < 0) return;
    uint8_t buf[2048];
    struct sockaddr_in src;
    socklen_t srclen = sizeof(src);
    for (int iter = 0; iter < 32; iter++) {
#ifdef __EMSCRIPTEN__
        uint32_t fromIp = 0;
        uint16_t fromPort = 0;
        ssize_t n = SampWebUdp_RecvFrom(g_br.udpSock, &fromIp, &fromPort, buf, sizeof(buf));
        (void)src; (void)srclen; (void)fromIp; (void)fromPort;
#else
        ssize_t n = recvfrom(g_br.udpSock, buf, sizeof(buf), 0, (struct sockaddr *)&src, &srclen);
#endif
        if (n < 11) break;
        if (memcmp(buf, "SAMP", 4) != 0) continue;

        uint32_t ip = 0;
        memcpy(&ip, buf + 4, 4);
        uint16_t port = (uint16_t)(buf[8] | ((uint16_t)buf[9] << 8));
        char op = (char)buf[10];

        ServerEntry *match = NULL;
        for (size_t i = 0; i < g_br.servers.size(); i++) {
            if (g_br.servers[i].ipResolved && g_br.servers[i].resolvedIp == ip && g_br.servers[i].port == port) {
                match = &g_br.servers[i];
                break;
            }
        }
        if (!match) continue;

        if (op == 'p' && n >= 15) {
            uint32_t cookie = 0;
            memcpy(&cookie, buf + 11, 4);
            if (cookie == match->pingCookie) {
                uint32_t rtt = NowMs() - match->lastPingSentMs;
                match->pingMs = (int)(rtt > 9999 ? 9999 : rtt);
                match->online = true;
            }
        } else if (op == 'i' && n >= 16) {
            size_t pos = 11;
            match->passworded = buf[pos++] != 0;
            uint16_t pl = 0, mx = 0;
            memcpy(&pl, buf + pos, 2); pos += 2;
            memcpy(&mx, buf + pos, 2); pos += 2;
            match->players = pl;
            match->maxPlayers = mx;
            match->online = true;

            auto readStr = [&](std::string &dst) {
                if (pos + 4 > (size_t)n) return;
                uint32_t len = 0;
                memcpy(&len, buf + pos, 4);
                pos += 4;
                if (len > 256 || pos + len > (size_t)n) return;
                dst = Cp1251ToUtf8Browser(std::string((const char *)buf + pos, len));
                pos += len;
            };
            readStr(match->hostname);
            readStr(match->gamemode);
            readStr(match->language);
        }
    }
}

void TriggerConnect(const std::string &host, uint16_t port)
{
    if (host.empty()) return;
    if (g_br.nickname.empty()) g_br.nickname = "Player";
    SaveFavorites();
    g_br.open = false;
    g_br.activeField = FIELD_NONE;

    // Launch SA-MP connection
    Samp_ConnectTo(host.c_str(), port, g_br.nickname.c_str(), g_br.passInput.c_str());

    // If we are currently in the main menu (not yet in-game), start the game world cleanly!
    if (FrontEndMenuManager.m_MainMenu) {
        FrontEndMenuManager.m_MainMenu = false;
        FrontEndMenuManager.m_WantsToRestartGame = true;
    }
}

bool InRect(int x, int y, const float r[4])
{
    return (float)x >= r[0] && (float)x <= r[2] && (float)y >= r[1] && (float)y <= r[3];
}

}  // namespace

void SampBrowser_Init(void)
{
    if (g_br.initialized) return;
    g_br.initialized = true;
    LoadFavorites();
}

void SampBrowser_Shutdown(void)
{
    if (g_br.udpSock >= 0) {
#ifdef __EMSCRIPTEN__
        SampWebUdp_Close(g_br.udpSock);
#else
        close(g_br.udpSock);
#endif
        g_br.udpSock = -1;
    }
    g_br.open = false;
}

void SampBrowser_SetOpen(bool open)
{
    if (!g_br.initialized) SampBrowser_Init();
    g_br.open = open;
    if (open) {
        g_br.activeField = FIELD_NONE;
        g_br.statusMsg.clear();
        QueryAllServers();
    }
}

bool SampBrowser_IsOpen(void)
{
    return g_br.open;
}

void SampBrowser_Tick(void)
{
    if (!g_br.open) return;
    PollUdpReplies();
    if (NowMs() - g_br.lastQueryAllMs > 5000u) {
        QueryAllServers();
    }
}

bool SampBrowser_WantsTextInput(void)
{
    return g_br.open && g_br.activeField != FIELD_NONE;
}

bool SampBrowser_WantsCursor(void)
{
    return g_br.open;
}

void SampBrowser_Render2D(void)
{
    if (!g_br.open) return;

    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float w = std::clamp(sw * 0.72f, 640.0f, 980.0f);
    float h = std::clamp(sh * 0.74f, 440.0f, 660.0f);
    float x = (sw - w) * 0.5f;
    float y = (sh - h) * 0.5f;
    g_br.boxX = x; g_br.boxY = y; g_br.boxW = w; g_br.boxH = h;

    // Dim backdrop
    DrawRectRGBA(0, 0, sw, sh, 0x000000A8u);
    // Main window
    DrawRectRGBA(x, y, x + w, y + h, 0x10141DF0u);
    DrawBorder(x, y, x + w, y + h, 2.0f, 0x4A90E2CCu);
    // Header bar
    DrawRectRGBA(x, y, x + w, y + 42.0f, 0x1B263BFFu);
    DrawTextUI(x + 16.0f, y + 11.0f, "SA-MP 0.3.7 Multiplayer — Server Browser", 18.0f, 0xFFFFFFFFu, true);

    // Nickname input in top-right of header
    DrawTextUI(x + w - 295.0f, y + 13.0f, "Nick:", 14.0f, 0xA9C4E4FFu, true);
    g_br.nickX1 = x + w - 250.0f; g_br.nickY1 = y + 7.0f;
    g_br.nickX2 = x + w - 105.0f; g_br.nickY2 = y + 35.0f;
    DrawRectRGBA(g_br.nickX1, g_br.nickY1, g_br.nickX2, g_br.nickY2, 0x0A0D14FFu);
    DrawBorder(g_br.nickX1, g_br.nickY1, g_br.nickX2, g_br.nickY2, 1.5f,
               g_br.activeField == FIELD_NICK ? 0x62B0FFFFu : 0x405068FFu);
    std::string nickDisp = g_br.nickname + (g_br.activeField == FIELD_NICK ? "_" : "");
    DrawTextUI(g_br.nickX1 + 6.0f, g_br.nickY1 + 6.0f, nickDisp, 14.0f, 0xFFFFFFFFu);

    // Refresh button
    g_br.btnRefresh[0] = x + w - 95.0f; g_br.btnRefresh[1] = y + 7.0f;
    g_br.btnRefresh[2] = x + w - 12.0f; g_br.btnRefresh[3] = y + 35.0f;
    DrawRectRGBA(g_br.btnRefresh[0], g_br.btnRefresh[1], g_br.btnRefresh[2], g_br.btnRefresh[3], 0x264B73FFu);
    DrawTextUI((g_br.btnRefresh[0] + g_br.btnRefresh[2]) * 0.5f, g_br.btnRefresh[1] + 6.0f, "Refresh", 13.0f, 0xFFFFFFFFu, true, true);

    // Table header
    float tblY = y + 50.0f;
    DrawRectRGBA(x + 12.0f, tblY, x + w - 12.0f, tblY + 26.0f, 0x1D2838FFu);
    DrawTextUI(x + 22.0f, tblY + 5.0f, "HostName / Server", 13.0f, 0x9CC2E5FFu, true);
    DrawTextUI(x + w - 285.0f, tblY + 5.0f, "Players", 13.0f, 0x9CC2E5FFu, true);
    DrawTextUI(x + w - 205.0f, tblY + 5.0f, "Ping", 13.0f, 0x9CC2E5FFu, true);
    DrawTextUI(x + w - 145.0f, tblY + 5.0f, "Mode", 13.0f, 0x9CC2E5FFu, true);

    // Server list
    g_br.listX1 = x + 12.0f; g_br.listY1 = tblY + 28.0f;
    g_br.listX2 = x + w - 12.0f; g_br.listY2 = y + h - 98.0f;
    g_br.rowH = 26.0f;
    DrawRectRGBA(g_br.listX1, g_br.listY1, g_br.listX2, g_br.listY2, 0x0B0F17FFu);
    DrawBorder(g_br.listX1, g_br.listY1, g_br.listX2, g_br.listY2, 1.0f, 0x2B384DFFu);

    int maxRows = std::max(1, (int)((g_br.listY2 - g_br.listY1) / g_br.rowH));
    for (int i = 0; i < maxRows; i++) {
        int idx = g_br.scroll + i;
        if (idx >= (int)g_br.servers.size()) break;
        const ServerEntry &sv = g_br.servers[idx];
        float ry = g_br.listY1 + i * g_br.rowH;
        if (idx == g_br.selected) {
            DrawRectRGBA(g_br.listX1 + 1.0f, ry, g_br.listX2 - 1.0f, ry + g_br.rowH, 0x2D5C96CCu);
        } else if (i & 1) {
            DrawRectRGBA(g_br.listX1 + 1.0f, ry, g_br.listX2 - 1.0f, ry + g_br.rowH, 0x121824AAu);
        }

        uint32_t textCol = sv.online ? 0xFFFFFFFFu : 0x8A94A6FFu;
        std::string nameStr = sv.hostname.empty() ? (sv.host + ":" + std::to_string(sv.port)) : sv.hostname;
        if (sv.passworded) nameStr = "[LOCK] " + nameStr;
        if (nameStr.size() > 54) nameStr = nameStr.substr(0, 51) + "...";
        DrawTextUI(g_br.listX1 + 10.0f, ry + 5.0f, nameStr, 13.5f, textCol);

        char plBuf[32];
        if (sv.online) snprintf(plBuf, sizeof(plBuf), "%u / %u", sv.players, sv.maxPlayers);
        else snprintf(plBuf, sizeof(plBuf), "offline");
        DrawTextUI(x + w - 285.0f, ry + 5.0f, plBuf, 13.5f, sv.online ? 0x90EE90FFu : 0x778090FFu);

        char pingBuf[32];
        if (sv.pingMs >= 0) snprintf(pingBuf, sizeof(pingBuf), "%d ms", sv.pingMs);
        else snprintf(pingBuf, sizeof(pingBuf), "--");
        DrawTextUI(x + w - 205.0f, ry + 5.0f, pingBuf, 13.5f, textCol);

        std::string modeStr = sv.gamemode.empty() ? "-" : sv.gamemode;
        if (modeStr.size() > 18) modeStr = modeStr.substr(0, 15) + "...";
        DrawTextUI(x + w - 145.0f, ry + 5.0f, modeStr, 13.0f, 0xB8C6D9FFu);
    }

    // Bottom Direct Connect / Add bar
    float barY = y + h - 86.0f;
    DrawTextUI(x + 16.0f, barY + 6.0f, "IP:Port:", 13.5f, 0xA9C4E4FFu, true);
    g_br.addrX1 = x + 76.0f; g_br.addrY1 = barY;
    g_br.addrX2 = x + 310.0f; g_br.addrY2 = barY + 28.0f;
    DrawRectRGBA(g_br.addrX1, g_br.addrY1, g_br.addrX2, g_br.addrY2, 0x0A0D14FFu);
    DrawBorder(g_br.addrX1, g_br.addrY1, g_br.addrX2, g_br.addrY2, 1.5f,
               g_br.activeField == FIELD_ADDR ? 0x62B0FFFFu : 0x405068FFu);
    DrawTextUI(g_br.addrX1 + 6.0f, g_br.addrY1 + 5.0f,
               g_br.addrInput + (g_br.activeField == FIELD_ADDR ? "_" : ""), 13.5f, 0xFFFFFFFFu);

    DrawTextUI(x + 324.0f, barY + 6.0f, "Pass:", 13.5f, 0xA9C4E4FFu, true);
    g_br.passX1 = x + 368.0f; g_br.passY1 = barY;
    g_br.passX2 = x + 510.0f; g_br.passY2 = barY + 28.0f;
    DrawRectRGBA(g_br.passX1, g_br.passY1, g_br.passX2, g_br.passY2, 0x0A0D14FFu);
    DrawBorder(g_br.passX1, g_br.passY1, g_br.passX2, g_br.passY2, 1.5f,
               g_br.activeField == FIELD_PASS ? 0x62B0FFFFu : 0x405068FFu);
    std::string maskedPass(g_br.passInput.size(), '*');
    if (g_br.activeField == FIELD_PASS) maskedPass.push_back('_');
    DrawTextUI(g_br.passX1 + 6.0f, g_br.passY1 + 5.0f, maskedPass, 13.5f, 0xFFFFFFFFu);

    // Buttons row
    float btnY = y + h - 46.0f;
    g_br.btnConnect[0] = x + 16.0f; g_br.btnConnect[1] = btnY;
    g_br.btnConnect[2] = x + 170.0f; g_br.btnConnect[3] = btnY + 32.0f;
    DrawRectRGBA(g_br.btnConnect[0], g_br.btnConnect[1], g_br.btnConnect[2], g_br.btnConnect[3], 0x227A43FFu);
    DrawTextUI((g_br.btnConnect[0] + g_br.btnConnect[2]) * 0.5f, btnY + 7.0f, "Connect", 15.0f, 0xFFFFFFFFu, true, true);

    g_br.btnAdd[0] = x + 182.0f; g_br.btnAdd[1] = btnY;
    g_br.btnAdd[2] = x + 312.0f; g_br.btnAdd[3] = btnY + 32.0f;
    DrawRectRGBA(g_br.btnAdd[0], g_br.btnAdd[1], g_br.btnAdd[2], g_br.btnAdd[3], 0x264B73FFu);
    DrawTextUI((g_br.btnAdd[0] + g_br.btnAdd[2]) * 0.5f, btnY + 7.0f, "+ Add Fav", 14.0f, 0xFFFFFFFFu, true, true);

    g_br.btnDelete[0] = x + 324.0f; g_br.btnDelete[1] = btnY;
    g_br.btnDelete[2] = x + 434.0f; g_br.btnDelete[3] = btnY + 32.0f;
    DrawRectRGBA(g_br.btnDelete[0], g_br.btnDelete[1], g_br.btnDelete[2], g_br.btnDelete[3], 0x7A2A2AFFu);
    DrawTextUI((g_br.btnDelete[0] + g_br.btnDelete[2]) * 0.5f, btnY + 7.0f, "Remove", 14.0f, 0xFFFFFFFFu, true, true);

    g_br.btnClose[0] = x + w - 126.0f; g_br.btnClose[1] = btnY;
    g_br.btnClose[2] = x + w - 16.0f; g_br.btnClose[3] = btnY + 32.0f;
    DrawRectRGBA(g_br.btnClose[0], g_br.btnClose[1], g_br.btnClose[2], g_br.btnClose[3], 0x353E4FFFu);
    DrawTextUI((g_br.btnClose[0] + g_br.btnClose[2]) * 0.5f, btnY + 7.0f, "Close (ESC)", 13.5f, 0xFFFFFFFFu, true, true);

    if (!g_br.statusMsg.empty()) {
        DrawTextUI(x + 450.0f, btnY + 8.0f, g_br.statusMsg, 13.0f, 0xFFD060FFu);
    }
}

bool SampBrowser_HandleKeyEvent(int sdlSym, int sdlMod, bool down, bool repeat)
{
    if (!g_br.open) return false;
    if (!down) return true;

    if (sdlSym == SDLK_ESCAPE) {
        if (g_br.activeField != FIELD_NONE) {
            g_br.activeField = FIELD_NONE;
        } else {
            g_br.open = false;
        }
        return true;
    }

    // Paste with Cmd+V / Ctrl+V
    if ((sdlSym == SDLK_v) && (sdlMod & (KMOD_GUI | KMOD_CTRL)) && g_br.activeField != FIELD_NONE) {
        char *clip = SDL_GetClipboardText();
        if (clip) {
            std::string add(clip);
            SDL_free(clip);
            while (!add.empty() && (add.back() == '\r' || add.back() == '\n')) add.pop_back();
            SampBrowser_HandleTextInput(add.c_str());
        }
        return true;
    }

    if (g_br.activeField != FIELD_NONE) {
        std::string *target = (g_br.activeField == FIELD_NICK) ? &g_br.nickname
                            : (g_br.activeField == FIELD_ADDR) ? &g_br.addrInput
                                                               : &g_br.passInput;
        if (sdlSym == SDLK_BACKSPACE) {
            PopUtf8(*target);
            return true;
        }
        if (sdlSym == SDLK_RETURN || sdlSym == SDLK_KP_ENTER) {
            if (g_br.activeField == FIELD_ADDR || g_br.activeField == FIELD_PASS) {
                std::string h; uint16_t p = 7777;
                if (ParseHostPort(g_br.addrInput, h, p))
                    TriggerConnect(h, p);
            } else {
                SaveFavorites();
                g_br.activeField = FIELD_NONE;
            }
            return true;
        }
        if (sdlSym == SDLK_TAB) {
            g_br.activeField = (ActiveField)((g_br.activeField % 3) + 1);
            return true;
        }
        return true;
    }

    (void)repeat;
    if (sdlSym == SDLK_UP && !g_br.servers.empty()) {
        g_br.selected = std::max(0, g_br.selected - 1);
        if (g_br.selected < g_br.scroll) g_br.scroll = g_br.selected;
        g_br.addrInput = g_br.servers[g_br.selected].host + ":" + std::to_string(g_br.servers[g_br.selected].port);
        return true;
    }
    if (sdlSym == SDLK_DOWN && !g_br.servers.empty()) {
        g_br.selected = std::min((int)g_br.servers.size() - 1, g_br.selected + 1);
        g_br.addrInput = g_br.servers[g_br.selected].host + ":" + std::to_string(g_br.servers[g_br.selected].port);
        return true;
    }
    if (sdlSym == SDLK_RETURN || sdlSym == SDLK_KP_ENTER) {
        if (g_br.selected >= 0 && g_br.selected < (int)g_br.servers.size()) {
            TriggerConnect(g_br.servers[g_br.selected].host, g_br.servers[g_br.selected].port);
        }
        return true;
    }
    return true;
}

bool SampBrowser_HandleTextInput(const char *utf8Text)
{
    if (!g_br.open || g_br.activeField == FIELD_NONE || !utf8Text) return false;
    std::string *target = (g_br.activeField == FIELD_NICK) ? &g_br.nickname
                        : (g_br.activeField == FIELD_ADDR) ? &g_br.addrInput
                                                           : &g_br.passInput;
    size_t maxLen = (g_br.activeField == FIELD_NICK) ? 24 : 96;
    if (target->size() + strlen(utf8Text) <= maxLen) {
        target->append(utf8Text);
    }
    return true;
}

bool SampBrowser_HandleMouseButton(int button, bool down, int x, int y, int clicks)
{
    if (!g_br.open) return false;
    if (!down || button != SDL_BUTTON_LEFT) return true;

    float nickR[4] = {g_br.nickX1, g_br.nickY1, g_br.nickX2, g_br.nickY2};
    float addrR[4] = {g_br.addrX1, g_br.addrY1, g_br.addrX2, g_br.addrY2};
    float passR[4] = {g_br.passX1, g_br.passY1, g_br.passX2, g_br.passY2};

    if (InRect(x, y, nickR)) { g_br.activeField = FIELD_NICK; return true; }
    if (InRect(x, y, addrR)) { g_br.activeField = FIELD_ADDR; return true; }
    if (InRect(x, y, passR)) { g_br.activeField = FIELD_PASS; return true; }
    g_br.activeField = FIELD_NONE;

    if (InRect(x, y, g_br.btnRefresh)) {
        QueryAllServers();
        g_br.statusMsg = "Refreshing...";
        return true;
    }
    if (InRect(x, y, g_br.btnClose)) {
        g_br.open = false;
        return true;
    }
    if (InRect(x, y, g_br.btnAdd)) {
        ServerEntry e;
        if (ParseHostPort(g_br.addrInput, e.host, e.port)) {
            e.hostname = e.host + ":" + std::to_string(e.port);
            g_br.servers.push_back(e);
            g_br.selected = (int)g_br.servers.size() - 1;
            SaveFavorites();
            SendSampQuery(g_br.servers.back());
            g_br.statusMsg = "Added to favorites";
        }
        return true;
    }
    if (InRect(x, y, g_br.btnDelete)) {
        if (g_br.selected >= 0 && g_br.selected < (int)g_br.servers.size()) {
            g_br.servers.erase(g_br.servers.begin() + g_br.selected);
            if (g_br.selected >= (int)g_br.servers.size())
                g_br.selected = std::max(0, (int)g_br.servers.size() - 1);
            SaveFavorites();
            g_br.statusMsg = "Removed";
        }
        return true;
    }
    if (InRect(x, y, g_br.btnConnect)) {
        std::string h; uint16_t p = 7777;
        if (ParseHostPort(g_br.addrInput, h, p)) {
            TriggerConnect(h, p);
        } else if (g_br.selected >= 0 && g_br.selected < (int)g_br.servers.size()) {
            TriggerConnect(g_br.servers[g_br.selected].host, g_br.servers[g_br.selected].port);
        }
        return true;
    }

    // List click / double-click
    if ((float)x >= g_br.listX1 && (float)x <= g_br.listX2 &&
        (float)y >= g_br.listY1 && (float)y <= g_br.listY2) {
        int idx = g_br.scroll + (int)(((float)y - g_br.listY1) / g_br.rowH);
        if (idx >= 0 && idx < (int)g_br.servers.size()) {
            g_br.selected = idx;
            g_br.addrInput = g_br.servers[idx].host + ":" + std::to_string(g_br.servers[idx].port);
            if (clicks >= 2) {
                TriggerConnect(g_br.servers[idx].host, g_br.servers[idx].port);
            }
        }
    }
    return true;
}

bool SampBrowser_HandleMouseWheel(int deltaY)
{
    if (!g_br.open) return false;
    g_br.scroll = std::max(0, std::min(std::max(0, (int)g_br.servers.size() - 1), g_br.scroll - deltaY));
    return true;
}

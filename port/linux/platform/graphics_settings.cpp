// Enhanced Graphics Settings (FullHD – 8K, Retina HiDPI, 16x Anisotropy, VSync,
// Extended LOD/Draw Distance, Widescreen Hor+ FOV, PostFX) persisted in settings.ini.

#include "graphics_settings.h"
#include "platform.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

// Applied in Game.cpp / Main.cpp via accessors; here we keep settings.cpp dependency-only
// so both gtasa_platform and gtasa_rq_metal can link cleanly without circular game deps.

namespace {

const char *kSection = "Graphics";
bool g_loaded = false;

PortGraphicsSettings g_gfx = {
    PORT_GFX_PRESET_HIGH_FHD,  // preset
    PORT_GFX_DISPLAY_FULLSCREEN, // displayMode
    100,                       // renderScalePct
    16,                        // maxAnisotropy (16x default for razor-sharp 1080p-8K!)
    1,                         // vsync
    150,                       // lodScalePct (1.5x default)
    150,                       // drawDistPct (1.5x default)
    5,                         // fovBoost (+5 deg widescreen default)
    PORT_GFX_FILTER_PC,        // colorFilter
    1,                         // heatHaze
    1,                         // speedBlur
    1,                         // widescreenFix
    0,                         // hudScalePct (0 = Auto HD/4K/8K compact)
    60,                        // targetFps (0 = Unlimited, 30, 60, 120, 144, 240)
    1,                         // highFpsFix (1 = On)
};

static const int kRenderScales[] = {50, 75, 100, 125, 150, 200};
static const int kAnisoLevels[] = {1, 2, 4, 8, 16};
static const int kLodLevels[] = {100, 125, 150, 200, 250, 300, 400};
static const int kDrawDistLevels[] = {100, 125, 150, 200, 250, 300};
static const int kFovLevels[] = {0, 5, 10, 15, 20, 25};

int ClampInt(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

int CycleInArray(int cur, const int *arr, int count, int dir)
{
    int best = 0;
    for (int i = 0; i < count; ++i) {
        if (arr[i] == cur) {
            best = i;
            break;
        }
        if (std::abs(arr[i] - cur) < std::abs(arr[best] - cur))
            best = i;
    }
    int next = (best + (dir >= 0 ? 1 : -1) + count) % count;
    return arr[next];
}

int ReadInt(const char *key, int fallback)
{
    int val = fallback;
    if (PortSettingsGetInt(kSection, key, &val))
        return val;
    return fallback;
}

}  // namespace

extern "C" {

void PortGraphics_Load(void)
{
    if (g_loaded)
        return;
    g_loaded = true;

    g_gfx.preset = ClampInt(ReadInt("Preset", g_gfx.preset), 0, 4);
    g_gfx.displayMode = ClampInt(ReadInt("DisplayMode", getenv("GTASA_PORT_WINDOWED") ? 1 : 0), 0, 1);
    g_gfx.renderScalePct = ClampInt(ReadInt("RenderScalePct", g_gfx.renderScalePct), 50, 200);
    g_gfx.maxAnisotropy = ClampInt(ReadInt("MaxAnisotropy", g_gfx.maxAnisotropy), 1, 16);
    g_gfx.vsync = ReadInt("VSync", g_gfx.vsync) ? 1 : 0;
    g_gfx.lodScalePct = ClampInt(ReadInt("LodScalePct", g_gfx.lodScalePct), 100, 400);
    g_gfx.drawDistPct = ClampInt(ReadInt("DrawDistPct", g_gfx.drawDistPct), 100, 300);
    g_gfx.fovBoost = ClampInt(ReadInt("FovBoost", g_gfx.fovBoost), 0, 25);
    g_gfx.colorFilter = ClampInt(ReadInt("ColorFilter", g_gfx.colorFilter), 0, 2);
    g_gfx.heatHaze = ReadInt("HeatHaze", g_gfx.heatHaze) ? 1 : 0;
    g_gfx.speedBlur = ReadInt("SpeedBlur", g_gfx.speedBlur) ? 1 : 0;
    g_gfx.widescreenFix = ReadInt("WidescreenFix", g_gfx.widescreenFix) ? 1 : 0;
    g_gfx.hudScalePct = ClampInt(ReadInt("HudScalePct", g_gfx.hudScalePct), 0, 100);
    g_gfx.targetFps = ClampInt(ReadInt("TargetFps", g_gfx.targetFps), 0, 240);
    g_gfx.highFpsFix = ReadInt("HighFpsFix", g_gfx.highFpsFix) ? 1 : 0;
}

void PortGraphics_Save(void)
{
    PortSettingsSetInt(kSection, "Preset", g_gfx.preset);
    PortSettingsSetInt(kSection, "DisplayMode", g_gfx.displayMode);
    PortSettingsSetInt(kSection, "RenderScalePct", g_gfx.renderScalePct);
    PortSettingsSetInt(kSection, "MaxAnisotropy", g_gfx.maxAnisotropy);
    PortSettingsSetInt(kSection, "VSync", g_gfx.vsync);
    PortSettingsSetInt(kSection, "LodScalePct", g_gfx.lodScalePct);
    PortSettingsSetInt(kSection, "DrawDistPct", g_gfx.drawDistPct);
    PortSettingsSetInt(kSection, "FovBoost", g_gfx.fovBoost);
    PortSettingsSetInt(kSection, "ColorFilter", g_gfx.colorFilter);
    PortSettingsSetInt(kSection, "HeatHaze", g_gfx.heatHaze);
    PortSettingsSetInt(kSection, "SpeedBlur", g_gfx.speedBlur);
    PortSettingsSetInt(kSection, "WidescreenFix", g_gfx.widescreenFix);
    PortSettingsSetInt(kSection, "HudScalePct", g_gfx.hudScalePct);
    PortSettingsSetInt(kSection, "TargetFps", g_gfx.targetFps);
    PortSettingsSetInt(kSection, "HighFpsFix", g_gfx.highFpsFix);
}

PortGraphicsSettings *PortGraphics_Get(void)
{
    if (!g_loaded)
        PortGraphics_Load();
    return &g_gfx;
}

void PortGraphics_ApplyPreset(int preset)
{
    if (!g_loaded)
        PortGraphics_Load();
    g_gfx.preset = ClampInt(preset, 0, 4);
    switch (g_gfx.preset) {
    case PORT_GFX_PRESET_STANDARD:
        g_gfx.renderScalePct = 100;
        g_gfx.maxAnisotropy = 4;
        g_gfx.lodScalePct = 120;
        g_gfx.drawDistPct = 100;
        g_gfx.fovBoost = 0;
        g_gfx.heatHaze = 1;
        break;
    case PORT_GFX_PRESET_HIGH_FHD:
        g_gfx.renderScalePct = 100;
        g_gfx.maxAnisotropy = 16;
        g_gfx.lodScalePct = 150;
        g_gfx.drawDistPct = 150;
        g_gfx.fovBoost = 5;
        g_gfx.heatHaze = 1;
        break;
    case PORT_GFX_PRESET_ULTRA_4K:
        g_gfx.renderScalePct = 150;
        g_gfx.maxAnisotropy = 16;
        g_gfx.lodScalePct = 250;
        g_gfx.drawDistPct = 200;
        g_gfx.fovBoost = 10;
        g_gfx.heatHaze = 1;
        break;
    case PORT_GFX_PRESET_EXTREME_8K:
        g_gfx.renderScalePct = 200;
        g_gfx.maxAnisotropy = 16;
        g_gfx.lodScalePct = 400;
        g_gfx.drawDistPct = 300;
        g_gfx.fovBoost = 10;
        g_gfx.heatHaze = 1;
        break;
    default:
        break;
    }
    PortGraphics_Save();
}

int PortGraphics_GetMaxAnisotropy(void)
{
    if (!g_loaded) PortGraphics_Load();
    return g_gfx.maxAnisotropy;
}

int PortGraphics_GetVsync(void)
{
    if (!g_loaded) PortGraphics_Load();
    return g_gfx.vsync;
}

int PortGraphics_GetRenderScalePct(void)
{
    if (!g_loaded) PortGraphics_Load();
    return g_gfx.renderScalePct;
}

int PortGraphics_GetDisplayMode(void)
{
    if (!g_loaded) PortGraphics_Load();
    return g_gfx.displayMode;
}

float PortGraphics_GetFovBoost(void)
{
    if (!g_loaded) PortGraphics_Load();
    return (float)g_gfx.fovBoost;
}

float PortGraphics_GetDrawDistMultiplier(void)
{
    if (!g_loaded) PortGraphics_Load();
    return (float)g_gfx.drawDistPct / 100.0f;
}

float PortGraphics_GetHudScale(int screenW, int screenH)
{
    (void)screenW;
    if (screenH <= 0)
        return 1.0f;
    if (g_gfx.hudScalePct >= 50 && g_gfx.hudScalePct <= 100)
        return (float)g_gfx.hudScalePct / 100.0f;
    // Auto compact HD/4K/8K HUD scaling
    if (screenH >= 2800) return 0.66f;
    if (screenH >= 1400) return 0.76f;
    if (screenH >= 1000) return 0.86f;
    return 0.95f;
}

int PortGraphics_GetTargetFps(void)
{
    return g_gfx.targetFps;
}

int PortGraphics_GetHighFpsFix(void)
{
    return g_gfx.highFpsFix;
}

void PortGraphics_CyclePreset(int dir)
{
    if (!g_loaded) PortGraphics_Load();
    int next = (g_gfx.preset + (dir >= 0 ? 1 : -1) + 5) % 5;
    if (next == 0) next = (dir >= 0 ? 1 : 4);
    PortGraphics_ApplyPreset(next);
}

void PortGraphics_CycleDisplayMode(int dir)
{
    (void)dir;
    if (!g_loaded) PortGraphics_Load();
    g_gfx.displayMode = g_gfx.displayMode ? 0 : 1;
    PortGraphics_Save();
}

void PortGraphics_CycleRenderScale(int dir)
{
    if (!g_loaded) PortGraphics_Load();
    g_gfx.renderScalePct = CycleInArray(g_gfx.renderScalePct, kRenderScales, 6, dir);
    g_gfx.preset = PORT_GFX_PRESET_CUSTOM;
    PortGraphics_Save();
}

void PortGraphics_CycleAnisotropy(int dir)
{
    if (!g_loaded) PortGraphics_Load();
    g_gfx.maxAnisotropy = CycleInArray(g_gfx.maxAnisotropy, kAnisoLevels, 5, dir);
    g_gfx.preset = PORT_GFX_PRESET_CUSTOM;
    PortGraphics_Save();
}

void PortGraphics_CycleVsync(int dir)
{
    (void)dir;
    if (!g_loaded) PortGraphics_Load();
    g_gfx.vsync = g_gfx.vsync ? 0 : 1;
    PortGraphics_Save();
}

void PortGraphics_CycleLodScale(int dir)
{
    if (!g_loaded) PortGraphics_Load();
    g_gfx.lodScalePct = CycleInArray(g_gfx.lodScalePct, kLodLevels, 7, dir);
    g_gfx.preset = PORT_GFX_PRESET_CUSTOM;
    PortGraphics_Save();
}

void PortGraphics_CycleDrawDist(int dir)
{
    if (!g_loaded) PortGraphics_Load();
    g_gfx.drawDistPct = CycleInArray(g_gfx.drawDistPct, kDrawDistLevels, 6, dir);
    g_gfx.preset = PORT_GFX_PRESET_CUSTOM;
    PortGraphics_Save();
}

void PortGraphics_CycleFovBoost(int dir)
{
    if (!g_loaded) PortGraphics_Load();
    g_gfx.fovBoost = CycleInArray(g_gfx.fovBoost, kFovLevels, 6, dir);
    g_gfx.preset = PORT_GFX_PRESET_CUSTOM;
    PortGraphics_Save();
}

void PortGraphics_CycleColorFilter(int dir)
{
    if (!g_loaded) PortGraphics_Load();
    g_gfx.colorFilter = (g_gfx.colorFilter + (dir >= 0 ? 1 : -1) + 3) % 3;
    g_gfx.preset = PORT_GFX_PRESET_CUSTOM;
    PortGraphics_Save();
}

void PortGraphics_CycleHeatHaze(int dir)
{
    (void)dir;
    if (!g_loaded) PortGraphics_Load();
    g_gfx.heatHaze = g_gfx.heatHaze ? 0 : 1;
    g_gfx.preset = PORT_GFX_PRESET_CUSTOM;
    PortGraphics_Save();
}

void PortGraphics_CycleHudScale(int dir)
{
    static const int kHudScales[] = {0, 60, 70, 80, 90, 100};
    if (!g_loaded) PortGraphics_Load();
    g_gfx.hudScalePct = CycleInArray(g_gfx.hudScalePct, kHudScales, 6, dir);
    PortGraphics_Save();
}

void PortGraphics_CycleTargetFps(int dir)
{
    static const int kFpsCaps[] = {30, 60, 120, 144, 240, 0};
    if (!g_loaded) PortGraphics_Load();
    g_gfx.targetFps = CycleInArray(g_gfx.targetFps, kFpsCaps, 6, dir);
    PortGraphics_Save();
}

void PortGraphics_CycleHighFpsFix(int dir)
{
    (void)dir;
    if (!g_loaded) PortGraphics_Load();
    g_gfx.highFpsFix = g_gfx.highFpsFix ? 0 : 1;
    PortGraphics_Save();
}

const char *PortGraphics_FormatValue(int optionIdx, char *buf, int bufSize)
{
    if (!g_loaded) PortGraphics_Load();
    switch (optionIdx) {
    case 0: {
        static const char *kPresetNames[] = {"CUSTOM", "STANDARD", "HIGH 1080P", "ULTRA 4K", "EXTREME 8K"};
        std::snprintf(buf, (size_t)bufSize, "%s", kPresetNames[ClampInt(g_gfx.preset, 0, 4)]);
        break;
    }
    case 1:
        std::snprintf(buf, (size_t)bufSize, "%s", g_gfx.displayMode ? "WINDOWED" : "FULLSCREEN");
        break;
    case 2:
        std::snprintf(buf, (size_t)bufSize, "%d%%", g_gfx.renderScalePct);
        break;
    case 3:
        if (g_gfx.maxAnisotropy <= 1) std::snprintf(buf, (size_t)bufSize, "OFF");
        else std::snprintf(buf, (size_t)bufSize, "%dX", g_gfx.maxAnisotropy);
        break;
    case 4:
        std::snprintf(buf, (size_t)bufSize, "%s", g_gfx.vsync ? "ON" : "OFF");
        break;
    case 5:
        std::snprintf(buf, (size_t)bufSize, "%.2fX", g_gfx.lodScalePct / 100.0f);
        break;
    case 6:
        std::snprintf(buf, (size_t)bufSize, "%.2fX", g_gfx.drawDistPct / 100.0f);
        break;
    case 7:
        std::snprintf(buf, (size_t)bufSize, "+%d DEG", g_gfx.fovBoost);
        break;
    case 8: {
        static const char *kFilters[] = {"PC", "PS2", "OFF"};
        std::snprintf(buf, (size_t)bufSize, "%s", kFilters[ClampInt(g_gfx.colorFilter, 0, 2)]);
        break;
    }
    case 9:
        std::snprintf(buf, (size_t)bufSize, "%s", g_gfx.heatHaze ? "ON" : "OFF");
        break;
    case 10:
        if (g_gfx.hudScalePct == 0) std::snprintf(buf, (size_t)bufSize, "AUTO");
        else std::snprintf(buf, (size_t)bufSize, "%d%%", g_gfx.hudScalePct);
        break;
    case 11:
        if (g_gfx.targetFps <= 0) std::snprintf(buf, (size_t)bufSize, "UNLIMITED");
        else std::snprintf(buf, (size_t)bufSize, "%d FPS", g_gfx.targetFps);
        break;
    case 12:
        std::snprintf(buf, (size_t)bufSize, "%s", g_gfx.highFpsFix ? "ON" : "OFF");
        break;
    default:
        buf[0] = '\0';
        break;
    }
    return buf;
}

}  // extern "C"

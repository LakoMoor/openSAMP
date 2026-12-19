#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Graphics presets
#define PORT_GFX_PRESET_CUSTOM   0
#define PORT_GFX_PRESET_STANDARD 1
#define PORT_GFX_PRESET_HIGH_FHD 2
#define PORT_GFX_PRESET_ULTRA_4K 3
#define PORT_GFX_PRESET_EXTREME_8K 4

// Color filter modes
#define PORT_GFX_FILTER_PC   0
#define PORT_GFX_FILTER_PS2  1
#define PORT_GFX_FILTER_OFF  2

// Display modes
#define PORT_GFX_DISPLAY_FULLSCREEN 0
#define PORT_GFX_DISPLAY_WINDOWED   1

typedef struct PortGraphicsSettings {
    int preset;             // PORT_GFX_PRESET_*
    int displayMode;        // 0 = Fullscreen, 1 = Windowed
    int renderScalePct;     // 50, 75, 100, 125, 150, 200
    int maxAnisotropy;      // 1, 2, 4, 8, 16
    int vsync;              // 0 = Off, 1 = On
    int lodScalePct;        // 100 .. 400 (1.0x .. 4.0x)
    int drawDistPct;        // 100 .. 300 (1.0x .. 3.0x)
    int fovBoost;           // 0 .. 25 degrees
    int colorFilter;        // PORT_GFX_FILTER_*
    int heatHaze;           // 0 = Off, 1 = On
    int speedBlur;          // 0 = Off, 1 = On
    int widescreenFix;      // 0 = Off, 1 = Hor+ Widescreen Fix
    int hudScalePct;        // 0 = Auto (HD/4K/8K compact), or 60..100
    int targetFps;          // 0 = Unlimited, 30, 60, 120, 144, 240
    int highFpsFix;         // 0 = Off, 1 = On (fixes >30 FPS swimming/scripts/effects)
} PortGraphicsSettings;

// Load from settings.ini [Graphics] section (safe to call multiple times).
void PortGraphics_Load(void);

// Save current settings to settings.ini [Graphics] section.
void PortGraphics_Save(void);

// Access live settings struct.
PortGraphicsSettings *PortGraphics_Get(void);

// Apply a preset (Standard / High 1080p / Ultra 4K / Extreme 8K) and save.
void PortGraphics_ApplyPreset(int preset);

// Apply live engine parameters (LOD scale, PostFX, etc.) each frame.
void PortGraphics_ApplyPerFrame(void);

// Fast accessors for Metal renderer & window layer.
int PortGraphics_GetMaxAnisotropy(void);
int PortGraphics_GetVsync(void);
int PortGraphics_GetRenderScalePct(void);
int PortGraphics_GetDisplayMode(void);
float PortGraphics_GetFovBoost(void);
float PortGraphics_GetDrawDistMultiplier(void);
float PortGraphics_GetHudScale(int screenW, int screenH);
int PortGraphics_GetTargetFps(void);
int PortGraphics_GetHighFpsFix(void);

// Cycle helpers for native GTA:SA FrontEnd menu options.
void PortGraphics_CyclePreset(int dir);
void PortGraphics_CycleDisplayMode(int dir);
void PortGraphics_CycleRenderScale(int dir);
void PortGraphics_CycleAnisotropy(int dir);
void PortGraphics_CycleVsync(int dir);
void PortGraphics_CycleLodScale(int dir);
void PortGraphics_CycleDrawDist(int dir);
void PortGraphics_CycleFovBoost(int dir);
void PortGraphics_CycleColorFilter(int dir);
void PortGraphics_CycleHeatHaze(int dir);
void PortGraphics_CycleHudScale(int dir);
void PortGraphics_CycleTargetFps(int dir);
void PortGraphics_CycleHighFpsFix(int dir);

// Format human-readable value string for a given option index (0..9).
const char *PortGraphics_FormatValue(int optionIdx, char *buf, int bufSize);

#ifdef __cplusplus
}
#endif

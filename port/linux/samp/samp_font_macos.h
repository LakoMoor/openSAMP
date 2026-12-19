#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Alignment constants for SampFont_DrawText
#define SAMP_FONT_ALIGN_LEFT   0
#define SAMP_FONT_ALIGN_CENTER 1
#define SAMP_FONT_ALIGN_RIGHT  2

// Draw crisp TrueType UTF-8 text (supporting SA-MP {RRGGBB} inline color tags,
// Cyrillic/Russian, and black outline + drop shadow) using a cached RenderWare texture.
// defaultRgba is 0xRRGGBBAA. Returns rendered height in pixels.
float SampFont_DrawText(float x, float y, float fontSizePx, const char *utf8Text,
                        uint32_t defaultRgba, int align, float maxWidthPx);

struct RwTexture;

// Renders multiline UTF-8 text (supporting {RRGGBB} tags, background color, alignment, bold, custom font)
// into a newly allocated RenderWare RwTexture (widthPx x heightPx).
// fontColorArgb and backColorArgb are SA-MP 0xAARRGGBB colors.
// Caller owns the returned RwTexture* (must call RwTextureDestroy when done).
struct RwTexture *SampFont_CreateMaterialTextTexture(int widthPx, int heightPx,
                                                     const char *fontName, int fontSizePx,
                                                     bool bold, uint32_t fontColorArgb,
                                                     uint32_t backColorArgb, int align,
                                                     const char *utf8Text);

// Release all cached RenderWare textures (call before RwEngineClose).
void SampFont_Shutdown(void);

// Captures the active macOS game window to a PNG file asynchronously (for SA-MP F8).
bool SampMacOS_SaveWindowScreenshot(const char *pngPath);

#ifdef __cplusplus
}
#endif

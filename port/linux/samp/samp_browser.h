#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initialize/load favorites from <userDir>/samp_favorites.ini
void SampBrowser_Init(void);
void SampBrowser_Shutdown(void);

// Open or close the in-game SA-MP 0.3.7 Server Browser overlay.
void SampBrowser_SetOpen(bool open);
bool SampBrowser_IsOpen(void);

// Tick non-blocking UDP SAMP Query ('i' / 'p') sockets.
void SampBrowser_Tick(void);

// Render the SA-MP Server Browser overlay (called in Render2dStuffAfterFade / menu).
void SampBrowser_Render2D(void);

// Input handlers (returns true if consumed).
bool SampBrowser_HandleKeyEvent(int sdlSym, int sdlMod, bool down, bool repeat);
bool SampBrowser_HandleTextInput(const char *utf8Text);
bool SampBrowser_HandleMouseButton(int button, bool down, int x, int y, int clicks);
bool SampBrowser_HandleMouseWheel(int deltaY);
bool SampBrowser_WantsTextInput(void);
bool SampBrowser_WantsCursor(void);

#ifdef __cplusplus
}
#endif

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Handle an SDL keyboard event; returns 1 if consumed by the native DebugMenu.
int DebugMenu_HandleKey(int sdlSym, int sdlMod, int down);

// Returns 1 while the native DebugMenu is open.
int DebugMenu_IsOpen(void);

// Per-frame logic & native 2D RenderWare rendering (call in Render2dStuffAfterFade).
void DebugMenu_Render(void);

// Cleanup on shutdown.
void DebugMenu_Shutdown(void);

#ifdef __cplusplus
}
#endif

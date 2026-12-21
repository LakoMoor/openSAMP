#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Parse --samp / --samp-host / --samp-port / --samp-name / --samp-password
// (and SAMP_HOST / SAMP_PORT / SAMP_NAME / SAMP_PASSWORD env vars).
// Strips recognized SA-MP arguments from argv.
void Samp_ParseArgs(int *argc, char **argv);

// Returns true when launched in SA-MP 0.3.7 multiplayer mode.
bool Samp_IsEnabled(void);

// Returns true when original GTA:SA Living World (NPCs, traffic, parked cars, trains, planes)
// is active inside an openSAMP Sandbox session. Always false on standard SA-MP servers.
bool Samp_IsLivingWorldEnabled(void);

// Called once right after InitialiseGame() when entering GS_PLAYING_GAME.
void Samp_OnGameInit(void);

// Called every frame after CGame::Process() inside Idle().
void Samp_Tick(void);

// Called every frame before RwCameraBeginUpdate(Scene.camera) to bake Font 5 3D model preview textures.
void Samp_PreRender(void);

// Called every frame inside Render2dStuffAfterFade() before RenderFontBuffer().
void Samp_Render2D(void);

// Called on clean exit to disconnect from server and free RakNet client.
void Samp_Shutdown(void);

// Called from SDL2 event loop (window_sdl2.cpp).
// Returns true if SA-MP consumed the event (do not forward to GTA).
bool Samp_HandleKeyEvent(int sdlSym, int sdlScancode, int sdlMod, bool down, bool repeat);
bool Samp_HandleTextInput(const char *utf8Text);
bool Samp_HandleMouseButton(int button, bool down, int x, int y, int clicks);
bool Samp_HandleMouseWheel(int deltaY);

// True when SA-MP wants SDL text input enabled (chat input or dialog input).
bool Samp_WantsTextInput(void);

// True when SA-MP wants the mouse cursor unlocked (dialog / scoreboard / chat).
bool Samp_WantsCursor(void);

// Debug info & control API for Dear ImGui in-game debug menu.
typedef struct SampDebugInfo {
    bool enabled;
    bool connected;
    bool spawned;
    bool showTimestamp;
    bool showVehicleDl;
    uint16_t localPlayerId;
    uint16_t port;
    char host[128];
    char nickname[32];
    char hostname[256];
    int playerCount;
    int remotePedCount;
    int vehicleCount;
    int objectCount;
    int textDrawCount;
    int labelCount;
    char netStats[1024];
} SampDebugInfo;

bool Samp_GetDebugInfo(SampDebugInfo *out);
void Samp_ConnectTo(const char *host, uint16_t port, const char *nickname, const char *password);
void Samp_Disconnect(void);
void Samp_SendChatOrCommand(const char *utf8Text);

// Thread-safe browser / external bridge (processed on the game thread each tick).
void Samp_ProcessPendingCommands(bool inFrontend);
void Samp_WebConnect(const char *host, int port, const char *nickname, const char *password);
void Samp_WebDisconnect(void);
void Samp_WebSendChat(const char *utf8Text);
void Samp_WebInjectText(const char *utf8Text);
void Samp_WebSetInputPaused(int paused);
void Samp_WebSetAudioVolume(int sfxPct, int musicPct);
void Samp_WebToggleGtaMenu(void);

// Called from CWeapon::ProcessLineOfSight when the local player fires a shot.
void Samp_OnLocalWeaponShot(int weaponType, const float origin[3], const float hitPos[3],
                            void *hitEntity, int bodyPart);

// Called from CRadar::DrawRadarGangOverlay to render SA-MP server gang zones.
void Samp_RenderGangZonesOnRadar(bool bFullMap);

// Called from CAutomobile::ProcessEntityCollision when RPC 167 (DisableRemoteVehicleCollisions) is active.
bool Samp_ShouldIgnoreVehicleCollision(void *vehA, void *vehB);

#ifdef __cplusplus
}
#endif

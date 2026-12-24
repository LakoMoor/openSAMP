#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Role constants: 0 = disabled, 1 = host (runs main.scm), 2 = guest (open world synced to host)
bool Coop_IsEnabled(void);
bool Coop_IsHost(void);
bool Coop_IsGuest(void);

void Coop_Tick(void);
void Coop_Render2D(void);
void Coop_OnLocalWeaponShot(int weaponType, const float origin[3], const float hitPos[3], void *hitEntity);
void Coop_OnHostText(int kind, const char *text, unsigned int duration, int style);
void Coop_OnExplosion(int type, float x, float y, float z);

// Web / JS bridge (exported to Emscripten Module)
void Coop_WebConfigure(int role, const char *room, const char *name, int skin);
void Coop_WebPushPeerState(int peerId, const char *name, int skin,
                           float x, float y, float z, float heading,
                           float vx, float vy, float vz,
                           float hp, float arm, int weapon, int interior,
                           int vehModel, int seat, int flags);
void Coop_WebRemovePeer(int peerId);
void Coop_WebPushWorldState(int hour, int minute, int weather, int interior,
                            int wanted, int onMission,
                            float hostX, float hostY, float hostZ);
void Coop_WebPushMissionPed(int netId, int model, float x, float y, float z,
                            float heading, float hp, int weapon, int active);
void Coop_WebPushMissionVeh(int netId, int model, float x, float y, float z,
                            float heading, float hp, int color1, int color2, int active);
void Coop_WebPushBlip(int idx, float x, float y, float z, int color, int active);
void Coop_WebPushRemoteShot(int fromPeer, int weapon,
                            float ox, float oy, float oz,
                            float hx, float hy, float hz);
void Coop_WebApplyPedDamage(int netId, float dmg, int weapon);
void Coop_WebTeleportToHost(void);
void Coop_WebPushChat(const char *sender, const char *text);

// Extended sa-coop story parity exports
void Coop_WebPushText(int kind, const char *text, int duration, int style);
void Coop_WebPushCheckpoint(int idx, int type, float x, float y, float z,
                            float dx, float dy, float dz, float size,
                            int r, int g, int b, int active);
void Coop_WebPushMissionWeapon(int weapon, int ammo);
void Coop_WebPushMissionReward(int deltaMoney);
void Coop_WebPushExplosion(int type, float x, float y, float z);
void Coop_WebPushMissionObj(int netId, int model, float x, float y, float z,
                            float heading, int active);
void Coop_WebPushWaypoint(float x, float y, float z, int active);
void Coop_WebSpawnCompanionVeh(int model);
void Coop_WebSummonGuests(void);
void Coop_WebBoardHostVehicle(void);
void Coop_WebPlayEmote(int emoteId);
void Coop_WebPushPeerEmote(int peerId, int emoteId);

#ifdef __cplusplus
}
#endif

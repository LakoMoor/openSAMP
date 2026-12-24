// openSAMP Story Co-op Engine (Host-Authoritative 2-4 Player Story Campaign Co-op)
// Host runs original GTA:SA main.scm with IndexedDB saves; Guests join via /coop-ws
// and sync players, vehicles, mission enemies (damage propagates back to Host's main.scm!),
// mission vehicles, radar blips, weather/time/interior/wanted, shots, and chat.

#include "coop_client.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <pthread.h>
#include <string>
#include <time.h>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define COOP_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define COOP_EXPORT
#endif

// sa_modern headers
#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/Game.h"
#include "Core/Pad.h"
#include "Core/Pools.h"
#include "Core/Timer.h"
#include "Core/Wanted.h"
#include "Core/World.h"
#include "Control/carctrl.h"
#include "Control/script.h"
#include "FrontEnd/Radar.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Peds/CivilianPed.h"
#include "Peds/copped.h"
#include "Peds/Ped.h"
#include "Peds/PedIntelligence.h"
#include "Peds/PlayerPed.h"
#include "Renderer/Sprite.h"
#include "Renderer/Streaming.h"
#include "Renderer/font.h"
#include "Renderer/sprite2d.h"
#include "Renderer/weather.h"
#include "Task/TaskCar.h"
#include "Task/TaskCarAccessories.h"
#include "Vehicles/Automobile.h"
#include "Vehicles/Bike.h"
#include "Vehicles/Boat.h"
#include "Vehicles/Heli.h"
#include "Vehicles/Planes.h"
#include "Vehicles/Vehicle.h"
#include "Weapons/Weapon.h"
#include "skeleton/skeleton.h"

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

inline bool IsValidCoord(float x, float y, float z)
{
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
           std::fabs(x) < 16000.0f && std::fabs(y) < 16000.0f &&
           z > -500.0f && z < 10000.0f;
}

inline uint32_t NowMs()
{
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000ull + (uint64_t)ts.tv_nsec / 1000000ull);
}

bool IsPedLive(CPed *p)
{
    if (!p || !CPools::ms_pPedPool) return false;
    return CPools::ms_pPedPool->IsValidPtr(p);
}

bool IsVehicleLive(CVehicle *v)
{
    if (!v || !CPools::ms_pVehiclePool) return false;
    return CPools::ms_pVehiclePool->IsValidPtr(v);
}

bool EnsureModelLoaded(int modelId)
{
    if (modelId < 0 || modelId >= 20000) return false;
    if (!CModelInfo::GetModelInfo(modelId)) return false;
    if (CStreaming::HasModelLoaded(modelId)) return true;
    CStreaming::RequestModel(modelId, STRFLAG_PRIORITY_LOAD);
    CStreaming::LoadAllRequestedModels(false);
    return CStreaming::HasModelLoaded(modelId);
}

CVehicle *SpawnCoopVehicle(int modelId, const CVector &pos, float headingRad, int color1, int color2)
{
    if (modelId < 400 || modelId > 611) return nullptr;
    if (!EnsureModelLoaded(modelId)) return nullptr;
    CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
    if (!mi || mi->GetModelType() != MI_TYPE_VEHICLE) return nullptr;

    CVehicle *v = CCarCtrl::GetNewVehicleDependingOnCarModel(modelId, MISSION_VEHICLE);
    if (!v) return nullptr;
    v->SetPosition(pos);
    v->SetHeading(headingRad);
    v->SetStatus(STATUS_PHYSICS);
    v->SetCarDoorLocks(CARLOCK_UNLOCKED);
    if (color1 >= 0) v->m_colour1 = (uint8)color1;
    if (color2 >= 0) v->m_colour2 = (uint8)color2;
    CWorld::Add(v);
    return v;
}

CPed *SpawnCoopPed(int modelId, const CVector &pos, float headingRad)
{
    if (modelId < 0 || modelId > 311 || modelId == 74) modelId = 270; // Sweet fallback
    if (!EnsureModelLoaded(modelId)) {
        modelId = 270;
        if (!EnsureModelLoaded(modelId)) return nullptr;
    }
    CCivilianPed *ped = new CCivilianPed(PEDTYPE_CIVMALE, (UInt32)modelId);
    if (!ped) return nullptr;
    ped->SetPosition(pos);
    ped->SetHeading(headingRad);
    ped->m_fCurrentHeading = headingRad;
    ped->m_fDesiredHeading = headingRad;
    ped->SetCharCreatedBy(MISSION_CHAR);
    ped->SetAreaCode(CGame::currArea);
    CWorld::Add(ped);
    return ped;
}

void EmitCoopJsonToJs(const std::string &json)
{
#ifdef __EMSCRIPTEN__
    char *dup = strdup(json.c_str());
    if (!dup) return;
    MAIN_THREAD_ASYNC_EM_ASM({
        var p = $0;
        if (!p) return;
        var s = UTF8ToString(p);
        _free(p);
        if (typeof window.__coopSendJson === 'function') {
            window.__coopSendJson(s);
        }
    }, dup);
#else
    (void)json;
#endif
}

struct CoopPeer {
    int peerId = 0;
    std::string name;
    int skin = 270;
    float pos[3] = {};
    float vel[3] = {};
    float heading = 0.0f;
    float hp = 100.0f;
    float armour = 0.0f;
    int weapon = 0;
    int interior = 0;
    int vehModel = 0;
    int seat = 0;
    int flags = 0;
    uint32_t lastUpdateMs = 0;
    CPed *ped = nullptr;
    CVehicle *veh = nullptr;
    int spawnedVehModel = 0;
    int32 radarBlip = 0;
    bool dirty = false;
};

struct CoopMissionPed {
    int netId = 0;
    int model = 0;
    float pos[3] = {};
    float heading = 0.0f;
    float hp = 100.0f;
    int weapon = 0;
    bool active = false;
    CPed *ped = nullptr;
    bool dirty = false;
};

struct CoopMissionVeh {
    int netId = 0;
    int model = 0;
    float pos[3] = {};
    float heading = 0.0f;
    float hp = 1000.0f;
    int color1 = 0;
    int color2 = 0;
    bool active = false;
    CVehicle *veh = nullptr;
    bool dirty = false;
};

struct CoopMissionBlip {
    float pos[3] = {};
    int color = 0;
    bool active = false;
    int32 blipHandle = 0;
    bool dirty = false;
};

struct CoopPendingShot {
    int fromPeer = 0;
    int weapon = 0;
    float origin[3] = {};
    float hit[3] = {};
};

struct CoopPendingDmg {
    int netId = 0;
    float dmg = 0.0f;
    int weapon = 0;
};

struct CoopChatMsg {
    std::string sender;
    std::string text;
    uint32_t expireMs = 0;
};

struct CoopWorldState {
    bool valid = false;
    bool dirty = false;
    int hour = 12;
    int minute = 0;
    int weather = 0;
    int interior = 0;
    int wanted = 0;
    int onMission = 0;
    float hostPos[3] = {};
};

struct CoopRuntime {
    pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    int role = 0; // 0=off, 1=host, 2=guest
    std::string room;
    std::string localName;
    int localSkin = 270;
    bool guestInitialSetupDone = false;
    bool teleportToHostPending = false;

    uint32_t lastPlayerSendMs = 0;
    uint32_t lastWorldSendMs = 0;

    CoopWorldState world;
    std::map<int, CoopPeer> peers;
    std::vector<CoopPeer> inboxPeers;
    std::vector<int> pendingRemovals;
    std::map<int, CoopMissionPed> missionPeds;
    std::vector<CoopMissionPed> inboxMissionPeds;
    std::map<int, CoopMissionVeh> missionVehs;
    std::vector<CoopMissionVeh> inboxMissionVehs;
    std::map<int, CoopMissionBlip> missionBlips;
    std::vector<std::pair<int, CoopMissionBlip>> inboxBlips;
    std::vector<CoopPendingShot> pendingShots;
    std::vector<CoopPendingDmg> pendingDmgs;
    std::deque<CoopChatMsg> chat;
};

CoopRuntime g_coop;

void CleanupPeerEntities(CoopPeer &p)
{
    if (p.radarBlip != 0) {
        CRadar::ClearBlip(p.radarBlip);
        p.radarBlip = 0;
    }
    if (p.ped) {
        if (IsPedLive(p.ped)) {
            CWorld::Remove(p.ped);
            delete p.ped;
        }
        p.ped = nullptr;
    }
    if (p.veh) {
        if (IsVehicleLive(p.veh)) {
            CWorld::Remove(p.veh);
            delete p.veh;
        }
        p.veh = nullptr;
    }
    p.spawnedVehModel = 0;
}

void TeleportLocalTo(float x, float y, float z, int interior)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped || !IsPedLive(ped)) return;
    if (!IsValidCoord(x, y, z)) return;
    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle && IsVehicleLive(ped->m_pMyVehicle)) {
        CTaskSimpleCarSetPedOut outTask(ped->m_pMyVehicle, 0, false);
        outTask.SetIsWarpingPedOutOfCar();
        outTask.ProcessPed(ped);
    }
    CGame::currArea = (uint8)interior;
    ped->SetAreaCode((uint8)interior);
    CStreaming::RemoveBuildingsNotInArea(interior);
    CVector dst(x + 1.8f, y + 1.2f, z + 0.5f);
    CStreaming::StreamZoneModels(dst);
    CStreaming::LoadScene(dst);
    ped->Teleport(dst, false);
    ped->SetMoveSpeed(0.0f, 0.0f, 0.0f);
    TheCamera.RestoreWithJumpCut();
}

void ApplyGuestSkinIfNeeded(CPlayerPed *ped)
{
    if (g_coop.role != 2 || g_coop.guestInitialSetupDone || !ped) return;
    g_coop.guestInitialSetupDone = true;
    int sk = g_coop.localSkin;
    if (sk > 0 && sk <= 311 && sk != 74 && EnsureModelLoaded(sk)) {
        ped->SetModelIndex(sk);
    }
    // Give partner starter gear for story missions
    if (EnsureModelLoaded(346)) { // Colt 45
        ped->GiveWeapon(WEAPONTYPE_PISTOL, 120, true);
    }
    if (EnsureModelLoaded(353)) { // MP5
        ped->GiveWeapon(WEAPONTYPE_MP5, 180, true);
    }
    ped->m_nHealth = 100.0f;
    ped->m_nArmour = 50.0f;
}

void UpdateHostBroadcast(CPlayerPed *ped, uint32_t now)
{
    if (now - g_coop.lastWorldSendMs < 120u) return; // ~8 Hz world & mission entity sync
    g_coop.lastWorldSendMs = now;

    CVector hp = ped->GetPosition();
    int onMission = (CTheScripts::OnAMissionFlag != 0 &&
                     CTheScripts::OnAMissionFlag < SIZE_SCRIPT_SPACE &&
                     CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag] != 0) ? 1 : 0;
    int wanted = ped->GetPlayerWanted() ? (int)ped->GetWantedLevel() : 0;

    char buf[4096];
    int pos = std::snprintf(
        buf, sizeof(buf),
        "{\"t\":\"world\",\"h\":%d,\"m\":%d,\"w\":%d,\"i\":%d,\"wl\":%d,\"om\":%d,"
        "\"hx\":%.2f,\"hy\":%.2f,\"hz\":%.2f",
        (int)CClock::GetGameClockHours(), (int)CClock::GetGameClockMinutes(),
        (int)CWeather::OldWeatherType, (int)CGame::currArea, wanted, onMission,
        hp.x, hp.y, hp.z);

    // Nearest 16 mission peds (MISSION_CHAR)
    pos += std::snprintf(buf + pos, sizeof(buf) - (size_t)pos, ",\"mp\":[");
    CPedPool &ppool = CPools::GetPedPool();
    int mpCount = 0;
    for (int32 i = 0; i < ppool.GetSize() && mpCount < 16 && pos < (int)sizeof(buf) - 240; ++i) {
        CPed *p = ppool.GetSlot(i);
        if (!p || p == ped) continue;
        if (p->GetCharCreatedBy() != MISSION_CHAR) continue;
        // Skip our own synced guest peer peds
        bool isPeer = false;
        for (const auto &kv : g_coop.peers) {
            if (kv.second.ped == p) { isPeer = true; break; }
        }
        if (isPeer) continue;
        CVector pp = p->GetPosition();
        if ((pp - hp).MagnitudeSqr() > 260.0f * 260.0f) continue;
        int wType = (p->m_nCurrentWeapon >= 0 && p->m_nCurrentWeapon < NUM_WEAPON_SLOTS)
            ? (int)p->m_WeaponSlots[p->m_nCurrentWeapon].m_eWeaponType : 0;
        pos += std::snprintf(
            buf + pos, sizeof(buf) - (size_t)pos,
            "%s[%d,%d,%.2f,%.2f,%.2f,%.1f,%.1f,%d]",
            mpCount ? "," : "", (int)i, (int)p->GetModelIndex(),
            pp.x, pp.y, pp.z, p->m_fCurrentHeading * kRadToDeg,
            std::max(0.0f, p->m_nHealth), wType);
        ++mpCount;
    }

    // Nearest 10 mission vehicles (MISSION_VEHICLE)
    pos += std::snprintf(buf + pos, sizeof(buf) - (size_t)pos, "],\"mv\":[");
    CVehiclePool &vpool = CPools::GetVehiclePool();
    int mvCount = 0;
    for (int32 i = 0; i < vpool.GetSize() && mvCount < 10 && pos < (int)sizeof(buf) - 200; ++i) {
        CVehicle *v = vpool.GetSlot(i);
        if (!v) continue;
        if (v->GetVehicleCreatedBy() != MISSION_VEHICLE) continue;
        bool isPeerV = false;
        for (const auto &kv : g_coop.peers) {
            if (kv.second.veh == v) { isPeerV = true; break; }
        }
        if (isPeerV) continue;
        CVector vp = v->GetPosition();
        if ((vp - hp).MagnitudeSqr() > 280.0f * 280.0f) continue;
        pos += std::snprintf(
            buf + pos, sizeof(buf) - (size_t)pos,
            "%s[%d,%d,%.2f,%.2f,%.2f,%.1f,%.0f,%d,%d]",
            mvCount ? "," : "", (int)i, (int)v->GetModelIndex(),
            vp.x, vp.y, vp.z, v->GetHeading() * kRadToDeg,
            std::max(0.0f, v->m_nHealth), (int)v->m_colour1, (int)v->m_colour2);
        ++mvCount;
    }

    // Active mission radar blips (up to 6)
    pos += std::snprintf(buf + pos, sizeof(buf) - (size_t)pos, "],\"bl\":[");
    int blCount = 0;
    for (int i = 0; i < NUM_RADAR_TRACES && blCount < 6 && pos < (int)sizeof(buf) - 100; ++i) {
        const sRadarTrace &tr = CRadar::ms_RadarTrace[i];
        if (tr.BlipType == BLIPTYPE_UNUSED || tr.nBlipDisplayFlag == BLIPDISPLAY_NEITHER) continue;
        if (tr.BlipType != BLIPTYPE_COORDS && tr.BlipType != BLIPTYPE_CHAR && tr.BlipType != BLIPTYPE_CAR)
            continue;
        CVector bp = tr.position;
        if (bp.x == 0.0f && bp.y == 0.0f && bp.z == 0.0f) continue;
        pos += std::snprintf(
            buf + pos, sizeof(buf) - (size_t)pos,
            "%s[%.1f,%.1f,%.1f,%u]",
            blCount ? "," : "", bp.x, bp.y, bp.z, (unsigned int)tr.nColour);
        ++blCount;
    }
    std::snprintf(buf + pos, sizeof(buf) - (size_t)pos, "]}");
    EmitCoopJsonToJs(buf);
}

void UpdateLocalPlayerBroadcast(CPlayerPed *ped, uint32_t now)
{
    if (now - g_coop.lastPlayerSendMs < 50u) return; // 20 Hz player sync
    g_coop.lastPlayerSendMs = now;

    CVector p = ped->GetPosition();
    CVector v = ped->GetMoveSpeed();
    float hdg = ped->m_fCurrentHeading * kRadToDeg;
    int vehModel = 0;
    int seat = 0;
    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle && IsVehicleLive(ped->m_pMyVehicle)) {
        CVehicle *veh = ped->m_pMyVehicle;
        vehModel = (int)veh->GetModelIndex();
        p = veh->GetPosition();
        v = veh->GetMoveSpeed();
        hdg = veh->GetHeading() * kRadToDeg;
        if (veh->pDriver == ped) seat = 0;
        else seat = 1;
    }
    int wType = (ped->m_nCurrentWeapon >= 0 && ped->m_nCurrentWeapon < NUM_WEAPON_SLOTS)
        ? (int)ped->m_WeaponSlots[ped->m_nCurrentWeapon].m_eWeaponType : 0;
    int flags = 0;
    if (ped->m_nPedFlags.bIsDucking) flags |= 1;
    if (v.Magnitude2D() > 0.08f) flags |= 2;

    char buf[512];
    std::snprintf(
        buf, sizeof(buf),
        "{\"t\":\"state\",\"sk\":%d,\"x\":%.2f,\"y\":%.2f,\"z\":%.2f,\"hdg\":%.1f,"
        "\"vx\":%.3f,\"vy\":%.3f,\"vz\":%.3f,\"hp\":%.1f,\"ar\":%.1f,"
        "\"w\":%d,\"i\":%d,\"vm\":%d,\"st\":%d,\"fl\":%d}",
        g_coop.role == 1 ? 0 : g_coop.localSkin,
        p.x, p.y, p.z, hdg, v.x, v.y, v.z,
        std::max(0.0f, ped->m_nHealth), std::max(0.0f, ped->m_nArmour),
        wType, (int)CGame::currArea, vehModel, seat, flags);
    EmitCoopJsonToJs(buf);
}

void ProcessIncomingUpdates(CPlayerPed *localPed)
{
    std::vector<CoopPeer> inPeers;
    std::vector<CoopMissionPed> inPeds;
    std::vector<CoopMissionVeh> inVehs;
    std::vector<std::pair<int, CoopMissionBlip>> inBlips;
    std::vector<int> removals;
    std::vector<CoopPendingShot> shots;
    std::vector<CoopPendingDmg> dmgs;
    bool doTeleportHost = false;

    pthread_mutex_lock(&g_coop.mu);
    inPeers.swap(g_coop.inboxPeers);
    inPeds.swap(g_coop.inboxMissionPeds);
    inVehs.swap(g_coop.inboxMissionVehs);
    inBlips.swap(g_coop.inboxBlips);
    removals.swap(g_coop.pendingRemovals);
    shots.swap(g_coop.pendingShots);
    dmgs.swap(g_coop.pendingDmgs);
    doTeleportHost = g_coop.teleportToHostPending;
    g_coop.teleportToHostPending = false;

    // 1. Apply world state on Guest
    if (g_coop.role == 2 && g_coop.world.valid && g_coop.world.dirty) {
        g_coop.world.dirty = false;
        CClock::SetGameClock((uint8)g_coop.world.hour, (uint8)g_coop.world.minute, 0);
        CWeather::ForceWeatherNow((int16)g_coop.world.weather);
        if (localPed && localPed->GetPlayerWanted()) {
            int curWl = (int)localPed->GetWantedLevel();
            if (curWl != g_coop.world.wanted) {
                localPed->CheatWantedLevel(g_coop.world.wanted);
            }
        }
        // Auto-follow host interior changes!
        if (localPed && (int)CGame::currArea != g_coop.world.interior &&
            IsValidCoord(g_coop.world.hostPos[0], g_coop.world.hostPos[1], g_coop.world.hostPos[2])) {
            doTeleportHost = true;
        }
    }
    float hostX = g_coop.world.hostPos[0];
    float hostY = g_coop.world.hostPos[1];
    float hostZ = g_coop.world.hostPos[2];
    int hostInt = g_coop.world.interior;
    bool hostValid = g_coop.world.valid;
    pthread_mutex_unlock(&g_coop.mu);

    if (doTeleportHost && hostValid && g_coop.role == 2) {
        TeleportLocalTo(hostX, hostY, hostZ, hostInt);
    }

    // 2. Apply queued peer/mission updates strictly on game thread (no std::map data races!)
    for (const auto &in : inPeers) {
        CoopPeer &p = g_coop.peers[in.peerId];
        p.peerId = in.peerId;
        if (!in.name.empty()) p.name = in.name;
        p.skin = in.skin;
        p.pos[0] = in.pos[0]; p.pos[1] = in.pos[1]; p.pos[2] = in.pos[2];
        p.vel[0] = in.vel[0]; p.vel[1] = in.vel[1]; p.vel[2] = in.vel[2];
        p.heading = in.heading;
        p.hp = in.hp;
        p.armour = in.armour;
        p.weapon = in.weapon;
        p.interior = in.interior;
        p.vehModel = in.vehModel;
        p.seat = in.seat;
        p.flags = in.flags;
        p.dirty = true;
    }
    for (const auto &in : inPeds) {
        CoopMissionPed &mp = g_coop.missionPeds[in.netId];
        mp.netId = in.netId;
        mp.model = in.model;
        mp.pos[0] = in.pos[0]; mp.pos[1] = in.pos[1]; mp.pos[2] = in.pos[2];
        mp.heading = in.heading;
        mp.hp = in.hp;
        mp.weapon = in.weapon;
        mp.active = in.active;
        mp.dirty = true;
    }
    for (const auto &in : inVehs) {
        CoopMissionVeh &mv = g_coop.missionVehs[in.netId];
        mv.netId = in.netId;
        mv.model = in.model;
        mv.pos[0] = in.pos[0]; mv.pos[1] = in.pos[1]; mv.pos[2] = in.pos[2];
        mv.heading = in.heading;
        mv.hp = in.hp;
        mv.color1 = in.color1;
        mv.color2 = in.color2;
        mv.active = in.active;
        mv.dirty = true;
    }
    for (const auto &kv : inBlips) {
        CoopMissionBlip &bl = g_coop.missionBlips[kv.first];
        bl.pos[0] = kv.second.pos[0]; bl.pos[1] = kv.second.pos[1]; bl.pos[2] = kv.second.pos[2];
        bl.color = kv.second.color;
        bl.active = kv.second.active;
        bl.dirty = true;
    }

    // 2b. Remove disconnected peers
    for (int pid : removals) {
        auto it = g_coop.peers.find(pid);
        if (it != g_coop.peers.end()) {
            CleanupPeerEntities(it->second);
            g_coop.peers.erase(it);
        }
    }

    // 3. Spawn & interpolate remote peers
    for (auto &kv : g_coop.peers) {
        CoopPeer &peer = kv.second;
        if (!IsValidCoord(peer.pos[0], peer.pos[1], peer.pos[2])) continue;
        CVector targetPos(peer.pos[0], peer.pos[1], peer.pos[2]);
        float targetHdg = peer.heading * kDegToRad;

        if (!peer.ped || !IsPedLive(peer.ped)) {
            int sk = (peer.skin == 0) ? 270 : peer.skin; // Sweet model for CJ/Host proxy (avoid player model 0 crash on CivPed)
            peer.ped = SpawnCoopPed(sk, targetPos, targetHdg);
            if (peer.ped) {
                peer.ped->m_nPhysicalFlags.bNotDamagedByBullets = 1;
                peer.ped->m_nPhysicalFlags.bNotDamagedByFlames = 1;
                peer.ped->m_nPhysicalFlags.bIgnoresExplosions = 1;
                peer.ped->m_nPhysicalFlags.bNotDamagedByCollisions = 1;
                peer.ped->m_nPhysicalFlags.bNotDamagedByMelee = 1;
                int32 pref = CPools::GetPedPool().GetIndex(peer.ped);
                peer.radarBlip = CRadar::SetEntityBlip(BLIPTYPE_CHAR, pref, 0, BLIPDISPLAY_BOTH, NULL);
                if (peer.radarBlip != 0) {
                    CRadar::ChangeBlipColour(peer.radarBlip, 0x34D399FFu); // Grove emerald friend blip
                    CRadar::ChangeBlipScale(peer.radarBlip, 2);
                }
            }
        }
        if (!peer.ped) continue;

        if (peer.vehModel >= 400 && peer.vehModel <= 611) {
            if (!peer.veh || !IsVehicleLive(peer.veh) || peer.spawnedVehModel != peer.vehModel) {
                if (peer.veh && IsVehicleLive(peer.veh)) {
                    CWorld::Remove(peer.veh);
                    delete peer.veh;
                }
                peer.veh = SpawnCoopVehicle(peer.vehModel, targetPos, targetHdg, -1, -1);
                peer.spawnedVehModel = peer.veh ? peer.vehModel : 0;
            }
            if (peer.veh) {
                CVector cur = peer.veh->GetPosition();
                CVector next = ((targetPos - cur).MagnitudeSqr() > 25.0f * 25.0f)
                    ? targetPos
                    : (cur + (targetPos - cur) * 0.35f);
                peer.veh->Teleport(next, false);
                peer.veh->SetHeading(targetHdg);
                peer.veh->SetMoveSpeed(peer.vel[0], peer.vel[1], peer.vel[2]);
                peer.ped->Teleport(next + CVector(0.0f, 0.0f, 0.4f), false);
            }
        } else {
            if (peer.veh && IsVehicleLive(peer.veh)) {
                CWorld::Remove(peer.veh);
                delete peer.veh;
                peer.veh = nullptr;
                peer.spawnedVehModel = 0;
            }
            CVector cur = peer.ped->GetPosition();
            CVector next = ((targetPos - cur).MagnitudeSqr() > 16.0f * 16.0f)
                ? targetPos
                : (cur + (targetPos - cur) * 0.35f);
            peer.ped->Teleport(next, false);
            peer.ped->SetHeading(targetHdg);
            peer.ped->m_fCurrentHeading = targetHdg;
            peer.ped->m_fDesiredHeading = targetHdg;
            peer.ped->SetMoveSpeed(peer.vel[0], peer.vel[1], peer.vel[2]);
            peer.ped->SetAreaCode((uint8)peer.interior);
        }
        peer.ped->m_nHealth = std::max(1.0f, peer.hp);
        if (peer.weapon > 0 && peer.weapon < 46) {
            int curW = (peer.ped->m_nCurrentWeapon >= 0 && peer.ped->m_nCurrentWeapon < NUM_WEAPON_SLOTS)
                ? (int)peer.ped->m_WeaponSlots[peer.ped->m_nCurrentWeapon].m_eWeaponType : 0;
            if (curW != peer.weapon) {
                peer.ped->GiveWeapon((eWeaponType)peer.weapon, 999, true);
                peer.ped->SetCurrentWeapon((eWeaponType)peer.weapon);
            }
        }
    }

    // 4. Guest: sync Host's mission peds, mission vehicles, and radar blips
    if (g_coop.role == 2) {
        for (auto &kv : g_coop.missionPeds) {
            CoopMissionPed &mp = kv.second;
            if (!mp.active) {
                if (mp.ped && IsPedLive(mp.ped)) {
                    CWorld::Remove(mp.ped);
                    delete mp.ped;
                }
                mp.ped = nullptr;
                continue;
            }
            if (!IsValidCoord(mp.pos[0], mp.pos[1], mp.pos[2])) continue;
            CVector targetPos(mp.pos[0], mp.pos[1], mp.pos[2]);
            float hdg = mp.heading * kDegToRad;
            if (!mp.ped || !IsPedLive(mp.ped)) {
                mp.ped = SpawnCoopPed(mp.model, targetPos, hdg);
            }
            if (mp.ped) {
                CVector cur = mp.ped->GetPosition();
                CVector next = ((targetPos - cur).MagnitudeSqr() > 16.0f * 16.0f)
                    ? targetPos : (cur + (targetPos - cur) * 0.3f);
                mp.ped->Teleport(next, false);
                mp.ped->SetHeading(hdg);
                mp.ped->m_nHealth = mp.hp;
                if (mp.weapon > 0 && mp.weapon < 46) {
                    int curW = (mp.ped->m_nCurrentWeapon >= 0 && mp.ped->m_nCurrentWeapon < NUM_WEAPON_SLOTS)
                        ? (int)mp.ped->m_WeaponSlots[mp.ped->m_nCurrentWeapon].m_eWeaponType : 0;
                    if (curW != mp.weapon) {
                        mp.ped->GiveWeapon((eWeaponType)mp.weapon, 999, true);
                        mp.ped->SetCurrentWeapon((eWeaponType)mp.weapon);
                    }
                }
            }
        }

        for (auto &kv : g_coop.missionVehs) {
            CoopMissionVeh &mv = kv.second;
            if (!mv.active) {
                if (mv.veh && IsVehicleLive(mv.veh)) {
                    CWorld::Remove(mv.veh);
                    delete mv.veh;
                }
                mv.veh = nullptr;
                continue;
            }
            if (!IsValidCoord(mv.pos[0], mv.pos[1], mv.pos[2])) continue;
            CVector targetPos(mv.pos[0], mv.pos[1], mv.pos[2]);
            float hdg = mv.heading * kDegToRad;
            if (!mv.veh || !IsVehicleLive(mv.veh)) {
                mv.veh = SpawnCoopVehicle(mv.model, targetPos, hdg, mv.color1, mv.color2);
            }
            if (mv.veh) {
                // Only snap if local player isn't driving it
                if (!localPed || !localPed->m_nPedFlags.bInVehicle || localPed->m_pMyVehicle != mv.veh) {
                    CVector cur = mv.veh->GetPosition();
                    CVector next = ((targetPos - cur).MagnitudeSqr() > 25.0f * 25.0f)
                        ? targetPos : (cur + (targetPos - cur) * 0.35f);
                    mv.veh->Teleport(next, false);
                    mv.veh->SetHeading(hdg);
                    mv.veh->m_nHealth = mv.hp;
                }
            }
        }

        for (auto &kv : g_coop.missionBlips) {
            CoopMissionBlip &bl = kv.second;
            if (!bl.dirty) continue;
            bl.dirty = false;
            if (bl.blipHandle != 0) {
                CRadar::ClearBlip(bl.blipHandle);
                bl.blipHandle = 0;
            }
            if (bl.active && IsValidCoord(bl.pos[0], bl.pos[1], bl.pos[2])) {
                bl.blipHandle = CRadar::SetCoordBlip(
                    BLIPTYPE_COORDS, CVector(bl.pos[0], bl.pos[1], bl.pos[2]),
                    (UInt32)(bl.color ? bl.color : 0xFFFF00FFu), BLIPDISPLAY_BOTH, NULL);
            }
        }
    }

    // 5. Host: apply real damage from Guest shots to Host's main.scm mission peds!
    if (g_coop.role == 1 && !dmgs.empty() && CPools::ms_pPedPool) {
        CPedPool &ppool = CPools::GetPedPool();
        for (const auto &d : dmgs) {
            if (d.netId < 0 || d.netId >= ppool.GetSize()) continue;
            CPed *target = ppool.GetSlot(d.netId);
            if (!target || target == localPed) continue;
            target->m_nHealth = std::max(0.0f, target->m_nHealth - d.dmg);
        }
    }

    // 6. Render remote shots (muzzle flash, tracers, sound)
    for (const auto &sh : shots) {
        auto it = g_coop.peers.find(sh.fromPeer);
        if (it == g_coop.peers.end() || !it->second.ped || !IsPedLive(it->second.ped)) continue;
        if (sh.weapon < 22 || sh.weapon > 38) continue;
        CWeapon w;
        w.Initialise((eWeaponType)sh.weapon, 999, it->second.ped);
        CVector orig(sh.origin[0], sh.origin[1], sh.origin[2]);
        CVector hit(sh.hit[0], sh.hit[1], sh.hit[2]);
        w.FireInstantHit(it->second.ped, &orig, &orig, nullptr, &hit, nullptr, false, true);
    }
}

} // namespace

bool Coop_IsEnabled(void) { return g_coop.role != 0; }
bool Coop_IsHost(void) { return g_coop.role == 1; }
bool Coop_IsGuest(void) { return g_coop.role == 2; }

void Coop_Tick(void)
{
    if (g_coop.role == 0) return;
    CPlayerPed *ped = FindPlayerPed();
    if (!ped || !IsPedLive(ped)) return;

    ApplyGuestSkinIfNeeded(ped);
    uint32_t now = NowMs();

    UpdateLocalPlayerBroadcast(ped, now);
    if (g_coop.role == 1) {
        UpdateHostBroadcast(ped, now);
    }
    ProcessIncomingUpdates(ped);
}

void Coop_Render2D(void)
{
    if (g_coop.role == 0) return;
    CPlayerPed *lp = FindPlayerPed();
    if (!lp || !IsPedLive(lp)) return;
    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    if (sw < 100.0f || sh < 100.0f) return;

    // 1. 3D Name tags above friends
    CFont::SetProportional(true);
    CFont::SetBackground(false, false);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 220));
    CFont::SetScale(0.38f * (sw / 640.0f), 0.72f * (sh / 448.0f));
    CFont::SetColor(CRGBA(134, 239, 172, 255));

    for (const auto &kv : g_coop.peers) {
        const CoopPeer &peer = kv.second;
        if (!peer.ped || !IsPedLive(peer.ped)) continue;
        CVector wp = peer.ped->GetPosition() + CVector(0.0f, 0.0f, 1.15f);
        RwV3d in{wp.x, wp.y, wp.z}, out{};
        float w = 0.0f, h = 0.0f;
        if (!CSprite::CalcScreenCoors(in, &out, &w, &h, false, false)) continue;
        if (out.z <= 0.5f || out.z > 90.0f) continue;
        char lbl[96];
        std::snprintf(lbl, sizeof(lbl), "%s [%d HP]", peer.name.c_str(), (int)peer.hp);
        CFont::PrintString(out.x, out.y, lbl);
    }

    // 2. Recent Co-op chat overlay (top-left)
    uint32_t now = NowMs();
    pthread_mutex_lock(&g_coop.mu);
    while (!g_coop.chat.empty() && g_coop.chat.front().expireMs < now) {
        g_coop.chat.pop_front();
    }
    std::vector<CoopChatMsg> lines(g_coop.chat.begin(), g_coop.chat.end());
    pthread_mutex_unlock(&g_coop.mu);

    if (!lines.empty()) {
        CFont::SetOrientation(FO_LEFT);
        CFont::SetScale(0.36f * (sw / 640.0f), 0.68f * (sh / 448.0f));
        CFont::SetColor(CRGBA(254, 243, 199, 255));
        float y = sh * 0.04f;
        for (const auto &ln : lines) {
            char lineBuf[220];
            std::snprintf(lineBuf, sizeof(lineBuf), "%s: %s", ln.sender.c_str(), ln.text.c_str());
            CFont::PrintString(sw * 0.02f, y, lineBuf);
            y += sh * 0.032f;
        }
    }
}

void Coop_OnLocalWeaponShot(int weaponType, const float origin[3], const float hitPos[3], void *hitEntity)
{
    if (g_coop.role == 0) return;

    char buf[256];
    std::snprintf(
        buf, sizeof(buf),
        "{\"t\":\"shot\",\"w\":%d,\"ox\":%.2f,\"oy\":%.2f,\"oz\":%.2f,\"hx\":%.2f,\"hy\":%.2f,\"hz\":%.2f}",
        weaponType, origin[0], origin[1], origin[2], hitPos[0], hitPos[1], hitPos[2]);
    EmitCoopJsonToJs(buf);

    // If Guest hit a synced mission ped, forward damage to Host's main.scm!
    if (g_coop.role == 2 && hitEntity) {
        for (const auto &kv : g_coop.missionPeds) {
            if (kv.second.active && kv.second.ped == hitEntity) {
                float dmg = (weaponType == 24 || weaponType == 34) ? 45.0f : 15.0f;
                char dbuf[128];
                std::snprintf(dbuf, sizeof(dbuf), "{\"t\":\"dmg_ped\",\"id\":%d,\"d\":%.1f,\"w\":%d}",
                              kv.first, dmg, weaponType);
                EmitCoopJsonToJs(dbuf);
                break;
            }
        }
    }
}

extern "C" {

COOP_EXPORT void Coop_WebConfigure(int role, const char *room, const char *name, int skin)
{
    pthread_mutex_lock(&g_coop.mu);
    g_coop.role = (role == 1 || role == 2) ? role : 0;
    g_coop.room = room ? room : "";
    g_coop.localName = (name && name[0]) ? name : "Player";
    g_coop.localSkin = (skin >= 0 && skin <= 311) ? skin : 270;
    g_coop.guestInitialSetupDone = false;
    g_coop.world = {};
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushPeerState(int peerId, const char *name, int skin,
                                       float x, float y, float z, float heading,
                                       float vx, float vy, float vz,
                                       float hp, float arm, int weapon, int interior,
                                       int vehModel, int seat, int flags)
{
    CoopPeer p;
    p.peerId = peerId;
    if (name && name[0]) p.name = name;
    p.skin = skin;
    p.pos[0] = x; p.pos[1] = y; p.pos[2] = z;
    p.vel[0] = vx; p.vel[1] = vy; p.vel[2] = vz;
    p.heading = heading;
    p.hp = hp;
    p.armour = arm;
    p.weapon = weapon;
    p.interior = interior;
    p.vehModel = vehModel;
    p.seat = seat;
    p.flags = flags;
    p.dirty = true;
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxPeers.size() < 64) g_coop.inboxPeers.push_back(std::move(p));
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebRemovePeer(int peerId)
{
    pthread_mutex_lock(&g_coop.mu);
    g_coop.pendingRemovals.push_back(peerId);
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushWorldState(int hour, int minute, int weather, int interior,
                                        int wanted, int onMission,
                                        float hostX, float hostY, float hostZ)
{
    pthread_mutex_lock(&g_coop.mu);
    g_coop.world.valid = true;
    g_coop.world.dirty = true;
    g_coop.world.hour = hour;
    g_coop.world.minute = minute;
    g_coop.world.weather = weather;
    g_coop.world.interior = interior;
    g_coop.world.wanted = wanted;
    g_coop.world.onMission = onMission;
    g_coop.world.hostPos[0] = hostX;
    g_coop.world.hostPos[1] = hostY;
    g_coop.world.hostPos[2] = hostZ;
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushMissionPed(int netId, int model, float x, float y, float z,
                                        float heading, float hp, int weapon, int active)
{
    CoopMissionPed mp;
    mp.netId = netId;
    mp.model = model;
    mp.pos[0] = x; mp.pos[1] = y; mp.pos[2] = z;
    mp.heading = heading;
    mp.hp = hp;
    mp.weapon = weapon;
    mp.active = (active != 0);
    mp.dirty = true;
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxMissionPeds.size() < 128) g_coop.inboxMissionPeds.push_back(mp);
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushMissionVeh(int netId, int model, float x, float y, float z,
                                        float heading, float hp, int color1, int color2, int active)
{
    CoopMissionVeh mv;
    mv.netId = netId;
    mv.model = model;
    mv.pos[0] = x; mv.pos[1] = y; mv.pos[2] = z;
    mv.heading = heading;
    mv.hp = hp;
    mv.color1 = color1;
    mv.color2 = color2;
    mv.active = (active != 0);
    mv.dirty = true;
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxMissionVehs.size() < 128) g_coop.inboxMissionVehs.push_back(mv);
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushBlip(int idx, float x, float y, float z, int color, int active)
{
    CoopMissionBlip bl;
    bl.pos[0] = x; bl.pos[1] = y; bl.pos[2] = z;
    bl.color = color;
    bl.active = (active != 0);
    bl.dirty = true;
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxBlips.size() < 64) g_coop.inboxBlips.push_back({idx, bl});
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushRemoteShot(int fromPeer, int weapon,
                                        float ox, float oy, float oz,
                                        float hx, float hy, float hz)
{
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.pendingShots.size() < 16) {
        g_coop.pendingShots.push_back({fromPeer, weapon, {ox, oy, oz}, {hx, hy, hz}});
    }
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebApplyPedDamage(int netId, float dmg, int weapon)
{
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.pendingDmgs.size() < 32) {
        g_coop.pendingDmgs.push_back({netId, dmg, weapon});
    }
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebTeleportToHost(void)
{
    pthread_mutex_lock(&g_coop.mu);
    g_coop.teleportToHostPending = true;
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushChat(const char *sender, const char *text)
{
    if (!text || !text[0]) return;
    pthread_mutex_lock(&g_coop.mu);
    g_coop.chat.push_back({sender ? sender : "Co-op", text, NowMs() + 12000u});
    while (g_coop.chat.size() > 6) g_coop.chat.pop_front();
    pthread_mutex_unlock(&g_coop.mu);
}

} // extern "C"

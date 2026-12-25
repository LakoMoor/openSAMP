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
#include "Animation/AnimBlendAssociation.h"
#include "Animation/AnimManager.h"
#include "Animation/CutsceneMgr.h"
#include "Animation/RpAnimBlend.h"
#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/Game.h"
#include "Core/Pad.h"
#include "Core/Pools.h"
#include "Core/Timer.h"
#include "Core/Wanted.h"
#include "Core/World.h"
#include "Core/player.h"
#include "Core/user.h"
#include "Control/carctrl.h"
#include "Control/script.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/Radar.h"
#include "FrontEnd/hud.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Objects/CutsceneObject.h"
#include "Objects/Object.h"
#include "Peds/CivilianPed.h"
#include "Peds/copped.h"
#include "Peds/Ped.h"
#include "Peds/PedIntelligence.h"
#include "Peds/PlayerPed.h"
#include "Renderer/Sprite.h"
#include "Renderer/Streaming.h"
#include "Renderer/font.h"
#include "Renderer/specialfx.h"
#include "Renderer/sprite2d.h"
#include "Renderer/weather.h"
#include "Task/TaskCar.h"
#include "Task/TaskCarAccessories.h"
#include "Text/messages.h"
#include "Vehicles/Automobile.h"
#include "Vehicles/Bike.h"
#include "Vehicles/Boat.h"
#include "Vehicles/Heli.h"
#include "Vehicles/Planes.h"
#include "Vehicles/Vehicle.h"
#include "Weapons/Weapon.h"
#include "Weapons/explosion.h"
#include "skeleton/skeleton.h"

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

inline float LerpAngleRad(float cur, float target, float t)
{
    float diff = std::atan2(std::sin(target - cur), std::cos(target - cur));
    return cur + diff * t;
}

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

int ResolveValidCoopPedModel(int modelId)
{
    // Vanilla GTA:SA peds.ide does NOT define SA-MP special skin IDs (265..272, 290..299 are special01..10).
    // Map story character presets to guaranteed peds.ide Grove Street / Aztecas models so SpawnCoopPed NEVER fails!
    switch (modelId) {
    case 0:   return 105; // Host CJ proxy -> FAM1 (Grove Street)
    case 270: return 105; // Sweet -> FAM1 (Grove Street)
    case 271: return 106; // Ryder -> FAM2 (Grove Street)
    case 269: return 107; // Big Smoke -> FAM3 (Grove Street)
    case 292: return 114; // Cesar -> VLA1 (Varrios Los Aztecas)
    default: break;
    }
    if (modelId < 7 || modelId > 288 || modelId == 74 || (modelId >= 265 && modelId <= 273)) {
        return 105;
    }
    if (!CModelInfo::GetModelInfo(modelId)) {
        return 105;
    }
    return modelId;
}

bool EnsureModelLoaded(int modelId)
{
    if (modelId < 0 || modelId >= 20000) return false;
    if (!CModelInfo::GetModelInfo(modelId)) return false;
    if (CStreaming::HasModelLoaded(modelId)) return true;
    CStreaming::RequestModel(modelId, STRFLAG_PRIORITY_LOAD | STRFLAG_MISSION_REQUIRED);
    CStreaming::LoadAllRequestedModels(true);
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
    modelId = ResolveValidCoopPedModel(modelId);
    if (!EnsureModelLoaded(modelId)) {
        static const int kFallbacks[] = { 105, 106, 107, 7, 19 };
        bool ok = false;
        for (int fb : kFallbacks) {
            if (EnsureModelLoaded(fb)) { modelId = fb; ok = true; break; }
        }
        if (!ok) return nullptr;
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
    int lastLocoAnim = -1;
    uint32_t emoteUntilMs = 0;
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

struct CoopPendingText {
    int kind = 0; // 0=subtitle, 1=big, 2=help
    std::string text;
    int duration = 4000;
    int style = 0;
};

struct CoopPendingCheckpoint {
    int idx = 0;
    int type = 0;
    float pos[3] = {};
    float dir[3] = {};
    float size = 4.0f;
    int r = 255, g = 0, b = 0;
    bool active = false;
};

struct CoopPendingWeapon {
    int weapon = 0;
    int ammo = 0;
};

struct CoopPendingExplosion {
    int type = 0;
    float pos[3] = {};
};

struct CoopMissionObj {
    int netId = 0;
    int model = 0;
    float pos[3] = {};
    float heading = 0.0f;
    bool active = false;
    CObject *obj = nullptr;
};

struct CoopPendingWaypoint {
    float pos[3] = {};
    bool active = false;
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

std::string EscapeJsonStr(const char *s)
{
    std::string out;
    if (!s) return out;
    out.reserve(strlen(s) + 8);
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        unsigned char c = *p;
        if (c == '"' || c == '\\') { out.push_back('\\'); out.push_back((char)c); }
        else if (c == '\n') { out += "\\n"; }
        else if (c == '\r') { /* skip */ }
        else if (c < 0x20) { out.push_back(' '); }
        else { out.push_back((char)c); }
    }
    return out;
}

bool IsObjectLive(CObject *o)
{
    if (!o || !CPools::ms_pObjectPool) return false;
    return CPools::ms_pObjectPool->IsValidPtr(o);
}

struct CoopRuntime {
    pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    int role = 0; // 0=off, 1=host, 2=guest
    std::string room;
    std::string localName;
    int localSkin = 270;
    bool guestInitialSetupDone = false;
    bool guestInitialTeleportDone = false;
    bool resetPending = false;
    bool teleportToHostPending = false;
    bool applyingRemote = false;

    uint32_t lastPlayerSendMs = 0;
    uint32_t lastWorldSendMs = 0;

    // Host mission progression trackers (sa-coop)
    bool prevCutsceneRunning = false;
    int prevOnMission = 0;
    int32 prevHostMoney = -1;
    uint32_t hostWeaponMask = 0;
    int lastCompanionVehModel = 0;
    uint32_t lastCompanionSpawnMs = 0;
    int pendingCompanionModel = 0;
    bool boardHostVehPending = false;
    int pendingLocalEmote = 0;
    std::vector<std::pair<int, int>> inboxPeerEmotes;
    int32 lastLocalWaypointHandle = 0;
    int32 waypointBlip = 0;

    CoopWorldState world;
    std::map<int, CoopPeer> peers;
    std::vector<CoopPeer> inboxPeers;
    std::vector<int> pendingRemovals;
    std::map<int, CoopMissionPed> missionPeds;
    std::vector<CoopMissionPed> inboxMissionPeds;
    std::map<int, CoopMissionVeh> missionVehs;
    std::vector<CoopMissionVeh> inboxMissionVehs;
    std::map<int, CoopMissionObj> missionObjs;
    std::vector<CoopMissionObj> inboxMissionObjs;
    std::map<int, CoopMissionBlip> missionBlips;
    std::vector<std::pair<int, CoopMissionBlip>> inboxBlips;
    std::vector<CoopPendingShot> pendingShots;
    std::vector<CoopPendingDmg> pendingDmgs;
    std::vector<CoopPendingText> inboxTexts;
    std::vector<CoopPendingCheckpoint> inboxCheckpoints;
    std::vector<CoopPendingWeapon> inboxWeapons;
    int pendingRewardMoney = 0;
    std::vector<CoopPendingExplosion> inboxExplosions;
    std::vector<CoopPendingWaypoint> inboxWaypoints;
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

void CleanupAllCoopEntities()
{
    for (auto &kv : g_coop.peers) CleanupPeerEntities(kv.second);
    g_coop.peers.clear();
    for (auto &kv : g_coop.missionPeds) {
        if (kv.second.ped && IsPedLive(kv.second.ped)) { CWorld::Remove(kv.second.ped); delete kv.second.ped; }
    }
    g_coop.missionPeds.clear();
    for (auto &kv : g_coop.missionVehs) {
        if (kv.second.veh && IsVehicleLive(kv.second.veh)) { CWorld::Remove(kv.second.veh); delete kv.second.veh; }
    }
    g_coop.missionVehs.clear();
    for (auto &kv : g_coop.missionObjs) {
        if (kv.second.obj && IsObjectLive(kv.second.obj)) { CWorld::Remove(kv.second.obj); delete kv.second.obj; }
    }
    g_coop.missionObjs.clear();
    for (auto &kv : g_coop.missionBlips) {
        if (kv.second.blipHandle != 0) CRadar::ClearBlip(kv.second.blipHandle);
    }
    g_coop.missionBlips.clear();
    if (g_coop.waypointBlip != 0) {
        CRadar::ClearBlip(g_coop.waypointBlip);
        g_coop.waypointBlip = 0;
    }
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
    // Ensure guest camera & HUD are never stuck faded black when main.scm is skipped
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(0.0f, 1);
    CHud::bScriptDontDisplayRadar = false;
    int sk = ResolveValidCoopPedModel(g_coop.localSkin);
    if (EnsureModelLoaded(sk)) {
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

    // 1. Cutscene end auto-summon (sa-coop: bring partners next to CJ after cutscene teleport!)
    bool cutNow = CCutsceneMgr::IsCutsceneRunning();
    if (g_coop.prevCutsceneRunning && !cutNow) {
        EmitCoopJsonToJs("{\"t\":\"summon\"}");
    }
    g_coop.prevCutsceneRunning = cutNow;

    // 2. Mission weapon grant sync (sa-coop G_MISSION_WEAPON)
    uint32_t wMask = 0;
    for (int s = 0; s < NUM_WEAPON_SLOTS; ++s) {
        int wt = (int)ped->m_WeaponSlots[s].m_eWeaponType;
        if (wt > 0 && wt < 46 && ped->m_WeaponSlots[s].m_nAmmoTotal > 0) {
            uint32_t bit = (wt < 32) ? (1u << wt) : 0u;
            wMask |= bit;
            if (onMission && bit && !(g_coop.hostWeaponMask & bit)) {
                char wbuf[96];
                std::snprintf(wbuf, sizeof(wbuf), "{\"t\":\"mweap\",\"w\":%d,\"a\":%d}",
                              wt, (int)ped->m_WeaponSlots[s].m_nAmmoTotal);
                EmitCoopJsonToJs(wbuf);
            }
        }
    }
    g_coop.hostWeaponMask = wMask;

    // 3. Mission cash reward sync (sa-coop G_MISSION_REWARD)
    int32 curMoney = CWorld::Players[0].Score;
    if (g_coop.prevHostMoney >= 0 && (onMission || g_coop.prevOnMission)) {
        int32 delta = curMoney - g_coop.prevHostMoney;
        if (delta >= 50 && delta <= 250000) {
            char rbuf[64];
            std::snprintf(rbuf, sizeof(rbuf), "{\"t\":\"mreward\",\"d\":%d}", (int)delta);
            EmitCoopJsonToJs(rbuf);
        }
    }
    g_coop.prevHostMoney = curMoney;
    g_coop.prevOnMission = onMission;

    // 4. Host vehicle info for Aboard smart companion vehicle spawner
    int hostVehModel = 0;
    int hostMaxPass = 0;
    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle && IsVehicleLive(ped->m_pMyVehicle)) {
        hostVehModel = (int)ped->m_pMyVehicle->GetModelIndex();
        hostMaxPass = (int)ped->m_pMyVehicle->m_nMaxPassengers;
    }

    // Active onscreen mission timer string (if any)
    std::string timerStr;
    if (CUserDisplay::OnscnTimer.ClockOrCountersToDisplay && CUserDisplay::OnscnTimer.TimerEntry[0].Clock) {
        timerStr = EscapeJsonStr(CUserDisplay::OnscnTimer.TimerEntry[0].ClockString);
    }

    char buf[6144];
    int pos = std::snprintf(
        buf, sizeof(buf),
        "{\"t\":\"world\",\"h\":%d,\"m\":%d,\"w\":%d,\"i\":%d,\"wl\":%d,\"om\":%d,"
        "\"hx\":%.2f,\"hy\":%.2f,\"hz\":%.2f,\"hvm\":%d,\"hmp\":%d,\"tm\":\"%s\"",
        (int)CClock::GetGameClockHours(), (int)CClock::GetGameClockMinutes(),
        (int)CWeather::OldWeatherType, (int)CGame::currArea, wanted, onMission,
        hp.x, hp.y, hp.z, hostVehModel, hostMaxPass, timerStr.c_str());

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

    // Active race/mission checkpoints (up to 4, sa-coop G_CHECKPOINTS)
    pos += std::snprintf(buf + pos, sizeof(buf) - (size_t)pos, "],\"cp\":[");
    int cpCount = 0;
    for (int i = 0; i < MAX_NUM_CHECKPOINTS && cpCount < 4 && pos < (int)sizeof(buf) - 160; ++i) {
        const CCheckpoint &cp = CCheckpoints::m_aCheckPtArray[i];
        if (!cp.m_bIsUsed) continue;
        pos += std::snprintf(
            buf + pos, sizeof(buf) - (size_t)pos,
            "%s[%d,%.1f,%.1f,%.1f,%.2f,%.2f,%.2f,%.1f,%d,%d,%d]",
            cpCount ? "," : "", (int)cp.m_nType,
            cp.m_pos.x, cp.m_pos.y, cp.m_pos.z,
            cp.m_pointDir.x, cp.m_pointDir.y, cp.m_pointDir.z,
            cp.m_fSize, (int)cp.rwColour.red, (int)cp.rwColour.green, (int)cp.rwColour.blue);
        ++cpCount;
    }

    // Nearest 10 mission objects (MISSION_OBJECT, sa-coop G_OBJ_SYNC)
    pos += std::snprintf(buf + pos, sizeof(buf) - (size_t)pos, "],\"mo\":[");
    if (CPools::ms_pObjectPool) {
        CObjectPool &opool = CPools::GetObjectPool();
        int moCount = 0;
        for (int32 i = 0; i < opool.GetSize() && moCount < 10 && pos < (int)sizeof(buf) - 140; ++i) {
            CObject *o = opool.GetSlot(i);
            if (!o || o->ObjectCreatedBy != MISSION_OBJECT) continue;
            CVector op = o->GetPosition();
            if ((op - hp).MagnitudeSqr() > 220.0f * 220.0f) continue;
            pos += std::snprintf(
                buf + pos, sizeof(buf) - (size_t)pos,
                "%s[%d,%d,%.2f,%.2f,%.2f,%.1f]",
                moCount ? "," : "", (int)i, (int)o->GetModelIndex(),
                op.x, op.y, op.z, o->GetHeading() * kRadToDeg);
            ++moCount;
        }
    }
    std::snprintf(buf + pos, sizeof(buf) - (size_t)pos, "]}");
    EmitCoopJsonToJs(buf);
}

void PlayPedEmote(CPed *ped, int emoteId)
{
    if (!ped || !IsPedLive(ped)) return;
    RpClump *clump = (RpClump *)ped->GetRwObject();
    if (!clump) return;
    AnimationId aid = ANIM_STD_IDLE;
    switch (emoteId) {
    case 1: aid = ANIM_STD_HANDSUP; break;
    case 2: aid = ANIM_STD_STARTWALK; break;
    case 3: aid = ANIM_STD_WEAPON_CROUCH; break;
    case 4: aid = ANIM_STD_FIGHT_2IDLE; break;
    case 5: aid = ANIM_STD_CHAT; break;
    default: return;
    }
    CAnimManager::BlendAnimation(clump, ANIM_STD_PED, aid, 6.0f);
}

void UpdateLocalPlayerBroadcast(CPlayerPed *ped, uint32_t now)
{
    // Auto-sync pause-map GPS waypoint (sa-coop waypoint/Waypoint.cpp)
    int32 wpHandle = FrontEndMenuManager.m_field2c;
    if (wpHandle != g_coop.lastLocalWaypointHandle) {
        g_coop.lastLocalWaypointHandle = wpHandle;
        if (wpHandle != 0) {
            int idx = wpHandle & 0xFFFF;
            if (idx >= 0 && idx < NUM_RADAR_TRACES && CRadar::ms_RadarTrace[idx].BlipType != BLIPTYPE_UNUSED) {
                CVector wp = CRadar::ms_RadarTrace[idx].position;
                if (IsValidCoord(wp.x, wp.y, wp.z)) {
                    char wbuf[128];
                    std::snprintf(wbuf, sizeof(wbuf), "{\"t\":\"wp\",\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"a\":1}", wp.x, wp.y, wp.z);
                    EmitCoopJsonToJs(wbuf);
                }
            }
        } else {
            EmitCoopJsonToJs("{\"t\":\"wp\",\"x\":0,\"y\":0,\"z\":0,\"a\":0}");
        }
    }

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
    std::vector<CoopMissionObj> inObjs;
    std::vector<std::pair<int, CoopMissionBlip>> inBlips;
    std::vector<int> removals;
    std::vector<CoopPendingShot> shots;
    std::vector<CoopPendingDmg> dmgs;
    std::vector<CoopPendingText> texts;
    std::vector<CoopPendingCheckpoint> cps;
    std::vector<CoopPendingWeapon> weaps;
    std::vector<CoopPendingExplosion> expls;
    std::vector<CoopPendingWaypoint> wps;
    int rewardMoney = 0;
    int companionModel = 0;
    int localEmote = 0;
    bool doBoardHostVeh = false;
    bool doTeleportHost = false;
    std::vector<std::pair<int, int>> peerEmotes;

    pthread_mutex_lock(&g_coop.mu);
    inPeers.swap(g_coop.inboxPeers);
    inPeds.swap(g_coop.inboxMissionPeds);
    inVehs.swap(g_coop.inboxMissionVehs);
    inObjs.swap(g_coop.inboxMissionObjs);
    inBlips.swap(g_coop.inboxBlips);
    removals.swap(g_coop.pendingRemovals);
    shots.swap(g_coop.pendingShots);
    dmgs.swap(g_coop.pendingDmgs);
    texts.swap(g_coop.inboxTexts);
    cps.swap(g_coop.inboxCheckpoints);
    weaps.swap(g_coop.inboxWeapons);
    expls.swap(g_coop.inboxExplosions);
    wps.swap(g_coop.inboxWaypoints);
    peerEmotes.swap(g_coop.inboxPeerEmotes);
    rewardMoney = g_coop.pendingRewardMoney;
    g_coop.pendingRewardMoney = 0;
    companionModel = g_coop.pendingCompanionModel;
    g_coop.pendingCompanionModel = 0;
    localEmote = g_coop.pendingLocalEmote;
    g_coop.pendingLocalEmote = 0;
    doBoardHostVeh = g_coop.boardHostVehPending;
    g_coop.boardHostVehPending = false;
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
        // Auto-teleport Guest next to Host on first world snapshot OR interior change!
        if (localPed && IsValidCoord(g_coop.world.hostPos[0], g_coop.world.hostPos[1], g_coop.world.hostPos[2])) {
            if (!g_coop.guestInitialTeleportDone) {
                g_coop.guestInitialTeleportDone = true;
                doTeleportHost = true;
            } else if ((int)CGame::currArea != g_coop.world.interior) {
                doTeleportHost = true;
            }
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
            int sk = ResolveValidCoopPedModel(peer.skin);
            peer.ped = SpawnCoopPed(sk, targetPos, targetHdg);
            if (peer.ped) {
                peer.ped->m_nPhysicalFlags.bNotDamagedByBullets = 1;
                peer.ped->m_nPhysicalFlags.bNotDamagedByFlames = 1;
                peer.ped->m_nPhysicalFlags.bIgnoresExplosions = 1;
                peer.ped->m_nPhysicalFlags.bNotDamagedByCollisions = 1;
                peer.ped->m_nPhysicalFlags.bNotDamagedByMelee = 1;
                int32 pref = CPools::GetPedPool().GetIndex(peer.ped);
                peer.radarBlip = CRadar::SetEntityBlip(BLIPTYPE_CHAR, pref, 0, BLIPDISPLAY_BLIPONLY, NULL);
                if (peer.radarBlip != 0) {
                    CRadar::ChangeBlipColour(peer.radarBlip, 0x34D399FFu); // Grove emerald friend blip
                    CRadar::ChangeBlipScale(peer.radarBlip, 1);
                }
            }
        }
        if (!peer.ped) continue;

        if (peer.vehModel >= 400 && peer.vehModel <= 611) {
            // If peer is a passenger (seat > 0), attach directly into an existing driver's vehicle
            // (local player's car or another peer's car) instead of spawning an overlapping duplicate!
            CVehicle *sharedVeh = nullptr;
            if (peer.seat > 0) {
                if (localPed && localPed->m_nPedFlags.bInVehicle && localPed->m_pMyVehicle &&
                    IsVehicleLive(localPed->m_pMyVehicle) &&
                    (int)localPed->m_pMyVehicle->GetModelIndex() == peer.vehModel &&
                    (localPed->m_pMyVehicle->GetPosition() - targetPos).MagnitudeSqr() < 22.0f * 22.0f) {
                    sharedVeh = localPed->m_pMyVehicle;
                }
                if (!sharedVeh) {
                    for (auto &otherKv : g_coop.peers) {
                        if (otherKv.first == peer.peerId) continue;
                        CVehicle *ov = otherKv.second.veh;
                        if (ov && IsVehicleLive(ov) && (int)ov->GetModelIndex() == peer.vehModel &&
                            (ov->GetPosition() - targetPos).MagnitudeSqr() < 22.0f * 22.0f) {
                            sharedVeh = ov;
                            break;
                        }
                    }
                }
            }

            if (sharedVeh) {
                if (peer.veh && IsVehicleLive(peer.veh)) {
                    CWorld::Remove(peer.veh);
                    delete peer.veh;
                    peer.veh = nullptr;
                    peer.spawnedVehModel = 0;
                }
                if (!peer.ped->m_nPedFlags.bInVehicle || peer.ped->m_pMyVehicle != sharedVeh) {
                    int passSeat = std::max(0, peer.seat - 1);
                    CTaskSimpleCarSetPedInAsPassenger inTask(sharedVeh, passSeat, NULL);
                    inTask.ProcessPed(peer.ped);
                }
            } else {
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
                    peer.veh->SetHeading(LerpAngleRad(peer.veh->GetHeading(), targetHdg, 0.35f));
                    peer.veh->SetMoveSpeed(peer.vel[0], peer.vel[1], peer.vel[2]);
                    if (!peer.ped->m_nPedFlags.bInVehicle || peer.ped->m_pMyVehicle != peer.veh) {
                        if (peer.seat == 0) {
                            CTaskSimpleCarSetPedInAsDriver inTask(peer.veh, NULL);
                            inTask.ProcessPed(peer.ped);
                        } else {
                            CTaskSimpleCarSetPedInAsPassenger inTask(peer.veh, 0, NULL);
                            inTask.ProcessPed(peer.ped);
                        }
                    }
                }
            }
        } else {
            if (peer.veh && IsVehicleLive(peer.veh)) {
                if (peer.ped->m_nPedFlags.bInVehicle && peer.ped->m_pMyVehicle == peer.veh) {
                    CTaskSimpleCarSetPedOut outTask(peer.veh, 0, false);
                    outTask.SetIsWarpingPedOutOfCar();
                    outTask.ProcessPed(peer.ped);
                }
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
            float smoothHdg = LerpAngleRad(peer.ped->m_fCurrentHeading, targetHdg, 0.35f);
            peer.ped->SetHeading(smoothHdg);
            peer.ped->m_fCurrentHeading = smoothHdg;
            peer.ped->m_fDesiredHeading = smoothHdg;
            peer.ped->SetMoveSpeed(peer.vel[0], peer.vel[1], peer.vel[2]);
            peer.ped->SetAreaCode((uint8)peer.interior);

            // Real velocity-driven locomotion animation blending (sa-coop anims)
            uint32_t animNow = NowMs();
            if (animNow >= peer.emoteUntilMs) {
                float spd2d = std::hypot(peer.vel[0], peer.vel[1]);
                AnimationId desired = ANIM_STD_IDLE;
                if (peer.flags & 1) desired = ANIM_STD_WEAPON_CROUCH;
                else if (spd2d > 0.14f) desired = ANIM_STD_RUNFAST;
                else if (spd2d > 0.06f) desired = ANIM_STD_RUN;
                else if (spd2d > 0.015f || (peer.flags & 2)) desired = ANIM_STD_WALK;
                if ((int)desired != peer.lastLocoAnim) {
                    RpClump *clump = (RpClump *)peer.ped->GetRwObject();
                    if (clump) {
                        CAnimManager::BlendAnimation(clump, ANIM_STD_PED, desired, 6.0f);
                        peer.lastLocoAnim = (int)desired;
                    }
                }
            }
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

        // 4b. Guest: mission objects (sa-coop G_OBJ_SYNC)
        for (const auto &in : inObjs) {
            CoopMissionObj &mo = g_coop.missionObjs[in.netId];
            mo.netId = in.netId;
            mo.model = in.model;
            mo.pos[0] = in.pos[0]; mo.pos[1] = in.pos[1]; mo.pos[2] = in.pos[2];
            mo.heading = in.heading;
            mo.active = in.active;
        }
        for (auto &kv : g_coop.missionObjs) {
            CoopMissionObj &mo = kv.second;
            if (!mo.active) {
                if (mo.obj && IsObjectLive(mo.obj)) {
                    CWorld::Remove(mo.obj);
                    delete mo.obj;
                }
                mo.obj = nullptr;
                continue;
            }
            if (!IsValidCoord(mo.pos[0], mo.pos[1], mo.pos[2])) continue;
            if (!mo.obj || !IsObjectLive(mo.obj)) {
                if (EnsureModelLoaded(mo.model)) {
                    mo.obj = CObject::Create(mo.model, false);
                    if (mo.obj) {
                        mo.obj->ObjectCreatedBy = MISSION_OBJECT;
                        mo.obj->SetPosition(CVector(mo.pos[0], mo.pos[1], mo.pos[2]));
                        mo.obj->SetHeading(mo.heading * kDegToRad);
                        CWorld::Add(mo.obj);
                    }
                }
            } else {
                mo.obj->SetPosition(CVector(mo.pos[0], mo.pos[1], mo.pos[2]));
                mo.obj->SetHeading(mo.heading * kDegToRad);
            }
        }

        // 4c. Guest: race/story checkpoints (sa-coop G_CHECKPOINTS)
        for (const auto &cp : cps) {
            uint32 id = 0xC00B0000u + (uint32)(cp.idx & 0xFF);
            if (!cp.active) {
                CCheckpoints::DeleteCP(id, (uint16)cp.type);
            } else if (IsValidCoord(cp.pos[0], cp.pos[1], cp.pos[2])) {
                CVector p(cp.pos[0], cp.pos[1], cp.pos[2]);
                CVector d(cp.dir[0], cp.dir[1], cp.dir[2]);
                CCheckpoints::PlaceMarker(
                    id, (uint16)cp.type, p, d, cp.size > 0.5f ? cp.size : 4.0f,
                    (uint8)cp.r, (uint8)cp.g, (uint8)cp.b, 220, 1024, 0.25f, 0);
            }
        }

        // 4d. Guest: mission texts, subtitles, help boxes (sa-coop G_TEXT)
        if (!texts.empty()) {
            static char s_textRing[8][256];
            static int s_textIdx = 0;
            g_coop.applyingRemote = true;
            for (const auto &t : texts) {
                if (t.text.empty()) continue;
                char *slot = s_textRing[s_textIdx++ & 7];
                std::snprintf(slot, 256, "%s", t.text.c_str());
                if (t.kind == 0) {
                    CMessages::AddMessage(slot, (UInt32)(t.duration > 500 ? t.duration : 4000), (UInt16)t.style, false);
                } else if (t.kind == 1) {
                    CMessages::AddBigMessage(slot, (UInt32)(t.duration > 500 ? t.duration : 4000), (UInt16)(t.style & 7));
                } else if (t.kind == 2) {
                    CHud::SetHelpMessage(slot, t.duration <= 3500, t.style != 0, false);
                }
            }
            g_coop.applyingRemote = false;
        }

        // 4e. Guest: mission weapons & cash rewards (sa-coop G_MISSION_WEAPON / G_MISSION_REWARD)
        if (localPed && !weaps.empty()) {
            for (const auto &w : weaps) {
                if (w.weapon > 0 && w.weapon < 46) {
                    localPed->GiveWeapon((eWeaponType)w.weapon, (UInt32)std::max(1, w.ammo), true);
                }
            }
        }
        if (rewardMoney > 0) {
            CWorld::Players[0].Score += rewardMoney;
        }

        // 4f. Guest: mission respawn next to Host (sa-coop: no hospital trip during story mission!)
        if (localPed && g_coop.world.onMission && hostValid &&
            (localPed->m_nHealth <= 1.0f || CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_HASDIED)) {
            localPed->m_nHealth = 100.0f;
            localPed->m_nArmour = 50.0f;
            CWorld::Players[0].PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            TeleportLocalTo(hostX, hostY, hostZ, hostInt);
        }

        // 4g. Guest: board Host's vehicle as real passenger (G / button) or spawn companion vehicle
        if (localPed && doBoardHostVeh) {
            CVehicle *hostVeh = nullptr;
            int fallbackModel = 0;
            for (auto &kv : g_coop.peers) {
                if (kv.second.veh && IsVehicleLive(kv.second.veh)) {
                    hostVeh = kv.second.veh;
                    fallbackModel = kv.second.spawnedVehModel;
                    if (kv.first == 1) break;
                }
            }
            if (hostVeh && hostVeh->m_nMaxPassengers > 0) {
                if (localPed->m_nPedFlags.bInVehicle && localPed->m_pMyVehicle && IsVehicleLive(localPed->m_pMyVehicle)) {
                    CTaskSimpleCarSetPedOut outTask(localPed->m_pMyVehicle, 0, false);
                    outTask.SetIsWarpingPedOutOfCar();
                    outTask.ProcessPed(localPed);
                }
                CTaskSimpleCarSetPedInAsPassenger inTask(hostVeh, 0, NULL);
                inTask.ProcessPed(localPed);
            } else if (fallbackModel >= 400 && fallbackModel <= 611) {
                companionModel = fallbackModel;
            }
        }
        if (localPed && companionModel >= 400 && companionModel <= 611 &&
            !localPed->m_nPedFlags.bInVehicle) {
            uint32_t nowMs = NowMs();
            if (nowMs - g_coop.lastCompanionSpawnMs > 3000u) {
                g_coop.lastCompanionSpawnMs = nowMs;
                CVector sp = localPed->GetPosition() + CVector(2.5f, 1.5f, 0.5f);
                CVehicle *cv = SpawnCoopVehicle(companionModel, sp, localPed->m_fCurrentHeading, -1, -1);
                if (cv) {
                    CTaskSimpleCarSetPedInAsDriver inTask(cv, NULL);
                    inTask.ProcessPed(localPed);
                }
            }
        }
    }

    // 4h. Shared map waypoint blip (sa-coop G_WAYPOINT)
    for (const auto &wp : wps) {
        if (g_coop.waypointBlip != 0) {
            CRadar::ClearBlip(g_coop.waypointBlip);
            g_coop.waypointBlip = 0;
        }
        if (wp.active && IsValidCoord(wp.pos[0], wp.pos[1], wp.pos[2])) {
            g_coop.waypointBlip = CRadar::SetCoordBlip(
                BLIPTYPE_COORDS, CVector(wp.pos[0], wp.pos[1], wp.pos[2]),
                0xA855F7FFu, BLIPDISPLAY_BOTH, NULL);
        }
    }

    // 4i. Mirror explosions (sa-coop G_EXPLOSION)
    if (!expls.empty()) {
        g_coop.applyingRemote = true;
        for (const auto &ex : expls) {
            if (IsValidCoord(ex.pos[0], ex.pos[1], ex.pos[2])) {
                CExplosion::AddExplosion(nullptr, nullptr, (eExplosionType)ex.type,
                                         CVector(ex.pos[0], ex.pos[1], ex.pos[2]), 0, true, 0.6f, false);
            }
        }
        g_coop.applyingRemote = false;
    }

    // 4j. Play local & remote emotes
    if (localPed && localEmote > 0) {
        PlayPedEmote(localPed, localEmote);
    }
    for (const auto &pe : peerEmotes) {
        auto it = g_coop.peers.find(pe.first);
        if (it != g_coop.peers.end() && it->second.ped && IsPedLive(it->second.ped)) {
            PlayPedEmote(it->second.ped, pe.second);
            it->second.emoteUntilMs = NowMs() + 3500u;
            it->second.lastLocoAnim = -1;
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
    bool doReset = false;
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.resetPending) {
        doReset = true;
        g_coop.resetPending = false;
    }
    pthread_mutex_unlock(&g_coop.mu);
    if (doReset) {
        CleanupAllCoopEntities();
    }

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
}

void Coop_OnHostText(int kind, const char *text, unsigned int duration, int style)
{
    if (g_coop.role != 1 || g_coop.applyingRemote || !text || !text[0]) return;
    static std::string s_lastSent;
    static uint32_t s_lastSentMs = 0;
    uint32_t now = NowMs();
    if (s_lastSent == text && (now - s_lastSentMs) < 1200u) return;
    s_lastSent = text;
    s_lastSentMs = now;
    std::string esc = EscapeJsonStr(text);
    if (esc.size() > 220) esc.resize(220);
    char buf[384];
    std::snprintf(buf, sizeof(buf), "{\"t\":\"text\",\"k\":%d,\"s\":\"%s\",\"d\":%u,\"st\":%d}",
                  kind, esc.c_str(), duration, style);
    EmitCoopJsonToJs(buf);
}

void Coop_OnExplosion(int type, float x, float y, float z)
{
    if (g_coop.role == 0 || g_coop.applyingRemote) return;
    if (!IsValidCoord(x, y, z)) return;
    char buf[160];
    std::snprintf(buf, sizeof(buf), "{\"t\":\"expl\",\"et\":%d,\"x\":%.2f,\"y\":%.2f,\"z\":%.2f}",
                  type, x, y, z);
    EmitCoopJsonToJs(buf);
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
    g_coop.guestInitialTeleportDone = false;
    g_coop.resetPending = true;
    g_coop.world = {};
    g_coop.inboxPeers.clear();
    g_coop.inboxMissionPeds.clear();
    g_coop.inboxMissionVehs.clear();
    g_coop.inboxMissionObjs.clear();
    g_coop.inboxBlips.clear();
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
    uint32_t exp = NowMs() + 12000u;
    pthread_mutex_lock(&g_coop.mu);
    g_coop.chat.push_back({sender ? sender : "Co-op", text, exp});
    while (g_coop.chat.size() > 6) g_coop.chat.pop_front();
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushText(int kind, const char *text, int duration, int style)
{
    if (!text || !text[0]) return;
    CoopPendingText t{kind, text, duration, style};
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxTexts.size() < 16) g_coop.inboxTexts.push_back(std::move(t));
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushCheckpoint(int idx, int type, float x, float y, float z,
                                        float dx, float dy, float dz, float size,
                                        int r, int g, int b, int active)
{
    CoopPendingCheckpoint cp;
    cp.idx = idx; cp.type = type;
    cp.pos[0] = x; cp.pos[1] = y; cp.pos[2] = z;
    cp.dir[0] = dx; cp.dir[1] = dy; cp.dir[2] = dz;
    cp.size = size; cp.r = r; cp.g = g; cp.b = b;
    cp.active = (active != 0);
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxCheckpoints.size() < 32) g_coop.inboxCheckpoints.push_back(cp);
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushMissionWeapon(int weapon, int ammo)
{
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxWeapons.size() < 16) g_coop.inboxWeapons.push_back({weapon, ammo});
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushMissionReward(int deltaMoney)
{
    if (deltaMoney <= 0) return;
    pthread_mutex_lock(&g_coop.mu);
    g_coop.pendingRewardMoney += deltaMoney;
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushExplosion(int type, float x, float y, float z)
{
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxExplosions.size() < 8) g_coop.inboxExplosions.push_back({type, {x, y, z}});
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushMissionObj(int netId, int model, float x, float y, float z,
                                        float heading, int active)
{
    CoopMissionObj mo;
    mo.netId = netId; mo.model = model;
    mo.pos[0] = x; mo.pos[1] = y; mo.pos[2] = z;
    mo.heading = heading; mo.active = (active != 0);
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxMissionObjs.size() < 64) g_coop.inboxMissionObjs.push_back(mo);
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPushWaypoint(float x, float y, float z, int active)
{
    CoopPendingWaypoint wp{{x, y, z}, active != 0};
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxWaypoints.size() < 8) g_coop.inboxWaypoints.push_back(wp);
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebSpawnCompanionVeh(int model)
{
    pthread_mutex_lock(&g_coop.mu);
    g_coop.pendingCompanionModel = model;
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebSummonGuests(void)
{
    if (g_coop.role == 1) {
        EmitCoopJsonToJs("{\"t\":\"summon\"}");
    }
}

COOP_EXPORT void Coop_WebBoardHostVehicle(void)
{
    pthread_mutex_lock(&g_coop.mu);
    g_coop.boardHostVehPending = true;
    pthread_mutex_unlock(&g_coop.mu);
}

COOP_EXPORT void Coop_WebPlayEmote(int emoteId)
{
    if (emoteId <= 0 || emoteId > 5) return;
    pthread_mutex_lock(&g_coop.mu);
    g_coop.pendingLocalEmote = emoteId;
    pthread_mutex_unlock(&g_coop.mu);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "{\"t\":\"emote\",\"e\":%d}", emoteId);
    EmitCoopJsonToJs(buf);
}

COOP_EXPORT void Coop_WebPushPeerEmote(int peerId, int emoteId)
{
    pthread_mutex_lock(&g_coop.mu);
    if (g_coop.inboxPeerEmotes.size() < 16) g_coop.inboxPeerEmotes.push_back({peerId, emoteId});
    pthread_mutex_unlock(&g_coop.mu);
}

} // extern "C"

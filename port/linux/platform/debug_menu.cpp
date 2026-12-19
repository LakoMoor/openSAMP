// Authentic GTA: San Andreas native Debug & Cheat Menu (1:1 GTA:SA centered UI + all reVC categories + all 92 CCheat entries).
// Rendered 100% with GTA:SA internal 2D UI (CSprite2d::DrawRect + CFont) — zero ImGui.
// Works identically on macOS Metal and Browser WebAssembly/WebGL2, with full Russian/English support and Hor+ 4K/8K scaling.

#include "debug_menu.h"
#include "graphics_settings.h"

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/Game.h"
#include "Core/Pools.h"
#include "Core/Timer.h"
#include "Core/World.h"
#include "Control/cheat.h"
#include "FrontEnd/Frontend.h"
#include "ModelInfo/ModelInfo.h"
#include "Objects/CutsceneObject.h"
#include "Peds/copped.h"
#include "Peds/PlayerPed.h"
#include "Renderer/PostEffects.h"
#include "Renderer/Streaming.h"
#include "Renderer/font.h"
#include "Renderer/sprite2d.h"
#include "Renderer/weather.h"
#include "Vehicles/Automobile.h"
#include "Vehicles/Bike.h"
#include "Vehicles/Boat.h"
#include "Vehicles/Heli.h"
#include "Vehicles/Planes.h"
#include "Vehicles/Vehicle.h"
#include "skeleton/skeleton.h"

extern "C" void PortWindowApplyDisplayMode(void);
extern "C" void PortWindowRequestDynamicResize(void);

namespace {

static bool g_open = false;
static bool g_initialized = false;
static bool g_godMode = false;
static bool g_freezeClock = false;
static bool g_showStatsHud = false;
static int g_clockHour = 12;
static int g_clockMin = 0;
static float g_timeScale = 1.0f;
static int g_weatherId = 1;
static int g_spawnModelId = 411;
static int g_carCol1 = 3;
static int g_carCol2 = 1;
static float g_fpsSmoothed = 60.0f;

static bool IsRu()
{
    return FrontEndMenuManager.m_PrefsLanguage == LANGUAGE_RUSSIAN;
}

static const char *L(const char *en, const char *ru)
{
    return IsRu() ? ru : en;
}

static void Utf8ToGameStr(const char *src, char *dst, size_t dstSize)
{
    if (!src || dstSize == 0) {
        if (dstSize > 0) dst[0] = '\0';
        return;
    }
    if (!IsRu()) {
        snprintf(dst, dstSize, "%s", src);
        return;
    }
    size_t out = 0;
    const unsigned char *p = (const unsigned char *)src;
    while (*p && out + 1 < dstSize) {
        if (*p < 0x80) {
            dst[out++] = (char)*p++;
        } else if ((p[0] == 0xD0 || p[0] == 0xD1) && p[1] >= 0x80 && p[1] <= 0xBF) {
            unsigned int cp = ((unsigned int)(p[0] & 0x1F) << 6) | (unsigned int)(p[1] & 0x3F);
            p += 2;
            if (cp >= 0x0410 && cp <= 0x044F)
                dst[out++] = (char)(0xC0 + (cp - 0x0410));
            else if (cp == 0x0401)
                dst[out++] = (char)0xA8;
            else if (cp == 0x0451)
                dst[out++] = (char)0xB8;
            else
                dst[out++] = '?';
        } else {
            p++;
        }
    }
    dst[out] = '\0';
}

// ---- Actions ----

static void SpawnVehicleById(int modelId)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped || modelId < 400 || modelId > 611)
        return;
    CStreaming::RequestModel(modelId, 0);
    CStreaming::LoadAllRequestedModels(false);
    if (!CStreaming::HasModelLoaded(modelId))
        return;

    CVehicle *veh = NULL;
    if (CModelInfo::IsHeliModel(modelId))
        veh = new CHeli(modelId, 2);
    else if (CModelInfo::IsPlaneModel(modelId))
        veh = new CPlane(modelId, 2);
    else if (CModelInfo::IsBoatModel(modelId))
        veh = new CBoat(modelId, 2);
    else if (CModelInfo::IsBikeModel(modelId))
        veh = new CBike(modelId, 2);
    else
        veh = new CAutomobile(modelId, 2, 1);
    if (!veh)
        return;

    CVector p = ped->GetPosition();
    float h = ped->m_fCurrentHeading;
    CVector spawnPos(p.x - sinf(h) * 4.5f, p.y + cosf(h) * 4.5f, p.z + 0.8f);
    veh->m_colour1 = (uint8)(g_carCol1 & 0xFF);
    veh->m_colour2 = (uint8)(g_carCol2 & 0xFF);
    veh->Teleport(spawnPos, false);
    veh->SetHeading(h);
    veh->m_nHealth = 1000.0f;
    CWorld::Add(veh);
}

static void TeleportTo(float x, float y, float z)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return;
    CVector dst(x, y, z);
    CStreaming::LoadScene(dst);
    ped->Teleport(dst, false);
}

// ---- Menu Tree (all reVC categories + all 11 GTA:SA Cheat categories) ----

enum MenuPageId {
    PAGE_ROOT = 0,
    // Cheats + 11 iconic GTA:SA submenus
    PAGE_CHEATS,
    PAGE_CH_WEAPONS,
    PAGE_CH_WEATHER,
    PAGE_CH_WANTED,
    PAGE_CH_TIME,
    PAGE_CH_PEDS,
    PAGE_CH_VEHICLES,
    PAGE_CH_SPAWN_VEH,
    PAGE_CH_PLAYER,
    PAGE_CH_TRAFFIC,
    PAGE_CH_GANGS,
    PAGE_CH_MISC,
    // reVC 1:1 categories
    PAGE_TIME_WEATHER,
    PAGE_SPAWN,
    PAGE_GAME_TP,
    PAGE_CAM,
    PAGE_RENDER,
    PAGE_DEBUG_RENDER,
    PAGE_DEBUG,
    PAGE_COUNT
};

enum EntryKind {
    EK_SUBMENU,
    EK_CMD,
    EK_CHEAT_TOGGLE, // CCheat::m_aCheatsActive[arg] + optional fn
    EK_BOOL,
    EK_BOOL8,
    EK_INT,
    EK_FLOAT,
    EK_GFX_OPT,
    EK_INFO,
};

typedef void (*CmdFn)(int arg);
typedef void (*CheatFn)(void);
typedef void (*InfoFn)(char *buf, size_t sz);

struct MenuEntry {
    const char *labelEn;
    const char *labelRu;
    EntryKind kind;
    int subPage;
    CmdFn cmd;
    CheatFn cheatFn;
    int arg;
    bool *bPtr;
    bool8 *b8Ptr;
    int *iPtr;
    int iMin, iMax, iStep;
    float *fPtr;
    float fMin, fMax, fStep;
    InfoFn infoFn;
};

struct MenuPage {
    const char *titleEn;
    const char *titleRu;
    MenuEntry entries[32];
    int count;
    int selected;
    int scroll;
};

static MenuPage g_pages[PAGE_COUNT];
static int g_pageStack[8];
static int g_stackDepth = 0;

static int CurrentPage()
{
    return g_stackDepth > 0 ? g_pageStack[g_stackDepth - 1] : PAGE_ROOT;
}

// ---- Command callbacks ----

static void CmdCheatFn(int) {}
static void CmdApplyClock(int) { CClock::SetGameClock((uint8)g_clockHour, (uint8)g_clockMin, 1); }
static void CmdApplyWeather(int) { CWeather::ForceWeatherNow((short)g_weatherId); }
static void CmdReleaseWeather(int) { CWeather::ReleaseWeather(); }
static void CmdApplyTimeScale(int) { CTimer::ms_fTimeScale = g_timeScale; }
static void CmdSpawnModel(int id) { SpawnVehicleById(id > 0 ? id : g_spawnModelId); }
static void CmdResetCheats(int) { CCheat::ResetCheats(); g_godMode = false; }

static void CmdRepairVehicle(int)
{
    if (CVehicle *v = FindPlayerVehicle()) {
        v->m_nHealth = 1000.0f;
        v->Fix();
    }
}

static void CmdFlipVehicle(int)
{
    if (CVehicle *v = FindPlayerVehicle()) {
        CVector p = v->GetPosition();
        p.z += 1.2f;
        v->Teleport(p, false);
        v->SetHeading(v->GetHeading());
    }
}

static void CmdTeleportPreset(int idx)
{
    static const float kCoords[][3] = {
        {2495.0f, -1688.0f, 14.0f},   // 0: Grove Street
        {1415.0f, -807.0f, 85.0f},    // 1: Vinewood Sign
        {1960.0f, -2183.0f, 14.0f},   // 2: LS Airport
        {-2322.0f, -1637.0f, 484.0f}, // 3: Mount Chiliad
        {213.0f, 1906.0f, 18.0f},     // 4: Area 69
        {-2670.0f, 1595.0f, 217.0f},  // 5: SF Golden Gate
        {2024.0f, 1007.0f, 11.0f},    // 6: LV Four Dragons
        {370.0f, -2042.0f, 8.0f},     // 7: Santa Maria Beach
        {1258.0f, -785.0f, 92.0f},    // 8: Madd Dogg's Crib
        {-1970.0f, 288.0f, 35.0f},    // 9: Wang Cars SF
    };
    if (idx >= 0 && idx < 10)
        TeleportTo(kCoords[idx][0], kCoords[idx][1], kCoords[idx][2]);
}

static void CmdToggleRadar(int)
{
    FrontEndMenuManager.m_field24 = (FrontEndMenuManager.m_field24 + 1) % 3;
}

static void InfoFpsRes(char *buf, size_t sz)
{
    snprintf(buf, sz, "%.0f FPS | %dx%d", g_fpsSmoothed, (int)RsGlobal.screenWidth, (int)RsGlobal.screenHeight);
}

static void InfoPos(char *buf, size_t sz)
{
    if (CPlayerPed *ped = FindPlayerPed()) {
        CVector p = ped->GetPosition();
        snprintf(buf, sz, "%.1f, %.1f, %.1f", p.x, p.y, p.z);
    } else {
        snprintf(buf, sz, "N/A");
    }
}

static void InfoPools(char *buf, size_t sz)
{
    int peds = CPools::ms_pPedPool ? CPools::ms_pPedPool->GetNoOfUsedSpaces() : 0;
    int vehs = CPools::ms_pVehiclePool ? CPools::ms_pVehiclePool->GetNoOfUsedSpaces() : 0;
    int objs = CPools::ms_pObjectPool ? CPools::ms_pObjectPool->GetNoOfUsedSpaces() : 0;
    snprintf(buf, sz, "P:%d V:%d O:%d", peds, vehs, objs);
}

// ---- Builders ----

static void AddEntry(int pageId, const MenuEntry &e)
{
    MenuPage &p = g_pages[pageId];
    if (p.count < 32)
        p.entries[p.count++] = e;
}

static MenuEntry MakeSub(const char *en, const char *ru, int target)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_SUBMENU; e.subPage = target;
    return e;
}

static MenuEntry MakeCmd(const char *en, const char *ru, CmdFn fn, int arg = 0)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_CMD; e.cmd = fn; e.arg = arg;
    return e;
}

static MenuEntry MakeCheatAct(const char *en, const char *ru, CheatFn fn)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_CMD; e.cmd = CmdCheatFn; e.cheatFn = fn;
    return e;
}

static MenuEntry MakeCheatToggle(const char *en, const char *ru, int cheatId, CheatFn fn = NULL)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_CHEAT_TOGGLE; e.arg = cheatId; e.cheatFn = fn;
    return e;
}

static MenuEntry MakeBool(const char *en, const char *ru, bool *ptr)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_BOOL; e.bPtr = ptr;
    return e;
}

static MenuEntry MakeBool8(const char *en, const char *ru, bool8 *ptr)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_BOOL8; e.b8Ptr = ptr;
    return e;
}

static MenuEntry MakeInt(const char *en, const char *ru, int *ptr, int mn, int mx, int step, CmdFn onChange = NULL)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_INT; e.iPtr = ptr;
    e.iMin = mn; e.iMax = mx; e.iStep = step; e.cmd = onChange;
    return e;
}

static MenuEntry MakeFloat(const char *en, const char *ru, float *ptr, float mn, float mx, float step, CmdFn onChange = NULL)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_FLOAT; e.fPtr = ptr;
    e.fMin = mn; e.fMax = mx; e.fStep = step; e.cmd = onChange;
    return e;
}

static MenuEntry MakeGfx(const char *en, const char *ru, int gfxIdx)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_GFX_OPT; e.arg = gfxIdx;
    return e;
}

static MenuEntry MakeInfo(const char *en, const char *ru, InfoFn fn)
{
    MenuEntry e; memset(&e, 0, sizeof(e));
    e.labelEn = en; e.labelRu = ru; e.kind = EK_INFO; e.infoFn = fn;
    return e;
}

static void InitPages()
{
    if (g_initialized)
        return;
    memset(g_pages, 0, sizeof(g_pages));

    // ---- ROOT (all reVC categories) ----
    g_pages[PAGE_ROOT].titleEn = "Debug Menu";
    g_pages[PAGE_ROOT].titleRu = "Debug Меню";
    AddEntry(PAGE_ROOT, MakeSub("Cheats", "Читы", PAGE_CHEATS));
    AddEntry(PAGE_ROOT, MakeSub("Time & Weather", "Время и погода", PAGE_TIME_WEATHER));
    AddEntry(PAGE_ROOT, MakeSub("Spawn", "Спавн транспорта", PAGE_SPAWN));
    AddEntry(PAGE_ROOT, MakeSub("Game & Teleport", "Игра и телепорт", PAGE_GAME_TP));
    AddEntry(PAGE_ROOT, MakeSub("Cam", "Камера", PAGE_CAM));
    AddEntry(PAGE_ROOT, MakeSub("Render", "Рендер и графика", PAGE_RENDER));
    AddEntry(PAGE_ROOT, MakeSub("Debug Render", "Пост-эффекты", PAGE_DEBUG_RENDER));
    AddEntry(PAGE_ROOT, MakeSub("Debug", "Отладка и статистика", PAGE_DEBUG));

    // ---- CHEATS (11 iconic GTA:SA categories matching screenshot 1:1) ----
    g_pages[PAGE_CHEATS].titleEn = "Cheats";
    g_pages[PAGE_CHEATS].titleRu = "Читы";
    AddEntry(PAGE_CHEATS, MakeSub("Weapons", "Оружие", PAGE_CH_WEAPONS));
    AddEntry(PAGE_CHEATS, MakeSub("Weather", "Погода", PAGE_CH_WEATHER));
    AddEntry(PAGE_CHEATS, MakeSub("Wanted Level", "Уровень розыска", PAGE_CH_WANTED));
    AddEntry(PAGE_CHEATS, MakeSub("Time Cheats", "Читы на время", PAGE_CH_TIME));
    AddEntry(PAGE_CHEATS, MakeSub("Ped Cheats", "Читы на пешеходов", PAGE_CH_PEDS));
    AddEntry(PAGE_CHEATS, MakeSub("Vehicle Cheats", "Читы на транспорт", PAGE_CH_VEHICLES));
    AddEntry(PAGE_CHEATS, MakeSub("Spawn Vehicles", "Спавн транспорта", PAGE_CH_SPAWN_VEH));
    AddEntry(PAGE_CHEATS, MakeSub("Player Cheats", "Читы на игрока", PAGE_CH_PLAYER));
    AddEntry(PAGE_CHEATS, MakeSub("Traffic Cheats", "Читы на трафик", PAGE_CH_TRAFFIC));
    AddEntry(PAGE_CHEATS, MakeSub("Gang Cheats", "Читы на банды", PAGE_CH_GANGS));
    AddEntry(PAGE_CHEATS, MakeSub("Miscellaneous", "Разное", PAGE_CH_MISC));

    // 1. Weapons
    g_pages[PAGE_CH_WEAPONS].titleEn = "Weapons";
    g_pages[PAGE_CH_WEAPONS].titleRu = "Оружие";
    AddEntry(PAGE_CH_WEAPONS, MakeCheatAct("Weapon Set 1", "Набор оружия 1", CCheat::WeaponCheat1));
    AddEntry(PAGE_CH_WEAPONS, MakeCheatAct("Weapon Set 2", "Набор оружия 2", CCheat::WeaponCheat2));
    AddEntry(PAGE_CH_WEAPONS, MakeCheatAct("Weapon Set 3", "Набор оружия 3", CCheat::WeaponCheat3));
    AddEntry(PAGE_CH_WEAPONS, MakeCheatToggle("Infinite Ammo", "Бесконечные патроны", CCheat::AMMO_CHEAT));
    AddEntry(PAGE_CH_WEAPONS, MakeCheatAct("Hitman Weapon Skills", "Макс. навык оружия", CCheat::WeaponSkillsCheat));
    AddEntry(PAGE_CH_WEAPONS, MakeCheatToggle("Aim While Driving", "Стрельба из машины", CCheat::DRIVEBY_CHEAT, CCheat::DrivebyCheat));
    AddEntry(PAGE_CH_WEAPONS, MakeCheatAct("Give Parachute", "Выдать парашют", CCheat::ParachuteCheat));
    AddEntry(PAGE_CH_WEAPONS, MakeCheatAct("Spawn Jetpack", "Выдать джетпак", CCheat::JetpackCheat));

    // 2. Weather
    g_pages[PAGE_CH_WEATHER].titleEn = "Weather";
    g_pages[PAGE_CH_WEATHER].titleRu = "Погода";
    AddEntry(PAGE_CH_WEATHER, MakeCheatAct("Sunny Weather", "Солнечно", CCheat::SunnyWeatherCheat));
    AddEntry(PAGE_CH_WEATHER, MakeCheatAct("Extra Sunny", "Очень солнечно", CCheat::ExtraSunnyWeatherCheat));
    AddEntry(PAGE_CH_WEATHER, MakeCheatAct("Cloudy Weather", "Облачно", CCheat::CloudyWeatherCheat));
    AddEntry(PAGE_CH_WEATHER, MakeCheatAct("Rainy Weather", "Дождь", CCheat::RainyWeatherCheat));
    AddEntry(PAGE_CH_WEATHER, MakeCheatAct("Foggy Weather", "Туман", CCheat::FoggyWeatherCheat));
    AddEntry(PAGE_CH_WEATHER, MakeCheatAct("Storm", "Гроза", CCheat::StormCheat));
    AddEntry(PAGE_CH_WEATHER, MakeCheatAct("Sandstorm", "Песчаная буря", CCheat::SandstormCheat));
    AddEntry(PAGE_CH_WEATHER, MakeCheatToggle("Fast Weather", "Быстрая смена погоды", CCheat::FASTWEATHER_CHEAT));
    AddEntry(PAGE_CH_WEATHER, MakeCmd("Release Weather", "Сбросить погоду", CmdReleaseWeather));

    // 3. Wanted Level
    g_pages[PAGE_CH_WANTED].titleEn = "Wanted Level";
    g_pages[PAGE_CH_WANTED].titleRu = "Розыск";
    AddEntry(PAGE_CH_WANTED, MakeCheatAct("Wanted Level Up (+2)", "Повысить розыск (+2)", CCheat::WantedLevelUpCheat));
    AddEntry(PAGE_CH_WANTED, MakeCheatAct("Clear Wanted Level", "Снять розыск", CCheat::WantedLevelDownCheat));
    AddEntry(PAGE_CH_WANTED, MakeCheatToggle("Never Wanted", "Отключить полицию", CCheat::NOTWANTED_CHEAT, CCheat::NotWantedCheat));
    AddEntry(PAGE_CH_WANTED, MakeCheatAct("6 Stars Wanted", "Макс. розыск (6 звёзд)", CCheat::WantedCheat));

    // 4. Time Cheats
    g_pages[PAGE_CH_TIME].titleEn = "Time Cheats";
    g_pages[PAGE_CH_TIME].titleRu = "Время";
    AddEntry(PAGE_CH_TIME, MakeCheatAct("Fast Time", "Ускорить время", CCheat::FastTimeCheat));
    AddEntry(PAGE_CH_TIME, MakeCheatAct("Slow Time", "Замедлить время", CCheat::SlowTimeCheat));
    AddEntry(PAGE_CH_TIME, MakeCheatToggle("Always Midnight", "Вечная полночь", CCheat::MIDNIGHT_CHEAT, CCheat::MidnightCheat));
    AddEntry(PAGE_CH_TIME, MakeCheatToggle("Orange Sky (21:00)", "Оранжевый закат", CCheat::DUSK_CHEAT, CCheat::DuskCheat));
    AddEntry(PAGE_CH_TIME, MakeBool("Freeze Clock", "Заморозить часы", &g_freezeClock));

    // 5. Ped Cheats
    g_pages[PAGE_CH_PEDS].titleEn = "Ped Cheats";
    g_pages[PAGE_CH_PEDS].titleRu = "Пешеходы";
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Mayhem / Ped Riot", "Хаос пешеходов", CCheat::MAYHEM_CHEAT, CCheat::MayhemCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Everybody Attacks You", "Все атакуют игрока", CCheat::EVERYBODYATTACKSPLAYER_CHEAT, CCheat::EverybodyAttacksPlayerCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Weapons For All", "Оружие у всех", CCheat::WEAPONSFORALL_CHEAT));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("City Riot Mode", "Режим бунта", CCheat::RIOT_CHEAT, CCheat::RiotCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Elvis Lives", "Элвис жив", CCheat::ELVISLIVES_CHEAT, CCheat::ElvisLivesCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Beach Party", "Пляжная вечеринка", CCheat::BEACHPARTY_CHEAT, CCheat::BeachPartyCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Ninja Theme", "Тема ниндзя", CCheat::NINJA_CHEAT, CCheat::NinjaCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Funhouse / Clowns", "Клоуны", CCheat::FUNHOUSE_CHEAT, CCheat::FunhouseCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Countryside Invasion", "Деревенская тема", CCheat::COUNTRYSIDEINVASION_CHEAT, CCheat::CountrysideInvasionCheat));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Pimp Mode", "Режим сутенёра", CCheat::PIMP_CHEAT));
    AddEntry(PAGE_CH_PEDS, MakeCheatToggle("Love Conquers All", "Все влюблены в CJ", CCheat::LOVECONQUERSALL_CHEAT, CCheat::LoveConquersAllCheat));

    // 6. Vehicle Cheats
    g_pages[PAGE_CH_VEHICLES].titleEn = "Vehicle Cheats";
    g_pages[PAGE_CH_VEHICLES].titleRu = "Транспорт";
    AddEntry(PAGE_CH_VEHICLES, MakeCheatAct("Blow Up All Cars", "Взорвать все машины", CCheat::BlowUpCarsCheat));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Pink Cars", "Розовые машины", CCheat::PINKCARS_CHEAT, CCheat::PinkCarsCheat));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Black Cars", "Чёрные машины", CCheat::BLACKCARS_CHEAT, CCheat::BlackCarsCheat));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Flying Cars", "Летающие машины", CCheat::FLYINGCARS_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Flying Boats", "Летающие лодки", CCheat::FLYINGFISH_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Drive On Water", "Езда по воде", CCheat::BACKTOTHEFUTURE_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Invisible Cars", "Невидимые машины", CCheat::ONLYRENDERWHEELS_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Perfect Handling", "Идеальное управление", CCheat::STRONGGRIP_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("All Cars Have Nitro", "Нитро на всех авто", CCheat::NITRO_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Cars Float Away", "Машины улетают", CCheat::SUPERPOWERCAR_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Tank Mode (Touch=Boom)", "Режим танка", CCheat::VEHICLEOFDEATH_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("All Cars Are Fast", "Только спорткары", CCheat::ALLCARSAREGREAT_CHEAT, CCheat::AllCarsAreGreatCheat));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("All Cars Are Junk", "Только старые авто", CCheat::ALLCARSARESHIT_CHEAT, CCheat::AllCarsAreShitCheat));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Taxi Nitro + Jump", "Нитро у такси", CCheat::TAXINITRO_CHEAT));
    AddEntry(PAGE_CH_VEHICLES, MakeCheatToggle("Huge BMX Bunny Hop", "Огромный прыжок BMX", CCheat::CJPHONEHOME_CHEAT));

    // 7. Spawn Vehicles (all official cheat vehicles)
    g_pages[PAGE_CH_SPAWN_VEH].titleEn = "Spawn Vehicles";
    g_pages[PAGE_CH_SPAWN_VEH].titleRu = "Спавн авто";
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Rhino Tank", "Танк Rhino", CCheat::TankCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Hydra Jet", "Истребитель Hydra", CCheat::FlyboyCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Hunter (Apache)", "Вертолёт Hunter", CCheat::ApacheCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Monster Truck", "Монстр-трак", CCheat::MonsterTruckCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Stunt Plane", "Кукурузник Stunt", CCheat::StuntPlaneCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Vortex Hovercraft", "Вездеход Vortex", CCheat::VortexCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Quadbike", "Квадроцикл Quad", CCheat::QuadCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Bloodring Banger", "Bloodring Banger", CCheat::StockCarCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Hotring Racer #1", "Hotring Racer #1", CCheat::StockCar2Cheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Hotring Racer #2", "Hotring Racer #2", CCheat::StockCar3Cheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Rancher", "Rancher", CCheat::StockCar4Cheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Romero Hearse", "Катафалк Romero", CCheat::HearseCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Stretch Limo", "Лимузин Stretch", CCheat::LovefistCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Trashmaster", "Мусоровоз", CCheat::TrashmasterCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Caddy Golfcart", "Гольф-кар Caddy", CCheat::GolfcartCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Tanker + Trailer", "Тягач с прицепом", CCheat::TankerCheat));
    AddEntry(PAGE_CH_SPAWN_VEH, MakeCheatAct("Bulldozer", "Бульдозер Dozer", CCheat::DozerCheat));

    // 8. Player Cheats
    g_pages[PAGE_CH_PLAYER].titleEn = "Player Cheats";
    g_pages[PAGE_CH_PLAYER].titleRu = "Игрок";
    AddEntry(PAGE_CH_PLAYER, MakeCheatAct("Health + Armor + $250K", "Здоровье + Броня + $250K", CCheat::MoneyArmourHealthCheat));
    AddEntry(PAGE_CH_PLAYER, MakeBool("God Mode (Full HP/AP)", "Бессмертие (God Mode)", &g_godMode));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Bulletproof", "Неуязвимость от пуль", CCheat::BULLETPROOF_CHEAT));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Infinite Oxygen", "Бесконечный кислород", CCheat::SCUBA_CHEAT));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Never Hungry", "Без голода", CCheat::NOFOOD_CHEAT));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Mega Jump", "Супер-прыжок", CCheat::HIGHJUMP_CHEAT));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Super Punch", "Супер-удар", CCheat::SUPERPUNCH_CHEAT));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Adrenaline Mode", "Режим адреналина", CCheat::ADRENALINE_CHEAT, CCheat::AdrenalineCheat));
    AddEntry(PAGE_CH_PLAYER, MakeCheatAct("Max Muscle", "Макс. мускулы", CCheat::MuscleCheat));
    AddEntry(PAGE_CH_PLAYER, MakeCheatAct("Max Fat", "Макс. жир", CCheat::FatCheat));
    AddEntry(PAGE_CH_PLAYER, MakeCheatAct("Skinny", "Худой", CCheat::SkinnyCheat));
    AddEntry(PAGE_CH_PLAYER, MakeCheatAct("Max Stamina", "Макс. выносливость", CCheat::StaminaCheat));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Max Respect", "Макс. авторитет", CCheat::RESPECT_CHEAT));
    AddEntry(PAGE_CH_PLAYER, MakeCheatToggle("Max Sex Appeal", "Макс. привлекательность", CCheat::SEXAPPEAL_CHEAT));
    AddEntry(PAGE_CH_PLAYER, MakeCheatAct("Max Vehicle Skills", "Макс. навык вождения", CCheat::VehicleSkillsCheat));
    AddEntry(PAGE_CH_PLAYER, MakeCheatAct("Suicide", "Самоубийство", CCheat::SuicideCheat));

    // 9. Traffic Cheats
    g_pages[PAGE_CH_TRAFFIC].titleEn = "Traffic Cheats";
    g_pages[PAGE_CH_TRAFFIC].titleRu = "Трафик";
    AddEntry(PAGE_CH_TRAFFIC, MakeCheatToggle("All Green Lights", "Все светофоры зелёные", CCheat::TRAFFICLIGHTS_CHEAT));
    AddEntry(PAGE_CH_TRAFFIC, MakeCheatToggle("Aggressive Drivers", "Агрессивные водители", CCheat::MADDRIVERS_CHEAT));
    AddEntry(PAGE_CH_TRAFFIC, MakeCheatToggle("Reduced Traffic", "Пустые улицы", CCheat::WASTELAND_CHEAT));

    // 10. Gang Cheats
    g_pages[PAGE_CH_GANGS].titleEn = "Gang Cheats";
    g_pages[PAGE_CH_GANGS].titleRu = "Банды";
    AddEntry(PAGE_CH_GANGS, MakeCheatToggle("Gangs Everywhere", "Банды повсюду", CCheat::GANGS_CHEAT, CCheat::GangsCheat));
    AddEntry(PAGE_CH_GANGS, MakeCheatToggle("Gang Control Streets", "Улицы под бандами", CCheat::GANGLAND_CHEAT, CCheat::GangLandCheat));
    AddEntry(PAGE_CH_GANGS, MakeCheatToggle("Recruit Anyone (9mm)", "Нанять любого (9мм)", CCheat::RECRUITME_CHEAT));
    AddEntry(PAGE_CH_GANGS, MakeCheatToggle("Recruit Anyone (AK-47)", "Нанять любого (AK-47)", CCheat::RECRUITME_AK47_CHEAT));
    AddEntry(PAGE_CH_GANGS, MakeCheatToggle("Recruit Anyone (RPG)", "Нанять любого (РПГ)", CCheat::RECRUITME_ROCKET_CHEAT));

    // 11. Miscellaneous
    g_pages[PAGE_CH_MISC].titleEn = "Miscellaneous";
    g_pages[PAGE_CH_MISC].titleRu = "Разное";
    AddEntry(PAGE_CH_MISC, MakeCmd("Repair Current Vehicle", "Починить машину", CmdRepairVehicle));
    AddEntry(PAGE_CH_MISC, MakeCmd("Flip Current Vehicle", "Перевернуть машину", CmdFlipVehicle));
    AddEntry(PAGE_CH_MISC, MakeCmd("Reset All Cheats", "Сбросить все читы", CmdResetCheats));

    // ---- TIME & WEATHER (reVC 1:1) ----
    g_pages[PAGE_TIME_WEATHER].titleEn = "Time & Weather";
    g_pages[PAGE_TIME_WEATHER].titleRu = "Время и погода";
    AddEntry(PAGE_TIME_WEATHER, MakeInt("Current Hour", "Текущий час", &g_clockHour, 0, 23, 1, CmdApplyClock));
    AddEntry(PAGE_TIME_WEATHER, MakeInt("Current Minute", "Текущая минута", &g_clockMin, 0, 59, 5, CmdApplyClock));
    AddEntry(PAGE_TIME_WEATHER, MakeBool("Freeze Clock", "Заморозить время", &g_freezeClock));
    AddEntry(PAGE_TIME_WEATHER, MakeFloat("Time Scale", "Скорость времени", &g_timeScale, 0.1f, 4.0f, 0.1f, CmdApplyTimeScale));
    AddEntry(PAGE_TIME_WEATHER, MakeInt("Weather ID", "Погода ID", &g_weatherId, 0, 22, 1, CmdApplyWeather));
    AddEntry(PAGE_TIME_WEATHER, MakeCmd("Force Weather", "Применить погоду", CmdApplyWeather));
    AddEntry(PAGE_TIME_WEATHER, MakeCmd("Release Weather", "Сбросить погоду", CmdReleaseWeather));

    // ---- SPAWN (reVC 1:1) ----
    g_pages[PAGE_SPAWN].titleEn = "Spawn";
    g_pages[PAGE_SPAWN].titleRu = "Спавн";
    AddEntry(PAGE_SPAWN, MakeInt("Spawn Car ID", "ID машины", &g_spawnModelId, 400, 611, 1));
    AddEntry(PAGE_SPAWN, MakeInt("First Colour", "Цвет 1", &g_carCol1, 0, 255, 1));
    AddEntry(PAGE_SPAWN, MakeInt("Second Colour", "Цвет 2", &g_carCol2, 0, 255, 1));
    AddEntry(PAGE_SPAWN, MakeCmd("Spawn Selected Car", "Заспавнить выбранную", CmdSpawnModel, 0));
    AddEntry(PAGE_SPAWN, MakeCmd("Infernus", "Infernus", CmdSpawnModel, 411));
    AddEntry(PAGE_SPAWN, MakeCmd("Cheetah", "Cheetah", CmdSpawnModel, 415));
    AddEntry(PAGE_SPAWN, MakeCmd("Banshee", "Banshee", CmdSpawnModel, 429));
    AddEntry(PAGE_SPAWN, MakeCmd("Turismo", "Turismo", CmdSpawnModel, 451));
    AddEntry(PAGE_SPAWN, MakeCmd("Bullet", "Bullet", CmdSpawnModel, 541));
    AddEntry(PAGE_SPAWN, MakeCmd("Sultan", "Sultan", CmdSpawnModel, 560));
    AddEntry(PAGE_SPAWN, MakeCmd("Elegy", "Elegy", CmdSpawnModel, 562));
    AddEntry(PAGE_SPAWN, MakeCmd("NRG-500", "NRG-500", CmdSpawnModel, 522));
    AddEntry(PAGE_SPAWN, MakeCmd("Sanchez", "Sanchez", CmdSpawnModel, 468));
    AddEntry(PAGE_SPAWN, MakeCmd("BMX", "BMX", CmdSpawnModel, 481));
    AddEntry(PAGE_SPAWN, MakeCmd("Hydra", "Hydra", CmdSpawnModel, 520));
    AddEntry(PAGE_SPAWN, MakeCmd("Hunter", "Hunter", CmdSpawnModel, 425));
    AddEntry(PAGE_SPAWN, MakeCmd("Maverick", "Maverick", CmdSpawnModel, 487));
    AddEntry(PAGE_SPAWN, MakeCmd("Shamal", "Shamal", CmdSpawnModel, 519));
    AddEntry(PAGE_SPAWN, MakeCmd("Rhino", "Rhino", CmdSpawnModel, 432));
    AddEntry(PAGE_SPAWN, MakeCmd("Police LS", "Полиция LS", CmdSpawnModel, 596));
    AddEntry(PAGE_SPAWN, MakeCmd("FBI Rancher", "FBI Rancher", CmdSpawnModel, 490));
    AddEntry(PAGE_SPAWN, MakeCmd("Taxi", "Такси", CmdSpawnModel, 420));
    AddEntry(PAGE_SPAWN, MakeCmd("Jetmax Boat", "Катер Jetmax", CmdSpawnModel, 493));

    // ---- GAME & TELEPORT (reVC 1:1) ----
    g_pages[PAGE_GAME_TP].titleEn = "Game & Teleport";
    g_pages[PAGE_GAME_TP].titleRu = "Телепорт";
    AddEntry(PAGE_GAME_TP, MakeCmd("Grove Street", "Гроув-Стрит", CmdTeleportPreset, 0));
    AddEntry(PAGE_GAME_TP, MakeCmd("Vinewood Sign", "Знак Вайнвуд", CmdTeleportPreset, 1));
    AddEntry(PAGE_GAME_TP, MakeCmd("LS Airport", "Аэропорт Лос-Сантоса", CmdTeleportPreset, 2));
    AddEntry(PAGE_GAME_TP, MakeCmd("Mount Chiliad", "Гора Чилиад", CmdTeleportPreset, 3));
    AddEntry(PAGE_GAME_TP, MakeCmd("Area 69", "Зона 69", CmdTeleportPreset, 4));
    AddEntry(PAGE_GAME_TP, MakeCmd("SF Golden Gate", "Мост Сан-Фиерро", CmdTeleportPreset, 5));
    AddEntry(PAGE_GAME_TP, MakeCmd("LV Four Dragons", "Казино Лас-Вентурас", CmdTeleportPreset, 6));
    AddEntry(PAGE_GAME_TP, MakeCmd("Santa Maria Beach", "Пляж Санта-Мария", CmdTeleportPreset, 7));
    AddEntry(PAGE_GAME_TP, MakeCmd("Madd Dogg's Crib", "Особняк Мэдд Догга", CmdTeleportPreset, 8));
    AddEntry(PAGE_GAME_TP, MakeCmd("Wang Cars (SF)", "Автосалон Wang Cars", CmdTeleportPreset, 9));

    // ---- CAM (reVC 1:1) ----
    g_pages[PAGE_CAM].titleEn = "Camera";
    g_pages[PAGE_CAM].titleRu = "Камера";
    AddEntry(PAGE_CAM, MakeGfx("FOV Boost", "Угол обзора (FOV)", 7));
    AddEntry(PAGE_CAM, MakeInfo("Player XYZ", "Координаты", InfoPos));

    // ---- RENDER (reVC 1:1 + 4K/8K Enhanced Graphics) ----
    g_pages[PAGE_RENDER].titleEn = "Render";
    g_pages[PAGE_RENDER].titleRu = "Рендер и графика";
    AddEntry(PAGE_RENDER, MakeBool8("Draw HUD", "Показывать HUD", &FrontEndMenuManager.m_PrefsDisplayHud));
    AddEntry(PAGE_RENDER, MakeCmd("Cycle Radar Mode", "Режим радара", CmdToggleRadar));
    AddEntry(PAGE_RENDER, MakeBool8("Frame Limiter", "Ограничитель кадров", &FrontEndMenuManager.m_PrefsFrameLimiter));
    AddEntry(PAGE_RENDER, MakeGfx("Target FPS", "Целевой FPS", 11));
    AddEntry(PAGE_RENDER, MakeGfx("High-FPS Fix (>30)", "Фикс >30 FPS", 12));
    AddEntry(PAGE_RENDER, MakeGfx("Graphics Preset", "Пресет графики", 0));
    AddEntry(PAGE_RENDER, MakeGfx("Display Mode", "Режим экрана", 1));
    AddEntry(PAGE_RENDER, MakeGfx("Render Scale", "Масштаб рендера", 2));
    AddEntry(PAGE_RENDER, MakeGfx("HUD Scale", "Масштаб HUD", 10));
    AddEntry(PAGE_RENDER, MakeGfx("Anisotropic Filter", "Анизотропия", 3));
    AddEntry(PAGE_RENDER, MakeGfx("VSync", "Верт. синхронизация", 4));
    AddEntry(PAGE_RENDER, MakeGfx("LOD Distance", "Дальность LOD", 5));
    AddEntry(PAGE_RENDER, MakeGfx("Draw Distance", "Дальность прорисовки", 6));
    AddEntry(PAGE_RENDER, MakeGfx("Color Filter", "Цветовой фильтр", 8));
    AddEntry(PAGE_RENDER, MakeGfx("Heat Haze", "Эффект жары", 9));

    // ---- DEBUG RENDER (reVC 1:1 PostFX & Render toggles) ----
    g_pages[PAGE_DEBUG_RENDER].titleEn = "Debug Render";
    g_pages[PAGE_DEBUG_RENDER].titleRu = "Пост-эффекты";
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Disable All PostFX", "Откл. все пост-эффекты", &CPostEffects::m_bDisableAllPostEffect));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Radiosity (PS2 Glow)", "Свечение (Radiosity)", &CPostEffects::m_bRadiosity));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Fog FX", "Эффект тумана", &CPostEffects::m_bFog));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Night Vision", "Ночное видение", &CPostEffects::m_bNightVision));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Infrared Vision", "Тепловизор", &CPostEffects::m_bInfraredVision));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("CCTV Overlay", "Режим камеры CCTV", &CPostEffects::m_bCCTV));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Darkness Filter", "Фильтр темноты", &CPostEffects::m_bDarknessFilter));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Speed Blur FX", "Размытие скорости", &CPostEffects::m_bSpeedFX));
    AddEntry(PAGE_DEBUG_RENDER, MakeBool("Water Reflection FX", "Отражения воды", &CPostEffects::m_waterEnable));

    // ---- DEBUG (reVC 1:1) ----
    g_pages[PAGE_DEBUG].titleEn = "Debug";
    g_pages[PAGE_DEBUG].titleRu = "Отладка";
    AddEntry(PAGE_DEBUG, MakeBool("Show FPS/XYZ HUD", "Показать HUD (FPS/XYZ)", &g_showStatsHud));
    AddEntry(PAGE_DEBUG, MakeInfo("Perf", "Кадры", InfoFpsRes));
    AddEntry(PAGE_DEBUG, MakeInfo("Coords", "Координаты", InfoPos));
    AddEntry(PAGE_DEBUG, MakeInfo("Pools", "Пулы", InfoPools));

    g_pageStack[0] = PAGE_ROOT;
    g_stackDepth = 1;
    g_initialized = true;
}

static void AdjustEntry(MenuEntry &e, int dir, bool fast)
{
    int mult = fast ? 10 : 1;
    switch (e.kind) {
    case EK_CHEAT_TOGGLE:
        if (e.cheatFn)
            e.cheatFn();
        else if (e.arg >= 0 && e.arg < CCheat::NUM_CHEATS)
            CCheat::ActivateCheat((uint32)e.arg);
        break;
    case EK_BOOL:
        if (e.bPtr)
            *e.bPtr = !(*e.bPtr);
        break;
    case EK_BOOL8:
        if (e.b8Ptr)
            *e.b8Ptr = !(*e.b8Ptr);
        break;
    case EK_INT:
        if (e.iPtr) {
            int v = *e.iPtr + dir * e.iStep * mult;
            if (v > e.iMax) v = e.iMin;
            if (v < e.iMin) v = e.iMax;
            *e.iPtr = v;
            if (e.cmd) e.cmd(0);
        }
        break;
    case EK_FLOAT:
        if (e.fPtr) {
            float v = *e.fPtr + (float)dir * e.fStep * (float)mult;
            if (v > e.fMax) v = e.fMax;
            if (v < e.fMin) v = e.fMin;
            *e.fPtr = v;
            if (e.cmd) e.cmd(0);
        }
        break;
    case EK_GFX_OPT:
        switch (e.arg) {
        case 0: PortGraphics_CyclePreset(dir); PortWindowRequestDynamicResize(); break;
        case 1: PortGraphics_CycleDisplayMode(dir); PortWindowApplyDisplayMode(); break;
        case 2: PortGraphics_CycleRenderScale(dir); PortWindowRequestDynamicResize(); break;
        case 3: PortGraphics_CycleAnisotropy(dir); break;
        case 4: PortGraphics_CycleVsync(dir); break;
        case 5: PortGraphics_CycleLodScale(dir); break;
        case 6: PortGraphics_CycleDrawDist(dir); break;
        case 7: PortGraphics_CycleFovBoost(dir); break;
        case 8: PortGraphics_CycleColorFilter(dir); break;
        case 9: PortGraphics_CycleHeatHaze(dir); break;
        case 10: PortGraphics_CycleHudScale(dir); break;
        case 11: PortGraphics_CycleTargetFps(dir); break;
        case 12: PortGraphics_CycleHighFpsFix(dir); break;
        }
        break;
    default:
        break;
    }
}

static void FormatEntryLine(const MenuEntry &e, char *out, size_t sz, bool *isOnOut)
{
    if (isOnOut) *isOnOut = false;
    const char *lbl = L(e.labelEn, e.labelRu);
    switch (e.kind) {
    case EK_CHEAT_TOGGLE: {
        bool on = (e.arg >= 0 && e.arg < CCheat::NUM_CHEATS) ? (CCheat::IsCheatActive((uint32)e.arg) != 0) : false;
        if (isOnOut) *isOnOut = on;
        snprintf(out, sz, "%s: %s", lbl, on ? L("ON", "ВКЛ") : L("OFF", "ВЫКЛ"));
        break;
    }
    case EK_BOOL: {
        bool on = e.bPtr ? *e.bPtr : false;
        if (isOnOut) *isOnOut = on;
        snprintf(out, sz, "%s: %s", lbl, on ? L("ON", "ВКЛ") : L("OFF", "ВЫКЛ"));
        break;
    }
    case EK_BOOL8: {
        bool on = e.b8Ptr ? (*e.b8Ptr != 0) : false;
        if (isOnOut) *isOnOut = on;
        snprintf(out, sz, "%s: %s", lbl, on ? L("ON", "ВКЛ") : L("OFF", "ВЫКЛ"));
        break;
    }
    case EK_INT:
        snprintf(out, sz, "%s: < %d >", lbl, e.iPtr ? *e.iPtr : 0);
        break;
    case EK_FLOAT:
        snprintf(out, sz, "%s: < %.1f >", lbl, e.fPtr ? *e.fPtr : 0.0f);
        break;
    case EK_GFX_OPT: {
        char val[64];
        PortGraphics_FormatValue(e.arg, val, sizeof(val));
        snprintf(out, sz, "%s: < %s >", lbl, val);
        break;
    }
    case EK_INFO: {
        char val[96];
        val[0] = '\0';
        if (e.infoFn) e.infoFn(val, sizeof(val));
        snprintf(out, sz, "%s: %s", lbl, val);
        break;
    }
    default:
        snprintf(out, sz, "%s", lbl);
        break;
    }
}

}  // namespace

extern "C" int DebugMenu_HandleKey(int sdlSym, int sdlMod, int down)
{
    if (!down)
        return g_open ? 1 : 0;

    bool ctrlOrGui = (sdlMod & (KMOD_CTRL | KMOD_GUI)) != 0;
    bool shift = (sdlMod & KMOD_SHIFT) != 0;

    // Toggle hotkey: F9, Insert, or Ctrl+M / Cmd+M
    if (sdlSym == SDLK_F9 || sdlSym == SDLK_INSERT || (ctrlOrGui && sdlSym == SDLK_m)) {
        InitPages();
        g_open = !g_open;
        if (g_open) {
            g_clockHour = CClock::ms_nGameClockHours;
            g_clockMin = CClock::ms_nGameClockMinutes;
            g_timeScale = CTimer::ms_fTimeScale;
        }
        return 1;
    }

    if (!g_open)
        return 0;

    MenuPage &page = g_pages[CurrentPage()];
    const int kVisibleRows = 13;

    switch (sdlSym) {
    case SDLK_UP:
    case SDLK_KP_8:
        if (page.count > 0) {
            page.selected = (page.selected - 1 + page.count) % page.count;
            if (page.selected < page.scroll)
                page.scroll = page.selected;
            if (page.selected >= page.scroll + kVisibleRows)
                page.scroll = page.selected - kVisibleRows + 1;
        }
        return 1;
    case SDLK_DOWN:
    case SDLK_KP_2:
        if (page.count > 0) {
            page.selected = (page.selected + 1) % page.count;
            if (page.selected < page.scroll)
                page.scroll = page.selected;
            if (page.selected >= page.scroll + kVisibleRows)
                page.scroll = page.selected - kVisibleRows + 1;
        }
        return 1;
    case SDLK_LEFT:
    case SDLK_KP_4:
        if (page.selected >= 0 && page.selected < page.count)
            AdjustEntry(page.entries[page.selected], -1, shift);
        return 1;
    case SDLK_RIGHT:
    case SDLK_KP_6:
        if (page.selected >= 0 && page.selected < page.count)
            AdjustEntry(page.entries[page.selected], 1, shift);
        return 1;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        if (page.selected >= 0 && page.selected < page.count) {
            MenuEntry &e = page.entries[page.selected];
            if (e.kind == EK_SUBMENU && g_stackDepth < 8) {
                g_pageStack[g_stackDepth++] = e.subPage;
            } else if (e.kind == EK_CMD) {
                if (e.cheatFn) e.cheatFn();
                else if (e.cmd) e.cmd(e.arg);
            } else {
                AdjustEntry(e, 1, shift);
            }
        }
        return 1;
    case SDLK_BACKSPACE:
    case SDLK_ESCAPE:
        if (g_stackDepth > 1)
            g_stackDepth--;
        else
            g_open = false;
        return 1;
    default:
        return 0;
    }
}

extern "C" int DebugMenu_IsOpen(void)
{
    return g_open ? 1 : 0;
}

extern "C" void DebugMenu_Render(void)
{
    float dt = CTimer::ms_fTimeStep / 50.0f;
    if (dt > 0.0005f && dt < 1.0f) {
        float instFps = 1.0f / dt;
        g_fpsSmoothed = g_fpsSmoothed * 0.92f + instFps * 0.08f;
    }

    if (g_godMode) {
        if (CPlayerPed *ped = FindPlayerPed()) {
            ped->m_nHealth = 100.0f;
            ped->m_nArmour = 100.0f;
        }
    }
    if (g_freezeClock) {
        CClock::SetGameClock((uint8)g_clockHour, (uint8)g_clockMin, 1);
    }

    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    if (sw < 320.0f || sh < 240.0f)
        return;

    float hudScale = PortGraphics_GetHudScale((int)sw, (int)sh);
    float uiY = (sh / 1080.0f) * hudScale;
    float uiX = uiY;  // Hor+ square pixel scaling — crisp & compact on 1080p, 4K, 8K

    // Optional compact Stats HUD strip (top-left/right when enabled)
    if (g_showStatsHud) {
        char infoRaw[128], infoGame[128];
        if (CPlayerPed *ped = FindPlayerPed()) {
            CVector p = ped->GetPosition();
            snprintf(infoRaw, sizeof(infoRaw), "%.0f FPS | %dx%d | %.0f, %.0f, %.0f",
                     g_fpsSmoothed, (int)sw, (int)sh, p.x, p.y, p.z);
        } else {
            snprintf(infoRaw, sizeof(infoRaw), "%.0f FPS | %dx%d", g_fpsSmoothed, (int)sw, (int)sh);
        }
        Utf8ToGameStr(infoRaw, infoGame, sizeof(infoGame));

        float pad = 12.0f * uiY;
        float barW = 330.0f * uiX;
        float barH = 26.0f * uiY;
        float x0 = pad;
        float y0 = pad;
        CSprite2d::DrawRect(CRect(x0, y0, x0 + barW, y0 + barH), CRGBA(0, 0, 0, 170));
        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetEdge(1);
        CFont::SetDropColor(CRGBA(0, 0, 0, 220));
        CFont::SetColor(CRGBA(210, 235, 255, 255));
        CFont::SetScale(uiX * 0.44f, uiY * 0.72f);
        CFont::PrintString(x0 + 8.0f * uiX, y0 + 3.0f * uiY, infoGame);
        CFont::RenderFontBuffer();
    }

    if (!g_open)
        return;

    InitPages();
    MenuPage &page = g_pages[CurrentPage()];

    // ---- Authentic GTA:SA Centered Translucent Box + Gothic Title (1:1 from screenshot) ----
    const int kVisibleRows = 13;
    int shown = page.count < kVisibleRows ? page.count : kVisibleRows;

    float boxW = 470.0f * uiX;
    if (boxW > sw * 0.65f) boxW = sw * 0.65f;
    float rowH = 34.0f * uiY;
    float topPad = 48.0f * uiY;
    float botPad = 24.0f * uiY;
    float boxH = topPad + (float)shown * rowH + botPad;
    float boxX = (sw - boxW) * 0.5f;
    float boxY = (sh - boxH) * 0.5f;

    // Centered translucent black panel (exact GTA:SA style)
    CSprite2d::DrawRect(CRect(boxX, boxY, boxX + boxW, boxY + boxH), CRGBA(0, 0, 0, 178));

    // Iconic Gothic / Diploma white title overlapping top-left corner of the dark box!
    char titleBuf[128];
    Utf8ToGameStr(L(page.titleEn, page.titleRu), titleBuf, sizeof(titleBuf));
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(IsRu() ? FO_FONT_STYLE_BANK : FO_FONT_STYLE_BANK);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetEdge(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetColor(CRGBA(255, 255, 255, 255));
    CFont::SetScale(uiX * 0.92f, uiY * 1.45f);
    CFont::PrintString(boxX + 18.0f * uiX, boxY - 22.0f * uiY, titleBuf);

    // Centered GTA:SA steel-blue menu entries with bright white highlight for active row
    float centerX = boxX + boxW * 0.5f;
    float y = boxY + topPad;

    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(boxW - 24.0f * uiX);
    CFont::SetEdge(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 235));

    for (int i = 0; i < shown; i++) {
        int idx = page.scroll + i;
        if (idx >= page.count)
            break;
        const MenuEntry &e = page.entries[idx];
        bool isSel = (idx == page.selected);
        bool isOn = false;

        char lineRaw[160], lineBuf[160];
        FormatEntryLine(e, lineRaw, sizeof(lineRaw), &isOn);
        Utf8ToGameStr(lineRaw, lineBuf, sizeof(lineBuf));

        CFont::SetScale(uiX * (isSel ? 0.60f : 0.56f), uiY * (isSel ? 0.96f : 0.90f));
        if (isSel)
            CFont::SetColor(CRGBA(235, 246, 255, 255));       // bright GTA:SA selected white-blue
        else if (isOn)
            CFont::SetColor(CRGBA(140, 225, 160, 245));       // subtle green for active cheats
        else
            CFont::SetColor(CRGBA(102, 138, 178, 240));       // iconic GTA:SA steel-blue

        CFont::PrintString(centerX, y, lineBuf);
        y += rowH;
    }

    // Scroll indicator if page has more entries
    if (page.count > kVisibleRows) {
        char scrollBuf[32];
        snprintf(scrollBuf, sizeof(scrollBuf), "%d / %d", page.selected + 1, page.count);
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetEdge(1);
        CFont::SetScale(uiX * 0.38f, uiY * 0.62f);
        CFont::SetColor(CRGBA(175, 195, 215, 215));
        CFont::PrintString(boxX + boxW - 12.0f * uiX, boxY + boxH - 18.0f * uiY, scrollBuf);
    }

    CFont::RenderFontBuffer();
}

extern "C" void DebugMenu_Shutdown(void)
{
    g_open = false;
}

// openSAMP Web — Interactive Sandbox / Freeroam Gamemode (open.mp + SA-MP 0.3.7-R5)
// Encoded as UTF-8 in repo; convert to Windows-1251 via iconv before compiling with pawncc
// so Russian text displays identically in openSAMP Web & classic SA-MP 0.3.7 clients.

#include <open.mp>

#pragma dynamic 16384

#define MAX_PLAYER_VEHICLES_SB  5
#define MAX_PLAYER_OBJECTS_SB   30

#define DLG_MAIN        100
#define DLG_VEH_CAT     101
#define DLG_VEH_SPORT   102
#define DLG_VEH_BIKE    103
#define DLG_VEH_AIR     104
#define DLG_VEH_OFF     105
#define DLG_VEH_BOAT    106
#define DLG_VEH_CUSTOM  107
#define DLG_TELEPORT    108
#define DLG_GOTO_PLAYER 109
#define DLG_WEAPONS     110
#define DLG_VEH_TOOLS   111
#define DLG_PLAYER_WLD  112
#define DLG_SKIN_INPUT  113
#define DLG_TIME_PICK   114
#define DLG_WEATH_PICK  115
#define DLG_GRAV_PICK   116
#define DLG_BUILD       117
#define DLG_OBJ_INPUT   118
#define DLG_LIVING_WLD  119
#define DLG_NEWYEAR     120
#define DLG_TUNE_NEON   121

#define NY_TREE_X       1481.0
#define NY_TREE_Y       -1742.0
#define NY_TREE_Z       13.55

new gSpawnCity = 0;       // 0=LS New Year Plaza (Pershing Sq), 1=SF, 2=LV, 3=Chiliad, 4=Grove Street
new gWorldWeather = 10;   // 10 = crisp clear winter sky (no heavy fog)
new gWorldTime = 21;
new Float:gWorldGrav = 0.008;
new gLivingWorld = 0;     // 0 = NPCs disabled by default
new gTrafficDensity = 0;  // 0..150 (%)
new gPoliceMaxWanted = 0; // 0 = peaceful cops, 6 = full 1..6 star GTA chases

new gPlayerVehs[MAX_PLAYERS][MAX_PLAYER_VEHICLES_SB];
new gPlayerVehCursor[MAX_PLAYERS];
new gPlayerObjs[MAX_PLAYERS][MAX_PLAYER_OBJECTS_SB];
new gPlayerObjCursor[MAX_PLAYERS];
new bool:gPlayerGod[MAX_PLAYERS];
new bool:gPlayerSanta[MAX_PLAYERS];
new bool:gSnowEnabled[MAX_PLAYERS];
new gSnowObj[MAX_PLAYERS];
new bool:gSnowballMode[MAX_PLAYERS];
new gLastSnowballTick[MAX_PLAYERS];
new gSnowballHits[MAX_PLAYERS];
new gDriftScore[MAX_PLAYERS];
new gBestDrift[MAX_PLAYERS];
new gLastGiftTick[MAX_PLAYERS];
new gLastFireworkTick[MAX_PLAYERS];
new gLastAdoptTick[MAX_PLAYERS];
new gGotoTargetIds[MAX_PLAYERS][MAX_PLAYERS];
new gGotoTargetCount[MAX_PLAYERS];
new gNyGiftPickup = -1;

new Text:gTdNyBg;
new Text:gTdNyTitle;
new Text:gTdNyHint;

static const Float:gCitySpawns[][4] = {
    { 1481.0, -1751.5, 15.45, 0.0 },   // 0: Los Santos New Year Plaza (Pershing Square + Christmas Tree)
    { -1648.0, -280.0, 14.5, 315.0 },  // 1: San Fierro Airport
    { 2024.0, 1343.0, 11.0, 270.0 },   // 2: Las Venturas Strip
    { -2322.0, -1622.0, 484.0, 210.0 },// 3: Mount Chiliad Summit
    { 2495.0, -1678.0, 13.5, 0.0 }     // 4: Los Santos — Grove Street
};

static const gSkins[] = {
    0, 270, 271, 269, 292, 294, 1, 297, 285, 61, 193, 299
};

static const gSkinNames[][] = {
    "CJ (Carl Johnson)",
    "Sweet Johnson",
    "Ryder",
    "Big Smoke",
    "Cesar Vialpando",
    "Wu Zi Mu (Woozie)",
    "The Truth",
    "Madd Dogg",
    "S.W.A.T. Officer",
    "LS Pilot",
    "Michelle (LS Girl)",
    "Claude (Winter Guest)"
};

static const gSportModels[] = { 411, 451, 541, 429, 415, 562, 560, 559, 477, 480, 506, 402 };
static const gBikeModels[]  = { 522, 521, 461, 468, 463, 471, 481, 510 };
static const gAirModels[]   = { 520, 425, 487, 519, 476, 513, 577, 593 };
static const gOffModels[]   = { 444, 495, 573, 432, 568, 571, 457, 494, 596, 601 };
static const gBoatModels[]  = { 493, 452, 446, 539 };

static const gPlayerColors[] = {
    0xFF6B6BFF, 0x4ECDC4FF, 0xFFE66DFF, 0xA8E6CFFF,
    0xFF8B94FF, 0x74B9FFFF, 0xA29BFEFF, 0x55EFC4FF,
    0xFAB1A0FF, 0xFD79A8FF, 0x81ECECFF, 0xFDCB6EFF
};

stock LoadSandboxConfig()
{
    if (!fexist("sandbox.cfg")) return;
    new File:f = fopen("sandbox.cfg", io_read);
    if (!f) return;
    new line[128];
    while (fread(f, line))
    {
        for (new i = 0; line[i]; i++)
        {
            if (line[i] == '\r' || line[i] == '\n') { line[i] = '\0'; break; }
        }
        if (strfind(line, "city=", true) == 0)
        {
            new c = strval(line[5]);
            if (c >= 0 && c < sizeof(gCitySpawns)) gSpawnCity = c;
        }
        else if (strfind(line, "weather=", true) == 0)
        {
            gWorldWeather = strval(line[8]);
        }
        else if (strfind(line, "time=", true) == 0)
        {
            gWorldTime = strval(line[5]) % 24;
        }
        else if (strfind(line, "gravity=", true) == 0)
        {
            new Float:gv = floatstr(line[8]);
            if (gv >= 0.001 && gv <= 0.05) gWorldGrav = gv;
        }
        else if (strfind(line, "living_world=", true) == 0)
        {
            gLivingWorld = (strval(line[13]) != 0) ? 1 : 0;
        }
        else if (strfind(line, "density=", true) == 0)
        {
            new d = strval(line[8]);
            if (d >= 0 && d <= 150) gTrafficDensity = d;
        }
        else if (strfind(line, "police=", true) == 0)
        {
            new p = strval(line[7]);
            if (p >= 0 && p <= 6) gPoliceMaxWanted = p;
        }
    }
    fclose(f);
}

stock SyncLivingWorldForPlayer(playerid)
{
    new tag[32];
    format(tag, sizeof(tag), "OSB:W%d:D%d:P%d", gLivingWorld ? 1 : 0, gTrafficDensity, gPoliceMaxWanted);
    SetPlayerShopName(playerid, tag);
}

stock SyncLivingWorldForAll()
{
    for (new p = 0; p < MAX_PLAYERS; p++)
    {
        if (IsPlayerConnected(p))
        {
            SyncLivingWorldForPlayer(p);
        }
    }
}

stock ReadNextToken(const src[], &pos, out[], outLen)
{
    while (src[pos] == ' ') pos++;
    new i = 0;
    while (src[pos] && src[pos] != ' ' && i < outLen - 1)
    {
        out[i++] = src[pos++];
    }
    out[i] = '\0';
    return i > 0;
}

stock SpawnWorldActor(skin, Float:x, Float:y, Float:z, Float:a, const lib[] = "", const anim[] = "")
{
    new aid = CreateActor(skin, x, y, z, a);
    if (aid != INVALID_ACTOR_ID)
    {
        SetActorInvulnerable(aid, true);
        if (lib[0] && anim[0])
        {
            ApplyActorAnimation(aid, lib, anim, 4.0, true, false, false, false, 0);
        }
    }
    return aid;
}

stock SpawnWorldVehiclesAndActors()
{
    // ---- Los Santos Airport ----
    CreateVehicle(411, 1966.0, -2177.0, 13.7, 90.0, 3, 1, 300);   // Infernus
    CreateVehicle(451, 1971.0, -2177.0, 13.7, 90.0, 6, 1, 300);   // Turismo
    CreateVehicle(522, 1976.0, -2177.0, 13.7, 90.0, 1, 3, 300);   // NRG-500
    CreateVehicle(562, 1966.0, -2171.0, 13.7, 90.0, 79, 1, 300);  // Elegy
    CreateVehicle(444, 1972.0, -2171.0, 14.0, 90.0, 2, 1, 300);   // Monster
    CreateVehicle(487, 1980.0, -2169.0, 13.9, 90.0, 1, 3, 300);   // Maverick
    CreateVehicle(560, 1951.0, -2177.0, 13.7, 270.0, 0, 1, 300);  // Sultan
    CreateVehicle(481, 1953.5, -2186.5, 13.6, 45.0, 6, 6, 300);   // BMX
    CreateVehicle(519, 1986.0, -2260.0, 14.5, 90.0, 1, 3, 300);   // Shamal (runway)
    CreateVehicle(593, 1970.0, -2260.0, 14.0, 90.0, 6, 1, 300);   // Dodo (runway)

    // ---- Grove Street (original GTA:SA neighborhood!) ----
    CreateVehicle(492, 2498.5, -1655.0, 13.5, 90.0, 86, 1, 300);  // Greenwood (Sweet's car)
    CreateVehicle(567, 2507.0, -1678.0, 13.5, 10.0, 86, 86, 300); // Savanna (Grove)
    CreateVehicle(536, 2483.0, -1654.0, 13.4, 270.0, 86, 1, 300); // Blade (Grove)
    CreateVehicle(412, 2472.5, -1691.5, 13.6, 0.0, 86, 0, 300);   // Voodoo
    CreateVehicle(481, 2502.5, -1673.0, 13.4, 120.0, 86, 1, 300); // BMX (CJ's driveway)
    CreateVehicle(468, 2488.5, -1682.0, 13.4, 250.0, 86, 1, 300); // Sanchez
    CreateVehicle(422, 2457.0, -1659.0, 13.4, 180.0, 2, 1, 300);  // Bobcat
    CreateVehicle(596, 2425.0, -1665.0, 13.5, 90.0, 0, 1, 300);   // Police LS

    // ---- LSPD / Pershing Square ----
    CreateVehicle(596, 1558.5, -1690.0, 5.9, 270.0, 0, 1, 300);   // Police LS
    CreateVehicle(596, 1558.5, -1684.0, 5.9, 270.0, 0, 1, 300);   // Police LS
    CreateVehicle(523, 1545.0, -1670.0, 13.6, 90.0, 0, 1, 300);   // HPV1000
    CreateVehicle(427, 1536.0, -1678.0, 13.6, 0.0, 0, 1, 300);    // Enforcer SWAT
    CreateVehicle(416, 1178.0, -1309.0, 13.9, 270.0, 1, 3, 300);  // Ambulance (All Saints)
    CreateVehicle(407, 1735.0, -1125.0, 24.0, 180.0, 3, 1, 300);  // Firetruck

    // ---- Santa Maria Beach & Pier ----
    CreateVehicle(539, 360.0, -2066.0, 8.0, 180.0, 1, 3, 300);    // Vortex
    CreateVehicle(471, 376.0, -2062.0, 8.0, 270.0, 6, 1, 300);    // Quad
    CreateVehicle(573, 384.0, -2066.0, 8.2, 180.0, 1, 6, 300);    // Dune
    CreateVehicle(429, 368.0, -2045.0, 8.0, 90.0, 3, 1, 300);     // Banshee
    CreateVehicle(495, 392.0, -2045.0, 8.0, 90.0, 1, 2, 300);     // Sandking
    CreateVehicle(493, 355.0, -2108.0, 0.5, 180.0, 1, 3, 300);    // Jetmax (water)
    CreateVehicle(452, 380.0, -2108.0, 0.5, 180.0, 6, 1, 300);    // Speeder (water)

    // ---- San Fierro Airport & Downtown ----
    CreateVehicle(541, -1640.0, -274.0, 14.5, 315.0, 3, 1, 300);  // Bullet
    CreateVehicle(559, -1635.0, -279.0, 14.5, 315.0, 79, 1, 300); // Jester
    CreateVehicle(477, -1630.0, -284.0, 14.5, 315.0, 6, 1, 300);  // ZR-350
    CreateVehicle(562, -1644.0, -269.0, 14.5, 315.0, 1, 3, 300);  // Elegy
    CreateVehicle(521, -1652.0, -270.0, 14.5, 315.0, 3, 1, 300);  // FCR-900
    CreateVehicle(513, -1605.0, -250.0, 14.5, 315.0, 1, 3, 300);  // Stuntplane
    CreateVehicle(476, -1590.0, -235.0, 14.5, 315.0, 2, 1, 300);  // Rustler
    CreateVehicle(487, -1620.0, -265.0, 14.6, 315.0, 1, 6, 300);  // Maverick

    // ---- Las Venturas Strip & Abandoned Airport ----
    CreateVehicle(506, 2032.0, 1348.0, 11.0, 270.0, 3, 1, 300);   // Super GT
    CreateVehicle(480, 2032.0, 1338.0, 11.0, 270.0, 6, 1, 300);   // Comet
    CreateVehicle(451, 2032.0, 1328.0, 11.0, 270.0, 1, 3, 300);   // Turismo
    CreateVehicle(409, 2040.0, 1343.0, 11.0, 0.0, 1, 1, 300);     // Stretch Limo
    CreateVehicle(494, 2018.0, 1352.0, 11.0, 180.0, 3, 6, 300);   // Hotring Racer
    CreateVehicle(461, 2018.0, 1332.0, 11.0, 180.0, 0, 1, 300);   // PCJ-600
    CreateVehicle(520, 415.0, 2536.0, 17.5, 90.0, 0, 0, 300);     // Hydra (Verdant Meadows)
    CreateVehicle(577, 390.0, 2515.0, 17.5, 90.0, 1, 3, 300);     // AT-400

    // ---- Mount Chiliad Summit ----
    CreateVehicle(468, -2316.0, -1616.0, 484.2, 210.0, 3, 1, 300);// Sanchez
    CreateVehicle(468, -2312.0, -1619.0, 484.2, 210.0, 6, 1, 300);// Sanchez
    CreateVehicle(510, -2326.0, -1614.0, 484.2, 210.0, 1, 3, 300);// Mountain Bike
    CreateVehicle(510, -2329.0, -1617.0, 484.2, 210.0, 2, 1, 300);// Mountain Bike
    CreateVehicle(444, -2310.0, -1628.0, 484.5, 210.0, 1, 3, 300);// Monster Truck
    CreateVehicle(471, -2332.0, -1625.0, 484.2, 210.0, 3, 1, 300);// Quad

    // ---- Area 51 (Area 69) ----
    CreateVehicle(432, 218.0, 1922.0, 18.2, 180.0, 43, 0, 300);   // Rhino Tank
    CreateVehicle(432, 206.0, 1922.0, 18.2, 180.0, 43, 0, 300);   // Rhino Tank
    CreateVehicle(520, 226.0, 1904.0, 18.2, 270.0, 0, 0, 300);    // Hydra
    CreateVehicle(520, 226.0, 1892.0, 18.2, 270.0, 0, 0, 300);    // Hydra
    CreateVehicle(425, 200.0, 1900.0, 18.2, 90.0, 43, 0, 300);    // Hunter
    CreateVehicle(470, 213.0, 1896.0, 18.0, 0.0, 43, 0, 300);     // Patriot
    CreateVehicle(433, 200.0, 1916.0, 18.2, 90.0, 43, 0, 300);    // Barracks

    // ---- Iconic Server-Synced GTA:SA NPCs (Actors with animations, verified peds.ide skins) ----
    // Grove Street crew (Grove OGs & neighborhood homies right in the cul-de-sac!)
    SpawnWorldActor(105, 2492.5, -1664.0, 13.4, 170.0, "DEALER",  "DEALER_IDLE");      // Grove OG
    SpawnWorldActor(107, 2496.5, -1664.5, 13.4, 195.0, "SMOKING", "M_smklean_loop");   // Grove OG
    SpawnWorldActor(106, 2500.5, -1666.5, 13.4, 210.0, "PED",     "IDLE_chat");        // Grove OG
    SpawnWorldActor(47,  2489.0, -1667.5, 13.4, 140.0, "GANGS",   "prtial_gngtlkA");   // Azteca / Cesar-style
    SpawnWorldActor(105, 2505.5, -1670.0, 13.4, 250.0, "GANGS",   "leanIDLE");         // Grove OG
    SpawnWorldActor(106, 2484.5, -1671.5, 13.4, 110.0, "SMOKING", "M_smk_in");         // Grove OG
    SpawnWorldActor(107, 2508.5, -1679.0, 13.5, 290.0, "GANGS",   "prtial_gngtlkB");   // Grove OG

    // LS Airport staff & racers
    SpawnWorldActor(61,  1962.0, -2179.0, 13.6, 180.0, "COP_AMBIENT", "Coplook_think");// Pilot
    SpawnWorldActor(50,  1966.5, -2181.0, 13.6, 140.0, "DEALER",      "DEALER_IDLE");  // Mechanic
    SpawnWorldActor(280, 1952.5, -2181.5, 13.6, 270.0, "COP_AMBIENT", "Coplook_loop"); // LSPD Officer
    SpawnWorldActor(29,  1968.5, -2167.0, 13.6, 90.0,  "GANGS",       "leanIDLE");     // Street Racer

    // Santa Maria Pier
    SpawnWorldActor(97,  371.5, -2069.0, 7.8, 180.0, "COP_AMBIENT", "Coplook_loop");   // Lifeguard
    SpawnWorldActor(138, 365.0, -2060.0, 7.8, 90.0,  "PED",         "IDLE_chat");      // Beachgirl
    SpawnWorldActor(19,  374.0, -2056.0, 7.8, 220.0, "DANCING",     "dance_loop");     // Beach Dancer

    // San Fierro Airport
    SpawnWorldActor(117, -1645.0, -276.0, 14.2, 315.0, "DEALER", "DEALER_IDLE");       // Triad
    SpawnWorldActor(170, -1650.0, -284.0, 14.2, 315.0, "GANGS",  "leanIDLE");          // Racer

    // Las Venturas Strip (right in front of High Roller casino!)
    SpawnWorldActor(82,  2028.0, 1345.0, 10.8, 90.0, "DANCING",     "dance_loop");     // Elvis
    SpawnWorldActor(171, 2028.5, 1340.5, 10.8, 90.0, "DEALER",      "DEALER_IDLE");    // Casino Dealer
    SpawnWorldActor(163, 2027.0, 1347.5, 10.8, 110.0, "COP_AMBIENT", "Coplook_loop");  // Security

    // Area 51 soldiers
    SpawnWorldActor(287, 210.0, 1914.0, 17.6, 180.0, "COP_AMBIENT", "Coplook_loop");   // Soldier
    SpawnWorldActor(287, 217.0, 1914.0, 17.6, 180.0, "COP_AMBIENT", "Coplook_think");  // Soldier
    SpawnWorldActor(287, 213.5, 1903.0, 17.6, 0.0,   "COP_AMBIENT", "Coplook_loop");   // Soldier
}

stock ClearPlayerVehicles(playerid)
{
    for (new i = 0; i < MAX_PLAYER_VEHICLES_SB; i++)
    {
        if (gPlayerVehs[playerid][i] != INVALID_VEHICLE_ID)
        {
            DestroyVehicle(gPlayerVehs[playerid][i]);
            gPlayerVehs[playerid][i] = INVALID_VEHICLE_ID;
        }
    }
    gPlayerVehCursor[playerid] = 0;
}

stock ClearPlayerObjects(playerid)
{
    for (new i = 0; i < MAX_PLAYER_OBJECTS_SB; i++)
    {
        if (gPlayerObjs[playerid][i] != INVALID_OBJECT_ID)
        {
            DestroyObject(gPlayerObjs[playerid][i]);
            gPlayerObjs[playerid][i] = INVALID_OBJECT_ID;
        }
    }
    gPlayerObjCursor[playerid] = 0;
}

stock SpawnSandboxVehicle(playerid, modelid)
{
    if (modelid < 400 || modelid > 611)
    {
        SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] ID модели транспорта должен быть от 400 до 611.");
        return 0;
    }
    new Float:x, Float:y, Float:z, Float:a;
    if (IsPlayerInAnyVehicle(playerid))
    {
        new cur = GetPlayerVehicleID(playerid);
        GetVehiclePos(cur, x, y, z);
        GetVehicleZAngle(cur, a);
    }
    else
    {
        GetPlayerPos(playerid, x, y, z);
        GetPlayerFacingAngle(playerid, a);
    }

    new slot = gPlayerVehCursor[playerid];
    if (gPlayerVehs[playerid][slot] != INVALID_VEHICLE_ID)
    {
        DestroyVehicle(gPlayerVehs[playerid][slot]);
        gPlayerVehs[playerid][slot] = INVALID_VEHICLE_ID;
    }

    new vid = CreateVehicle(modelid, x, y, z + 0.8, a, random(126), random(126), 600);
    if (vid == INVALID_VEHICLE_ID)
    {
        SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Не удалось создать транспорт.");
        return 0;
    }
    LinkVehicleToInterior(vid, GetPlayerInterior(playerid));
    SetVehicleVirtualWorld(vid, GetPlayerVirtualWorld(playerid));
    PutPlayerInVehicle(playerid, vid, 0);

    gPlayerVehs[playerid][slot] = vid;
    gPlayerVehCursor[playerid] = (slot + 1) % MAX_PLAYER_VEHICLES_SB;

    new msg[96];
    format(msg, sizeof(msg), "[Sandbox] Транспорт #%d создан! Нажмите L.ALT / /menu для тюнинга и ремонта.", modelid);
    SendClientMessage(playerid, 0x55EFC4FF, msg);
    return 1;
}

stock SpawnSandboxObject(playerid, modelid, Float:distAhead = 8.0, Float:zOff = 0.0, Float:rx = 0.0, Float:ry = 0.0, Float:rzOff = 0.0)
{
    if (modelid < 321 || modelid > 19999)
    {
        SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] ID объекта должен быть от 321 до 19999.");
        return 0;
    }
    new Float:x, Float:y, Float:z, Float:a;
    GetPlayerPos(playerid, x, y, z);
    GetPlayerFacingAngle(playerid, a);
    new Float:ox = x + distAhead * floatsin(-a, degrees);
    new Float:oy = y + distAhead * floatcos(-a, degrees);
    new Float:oz = z + zOff;

    new slot = gPlayerObjCursor[playerid];
    if (gPlayerObjs[playerid][slot] != INVALID_OBJECT_ID)
    {
        DestroyObject(gPlayerObjs[playerid][slot]);
        gPlayerObjs[playerid][slot] = INVALID_OBJECT_ID;
    }

    new oid = CreateObject(modelid, ox, oy, oz, rx, ry, a + rzOff, 300.0);
    gPlayerObjs[playerid][slot] = oid;
    gPlayerObjCursor[playerid] = (slot + 1) % MAX_PLAYER_OBJECTS_SB;

    new msg[96];
    format(msg, sizeof(msg), "[Sandbox] Объект #%d установлен перед вами (%d/%d). /clearobj — очистить.", modelid, slot + 1, MAX_PLAYER_OBJECTS_SB);
    SendClientMessage(playerid, 0xFFE66DFF, msg);
    return 1;
}

stock TeleportPlayerSafe(playerid, Float:x, Float:y, Float:z, Float:a, const label[])
{
    SetPlayerInterior(playerid, 0);
    if (IsPlayerInAnyVehicle(playerid) && GetPlayerState(playerid) == PLAYER_STATE_DRIVER)
    {
        new vid = GetPlayerVehicleID(playerid);
        SetVehiclePos(vid, x, y, z + 0.8);
        SetVehicleZAngle(vid, a);
        LinkVehicleToInterior(vid, 0);
    }
    else
    {
        SetPlayerPos(playerid, x, y, z);
        SetPlayerFacingAngle(playerid, a);
    }
    SetCameraBehindPlayer(playerid);
    new msg[128];
    format(msg, sizeof(msg), "[Sandbox] Телепорт: %s", label);
    SendClientMessage(playerid, 0x74B9FFFF, msg);
}

stock ShowSandboxMainMenu(playerid)
{
    ShowPlayerDialog(playerid, DLG_MAIN, DIALOG_STYLE_TABLIST_HEADERS,
        "{FFE66D}openSAMP Sandbox {74B9FF}— Новогоднее меню 2027",
        "Раздел\tОписание\n\
{FFE66D}Новый Год 2027\t{CBD5E1}Ёлка, Подарок, Салют, Снег, Снежки, Шапка\n\
{55EFC4}Транспорт (/v)\t{CBD5E1}Спорткары, мотоциклы, авиация, внедорожники\n\
{74B9FF}Телепорты (/tp)\t{CBD5E1}Главная Ёлка, Grove St, LSIA, SF, LV, Чилиад\n\
{FF8B94}Оружие и Джетпак\t{CBD5E1}Наборы оружия, парашют, Джетпак (/jp)\n\
{FDCB6E}Тюнинг и Ремонт\t{CBD5E1}Починить авто, перевернуть, Нитро x10\n\
{A29BFE}Персонаж и Мир\t{CBD5E1}HP/Броня, GodMode, скин, время, погода\n\
{81ECEC}Строительство\t{CBD5E1}Рампы, петли, неон, любые объекты",
        "Выбрать", "Закрыть");
}

stock ShowNewYearMenu(playerid)
{
    new body[640];
    format(body, sizeof(body),
        "Действие\tСтатус / Команда\n\
{FFE66D}Телепорт к Главной Ёлке\t{CBD5E1}/tree\n\
{55EFC4}Открыть подарок под ёлкой\t{CBD5E1}/gift\n\
{FF8B94}Запустить праздничный салют\t{CBD5E1}/firework\n\
{74B9FF}Падающий 3D снег\t%s\n\
{FFFFFF}Кидаться снежками (ЛКМ)\t%s\n\
{FDCB6E}Шапка Санты\t%s\n\
{A29BFE}Зимняя ночь (21:00)\t{CBD5E1}Уютный вечер\n\
{FFE66D}Морозный день (12:00)\t{CBD5E1}Ясный день",
        gSnowEnabled[playerid] ? "{55EFC4}ВКЛ (/snow)" : "{FF6B6B}ВЫКЛ (/snow)",
        gSnowballMode[playerid] ? "{55EFC4}ВКЛ (/snowball)" : "{FF6B6B}ВЫКЛ (/snowball)",
        gPlayerSanta[playerid] ? "{55EFC4}НАДЕТА (/santa)" : "{FF6B6B}СНЯТА (/santa)");
    ShowPlayerDialog(playerid, DLG_NEWYEAR, DIALOG_STYLE_TABLIST_HEADERS,
        "{FFE66D}Новогодняя площадь openSAMP 2027", body, "Выбрать", "Назад");
}

stock TogglePlayerSnow(playerid, bool:enable)
{
    gSnowEnabled[playerid] = enable;
    if (gSnowObj[playerid] != INVALID_OBJECT_ID)
    {
        DestroyPlayerObject(playerid, gSnowObj[playerid]);
        gSnowObj[playerid] = INVALID_OBJECT_ID;
    }
    if (enable && IsPlayerConnected(playerid))
    {
        new Float:x, Float:y, Float:z;
        GetPlayerPos(playerid, x, y, z);
        gSnowObj[playerid] = CreatePlayerObject(playerid, 18864, x, y, z - 4.0, 0.0, 0.0, 0.0, 300.0);
    }
}

forward UpdateSnowfalls();
public UpdateSnowfalls()
{
    new Float:x, Float:y, Float:z;
    for (new p = 0; p < MAX_PLAYERS; p++)
    {
        if (!IsPlayerConnected(p)) continue;
        if (gSnowEnabled[p] && gSnowObj[p] != INVALID_OBJECT_ID)
        {
            GetPlayerPos(p, x, y, z);
            SetPlayerObjectPos(p, gSnowObj[p], x, y, z - 4.0);
        }
    }
    return 1;
}

forward OnSnowballImpact(playerid, objid, Float:tx, Float:ty, Float:tz);
public OnSnowballImpact(playerid, objid, Float:tx, Float:ty, Float:tz)
{
    if (IsValidObject(objid)) DestroyObject(objid);
    if (!IsPlayerConnected(playerid)) return 1;

    new throwerName[MAX_PLAYER_NAME], targetName[MAX_PLAYER_NAME], msg[144];
    GetPlayerName(playerid, throwerName, sizeof(throwerName));

    for (new p = 0; p < MAX_PLAYERS; p++)
    {
        if (!IsPlayerConnected(p) || p == playerid) continue;
        if (IsPlayerInRangeOfPoint(p, 3.3, tx, ty, tz))
        {
            GetPlayerName(p, targetName, sizeof(targetName));
            gSnowballHits[playerid]++;
            ApplyAnimation(p, "PED", "HIT_front", 4.1, false, false, false, false, 600, SYNC_ALL);
            PlayerPlaySound(p, 1134, tx, ty, tz);
            PlayerPlaySound(playerid, 1057, tx, ty, tz);
            GameTextForPlayer(p, "~w~SNOWBALL HIT!", 1800, 3);
            format(msg, sizeof(msg), "{74B9FF}[Снежная битва] {FFFFFF}%s {CBD5E1}попал снежком в {FFE66D}%s{CBD5E1}! (Попаданий: %d)", throwerName, targetName, gSnowballHits[playerid]);
            SendClientMessageToAll(0xFFFFFFFF, msg);
            break;
        }
    }
    return 1;
}

stock ThrowSnowball(playerid)
{
    if (IsPlayerInAnyVehicle(playerid)) return 0;
    new nowTick = GetTickCount();
    if (nowTick - gLastSnowballTick[playerid] < 700) return 0;
    gLastSnowballTick[playerid] = nowTick;

    new Float:px, Float:py, Float:pz, Float:pa;
    GetPlayerPos(playerid, px, py, pz);
    GetPlayerFacingAngle(playerid, pa);

    new Float:cx, Float:cy, Float:cz, Float:vx, Float:vy, Float:vz;
    GetPlayerCameraPos(playerid, cx, cy, cz);
    GetPlayerCameraFrontVector(playerid, vx, vy, vz);
    if (vx == 0.0 && vy == 0.0)
    {
        vx = -floatsin(pa, degrees);
        vy = floatcos(pa, degrees);
        vz = 0.05;
    }

    ApplyAnimation(playerid, "GRENADE", "WEAPON_throw", 4.1, false, true, true, false, 600, SYNC_ALL);
    PlayerPlaySound(playerid, 1130, px, py, pz);

    new Float:sx = px + vx * 0.9;
    new Float:sy = py + vy * 0.9;
    new Float:sz = pz + 0.55;
    new Float:tx = px + vx * 19.0;
    new Float:ty = py + vy * 19.0;
    new Float:tz = pz + vz * 16.0 - 0.5;

    new obj = CreateObject(3003, sx, sy, sz, 0.0, 0.0, 0.0, 150.0);
    if (obj != INVALID_OBJECT_ID)
    {
        SetObjectMaterial(obj, 0, -1, "none", "none", 0xFFFFFFFF);
        MoveObject(obj, tx, ty, tz, 27.0, 180.0, 180.0, 0.0);
        SetTimerEx("OnSnowballImpact", 680, false, "ddfff", playerid, obj, tx, ty, tz);
    }
    return 1;
}

stock ApplySantaHat(playerid, bool:enable)
{
    gPlayerSanta[playerid] = enable;
    if (enable)
    {
        SetPlayerAttachedObject(playerid, 0, 19064, 2, 0.13, 0.0, 0.0, 0.0, 80.0, 80.0, 1.0, 1.0, 1.0);
    }
    else
    {
        RemovePlayerAttachedObject(playerid, 0);
    }
}

forward NyFireworkBurst(Float:x, Float:y, Float:z, step);
public NyFireworkBurst(Float:x, Float:y, Float:z, step)
{
    new Float:ox = float(random(16) - 8);
    new Float:oy = float(random(16) - 8);
    new Float:oz = 14.0 + float(random(10));
    CreateExplosion(x + ox, y + oy, z + oz, 12, 6.0);
    CreateExplosion(x - ox * 0.5, y + oy * 0.5, z + oz + 3.0, 12, 6.0);
    if (step < 4)
    {
        SetTimerEx("NyFireworkBurst", 550, false, "fffd", x, y, z, step + 1);
    }
    return 1;
}

stock LaunchNewYearFireworks(playerid)
{
    new nowTick = GetTickCount();
    if (nowTick - gLastFireworkTick[playerid] < 8000)
    {
        SendClientMessage(playerid, 0xFFE66DFF, "[Новый год] Подождите пару секунд перед следующим залпом салюта!");
        return 1;
    }
    gLastFireworkTick[playerid] = nowTick;
    new Float:x, Float:y, Float:z;
    GetPlayerPos(playerid, x, y, z);
    NyFireworkBurst(x, y, z, 0);
    new name[MAX_PLAYER_NAME], msg[144];
    GetPlayerName(playerid, name, sizeof(name));
    format(msg, sizeof(msg), "{FFE66D}*** {FFFFFF}%s запустил новогодний салют! С Новым Годом! {FFE66D}***", name);
    SendClientMessageToAll(0xFFE66DFF, msg);
    return 1;
}

stock ClaimNewYearGift(playerid)
{
    new nowTick = GetTickCount();
    if (gLastGiftTick[playerid] != 0 && nowTick - gLastGiftTick[playerid] < 120000)
    {
        new left = (120000 - (nowTick - gLastGiftTick[playerid])) / 1000;
        new wmsg[128];
        format(wmsg, sizeof(wmsg), "[Новый год] Следующий подарок под ёлкой будет готов через %d сек!", left);
        SendClientMessage(playerid, 0xFFE66DFF, wmsg);
        return 1;
    }
    gLastGiftTick[playerid] = nowTick;
    new roll = random(4);
    switch (roll)
    {
        case 0:
        {
            GivePlayerMoney(playerid, 25000);
            SetPlayerHealth(playerid, 100.0);
            SetPlayerArmour(playerid, 100.0);
            SendClientMessage(playerid, 0x55EFC4FF, "[Подарок] Вы получили $25,000, 100 HP и 100 Брони! С Новым Годом!");
            GameTextForPlayer(playerid, "~y~NEW YEAR GIFT!~n~~g~+$25,000 + ARMOUR", 3200, 3);
        }
        case 1:
        {
            SpawnSandboxVehicle(playerid, 411);
            SendClientMessage(playerid, 0x55EFC4FF, "[Подарок] Дед Мороз подарил вам праздничный суперкар Infernus!");
            GameTextForPlayer(playerid, "~y~NEW YEAR GIFT!~n~~w~INFERNUS", 3200, 3);
        }
        case 2:
        {
            SetPlayerSpecialAction(playerid, SPECIAL_ACTION_USEJETPACK);
            SendClientMessage(playerid, 0x55EFC4FF, "[Подарок] Вы получили Новогодний Джетпак! Взлетаем!");
            GameTextForPlayer(playerid, "~y~NEW YEAR GIFT!~n~~b~JETPACK", 3200, 3);
        }
        default:
        {
            GivePlayerMoney(playerid, 50000);
            LaunchNewYearFireworks(playerid);
            SendClientMessage(playerid, 0x55EFC4FF, "[Подарок] Джекпот! +$50,000 и праздничный салют в вашу честь!");
            GameTextForPlayer(playerid, "~y~JACKPOT GIFT!~n~~g~+$50,000", 3200, 3);
        }
    }
    return 1;
}

stock SpawnNewYearPlazaDecor()
{
    // 1. Giant Christmas Tree in the center of Pershing Square Plaza (SA-MP model 19076)
    CreateObject(19076, NY_TREE_X, NY_TREE_Y, NY_TREE_Z - 0.15, 0.0, 0.0, 0.0, 300.0);

    // 2. Festive Gift Boxes (19054..19058) neatly arranged around the Christmas Tree
    static const giftModels[6] = { 19054, 19055, 19056, 19057, 19058, 19054 };
    for (new i = 0; i < 6; i++)
    {
        new Float:ang = float(i) * 60.0;
        new Float:gx = NY_TREE_X + 2.6 * floatcos(ang, degrees);
        new Float:gy = NY_TREE_Y + 2.6 * floatsin(ang, degrees);
        CreateObject(giftModels[i], gx, gy, NY_TREE_Z + 0.35, 0.0, 0.0, ang, 250.0);
    }

    // 3. Glowing Neon Festive Lights Ring laid flat around the Christmas Tree
    static const neonModels[5] = { 18647, 18648, 18649, 18650, 18651 };
    for (new j = 0; j < 8; j++)
    {
        new Float:a = float(j) * 45.0;
        new Float:nx = NY_TREE_X + 5.6 * floatcos(a, degrees);
        new Float:ny = NY_TREE_Y + 5.6 * floatsin(a, degrees);
        CreateObject(neonModels[j % 5], nx, ny, NY_TREE_Z + 0.08, 0.0, 0.0, a + 90.0, 250.0);
    }

    // 4. Glowing Bollard Lights framing the spawn walkway
    for (new k = 0; k < 6; k++)
    {
        new Float:wy = -1754.0 + float(k) * 4.5;
        CreateObject(19121 + (k % 6), NY_TREE_X - 7.5, wy, NY_TREE_Z + 0.1, 0.0, 0.0, 0.0, 250.0);
        CreateObject(19121 + ((k + 3) % 6), NY_TREE_X + 7.5, wy, NY_TREE_Z + 0.1, 0.0, 0.0, 0.0, 250.0);
    }

    // 5. Festive 3D Label & Interactive Gift Pickup right by the Christmas Tree
    Create3DTextLabel("{FFE66D}С Новым 2027 Годом!{FFFFFF}\nПодарок: {55EFC4}/gift  {FFFFFF}| Салют: {FFE66D}/firework\n{74B9FF}Снег: /snow  | Снежки: ЛКМ (кулаки) или /throw", 0xFFE66DFF, NY_TREE_X, NY_TREE_Y, NY_TREE_Z + 3.2, 45.0, 0, false);
    gNyGiftPickup = CreatePickup(19056, 1, NY_TREE_X, NY_TREE_Y - 3.6, NY_TREE_Z + 0.6, 0);

    // 6. Cleanly parked New Year Fleet (red/white/gold) on both sides of Pershing Square
    AddStaticVehicleEx(411, 1466.5, -1744.0, 13.5, 270.0, 3, 1, 120); // Infernus (Red/White)
    AddStaticVehicleEx(451, 1466.5, -1748.5, 13.5, 270.0, 1, 3, 120); // Turismo (White/Red)
    AddStaticVehicleEx(560, 1466.5, -1753.0, 13.5, 270.0, 6, 1, 120); // Sultan (Gold/White)
    AddStaticVehicleEx(562, 1495.5, -1744.0, 13.5, 90.0,  3, 1, 120); // Elegy (Red/White)
    AddStaticVehicleEx(495, 1495.5, -1748.5, 13.8, 90.0,  1, 3, 120); // Sandking (White/Red)
    AddStaticVehicleEx(522, 1495.5, -1753.0, 13.5, 90.0,  3, 6, 120); // NRG-500 (Red/Gold)
    AddStaticVehicleEx(487, 1481.0, -1722.0, 14.0, 180.0, 3, 1, 180); // Maverick (Red/White)

    // 7. Bonus Christmas Tree + Gifts on Grove Street cul-de-sac!
    CreateObject(19076, 2495.3, -1668.5, 13.2, 0.0, 0.0, 0.0, 300.0);
    CreateObject(19054, 2497.5, -1668.5, 13.6, 0.0, 0.0, 20.0, 250.0);
    CreateObject(19057, 2493.2, -1668.5, 13.6, 0.0, 0.0, 140.0, 250.0);

    // 8. UIF-Style Sky Mega Ramp above LSIA (1850, -2520, 120)
    for (new r = 0; r < 5; r++)
    {
        CreateObject(1632, 1850.0, -2520.0 + float(r) * 18.0, 120.0 - float(r) * 6.0, 18.0, 0.0, 180.0, 300.0);
        CreateObject(18648, 1844.5, -2520.0 + float(r) * 18.0, 121.5 - float(r) * 6.0, 0.0, 0.0, 90.0, 250.0);
        CreateObject(18647, 1855.5, -2520.0 + float(r) * 18.0, 121.5 - float(r) * 6.0, 0.0, 0.0, 90.0, 250.0);
    }
    CreateObject(1634, 1850.0, -2425.0, 90.0, 0.0, 0.0, 0.0, 300.0);

    // 9. Sky Destruction Derby Platform above Santa Maria Ocean (365, -2250, 55)
    for (new dx = -1; dx <= 1; dx++)
    {
        for (new dy = -1; dy <= 1; dy++)
        {
            CreateObject(18753, 365.0 + float(dx) * 28.0, -2250.0 + float(dy) * 28.0, 54.0, 0.0, 0.0, 0.0, 300.0);
        }
    }
    AddStaticVehicleEx(444, 355.0, -2250.0, 57.0, 270.0, 3, 1, 60);
    AddStaticVehicleEx(495, 375.0, -2250.0, 57.0, 90.0, 1, 6, 60);
}

stock InitNewYearHudTextDraws()
{
    gTdNyBg = TextDrawCreate(478.0, 412.0, "_");
    TextDrawUseBox(gTdNyBg, true);
    TextDrawBoxColour(gTdNyBg, 0x0B1120AA);
    TextDrawTextSize(gTdNyBg, 632.0, 0.0);
    TextDrawLetterSize(gTdNyBg, 0.0, 2.75);

    gTdNyTitle = TextDrawCreate(555.0, 413.0, "~y~openSAMP ~w~NEW YEAR 2027");
    TextDrawAlignment(gTdNyTitle, TEXT_DRAW_ALIGN_CENTRE);
    TextDrawFont(gTdNyTitle, TEXT_DRAW_FONT_1);
    TextDrawLetterSize(gTdNyTitle, 0.25, 1.05);
    TextDrawColour(gTdNyTitle, 0xFFFFFFFF);
    TextDrawSetOutline(gTdNyTitle, 1);
    TextDrawSetProportional(gTdNyTitle, true);

    gTdNyHint = TextDrawCreate(555.0, 425.0, "~g~ALT/Y ~w~Menu  ~y~/gift  ~b~/snow  ~w~LMB Snow");
    TextDrawAlignment(gTdNyHint, TEXT_DRAW_ALIGN_CENTRE);
    TextDrawFont(gTdNyHint, TEXT_DRAW_FONT_1);
    TextDrawLetterSize(gTdNyHint, 0.20, 0.88);
    TextDrawColour(gTdNyHint, 0xE2E8F0FF);
    TextDrawSetOutline(gTdNyHint, 1);
    TextDrawSetProportional(gTdNyHint, true);
}

stock ShowLivingWorldMenu(playerid)
{
    new body[512];
    format(body, sizeof(body),
        "Живой мир GTA:SA (NPC, трафик, поезда, самолёты): %s\nПлотность трафика и прохожих: %d%% (50%% / 85%% / 130%%)\nПолиция и розыск: %s\nВыдать розыск +2 звезды (/wanted)\nСнять розыск (0 звёзд)\nТелепорт в гущу событий (Grove Street)",
        gLivingWorld ? "{55EFC4}ВКЛ" : "{FF6B6B}ВЫКЛ",
        gTrafficDensity,
        gPoliceMaxWanted > 0 ? "{55EFC4}ВКЛ (до 6 звёзд)" : "{FFE66D}МИРНАЯ (0 звёзд)");
    ShowPlayerDialog(playerid, DLG_LIVING_WLD, DIALOG_STYLE_LIST,
        "{F59E0B}Живой мир GTA:SA (NPC и трафик)", body, "Выбрать", "Назад");
}

forward UpdateWinterDrift();
public UpdateWinterDrift()
{
    new Float:vx, Float:vy, Float:vz, Float:ang;
    for (new p = 0; p < MAX_PLAYERS; p++)
    {
        if (!IsPlayerConnected(p)) continue;
        if (GetPlayerState(p) == PLAYER_STATE_DRIVER)
        {
            new vid = GetPlayerVehicleID(p);
            if (vid != INVALID_VEHICLE_ID)
            {
                GetVehicleVelocity(vid, vx, vy, vz);
                new Float:spd = floatsqroot(vx * vx + vy * vy);
                if (spd > 0.22 && floatabs(vz) < 0.15)
                {
                    GetVehicleZAngle(vid, ang);
                    new Float:fx = -floatsin(ang, degrees);
                    new Float:fy = floatcos(ang, degrees);
                    new Float:dot = (vx * fx + vy * fy) / spd;
                    if (dot > 0.15 && dot < 0.90)
                    {
                        new pts = floatround((1.0 - dot) * spd * 420.0);
                        if (pts > 5)
                        {
                            gDriftScore[p] += pts;
                            new gt[64];
                            format(gt, sizeof(gt), "~y~WINTER DRIFT~n~~w~+%d pts", gDriftScore[p]);
                            GameTextForPlayer(p, gt, 700, 4);
                            continue;
                        }
                    }
                }
            }
        }
        if (gDriftScore[p] >= 150)
        {
            new bonus = gDriftScore[p] * 2;
            GivePlayerMoney(p, bonus);
            if (gDriftScore[p] > gBestDrift[p]) gBestDrift[p] = gDriftScore[p];
            new dmsg[112];
            format(dmsg, sizeof(dmsg), "{FFE66D}[Зимний дрифт] {FFFFFF}Серия: %d очков (+$%d) | Рекорд: %d", gDriftScore[p], bonus, gBestDrift[p]);
            SendClientMessage(p, 0xFFFFFFFF, dmsg);
        }
        gDriftScore[p] = 0;
    }
    return 1;
}

main()
{
    print("openSAMP Sandbox Gamemode initialized.");
}

public OnGameModeInit()
{
    LoadSandboxConfig();
    SetGameModeText("openSAMP Sandbox");
    UsePlayerPedAnims();
    EnableStuntBonusForAll(true);
    ShowNameTags(true);
    ShowPlayerMarkers(PLAYER_MARKERS_MODE_GLOBAL);
    SetWeather(gWorldWeather);
    SetWorldTime(gWorldTime);
    SetGravity(gWorldGrav);

    for (new i = 0; i < sizeof(gSkins); i++)
    {
        AddPlayerClass(gSkins[i],
            gCitySpawns[gSpawnCity][0],
            gCitySpawns[gSpawnCity][1],
            gCitySpawns[gSpawnCity][2],
            gCitySpawns[gSpawnCity][3],
            WEAPON_DEAGLE, 150, WEAPON_M4, 300, WEAPON_PARACHUTE, 1);
    }

    if (gLivingWorld != 0)
    {
        SpawnWorldVehiclesAndActors();
    }
    SpawnNewYearPlazaDecor();
    InitNewYearHudTextDraws();
    SetTimer("UpdateSnowfalls", 900, true);
    SetTimer("UpdateWinterDrift", 250, true);
    return 1;
}

public OnGameModeExit()
{
    return 1;
}

public OnPlayerConnect(playerid)
{
    for (new i = 0; i < MAX_PLAYER_VEHICLES_SB; i++) gPlayerVehs[playerid][i] = INVALID_VEHICLE_ID;
    for (new i = 0; i < MAX_PLAYER_OBJECTS_SB; i++) gPlayerObjs[playerid][i] = INVALID_OBJECT_ID;
    gPlayerVehCursor[playerid] = 0;
    gPlayerObjCursor[playerid] = 0;
    gPlayerGod[playerid] = false;
    gPlayerSanta[playerid] = true;
    gSnowEnabled[playerid] = true;
    gSnowObj[playerid] = INVALID_OBJECT_ID;
    gSnowballMode[playerid] = true;
    gLastSnowballTick[playerid] = 0;
    gSnowballHits[playerid] = 0;
    gDriftScore[playerid] = 0;
    gBestDrift[playerid] = 0;
    gLastGiftTick[playerid] = 0;
    gLastFireworkTick[playerid] = 0;
    gLastAdoptTick[playerid] = 0;

    SetPlayerColor(playerid, gPlayerColors[playerid % sizeof(gPlayerColors)]);
    SetPlayerWeather(playerid, gWorldWeather);
    SetPlayerTime(playerid, gWorldTime, 0);

    TextDrawShowForPlayer(playerid, gTdNyBg);
    TextDrawShowForPlayer(playerid, gTdNyTitle);
    TextDrawShowForPlayer(playerid, gTdNyHint);

    new name[MAX_PLAYER_NAME], msg[128];
    GetPlayerName(playerid, name, sizeof(name));
    format(msg, sizeof(msg), "{55EFC4}» {FFFFFF}%s (%d) зашёл на Новогоднюю площадь!", name, playerid);
    SendClientMessageToAll(0xFFFFFFFF, msg);

    SendClientMessage(playerid, 0xFFE66DFF, "[2027] openSAMP Winter Sandbox — Добро пожаловать!");
    SendClientMessage(playerid, 0xCBD5E1FF, "Меню: {55EFC4}ALT / Y / /menu{CBD5E1}  |  Подарок: {FFE66D}/gift{CBD5E1}  |  Салют: {FF8B94}/firework");
    SendClientMessage(playerid, 0x74B9FFFF, "Снежки: {FFFFFF}ЛКМ с кулаками{74B9FF} (/snowball)  |  Снегопад: {FFFFFF}/snow  |  ESC: меню и карта");
    return 1;
}

public OnPlayerDisconnect(playerid, reason)
{
    TogglePlayerSnow(playerid, false);
    ClearPlayerVehicles(playerid);
    ClearPlayerObjects(playerid);
    new name[MAX_PLAYER_NAME], msg[128];
    GetPlayerName(playerid, name, sizeof(name));
    format(msg, sizeof(msg), "{FF8B94}« {FFFFFF}%s (%d) покинул комнату.", name, playerid);
    SendClientMessageToAll(0xFFFFFFFF, msg);
    return 1;
}

public OnPlayerRequestClass(playerid, classid)
{
    new Float:sx = gCitySpawns[gSpawnCity][0];
    new Float:sy = gCitySpawns[gSpawnCity][1];
    new Float:sz = gCitySpawns[gSpawnCity][2];
    if (gSpawnCity == 0)
    {
        // Full-body spotlight podium right in front of the glowing Christmas Tree!
        SetPlayerPos(playerid, NY_TREE_X, NY_TREE_Y - 8.2, NY_TREE_Z + 0.35);
        SetPlayerFacingAngle(playerid, 180.0);
        SetPlayerCameraPos(playerid, NY_TREE_X, NY_TREE_Y - 12.6, NY_TREE_Z + 1.05);
        SetPlayerCameraLookAt(playerid, NY_TREE_X, NY_TREE_Y - 3.5, NY_TREE_Z + 0.85);
    }
    else
    {
        SetPlayerPos(playerid, sx, sy, sz);
        SetPlayerFacingAngle(playerid, gCitySpawns[gSpawnCity][3]);
        SetPlayerCameraPos(playerid, sx + 4.0, sy - 5.0, sz + 2.0);
        SetPlayerCameraLookAt(playerid, sx, sy, sz + 0.5);
    }
    if (classid >= 0 && classid < sizeof(gSkinNames))
    {
        new gt[96];
        format(gt, sizeof(gt), "~y~SKIN %d/%d~n~~w~%s", classid + 1, sizeof(gSkins), gSkinNames[classid]);
        GameTextForPlayer(playerid, gt, 4000, 3);
    }
    return 1;
}

public OnPlayerSpawn(playerid)
{
    SetPlayerInterior(playerid, 0);
    if (gSpawnCity == 0)
    {
        // Safe circular spawn around the New Year Plaza so players never overlap or spawn in cars
        new Float:ang = float((playerid * 47) % 360);
        new Float:rx = NY_TREE_X + 9.0 * floatcos(ang, degrees);
        new Float:ry = NY_TREE_Y - 5.0 + 4.0 * floatsin(ang, degrees);
        SetPlayerPos(playerid, rx, ry, NY_TREE_Z + 0.5);
        SetPlayerFacingAngle(playerid, 0.0);
    }
    SetPlayerHealth(playerid, gPlayerGod[playerid] ? 99999.0 : 100.0);
    SetPlayerArmour(playerid, 100.0);
    GivePlayerMoney(playerid, 50000);
    SetPlayerArmedWeapon(playerid, WEAPON_FIST);
    ApplySantaHat(playerid, gPlayerSanta[playerid]);
    TogglePlayerSnow(playerid, gSnowEnabled[playerid]);
    SyncLivingWorldForPlayer(playerid);
    SetCameraBehindPlayer(playerid);
    GameTextForPlayer(playerid, "~y~openSAMP ~w~NEW YEAR 2027~n~~b~WINTER SANDBOX", 3500, 3);
    return 1;
}

public OnPlayerPickUpPickup(playerid, pickupid)
{
    if (pickupid == gNyGiftPickup)
    {
        ClaimNewYearGift(playerid);
    }
    return 1;
}

public OnPlayerDeath(playerid, killerid, WEAPON:reason)
{
    SendDeathMessage(killerid, playerid, reason);
    return 1;
}

public OnPlayerKeyStateChange(playerid, KEY:newkeys, KEY:oldkeys)
{
    if (((newkeys & KEY_WALK) && !(oldkeys & KEY_WALK)) ||
        ((newkeys & KEY_YES) && !(oldkeys & KEY_YES)) ||
        (IsPlayerInAnyVehicle(playerid) && (newkeys & KEY_SUBMISSION) && !(oldkeys & KEY_SUBMISSION)))
    {
        ShowSandboxMainMenu(playerid);
        return 1;
    }
    if (gSnowballMode[playerid] && !IsPlayerInAnyVehicle(playerid) &&
        GetPlayerWeapon(playerid) == WEAPON_FIST &&
        (newkeys & KEY_FIRE) && !(oldkeys & KEY_FIRE))
    {
        ThrowSnowball(playerid);
    }
    return 1;
}

public OnPlayerCommandText(playerid, cmdtext[])
{
    new cmd[32], idx = 0;
    while (cmdtext[idx] && cmdtext[idx] != ' ' && idx < sizeof(cmd) - 1)
    {
        cmd[idx] = cmdtext[idx];
        idx++;
    }
    cmd[idx] = '\0';
    while (cmdtext[idx] == ' ') idx++;

    if (!strcmp(cmd, "/menu", true) || !strcmp(cmd, "/sb", true) || !strcmp(cmd, "/mm", true))
    {
        ShowSandboxMainMenu(playerid);
        return 1;
    }
    if (!strcmp(cmd, "/gift", true) || !strcmp(cmd, "/ny", true))
    {
        ClaimNewYearGift(playerid);
        return 1;
    }
    if (!strcmp(cmd, "/firework", true) || !strcmp(cmd, "/salute", true))
    {
        LaunchNewYearFireworks(playerid);
        return 1;
    }
    if (!strcmp(cmd, "/santa", true))
    {
        ApplySantaHat(playerid, !gPlayerSanta[playerid]);
        SendClientMessage(playerid, 0xFFE66DFF, gPlayerSanta[playerid] ? "[Новый год] Шапка Санты надета!" : "[Новый год] Шапка Санты снята.");
        return 1;
    }
    if (!strcmp(cmd, "/tree", true) || !strcmp(cmd, "/elka", true))
    {
        TeleportPlayerSafe(playerid, NY_TREE_X, NY_TREE_Y - 9.0, NY_TREE_Z + 0.5, 0.0, "Новогодняя Ёлка (Pershing Square)");
        return 1;
    }
    if (!strcmp(cmd, "/snow", true))
    {
        TogglePlayerSnow(playerid, !gSnowEnabled[playerid]);
        SendClientMessage(playerid, 0x74B9FFFF, gSnowEnabled[playerid] ? "[Зима] Падающий 3D снег ВКЛЮЧЁН!" : "[Зима] Падающий 3D снег ВЫКЛЮЧЕН.");
        return 1;
    }
    if (!strcmp(cmd, "/snowball", true) || !strcmp(cmd, "/snowballs", true))
    {
        gSnowballMode[playerid] = !gSnowballMode[playerid];
        if (gSnowballMode[playerid])
        {
            SetPlayerArmedWeapon(playerid, WEAPON_FIST);
            SendClientMessage(playerid, 0x74B9FFFF, "[Снежки] Режим снежков ВКЛ! Выберите кулаки и жмите ЛКМ, чтобы кидать снежки!");
        }
        else
        {
            SendClientMessage(playerid, 0xCBD5E1FF, "[Снежки] Режим снежков ВЫКЛ.");
        }
        return 1;
    }
    if (!strcmp(cmd, "/throw", true))
    {
        ThrowSnowball(playerid);
        return 1;
    }
    if (!strcmp(cmd, "/bttf", true) || !strcmp(cmd, "/delorean", true))
    {
        new vid = SpawnSandboxVehicle(playerid, 411);
        if (vid != INVALID_VEHICLE_ID)
        {
            ChangeVehicleColours(vid, 1, 1);
            AddVehicleComponent(vid, 1010);
            new nL = CreateObject(18648, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 150.0);
            new nR = CreateObject(18648, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 150.0);
            new nB = CreateObject(18651, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 150.0);
            if (nL != INVALID_OBJECT_ID) AttachObjectToVehicle(nL, vid, -0.92, 0.0, -0.35, 0.0, 0.0, 0.0);
            if (nR != INVALID_OBJECT_ID) AttachObjectToVehicle(nR, vid,  0.92, 0.0, -0.35, 0.0, 0.0, 0.0);
            if (nB != INVALID_OBJECT_ID) AttachObjectToVehicle(nB, vid,  0.0, -2.15, 0.25, 0.0, 0.0, 90.0);
            SendClientMessage(playerid, 0x38BDF8FF, "[BTTF] Машина времени DeLorean подана! Нажмите F11 -> Моды, разгонитесь до 88 MPH!");
            GameTextForPlayer(playerid, "~b~DELOREAN TIME MACHINE~n~~y~REACH 88 MPH!", 3200, 3);
        }
        return 1;
    }
    if (!strcmp(cmd, "/megaramp", true) || !strcmp(cmd, "/ramp", true))
    {
        TeleportPlayerSafe(playerid, 1850.0, -2526.0, 123.5, 0.0, "Небесная Мега-Рампа (Sky Stunt)");
        if (!IsPlayerInAnyVehicle(playerid))
        {
            new vid = SpawnSandboxVehicle(playerid, 411);
            if (vid != INVALID_VEHICLE_ID) AddVehicleComponent(vid, 1010);
        }
        GameTextForPlayer(playerid, "~y~SKY MEGA RAMP~n~~w~FULL THROTTLE!", 3000, 3);
        return 1;
    }
    if (!strcmp(cmd, "/derby", true))
    {
        TeleportPlayerSafe(playerid, 365.0, -2250.0, 57.5, 0.0, "Destruction Derby Арена");
        new vid = SpawnSandboxVehicle(playerid, 444);
        if (vid != INVALID_VEHICLE_ID) AddVehicleComponent(vid, 1010);
        GameTextForPlayer(playerid, "~r~DESTRUCTION DERBY~n~~w~SMASH THEM OFF!", 3000, 3);
        return 1;
    }
    if (!strcmp(cmd, "/duel", true))
    {
        TeleportPlayerSafe(playerid, 1544.0, -1353.0, 330.0, 0.0, "Арена Дуэлей (Небоскрёб LS)");
        SetPlayerHealth(playerid, 100.0);
        SetPlayerArmour(playerid, 100.0);
        GivePlayerWeapon(playerid, WEAPON_DEAGLE, 250);
        GivePlayerWeapon(playerid, WEAPON_M4, 500);
        GameTextForPlayer(playerid, "~r~DUEL ARENA~n~~w~DEAGLE + M4", 3000, 3);
        return 1;
    }
    if (!strcmp(cmd, "/tune", true) || !strcmp(cmd, "/neon", true))
    {
        if (!IsPlayerInAnyVehicle(playerid))
        {
            SendClientMessage(playerid, 0xFF6B6BFF, "[Тюнинг] Сначала сядьте в автомобиль!");
            return 1;
        }
        ShowPlayerDialog(playerid, DLG_TUNE_NEON, DIALOG_STYLE_LIST,
            "{38BDF8}Тюнинг-студия и Неон",
            "{FF6B6B}Красный неон\n{38BDF8}Синий неон\n{55EFC4}Зелёный неон\n{FFE66D}Золотой неон\n{FD79A8}Розовый неон\n{FFFFFF}Установить Нитро x10 + Гидравлику + Диски\n{FDCB6E}Случайная перекраска авто",
            "Установить", "Закрыть");
        return 1;
    }
    if (!strcmp(cmd, "/tpc", true))
    {
        new t1[32], t2[32], t3[32], p = idx;
        if (!ReadNextToken(cmdtext, p, t1, sizeof(t1)) || !ReadNextToken(cmdtext, p, t2, sizeof(t2)))
        {
            SendClientMessage(playerid, 0xCBD5E1FF, "Использование: /tpc <x> <y> [z]");
            return 1;
        }
        new Float:tx = floatstr(t1);
        new Float:ty = floatstr(t2);
        new Float:tz = ReadNextToken(cmdtext, p, t3, sizeof(t3)) ? floatstr(t3) : 25.0;
        if (tx < -3000.0) tx = -3000.0;
        if (tx > 3000.0) tx = 3000.0;
        if (ty < -3000.0) ty = -3000.0;
        if (ty > 3000.0) ty = 3000.0;
        TeleportPlayerSafe(playerid, tx, ty, tz, 0.0, "Точка на карте");
        return 1;
    }
    if (!strcmp(cmd, "/__adoptveh", true))
    {
        if (!gLivingWorld) return 1;
        new nowTick = GetTickCount();
        if (nowTick - gLastAdoptTick[playerid] < 600) return 1;
        if (IsPlayerInAnyVehicle(playerid)) return 1;

        new tok[32], p = idx;
        if (!ReadNextToken(cmdtext, p, tok, sizeof(tok))) return 1;
        new modelid = strval(tok);
        if (modelid < 400 || modelid > 611 || modelid == 537 || modelid == 538 ||
            modelid == 569 || modelid == 570 || modelid == 590) return 1;

        new Float:vx, Float:vy, Float:vz, Float:va, c1 = -1, c2 = -1;
        if (!ReadNextToken(cmdtext, p, tok, sizeof(tok))) return 1;
        vx = floatstr(tok);
        if (!ReadNextToken(cmdtext, p, tok, sizeof(tok))) return 1;
        vy = floatstr(tok);
        if (!ReadNextToken(cmdtext, p, tok, sizeof(tok))) return 1;
        vz = floatstr(tok);
        if (!ReadNextToken(cmdtext, p, tok, sizeof(tok))) return 1;
        va = floatstr(tok);
        if (ReadNextToken(cmdtext, p, tok, sizeof(tok))) c1 = strval(tok);
        if (ReadNextToken(cmdtext, p, tok, sizeof(tok))) c2 = strval(tok);

        new Float:px, Float:py, Float:pz;
        GetPlayerPos(playerid, px, py, pz);
        new Float:dx = vx - px, Float:dy = vy - py, Float:dz = vz - pz;
        if (dx * dx + dy * dy + dz * dz > 1600.0) return 1; // >40m sanity check

        new slot = gPlayerVehCursor[playerid];
        if (gPlayerVehs[playerid][slot] != INVALID_VEHICLE_ID)
        {
            DestroyVehicle(gPlayerVehs[playerid][slot]);
            gPlayerVehs[playerid][slot] = INVALID_VEHICLE_ID;
        }
        new vid = CreateVehicle(modelid, vx, vy, vz, va, c1, c2, 300);
        if (vid != INVALID_VEHICLE_ID)
        {
            LinkVehicleToInterior(vid, GetPlayerInterior(playerid));
            SetVehicleVirtualWorld(vid, GetPlayerVirtualWorld(playerid));
            PutPlayerInVehicle(playerid, vid, 0);
            gPlayerVehs[playerid][slot] = vid;
            gPlayerVehCursor[playerid] = (slot + 1) % MAX_PLAYER_VEHICLES_SB;
            gLastAdoptTick[playerid] = nowTick;
        }
        return 1;
    }
    if (!strcmp(cmd, "/traffic", true) || !strcmp(cmd, "/npc", true))
    {
        if (!cmdtext[idx])
        {
            gLivingWorld = gLivingWorld ? 0 : 1;
            if (gLivingWorld && gTrafficDensity < 20) gTrafficDensity = 85;
        }
        else
        {
            new d = strval(cmdtext[idx]);
            if (d <= 0)
            {
                gLivingWorld = 0;
            }
            else
            {
                if (d > 150) d = 150;
                gLivingWorld = 1;
                gTrafficDensity = d;
            }
        }
        SyncLivingWorldForAll();
        new msg[128];
        if (gLivingWorld)
            format(msg, sizeof(msg), "[Sandbox] Живой мир GTA:SA (NPC, трафик, поезда, самолёты) ВКЛ (плотность %d%%)!", gTrafficDensity);
        else
            format(msg, sizeof(msg), "[Sandbox] Живой мир GTA:SA (NPC и трафик) ВЫКЛ.");
        SendClientMessageToAll(0x55EFC4FF, msg);
        return 1;
    }
    if (!strcmp(cmd, "/police", true))
    {
        gPoliceMaxWanted = (gPoliceMaxWanted > 0) ? 0 : 6;
        if (gPoliceMaxWanted > 0) gLivingWorld = 1;
        SyncLivingWorldForAll();
        if (gPoliceMaxWanted == 0)
        {
            for (new p = 0; p < MAX_PLAYERS; p++)
            {
                if (IsPlayerConnected(p)) SetPlayerWantedLevel(p, 0);
            }
        }
        SendClientMessageToAll(0x74B9FFFF, gPoliceMaxWanted > 0
            ? "[Sandbox] Полиция и розыск GTA:SA ВКЛЮЧЕНЫ (до 6 звёзд + спецназ и армия)!"
            : "[Sandbox] Полиция переведена в мирный режим (0 звёзд).");
        return 1;
    }
    if (!strcmp(cmd, "/wanted", true))
    {
        new w = cmdtext[idx] ? strval(cmdtext[idx]) : 2;
        if (w < 0) w = 0;
        if (w > 6) w = 6;
        if (w > 0 && (!gLivingWorld || gPoliceMaxWanted < w))
        {
            gLivingWorld = 1;
            if (gPoliceMaxWanted < w) gPoliceMaxWanted = 6;
            SyncLivingWorldForPlayer(playerid);
        }
        SetPlayerWantedLevel(playerid, w);
        new msg[96];
        format(msg, sizeof(msg), "[Sandbox] Уровень розыска: %d звёзд.", w);
        SendClientMessage(playerid, 0xFFE66DFF, msg);
        return 1;
    }
    if (!strcmp(cmd, "/help", true))
    {
        SendClientMessage(playerid, 0xF59E0BFF, "[Sandbox Помощь] /menu (или L.ALT / Y) — интерактивное меню");
        SendClientMessage(playerid, 0xE2E8F0FF, "Транспорт: /v <400-611>  /fix  /flip  /nitro  (можно угонять любые авто трафика!)");
        SendClientMessage(playerid, 0xE2E8F0FF, "Телепорт: /tp <grove|ls|sf|lv|chiliad|a51|airport>  /goto <id>");
        SendClientMessage(playerid, 0xE2E8F0FF, "Живой мир: /traffic [0-150]  /npc  /police  /wanted <0-6>  /time <0-23>  /weather <0-45>");
        SendClientMessage(playerid, 0xE2E8F0FF, "Игрок и стройка: /heal  /god  /jetpack  /skin <0-311>  /w <id>  /ramp  /obj <id>  /clearobj");
        return 1;
    }
    if (!strcmp(cmd, "/v", true) || !strcmp(cmd, "/car", true) || !strcmp(cmd, "/veh", true))
    {
        if (!cmdtext[idx])
        {
            ShowPlayerDialog(playerid, DLG_VEH_CAT, DIALOG_STYLE_LIST, "{F59E0B}Выбор транспорта",
                "Спорткары\nМотоциклы и велосипеды\nАвиация (Самолёты и вертолёты)\nВездеходы, танк и спецтехника\nЛодки и катера\nВвести ID модели (400-611)",
                "Выбрать", "Назад");
            return 1;
        }
        new m = strval(cmdtext[idx]);
        if (m == 0)
        {
            if (!strcmp(cmdtext[idx], "infernus", true)) m = 411;
            else if (!strcmp(cmdtext[idx], "turismo", true)) m = 451;
            else if (!strcmp(cmdtext[idx], "bullet", true)) m = 541;
            else if (!strcmp(cmdtext[idx], "banshee", true)) m = 429;
            else if (!strcmp(cmdtext[idx], "cheetah", true)) m = 415;
            else if (!strcmp(cmdtext[idx], "elegy", true)) m = 562;
            else if (!strcmp(cmdtext[idx], "sultan", true)) m = 560;
            else if (!strcmp(cmdtext[idx], "nrg", true)) m = 522;
            else if (!strcmp(cmdtext[idx], "hydra", true)) m = 520;
            else if (!strcmp(cmdtext[idx], "hunter", true)) m = 425;
            else if (!strcmp(cmdtext[idx], "tank", true) || !strcmp(cmdtext[idx], "rhino", true)) m = 432;
            else if (!strcmp(cmdtext[idx], "monster", true)) m = 444;
            else if (!strcmp(cmdtext[idx], "bmx", true)) m = 481;
            else if (!strcmp(cmdtext[idx], "maverick", true)) m = 487;
            else if (!strcmp(cmdtext[idx], "shamal", true)) m = 519;
        }
        SpawnSandboxVehicle(playerid, m);
        return 1;
    }
    if (!strcmp(cmd, "/fix", true) || !strcmp(cmd, "/repair", true))
    {
        if (!IsPlayerInAnyVehicle(playerid))
            return SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Сядьте в транспорт!");
        new vid = GetPlayerVehicleID(playerid);
        RepairVehicle(vid);
        SetVehicleHealth(vid, 1000.0);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Транспорт полностью отремонтирован!");
        return 1;
    }
    if (!strcmp(cmd, "/flip", true))
    {
        if (!IsPlayerInAnyVehicle(playerid))
            return SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Сядьте в транспорт!");
        new vid = GetPlayerVehicleID(playerid);
        new Float:x, Float:y, Float:z, Float:a;
        GetVehiclePos(vid, x, y, z);
        GetVehicleZAngle(vid, a);
        SetVehiclePos(vid, x, y, z + 1.0);
        SetVehicleZAngle(vid, a);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Транспорт перевёрнут на колёса!");
        return 1;
    }
    if (!strcmp(cmd, "/nitro", true) || !strcmp(cmd, "/nos", true))
    {
        if (!IsPlayerInAnyVehicle(playerid))
            return SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Сядьте в транспорт!");
        AddVehicleComponent(GetPlayerVehicleID(playerid), 1010);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Установлено Нитро x10!");
        return 1;
    }
    if (!strcmp(cmd, "/heal", true))
    {
        SetPlayerHealth(playerid, gPlayerGod[playerid] ? 99999.0 : 100.0);
        SetPlayerArmour(playerid, 100.0);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Здоровье и броня восстановлены!");
        return 1;
    }
    if (!strcmp(cmd, "/god", true))
    {
        gPlayerGod[playerid] = !gPlayerGod[playerid];
        SetPlayerHealth(playerid, gPlayerGod[playerid] ? 99999.0 : 100.0);
        SendClientMessage(playerid, 0xFFE66DFF, gPlayerGod[playerid] ? "[Sandbox] Бессмертие ВКЛЮЧЕНО!" : "[Sandbox] Бессмертие ВЫКЛЮЧЕНО.");
        return 1;
    }
    if (!strcmp(cmd, "/jetpack", true) || !strcmp(cmd, "/jp", true))
    {
        SetPlayerSpecialAction(playerid, SPECIAL_ACTION_USEJETPACK);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Джетпак выдан!");
        return 1;
    }
    if (!strcmp(cmd, "/kill", true))
    {
        gPlayerGod[playerid] = false;
        SetPlayerHealth(playerid, 0.0);
        return 1;
    }
    if (!strcmp(cmd, "/skin", true))
    {
        if (!cmdtext[idx])
            return SendClientMessage(playerid, 0xFFE66DFF, "Использование: /skin <0-311>");
        new sid = strval(cmdtext[idx]);
        if (sid < 0 || sid > 311 || sid == 74)
            return SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Неверный ID скина (0-311, кроме 74).");
        SetPlayerSkin(playerid, sid);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Скин изменён!");
        return 1;
    }
    if (!strcmp(cmd, "/w", true) || !strcmp(cmd, "/weapon", true))
    {
        if (!cmdtext[idx])
        {
            GivePlayerWeapon(playerid, WEAPON_DEAGLE, 500);
            GivePlayerWeapon(playerid, WEAPON_M4, 1000);
            GivePlayerWeapon(playerid, WEAPON_SNIPER, 100);
            GivePlayerWeapon(playerid, WEAPON_SHOTGSPA, 200);
            GivePlayerWeapon(playerid, WEAPON_PARACHUTE, 1);
            SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Выдан набор оружия! Или /w <1-46>.");
            return 1;
        }
        new wid = strval(cmdtext[idx]);
        if (wid < 1 || wid > 46)
            return SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] ID оружия от 1 до 46.");
        GivePlayerWeapon(playerid, WEAPON:wid, 999);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Оружие выдано!");
        return 1;
    }
    if (!strcmp(cmd, "/tp", true))
    {
        if (!cmdtext[idx])
        {
            ShowPlayerDialog(playerid, DLG_TELEPORT, DIALOG_STYLE_LIST, "{F59E0B}Телепорты",
                "Los Santos — Пляж Санта-Мария\nLos Santos — Grove Street\nLos Santos — Аэропорт\nSan Fierro — Аэропорт (Дрифт)\nSan Fierro — Центр / Мост\nLas Venturas — Стрип (Казино)\nLas Venturas — Заброшенный аэропорт\nГора Чилиад (Вершина)\nЗона 51 (Area 69)\nТелепорт к игроку...",
                "Телепорт", "Назад");
            return 1;
        }
        if (!strcmp(cmdtext[idx], "ls", true))           TeleportPlayerSafe(playerid, 369.5, -2062.0, 8.0, 0.0, "Los Santos (Пляж)");
        else if (!strcmp(cmdtext[idx], "grove", true))   TeleportPlayerSafe(playerid, 2495.0, -1678.0, 13.5, 0.0, "Grove Street");
        else if (!strcmp(cmdtext[idx], "sf", true))      TeleportPlayerSafe(playerid, -1648.0, -280.0, 14.5, 315.0, "San Fierro (Аэропорт)");
        else if (!strcmp(cmdtext[idx], "lv", true))      TeleportPlayerSafe(playerid, 2024.0, 1343.0, 11.0, 270.0, "Las Venturas (Стрип)");
        else if (!strcmp(cmdtext[idx], "chiliad", true)) TeleportPlayerSafe(playerid, -2322.0, -1622.0, 484.0, 210.0, "Гора Чилиад");
        else if (!strcmp(cmdtext[idx], "a51", true))     TeleportPlayerSafe(playerid, 213.0, 1911.0, 18.0, 0.0, "Зона 51");
        else if (!strcmp(cmdtext[idx], "airport", true)) TeleportPlayerSafe(playerid, 1957.0, -2184.0, 14.0, 0.0, "Аэропорт Лос-Сантоса");
        else SendClientMessage(playerid, 0xFFE66DFF, "Точки: /tp ls | grove | sf | lv | chiliad | a51 | airport");
        return 1;
    }
    if (!strcmp(cmd, "/goto", true))
    {
        if (!cmdtext[idx])
            return SendClientMessage(playerid, 0xFFE66DFF, "Использование: /goto <ID игрока>");
        new tid = strval(cmdtext[idx]);
        if (!IsPlayerConnected(tid) || tid == playerid)
            return SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Игрок не найден.");
        new Float:tx, Float:ty, Float:tz, tname[MAX_PLAYER_NAME];
        GetPlayerPos(tid, tx, ty, tz);
        GetPlayerName(tid, tname, sizeof(tname));
        TeleportPlayerSafe(playerid, tx + 2.5, ty, tz + 0.5, 0.0, tname);
        return 1;
    }
    if (!strcmp(cmd, "/time", true))
    {
        new h = strval(cmdtext[idx]) % 24;
        if (h < 0) h = 12;
        gWorldTime = h;
        SetWorldTime(h);
        new msg[64];
        format(msg, sizeof(msg), "[Sandbox] Время установлено: %02d:00", h);
        SendClientMessageToAll(0xFFE66DFF, msg);
        return 1;
    }
    if (!strcmp(cmd, "/weather", true))
    {
        new w = strval(cmdtext[idx]);
        if (w < 0 || w > 45) w = 10;
        gWorldWeather = w;
        SetWeather(w);
        new msg[64];
        format(msg, sizeof(msg), "[Sandbox] Погода изменена (ID %d)", w);
        SendClientMessageToAll(0xFFE66DFF, msg);
        return 1;
    }
    if (!strcmp(cmd, "/grav", true))
    {
        new Float:gv = floatstr(cmdtext[idx]);
        if (gv < 0.001 || gv > 0.05) gv = 0.008;
        gWorldGrav = gv;
        SetGravity(gv);
        new msg[64];
        format(msg, sizeof(msg), "[Sandbox] Гравитация: %.4f (стандарт 0.0080)", gv);
        SendClientMessageToAll(0xFFE66DFF, msg);
        return 1;
    }
    if (!strcmp(cmd, "/ramp", true))
    {
        SpawnSandboxObject(playerid, 1634, 14.0, -0.4, 0.0, 0.0, 0.0);
        return 1;
    }
    if (!strcmp(cmd, "/obj", true))
    {
        if (!cmdtext[idx])
            return SendClientMessage(playerid, 0xFFE66DFF, "Использование: /obj <ID модели 321-19999>");
        SpawnSandboxObject(playerid, strval(cmdtext[idx]), 8.0, 0.0);
        return 1;
    }
    if (!strcmp(cmd, "/clearobj", true))
    {
        ClearPlayerObjects(playerid);
        SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Все ваши объекты удалены.");
        return 1;
    }
    return 0;
}

public OnDialogResponse(playerid, dialogid, response, listitem, inputtext[])
{
    if (!response)
    {
        if (dialogid != DLG_MAIN && dialogid >= DLG_VEH_CAT && dialogid <= DLG_NEWYEAR)
        {
            ShowSandboxMainMenu(playerid);
        }
        return 1;
    }

    switch (dialogid)
    {
        case DLG_MAIN:
        {
            switch (listitem)
            {
                case 0: ShowNewYearMenu(playerid);
                case 1: ShowPlayerDialog(playerid, DLG_VEH_CAT, DIALOG_STYLE_LIST, "{F59E0B}Выбор транспорта",
                    "Спорткары\nМотоциклы и велосипеды\nАвиация (Самолёты и вертолёты)\nВездеходы, танк и спецтехника\nЛодки и катера\nВвести ID модели (400-611)",
                    "Выбрать", "Назад");
                case 2: ShowPlayerDialog(playerid, DLG_TELEPORT, DIALOG_STYLE_LIST, "{F59E0B}Телепорты",
                    "Los Santos — Пляж Санта-Мария\nLos Santos — Grove Street\nLos Santos — Аэропорт\nSan Fierro — Аэропорт (Дрифт)\nSan Fierro — Центр / Мост\nLas Venturas — Стрип (Казино)\nLas Venturas — Заброшенный аэропорт\nГора Чилиад (Вершина)\nЗона 51 (Area 69)\nТелепорт к игроку...",
                    "Телепорт", "Назад");
                case 3: ShowPlayerDialog(playerid, DLG_WEAPONS, DIALOG_STYLE_LIST, "{F59E0B}Оружие и снаряжение",
                    "Набор бойца (Deagle + M4 + Sniper + Shot + Parachute)\nТяжёлый набор (Minigun + RPG + Гранаты + Броня)\nДжетпак (Jetpack)\nПарашют\nОчистить оружие",
                    "Взять", "Назад");
                case 4: ShowPlayerDialog(playerid, DLG_VEH_TOOLS, DIALOG_STYLE_LIST, "{F59E0B}Тюнинг и ремонт авто",
                    "Починить авто (/fix)\nПеревернуть на колёса (/flip)\nУстановить Нитро x10 (/nitro)\nУстановить Гидравлику\nСлучайный цвет авто\nУдалить все мои авто",
                    "Применить", "Назад");
                case 5: ShowPlayerDialog(playerid, DLG_PLAYER_WLD, DIALOG_STYLE_LIST, "{F59E0B}Персонаж и мир",
                    "Восстановить HP и броню (/heal)\nБессмертие ВКЛ/ВЫКЛ (/god)\nСменить скин (ID 0-311)\nИзменить время суток\nИзменить погоду\nИзменить гравитацию",
                    "Выбрать", "Назад");
                case 6: ShowPlayerDialog(playerid, DLG_BUILD, DIALOG_STYLE_LIST, "{F59E0B}Строительство (Sandbox)",
                    "Поставить трамплин (Рампа)\nПоставить большую горку / петлю\nПоставить бетонный барьер\nПоставить неоновую трубу (SA-MP)\nПоставить объект по ID (321-19999)\nУдалить все мои объекты",
                    "Поставить", "Назад");
                case 7: ShowLivingWorldMenu(playerid);
            }
        }
        case DLG_TUNE_NEON:
        {
            new vid = GetPlayerVehicleID(playerid);
            if (vid == INVALID_VEHICLE_ID) return 1;
            if (listitem >= 0 && listitem <= 4)
            {
                static const neonIds[5] = { 18647, 18648, 18649, 18650, 18651 };
                new nL = CreateObject(neonIds[listitem], 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 150.0);
                new nR = CreateObject(neonIds[listitem], 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 150.0);
                if (nL != INVALID_OBJECT_ID) AttachObjectToVehicle(nL, vid, -0.88, 0.0, -0.45, 0.0, 0.0, 0.0);
                if (nR != INVALID_OBJECT_ID) AttachObjectToVehicle(nR, vid,  0.88, 0.0, -0.45, 0.0, 0.0, 0.0);
                SendClientMessage(playerid, 0x55EFC4FF, "[Тюнинг] Неоновая подсветка установлена!");
            }
            else if (listitem == 5)
            {
                AddVehicleComponent(vid, 1010);
                AddVehicleComponent(vid, 1087);
                AddVehicleComponent(vid, 1079);
                SendClientMessage(playerid, 0x55EFC4FF, "[Тюнинг] Нитро x10, Гидравлика и диски Cutter установлены!");
            }
            else if (listitem == 6)
            {
                ChangeVehicleColours(vid, random(255), random(255));
                SendClientMessage(playerid, 0xFFE66DFF, "[Тюнинг] Авто перекрашено!");
            }
        }
        case DLG_NEWYEAR:
        {
            switch (listitem)
            {
                case 0: TeleportPlayerSafe(playerid, NY_TREE_X, NY_TREE_Y - 9.0, NY_TREE_Z + 0.5, 0.0, "Новогодняя Ёлка (Pershing Square)");
                case 1: ClaimNewYearGift(playerid);
                case 2: LaunchNewYearFireworks(playerid);
                case 3:
                {
                    TogglePlayerSnow(playerid, !gSnowEnabled[playerid]);
                    SendClientMessage(playerid, 0x74B9FFFF, gSnowEnabled[playerid] ? "[Зима] Падающий 3D снег ВКЛЮЧЁН!" : "[Зима] Падающий 3D снег ВЫКЛЮЧЕН.");
                    ShowNewYearMenu(playerid);
                }
                case 4:
                {
                    gSnowballMode[playerid] = !gSnowballMode[playerid];
                    if (gSnowballMode[playerid]) SetPlayerArmedWeapon(playerid, WEAPON_FIST);
                    SendClientMessage(playerid, 0x74B9FFFF, gSnowballMode[playerid] ? "[Снежки] Режим снежков ВКЛ! Жмите ЛКМ с кулаками." : "[Снежки] Режим снежков ВЫКЛ.");
                    ShowNewYearMenu(playerid);
                }
                case 5:
                {
                    ApplySantaHat(playerid, !gPlayerSanta[playerid]);
                    SendClientMessage(playerid, 0xFFE66DFF, gPlayerSanta[playerid] ? "[Новый год] Шапка Санты надета!" : "[Новый год] Шапка Санты снята.");
                    ShowNewYearMenu(playerid);
                }
                case 6: { gWorldTime = 21; gWorldWeather = 10; SetWorldTime(21); SetWeather(10); SendClientMessageToAll(0x74B9FFFF, "[Новый год] Установлена чистая зимняя ночь (21:00)!"); }
                case 7: { gWorldTime = 12; gWorldWeather = 10; SetWorldTime(12); SetWeather(10); SendClientMessageToAll(0xFFE66DFF, "[Новый год] Установлен ясный морозный день (12:00)!"); }
            }
        }
        case DLG_VEH_CAT:
        {
            switch (listitem)
            {
                case 0: ShowPlayerDialog(playerid, DLG_VEH_SPORT, DIALOG_STYLE_LIST, "{F59E0B}Спорткары",
                    "Infernus (411)\nTurismo (451)\nBullet (541)\nBanshee (429)\nCheetah (415)\nElegy (562)\nSultan (560)\nJester (559)\nZR-350 (477)\nComet (480)\nSuper GT (506)\nBuffalo (402)",
                    "Создать", "Назад");
                case 1: ShowPlayerDialog(playerid, DLG_VEH_BIKE, DIALOG_STYLE_LIST, "{F59E0B}Мотоциклы и велосипеды",
                    "NRG-500 (522)\nFCR-900 (521)\nPCJ-600 (461)\nSanchez (468)\nFreeway (463)\nQuad (471)\nBMX (481)\nMountain Bike (510)",
                    "Создать", "Назад");
                case 2: ShowPlayerDialog(playerid, DLG_VEH_AIR, DIALOG_STYLE_LIST, "{F59E0B}Авиация",
                    "Hydra (520)\nHunter (425)\nMaverick (487)\nShamal (519)\nRustler (476)\nStuntplane (513)\nAT-400 (577)\nDodo (593)",
                    "Создать", "Назад");
                case 3: ShowPlayerDialog(playerid, DLG_VEH_OFF, DIALOG_STYLE_LIST, "{F59E0B}Вездеходы и спецтехника",
                    "Monster Truck (444)\nSandking (495)\nDune (573)\nRhino Tank (432)\nBandito (568)\nKart (571)\nCaddy (457)\nHotring Racer (494)\nPolice LS (596)\nSWAT Tank (601)",
                    "Создать", "Назад");
                case 4: ShowPlayerDialog(playerid, DLG_VEH_BOAT, DIALOG_STYLE_LIST, "{F59E0B}Лодки и катера",
                    "Jetmax (493)\nSpeeder (452)\nSqualo (446)\nVortex Hovercraft (539)",
                    "Создать", "Назад");
                case 5: ShowPlayerDialog(playerid, DLG_VEH_CUSTOM, DIALOG_STYLE_INPUT, "{F59E0B}Транспорт по ID",
                    "Введите ID модели транспорта от 400 до 611 (например 411 = Infernus):", "Создать", "Назад");
            }
        }
        case DLG_VEH_SPORT:  if (listitem >= 0 && listitem < sizeof(gSportModels)) SpawnSandboxVehicle(playerid, gSportModels[listitem]);
        case DLG_VEH_BIKE:   if (listitem >= 0 && listitem < sizeof(gBikeModels))  SpawnSandboxVehicle(playerid, gBikeModels[listitem]);
        case DLG_VEH_AIR:    if (listitem >= 0 && listitem < sizeof(gAirModels))   SpawnSandboxVehicle(playerid, gAirModels[listitem]);
        case DLG_VEH_OFF:    if (listitem >= 0 && listitem < sizeof(gOffModels))   SpawnSandboxVehicle(playerid, gOffModels[listitem]);
        case DLG_VEH_BOAT:   if (listitem >= 0 && listitem < sizeof(gBoatModels))  SpawnSandboxVehicle(playerid, gBoatModels[listitem]);
        case DLG_VEH_CUSTOM: SpawnSandboxVehicle(playerid, strval(inputtext));

        case DLG_TELEPORT:
        {
            switch (listitem)
            {
                case 0: TeleportPlayerSafe(playerid, 369.5, -2062.0, 8.0, 0.0, "Los Santos (Пляж Санта-Мария)");
                case 1: TeleportPlayerSafe(playerid, 2495.0, -1678.0, 13.5, 0.0, "Los Santos (Grove Street)");
                case 2: TeleportPlayerSafe(playerid, 1957.0, -2184.0, 14.0, 0.0, "Los Santos (Аэропорт)");
                case 3: TeleportPlayerSafe(playerid, -1648.0, -280.0, 14.5, 315.0, "San Fierro (Аэропорт / Дрифт)");
                case 4: TeleportPlayerSafe(playerid, -2655.0, 1595.0, 217.5, 0.0, "San Fierro (Мост Gant Bridge)");
                case 5: TeleportPlayerSafe(playerid, 2024.0, 1343.0, 11.0, 270.0, "Las Venturas (Стрип)");
                case 6: TeleportPlayerSafe(playerid, 405.0, 2536.0, 17.0, 90.0, "Заброшенный аэропорт LV");
                case 7: TeleportPlayerSafe(playerid, -2322.0, -1622.0, 484.0, 210.0, "Гора Чилиад");
                case 8: TeleportPlayerSafe(playerid, 213.0, 1911.0, 18.0, 0.0, "Зона 51 (Area 69)");
                case 9:
                {
                    new list[1024], line[64], pname[MAX_PLAYER_NAME];
                    gGotoTargetCount[playerid] = 0;
                    for (new p = 0; p < MAX_PLAYERS; p++)
                    {
                        if (!IsPlayerConnected(p) || p == playerid) continue;
                        GetPlayerName(p, pname, sizeof(pname));
                        format(line, sizeof(line), "[%d] %s\n", p, pname);
                        if (strlen(list) + strlen(line) < sizeof(list) - 1)
                        {
                            strcat(list, line);
                            gGotoTargetIds[playerid][gGotoTargetCount[playerid]++] = p;
                        }
                    }
                    if (gGotoTargetCount[playerid] == 0)
                        SendClientMessage(playerid, 0xFFE66DFF, "[Sandbox] В комнате пока нет других игроков — пригласите друзей по ссылке!");
                    else
                        ShowPlayerDialog(playerid, DLG_GOTO_PLAYER, DIALOG_STYLE_LIST, "{F59E0B}Телепорт к игроку", list, "Телепорт", "Назад");
                }
            }
        }
        case DLG_GOTO_PLAYER:
        {
            if (listitem >= 0 && listitem < gGotoTargetCount[playerid])
            {
                new tid = gGotoTargetIds[playerid][listitem];
                if (IsPlayerConnected(tid))
                {
                    new Float:tx, Float:ty, Float:tz, tname[MAX_PLAYER_NAME];
                    GetPlayerPos(tid, tx, ty, tz);
                    GetPlayerName(tid, tname, sizeof(tname));
                    TeleportPlayerSafe(playerid, tx + 2.5, ty, tz + 0.5, 0.0, tname);
                }
            }
        }
        case DLG_WEAPONS:
        {
            switch (listitem)
            {
                case 0:
                {
                    GivePlayerWeapon(playerid, WEAPON_DEAGLE, 500);
                    GivePlayerWeapon(playerid, WEAPON_M4, 1200);
                    GivePlayerWeapon(playerid, WEAPON_SNIPER, 100);
                    GivePlayerWeapon(playerid, WEAPON_SHOTGSPA, 250);
                    GivePlayerWeapon(playerid, WEAPON_PARACHUTE, 1);
                    SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Выдан набор бойца!");
                }
                case 1:
                {
                    GivePlayerWeapon(playerid, WEAPON_MINIGUN, 2000);
                    GivePlayerWeapon(playerid, WEAPON_ROCKETLAUNCHER, 50);
                    GivePlayerWeapon(playerid, WEAPON_GRENADE, 50);
                    SetPlayerArmour(playerid, 100.0);
                    SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Выдан тяжёлый набор!");
                }
                case 2: SetPlayerSpecialAction(playerid, SPECIAL_ACTION_USEJETPACK);
                case 3: GivePlayerWeapon(playerid, WEAPON_PARACHUTE, 1);
                case 4: ResetPlayerWeapons(playerid);
            }
        }
        case DLG_VEH_TOOLS:
        {
            if (listitem == 5)
            {
                ClearPlayerVehicles(playerid);
                SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Все ваши авто удалены.");
                return 1;
            }
            if (!IsPlayerInAnyVehicle(playerid))
            {
                SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Сначала сядьте в транспорт!");
                return 1;
            }
            new vid = GetPlayerVehicleID(playerid);
            switch (listitem)
            {
                case 0: { RepairVehicle(vid); SetVehicleHealth(vid, 1000.0); SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Отремонтировано!"); }
                case 1:
                {
                    new Float:x, Float:y, Float:z, Float:a;
                    GetVehiclePos(vid, x, y, z); GetVehicleZAngle(vid, a);
                    SetVehiclePos(vid, x, y, z + 1.0); SetVehicleZAngle(vid, a);
                }
                case 2: { AddVehicleComponent(vid, 1010); SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Нитро x10 установлено!"); }
                case 3: { AddVehicleComponent(vid, 1087); SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Гидравлика установлена!"); }
                case 4: { ChangeVehicleColours(vid, random(126), random(126)); SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Цвет авто изменён!"); }
            }
        }
        case DLG_PLAYER_WLD:
        {
            switch (listitem)
            {
                case 0: { SetPlayerHealth(playerid, gPlayerGod[playerid] ? 99999.0 : 100.0); SetPlayerArmour(playerid, 100.0); }
                case 1:
                {
                    gPlayerGod[playerid] = !gPlayerGod[playerid];
                    SetPlayerHealth(playerid, gPlayerGod[playerid] ? 99999.0 : 100.0);
                    SendClientMessage(playerid, 0xFFE66DFF, gPlayerGod[playerid] ? "[Sandbox] Бессмертие ВКЛ!" : "[Sandbox] Бессмертие ВЫКЛ.");
                }
                case 2: ShowPlayerDialog(playerid, DLG_SKIN_INPUT, DIALOG_STYLE_INPUT, "{F59E0B}Смена скина", "Введите ID скина (0–311, включая SA-MP скины 300–311):", "Применить", "Назад");
                case 3: ShowPlayerDialog(playerid, DLG_TIME_PICK, DIALOG_STYLE_LIST, "{F59E0B}Время суток", "Утро (07:00)\nДень (12:00)\nЗакат (19:00)\nНочь (00:00)", "Выбрать", "Назад");
                case 4: ShowPlayerDialog(playerid, DLG_WEATH_PICK, DIALOG_STYLE_LIST, "{F59E0B}Погода", "Ясно (ID 10)\nСолнечно-оранжевый закат (ID 11)\nТуман (ID 9)\nГроза и дождь (ID 8)\nПесчаная буря (ID 19)", "Выбрать", "Назад");
                case 5: ShowPlayerDialog(playerid, DLG_GRAV_PICK, DIALOG_STYLE_LIST, "{F59E0B}Гравитация", "Обычная (0.008)\nНизкая (0.004)\nЛунная (0.002)\nВысокая (0.015)", "Выбрать", "Назад");
            }
        }
        case DLG_SKIN_INPUT:
        {
            new sid = strval(inputtext);
            if (sid >= 0 && sid <= 311 && sid != 74) SetPlayerSkin(playerid, sid);
            else SendClientMessage(playerid, 0xFF6666FF, "[Sandbox] Неверный ID скина (0–311, кроме 74).");
        }
        case DLG_TIME_PICK:
        {
            new const hrs[] = { 7, 12, 19, 0 };
            if (listitem >= 0 && listitem < sizeof(hrs)) { gWorldTime = hrs[listitem]; SetWorldTime(gWorldTime); }
        }
        case DLG_WEATH_PICK:
        {
            new const ws[] = { 10, 11, 9, 8, 19 };
            if (listitem >= 0 && listitem < sizeof(ws)) { gWorldWeather = ws[listitem]; SetWeather(gWorldWeather); }
        }
        case DLG_GRAV_PICK:
        {
            new const Float:gs[] = { 0.008, 0.004, 0.002, 0.015 };
            if (listitem >= 0 && listitem < sizeof(gs)) { gWorldGrav = gs[listitem]; SetGravity(gWorldGrav); }
        }
        case DLG_BUILD:
        {
            switch (listitem)
            {
                case 0: SpawnSandboxObject(playerid, 1634, 14.0, -0.4, 0.0, 0.0, 0.0);
                case 1: SpawnSandboxObject(playerid, 13592, 22.0, 4.0, 0.0, 0.0, 0.0);
                case 2: SpawnSandboxObject(playerid, 981, 6.0, 0.0, 0.0, 0.0, 0.0);
                case 3: SpawnSandboxObject(playerid, 18648, 4.0, 0.5, 0.0, 0.0, 0.0);
                case 4: ShowPlayerDialog(playerid, DLG_OBJ_INPUT, DIALOG_STYLE_INPUT, "{F59E0B}Объект по ID", "Введите ID модели объекта (321–19999, включая SA-MP объекты 18631+):", "Поставить", "Назад");
                case 5: { ClearPlayerObjects(playerid); SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Ваши объекты удалены."); }
            }
        }
        case DLG_OBJ_INPUT: SpawnSandboxObject(playerid, strval(inputtext), 8.0, 0.0);
        case DLG_LIVING_WLD:
        {
            switch (listitem)
            {
                case 0:
                {
                    gLivingWorld = gLivingWorld ? 0 : 1;
                    SyncLivingWorldForAll();
                    SendClientMessageToAll(0x55EFC4FF, gLivingWorld
                        ? "[Sandbox] Живой мир GTA:SA (NPC, трафик, поезда, самолёты) ВКЛ!"
                        : "[Sandbox] Живой мир GTA:SA ВЫКЛ.");
                    ShowLivingWorldMenu(playerid);
                }
                case 1:
                {
                    if (gTrafficDensity < 70) gTrafficDensity = 85;
                    else if (gTrafficDensity < 110) gTrafficDensity = 130;
                    else gTrafficDensity = 50;
                    gLivingWorld = 1;
                    SyncLivingWorldForAll();
                    new msg[96];
                    format(msg, sizeof(msg), "[Sandbox] Плотность трафика и NPC: %d%%", gTrafficDensity);
                    SendClientMessageToAll(0x55EFC4FF, msg);
                    ShowLivingWorldMenu(playerid);
                }
                case 2:
                {
                    gPoliceMaxWanted = (gPoliceMaxWanted > 0) ? 0 : 6;
                    if (gPoliceMaxWanted > 0) gLivingWorld = 1;
                    SyncLivingWorldForAll();
                    if (gPoliceMaxWanted == 0)
                    {
                        for (new p = 0; p < MAX_PLAYERS; p++) if (IsPlayerConnected(p)) SetPlayerWantedLevel(p, 0);
                    }
                    SendClientMessageToAll(0x74B9FFFF, gPoliceMaxWanted > 0
                        ? "[Sandbox] Полиция и розыск ВКЛ (до 6 звёзд)!"
                        : "[Sandbox] Полиция переведена в мирный режим.");
                    ShowLivingWorldMenu(playerid);
                }
                case 3:
                {
                    new w = GetPlayerWantedLevel(playerid) + 2;
                    if (w > 6) w = 6;
                    gLivingWorld = 1;
                    gPoliceMaxWanted = 6;
                    SyncLivingWorldForPlayer(playerid);
                    SetPlayerWantedLevel(playerid, w);
                    ShowLivingWorldMenu(playerid);
                }
                case 4:
                {
                    SetPlayerWantedLevel(playerid, 0);
                    SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Розыск снят!");
                    ShowLivingWorldMenu(playerid);
                }
                case 5: TeleportPlayerSafe(playerid, 2495.0, -1678.0, 13.5, 0.0, "Grove Street (Живой мир GTA:SA)");
            }
        }
    }
    return 1;
}

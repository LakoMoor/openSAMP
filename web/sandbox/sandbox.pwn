// openSAMP Web — Interactive Sandbox / Freeroam Gamemode (open.mp + SA-MP 0.3.7-R5)
// Encoded as UTF-8 in repo; convert to Windows-1251 via iconv before compiling with pawncc
// so Russian text displays identically in openSAMP Web & classic SA-MP 0.3.7 clients.

#include <open.mp>

#pragma dynamic 16384

#define MAX_PLAYER_VEHICLES_SB  3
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

new gSpawnCity = 0;       // 0=LS, 1=SF, 2=LV, 3=Chiliad
new gWorldWeather = 10;
new gWorldTime = 12;
new Float:gWorldGrav = 0.008;

new gPlayerVehs[MAX_PLAYERS][MAX_PLAYER_VEHICLES_SB];
new gPlayerVehCursor[MAX_PLAYERS];
new gPlayerObjs[MAX_PLAYERS][MAX_PLAYER_OBJECTS_SB];
new gPlayerObjCursor[MAX_PLAYERS];
new bool:gPlayerGod[MAX_PLAYERS];
new gGotoTargetIds[MAX_PLAYERS][MAX_PLAYERS];
new gGotoTargetCount[MAX_PLAYERS];

static const Float:gCitySpawns[][4] = {
    { 1958.0, -2183.0, 13.6, 0.0 },    // 0: Los Santos Airport (wide tarmac for cars, jets & ramps)
    { -1648.0, -280.0, 14.5, 315.0 },  // 1: San Fierro Airport
    { 2024.0, 1343.0, 11.0, 270.0 },   // 2: Las Venturas Strip
    { -2322.0, -1622.0, 484.0, 210.0 } // 3: Mount Chiliad Summit
};

static const gSkins[] = {
    0, 29, 46, 60, 101, 102, 105, 106, 107, 108,
    115, 120, 124, 163, 165, 170, 177, 186, 217, 240,
    269, 270, 271, 280, 285, 287, 292, 293, 294, 299,
    300, 303, 304, 305, 311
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
    }
    fclose(f);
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
    ShowPlayerDialog(playerid, DLG_MAIN, DIALOG_STYLE_LIST,
        "{F59E0B}openSAMP Sandbox {FFFFFF}— Главное меню",
        "1. Создать транспорт (/v)\n2. Телепорты и игроки (/tp)\n3. Оружие и Джетпак (/w)\n4. Тюнинг, ремонт и нитро (/fix)\n5. Персонаж, погода и время\n6. Строительство объектов (/ramp)",
        "Выбрать", "Закрыть");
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

    // Starter park of fun vehicles around the active spawn city
    new Float:sx = gCitySpawns[gSpawnCity][0];
    new Float:sy = gCitySpawns[gSpawnCity][1];
    new Float:sz = gCitySpawns[gSpawnCity][2];
    CreateVehicle(411, sx + 8.0,  sy + 6.0, sz + 0.5, 90.0, 3, 1, 300);   // Infernus
    CreateVehicle(451, sx + 13.0, sy + 6.0, sz + 0.5, 90.0, 6, 1, 300);   // Turismo
    CreateVehicle(522, sx + 18.0, sy + 6.0, sz + 0.5, 90.0, 1, 3, 300);   // NRG-500
    CreateVehicle(562, sx + 8.0,  sy + 12.0, sz + 0.5, 90.0, 79, 1, 300); // Elegy
    CreateVehicle(444, sx + 14.0, sy + 12.0, sz + 0.5, 90.0, 2, 1, 300);  // Monster
    CreateVehicle(487, sx + 22.0, sy + 14.0, sz + 0.5, 90.0, 1, 3, 300);  // Maverick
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

    SetPlayerColor(playerid, gPlayerColors[playerid % sizeof(gPlayerColors)]);
    SetPlayerWeather(playerid, gWorldWeather);
    SetPlayerTime(playerid, gWorldTime, 0);

    new name[MAX_PLAYER_NAME], msg[128];
    GetPlayerName(playerid, name, sizeof(name));
    format(msg, sizeof(msg), "{55EFC4}» {FFFFFF}%s (%d) подключился к комнате Sandbox!", name, playerid);
    SendClientMessageToAll(0xFFFFFFFF, msg);

    SendClientMessage(playerid, 0xF59E0BFF, "======================================================");
    SendClientMessage(playerid, 0xFFFFFFFF, "Добро пожаловать в {F59E0B}openSAMP Sandbox{FFFFFF}! (sa.lakomoor.com)");
    SendClientMessage(playerid, 0xA8E6CFFF, "Нажмите {FFFFFF}L.ALT / Y{A8E6CF} или введите {FFFFFF}/menu{A8E6CF} — транспорт, телепорты, оружие, стройка!");
    SendClientMessage(playerid, 0xCBD5E1FF, "Команды: /v <id>  /tp <ls|sf|lv|chiliad|a51>  /fix  /flip  /nitro  /god  /ramp  /help");
    SendClientMessage(playerid, 0xF59E0BFF, "======================================================");
    return 1;
}

public OnPlayerDisconnect(playerid, reason)
{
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
    SetPlayerPos(playerid, sx, sy, sz);
    SetPlayerFacingAngle(playerid, gCitySpawns[gSpawnCity][3]);
    SetPlayerCameraPos(playerid, sx + 4.0, sy - 5.0, sz + 2.0);
    SetPlayerCameraLookAt(playerid, sx, sy, sz + 0.5);
    return 1;
}

public OnPlayerSpawn(playerid)
{
    SetPlayerInterior(playerid, 0);
    SetPlayerHealth(playerid, gPlayerGod[playerid] ? 99999.0 : 100.0);
    SetPlayerArmour(playerid, 100.0);
    GivePlayerMoney(playerid, 50000);
    SetCameraBehindPlayer(playerid);
    GameTextForPlayer(playerid, "~y~SANDBOX~n~~w~ALT / /menu", 3000, 3);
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
    if (!strcmp(cmd, "/help", true))
    {
        SendClientMessage(playerid, 0xF59E0BFF, "[Sandbox Помощь] /menu (или L.ALT / Y) — интерактивное меню");
        SendClientMessage(playerid, 0xE2E8F0FF, "Транспорт: /v <400-611>  /fix  /flip  /nitro  /color <c1> <c2>");
        SendClientMessage(playerid, 0xE2E8F0FF, "Телепорт: /tp <ls|sf|lv|chiliad|a51|airport>  /goto <id>");
        SendClientMessage(playerid, 0xE2E8F0FF, "Игрок и стройка: /heal  /god  /jetpack  /skin <0-311>  /w <id>  /ramp  /obj <id>  /clearobj  /time <0-23>  /weather <0-45>");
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
        else if (!strcmp(cmdtext[idx], "grove", true))   TeleportPlayerSafe(playerid, 2495.0, -1688.0, 14.0, 0.0, "Grove Street");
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
        if (dialogid != DLG_MAIN && dialogid >= DLG_VEH_CAT && dialogid <= DLG_OBJ_INPUT)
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
                case 0: ShowPlayerDialog(playerid, DLG_VEH_CAT, DIALOG_STYLE_LIST, "{F59E0B}Выбор транспорта",
                    "Спорткары\nМотоциклы и велосипеды\nАвиация (Самолёты и вертолёты)\nВездеходы, танк и спецтехника\nЛодки и катера\nВвести ID модели (400-611)",
                    "Выбрать", "Назад");
                case 1: ShowPlayerDialog(playerid, DLG_TELEPORT, DIALOG_STYLE_LIST, "{F59E0B}Телепорты",
                    "Los Santos — Пляж Санта-Мария\nLos Santos — Grove Street\nLos Santos — Аэропорт\nSan Fierro — Аэропорт (Дрифт)\nSan Fierro — Центр / Мост\nLas Venturas — Стрип (Казино)\nLas Venturas — Заброшенный аэропорт\nГора Чилиад (Вершина)\nЗона 51 (Area 69)\nТелепорт к игроку...",
                    "Телепорт", "Назад");
                case 2: ShowPlayerDialog(playerid, DLG_WEAPONS, DIALOG_STYLE_LIST, "{F59E0B}Оружие и снаряжение",
                    "Набор бойца (Deagle + M4 + Sniper + Shot + Parachute)\nТяжёлый набор (Minigun + RPG + Гранаты + Броня)\nДжетпак (Jetpack)\nПарашют\nОчистить оружие",
                    "Взять", "Назад");
                case 3: ShowPlayerDialog(playerid, DLG_VEH_TOOLS, DIALOG_STYLE_LIST, "{F59E0B}Тюнинг и ремонт авто",
                    "Починить авто (/fix)\nПеревернуть на колёса (/flip)\nУстановить Нитро x10 (/nitro)\nУстановить Гидравлику\nСлучайный цвет авто\nУдалить все мои авто",
                    "Применить", "Назад");
                case 4: ShowPlayerDialog(playerid, DLG_PLAYER_WLD, DIALOG_STYLE_LIST, "{F59E0B}Персонаж и мир",
                    "Восстановить HP и броню (/heal)\nБессмертие ВКЛ/ВЫКЛ (/god)\nСменить скин (ID 0-311)\nИзменить время суток\nИзменить погоду\nИзменить гравитацию",
                    "Выбрать", "Назад");
                case 5: ShowPlayerDialog(playerid, DLG_BUILD, DIALOG_STYLE_LIST, "{F59E0B}Строительство (Sandbox)",
                    "Поставить трамплин (Рампа)\nПоставить большую горку / петлю\nПоставить бетонный барьер\nПоставить неоновую трубу (SA-MP)\nПоставить объект по ID (321-19999)\nУдалить все мои объекты",
                    "Поставить", "Назад");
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
                case 1: TeleportPlayerSafe(playerid, 2495.0, -1688.0, 14.0, 0.0, "Los Santos (Grove Street)");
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
                case 4: { ChangeVehicleColor(vid, random(126), random(126)); SendClientMessage(playerid, 0x55EFC4FF, "[Sandbox] Цвет авто изменён!"); }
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
    }
    return 1;
}

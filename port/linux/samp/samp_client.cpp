// Native SA-MP 0.3.7 client integration for sa_modern (macOS / Linux).
// Uses Knogle/libsamp's SA-MP 0.3.7-R5 RakNet protocol stack (sampdll_net),
// CoreText TrueType rendering on macOS (full Cyrillic CP1251<->UTF-8 + {RRGGBB} colors),
// and direct C++ integration with sa_modern's GTA:SA engine.

#include "samp_client.h"
#include "samp_anim_table.h"
#include "samp_browser.h"
#include "samp_audio_stream.h"
#include "../platform/platform.h"
#if defined(__APPLE__) || defined(__EMSCRIPTEN__)
#include "samp_font_macos.h"
#endif

#include <SDL.h>
#include <pthread.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include "samp_web_udp.h"
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "sampdll/net/raknet_client_adapter.h"

// sa_modern headers
#include "Animation/AnimBlendAssociation.h"
#include "Animation/AnimManager.h"
#include "Animation/RpAnimBlend.h"
#include "Audio/AudioEngine.h"
#include "Buildings/Building.h"
#include "Clothes/clothes.h"
#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/Clock.h"
#include "Core/Fire.h"
#include "Core/Game.h"
#include "Core/KeyGen.h"
#include "Core/Main.h"
#include "Core/Pad.h"
#include "Core/Physical.h"
#include "Core/Pools.h"
#include "Core/Stats.h"
#include "Core/Timer.h"
#include "Core/Wanted.h"
#include "Core/World.h"
#include "Control/carctrl.h"
#include "Control/entryexits.h"
#include "Control/script.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/hud.h"
#include "FrontEnd/Radar.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Objects/CutsceneObject.h"
#include "Objects/Object.h"
#include "Peds/CivilianPed.h"
#include "Peds/copped.h"
#include "Peds/Ped.h"
#include "Peds/PedIntelligence.h"
#include "Peds/PlayerPed.h"
#include "Peds/population.h"
#include "Renderer/CustomCarPlateMgr.h"
#include "Renderer/Sprite.h"
#include "Renderer/Streaming.h"
#include "Renderer/font.h"
#include "Renderer/sprite2d.h"
#include "Renderer/weather.h"
#include "RwStuff/TxdStore.h"
#include "RwStuff/handy.h"
#include "RwStuff/lights.h"
#include "RwStuff/setup.h"
#include "SaveLoad/GenericGameStorage.h"
#include "Task/TaskAnims.h"
#include "Task/TaskCar.h"
#include "Task/TaskCarAccessories.h"
#include "Task/TaskJumpFall.h"
#include "Task/TaskSecondary.h"
#include "Vehicles/Automobile.h"
#include "Vehicles/Bike.h"
#include "Vehicles/Boat.h"
#include "Vehicles/cargen.h"
#include "Vehicles/Heli.h"
#include "Vehicles/Planes.h"
#include "Vehicles/train.h"
#include "Vehicles/Vehicle.h"
#include "Weapons/Weapon.h"
#include "Weapons/WeaponInfo.h"
#include "Weapons/explosion.h"
#include "skeleton/skeleton.h"

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;

constexpr uint32_t kSampNetGameVersion = 4057u;
constexpr const char *kSampClientVersion = "0.3.7-R5";
constexpr uint8_t kSampModByte = 1u;

// ---- CP1251 <-> UTF-8 conversion for SA-MP 0.3.7 Cyrillic support ----

bool IsValidUtf8(const std::string &s)
{
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) {
            ++i;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= s.size() || ((unsigned char)s[i + 1] & 0xC0) != 0x80)
                return false;
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= s.size() || ((unsigned char)s[i + 1] & 0xC0) != 0x80 ||
                ((unsigned char)s[i + 2] & 0xC0) != 0x80)
                return false;
            i += 3;
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= s.size() || ((unsigned char)s[i + 1] & 0xC0) != 0x80 ||
                ((unsigned char)s[i + 2] & 0xC0) != 0x80 || ((unsigned char)s[i + 3] & 0xC0) != 0x80)
                return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

void AppendUtf8(std::string &out, uint32_t cp)
{
    if (cp < 0x80) {
        out.push_back((char)cp);
    } else if (cp < 0x800) {
        out.push_back((char)(0xC0 | (cp >> 6)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back((char)(0xE0 | (cp >> 12)));
        out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
}

std::string Cp1251ToUtf8(const std::string &in)
{
    if (in.empty())
        return in;
    bool hasHigh = false;
    for (unsigned char c : in) {
        if (c >= 0x80) {
            hasHigh = true;
            break;
        }
    }
    if (!hasHigh || IsValidUtf8(in))
        return in;

    static const uint16_t kCp1251High[128] = {
        0x0402,0x0403,0x201A,0x0453,0x201E,0x2026,0x2020,0x2021,0x20AC,0x2030,0x0409,0x2039,0x040A,0x040C,0x040B,0x040F,
        0x0452,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x0020,0x2122,0x0459,0x203A,0x045A,0x045C,0x045B,0x045F,
        0x00A0,0x040E,0x045E,0x0408,0x00A4,0x0490,0x00A6,0x00A7,0x0401,0x00A9,0x0404,0x00AB,0x00AC,0x00AD,0x00AE,0x0407,
        0x00B0,0x00B1,0x0406,0x0456,0x0491,0x00B5,0x00B6,0x00B7,0x0451,0x2116,0x0454,0x00BB,0x0458,0x0405,0x0455,0x0457,
        0x0410,0x0411,0x0412,0x0413,0x0414,0x0415,0x0416,0x0417,0x0418,0x0419,0x041A,0x041B,0x041C,0x041D,0x041E,0x041F,
        0x0420,0x0421,0x0422,0x0423,0x0424,0x0425,0x0426,0x0427,0x0428,0x0429,0x042A,0x042B,0x042C,0x042D,0x042E,0x042F,
        0x0430,0x0431,0x0432,0x0433,0x0434,0x0435,0x0436,0x0437,0x0438,0x0439,0x043A,0x043B,0x043C,0x043D,0x043E,0x043F,
        0x0440,0x0441,0x0442,0x0443,0x0444,0x0445,0x0446,0x0447,0x0448,0x0449,0x044A,0x044B,0x044C,0x044D,0x044E,0x044F,
    };

    std::string out;
    out.reserve(in.size() * 2);
    for (unsigned char c : in) {
        if (c < 0x80)
            out.push_back((char)c);
        else
            AppendUtf8(out, kCp1251High[c - 0x80]);
    }
    return out;
}

std::string Utf8ToCp1251(const std::string &in)
{
    std::string out;
    out.reserve(in.size());
    size_t i = 0;
    while (i < in.size()) {
        unsigned char c = (unsigned char)in[i];
        if (c < 0x80) {
            out.push_back((char)c);
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < in.size()) {
            uint32_t cp = ((uint32_t)(c & 0x1F) << 6) | ((unsigned char)in[i + 1] & 0x3F);
            i += 2;
            if (cp >= 0x0410 && cp <= 0x044F) {
                out.push_back((char)(0xC0 + (cp - 0x0410)));
            } else if (cp == 0x0401) {
                out.push_back((char)0xA8);  // Ё
            } else if (cp == 0x0451) {
                out.push_back((char)0xB8);  // ё
            } else if (cp == 0x0404) {
                out.push_back((char)0xAA);
            } else if (cp == 0x0454) {
                out.push_back((char)0xBA);
            } else if (cp == 0x0406) {
                out.push_back((char)0xB2);
            } else if (cp == 0x0456) {
                out.push_back((char)0xB3);
            } else if (cp == 0x0407) {
                out.push_back((char)0xAF);
            } else if (cp == 0x0457) {
                out.push_back((char)0xBF);
            } else {
                out.push_back('?');
            }
        } else if ((c & 0xF0) == 0xE0 && i + 2 < in.size()) {
            uint32_t cp = ((uint32_t)(c & 0x0F) << 12) | (((unsigned char)in[i + 1] & 0x3F) << 6) |
                          ((unsigned char)in[i + 2] & 0x3F);
            i += 3;
            if (cp == 0x2116)
                out.push_back((char)0xB9);  // №
            else
                out.push_back('?');
        } else if ((c & 0xF8) == 0xF0 && i + 3 < in.size()) {
            i += 4;
            out.push_back('?');
        } else {
            ++i;
        }
    }
    return out;
}

void PopUtf8Char(std::string &s)
{
    while (!s.empty()) {
        unsigned char back = (unsigned char)s.back();
        s.pop_back();
        if ((back & 0xC0) != 0x80)
            break;
    }
}

struct SampConfig {
    bool enabled = false;
    std::string host;
    uint16_t port = 7777;
    std::string name = "Player";
    std::string password;
};

struct ChatLine {
    std::string text;  // UTF-8 with {RRGGBB} tags preserved
    std::string timestamp;
    uint32_t rgba = 0xFFFFFFFFu;
};

struct KillFeedEntry {
    std::string killer;
    std::string killee;
    uint8_t reason = 0;
    uint32_t killerColor = 0xFFFFFFFFu;
    uint32_t killeeColor = 0xFFFFFFFFu;
};

struct PlayerPoolEntry {
    bool connected = false;
    bool isNpc = false;
    std::string name;
    uint32_t color = 0xFFFFFFFFu;
    int32_t score = 0;
    uint32_t ping = 0;
    uint8_t team = 255;
};

struct PendingPedAnim {
    bool active = false;
    bool useTask = true;
    bool isPartial = false;
    char lib[32] = {};
    char name[32] = {};
    float delta = 4.0f;
    bool loop = false;
    bool lockX = false;
    bool lockY = false;
    bool freeze = false;
    int32_t time = 0;
    uint32_t requestedMs = 0;
};

struct MotionTraceSample {
    float dtMs = 0.0f;
    float stepM = 0.0f;
    float rotDeg = 0.0f;
    float errM = 0.0f;
    float dotPrev = 1.0f;
};

struct MotionTraceRing {
    static constexpr int kCap = 40;
    MotionTraceSample samples[kCap]{};
    int head = 0;
    int count = 0;
    float prevDx = 0.0f;
    float prevDy = 0.0f;
    bool hasPrevDir = false;

    void Push(float dtMs, float dx, float dy, float dz, float rotDeg, float errM)
    {
        float stepM = std::sqrt(dx * dx + dy * dy + dz * dz);
        float dotPrev = 1.0f;
        float horiz = std::hypot(dx, dy);
        if (horiz > 0.01f) {
            float nx = dx / horiz, ny = dy / horiz;
            if (hasPrevDir) {
                dotPrev = nx * prevDx + ny * prevDy;
            }
            prevDx = nx;
            prevDy = ny;
            hasPrevDir = true;
        }
        samples[head] = MotionTraceSample{dtMs, stepM, rotDeg, errM, dotPrev};
        head = (head + 1) % kCap;
        if (count < kCap) ++count;
    }

    void Reset()
    {
        head = 0;
        count = 0;
        hasPrevDir = false;
    }
};

enum class RemoteVehTransit : uint8_t {
    None = 0,
    Entering = 1,
    Exiting = 2,
};

struct RemotePlayerEntity {
    bool streamedIn = false;
    CCivilianPed *ped = nullptr;
    int32_t skin = 0;
    uint8_t fightingStyle = 4;
    uint8_t team = 255;
    float pos[3] = {0, 0, 0};
    float vel[3] = {0, 0, 0};
    float prevNetPos[3] = {0, 0, 0};
    uint32_t prevNetMs = 0;
    float headingDeg = 0.0f;
    float midHeadingDeg = 0.0f;
    float renderedHeadingDeg = 0.0f;
    float renderedPos[3] = {0, 0, 0};
    float simVel[3] = {0, 0, 0};
    bool hasRenderedPos = false;
    float obsSpeedMps = 0.0f;
    bool ghostedForLocalOverlap = false;
    MotionTraceRing trace{};
    uint8_t health = 100;
    uint8_t armour = 0;
    uint8_t weapon = 0;
    uint8_t appliedWeapon = 0;
    uint16_t lrKeys = 0;
    uint16_t udKeys = 0;
    uint16_t keys = 0;
    uint8_t specialAction = 0;
    uint8_t appliedSpecialAction = 0;
    uint16_t syncAnimId = 0;
    uint16_t syncAnimFlags = 0;
    uint16_t appliedSyncAnimId = 0;
    uint16_t appliedSyncAnimFlags = 0;
    bool hasRpcAnim = false;
    uint32_t rpcAnimUntilMs = 0;
    PendingPedAnim pendingAnim;
    bool hasAimSync = false;
    uint32_t lastAimSyncMs = 0;
    uint8_t aimCameraMode = 0;
    uint8_t aimWeaponState = 0;
    float aimFront[3] = {0, 1, 0};
    float aimPos[3] = {0, 0, 0};
    float aimZ = 0.0f;
    bool aimingApplied = false;
    uint16_t vehicleId = 0xFFFF;
    uint8_t seatId = 0;
    bool inVehicle = false;
    bool seatedInVehicle = false;
    uint16_t seatedVehicleId = 0xFFFF;
    bool passengerDriveBy = false;
    RemoteVehTransit transitState = RemoteVehTransit::None;
    uint16_t transitVehId = 0xFFFF;
    bool transitPassenger = false;
    uint32_t transitStartMs = 0;
    uint16_t exitIgnoreVehId = 0xFFFF;
    uint32_t exitIgnoreVehSyncUntilMs = 0;
    uint16_t surfingVehicleId = 0xFFFF;
    float surfingOffsets[3] = {0, 0, 0};
    int lastLocoAnim = -1;
    uint32_t lastSyncMs = 0;
};

struct SampVehicleEntity {
    bool active = false;
    CVehicle *veh = nullptr;
    int32_t model = 400;
    float pos[3] = {0, 0, 0};
    float vel[3] = {0, 0, 0};
    float quat[4] = {1, 0, 0, 0};
    float prevNetPos[3] = {0, 0, 0};
    uint32_t prevNetMs = 0;
    int16_t lrKeys = 0;
    int16_t udKeys = 0;
    uint16_t keys = 0;
    float renderedPos[3] = {0, 0, 0};
    float simVel[3] = {0, 0, 0};
    float midQuat[4] = {1, 0, 0, 0};
    float renderedQuat[4] = {1, 0, 0, 0};
    bool hasRenderedPose = false;
    float renderedSteer = 0.0f;
    MotionTraceRing trace{};
    uint16_t remoteDriverId = 0xFFFF;
    bool isUnoccupiedSync = false;
    bool remotePhysicsLocked = false;
    bool hasRemoteSync = false;
    uint32_t lastRemoteSyncMs = 0;
    float headingDeg = 0.0f;
    float health = 1000.0f;
    uint8_t color1 = 0;
    uint8_t color2 = 0;
    uint8_t interior = 0;
    int32 objectiveBlip = 0;
};

struct SampPickupEntity {
    bool active = false;
    int32_t pickupId = -1;
    int32_t model = 0;
    int32_t type = 0;
    float pos[3] = {0, 0, 0};
    CObject *obj = nullptr;
    uint32_t lastTriggeredMs = 0;
};

struct SampActorEntity {
    bool active = false;
    CCivilianPed *ped = nullptr;
    int32_t skin = 0;
    float pos[3] = {0, 0, 0};
    float headingDeg = 0.0f;
    float health = 100.0f;
    bool invulnerable = true;
    PendingPedAnim pendingAnim;
};

struct SampChatBubble {
    bool active = false;
    std::string text;
    uint32_t color = 0xFFFFFFFFu;
    float drawDistance = 35.0f;
    uint32_t expireMs = 0;
};

struct SampBulletTracer {
    float origin[3];
    float hit[3];
    uint32_t expireMs;
};

struct SampCheckpointState {
    bool active = false;
    float pos[3] = {0, 0, 0};
    float nextPos[3] = {0, 0, 0};
    float size = 3.0f;
    uint8_t type = 0;
    int32_t blip = 0;
};

struct SampSavedMaterial {
    RpMaterial *mat = nullptr;
    RwTexture *origTex = nullptr;
    RwRGBA origColor = {255, 255, 255, 255};
};

struct SampObjectEntity {
    bool active = false;
    CObject *obj = nullptr;
    int32_t model = 0;
    uint32_t generation = 0;
    float pos[3] = {0, 0, 0};
    float rot[3] = {0, 0, 0};
    bool moving = false;
    float moveTo[3] = {0, 0, 0};
    float moveSpeed = 0.0f;
    bool hasAttachment = false;
    uint8_t attachmentType = 0;
    uint16_t attachmentParentId = 0xFFFF;
    float attachmentOffset[3] = {0, 0, 0};
    float attachmentRot[3] = {0, 0, 0};
    uint32_t materialRevisions[SAMP_RAKNET_OBJECT_MATERIAL_SLOTS] = {};
    RwTexture *ownedMaterialTextures[SAMP_RAKNET_OBJECT_MATERIAL_SLOTS] = {};
    std::vector<SampSavedMaterial> savedMaterials;
};

struct SampAttachedObjectSlot {
    bool active = false;
    uint32_t model = 0;
    uint32_t bone = 1;
    float offset[3] = {0.0f, 0.0f, 0.0f};
    float rotation[3] = {0.0f, 0.0f, 0.0f};
    float scale[3] = {1.0f, 1.0f, 1.0f};
    uint32_t color1 = 0;
    uint32_t color2 = 0;
    CObject *obj = nullptr;
};

struct SampTextDraw {
    bool visible = false;
    samp_raknet_textdraw_transmit tx{};
    std::string text;
};

struct SampTextLabel3D {
    bool active = false;
    uint32_t color = 0xFFFFFFFFu;
    float pos[3] = {0, 0, 0};
    float drawDistance = 50.0f;
    uint16_t attachedPlayerId = 0xFFFF;
    uint16_t attachedVehicleId = 0xFFFF;
    std::string text;
};

struct SampClassicMenuState {
    bool visible = false;
    uint8_t menuId = 0;
    uint8_t columns = 1;
    bool interactionEnabled = true;
    int selectedRow = 0;
    int rowCount = 0;
    bool rowEnabled[SAMP_RAKNET_MENU_MAX_ITEMS] = {};
    std::string title;
    std::string colHeaders[SAMP_RAKNET_MENU_MAX_COLUMNS];
    std::string items[SAMP_RAKNET_MENU_MAX_COLUMNS][SAMP_RAKNET_MENU_MAX_ITEMS];
};

struct SampDialogState {
    bool active = false;
    uint16_t id = 0;
    uint8_t style = 0;
    std::string title;
    std::string info;
    std::string button1;
    std::string button2;
    std::vector<std::string> listItems;
    int selectedItem = 0;
    int scrollOffset = 0;
    std::string inputText;

    // Layout rects updated each frame for mouse hit-testing
    float boxLeft = 0, boxTop = 0, boxW = 0, boxH = 0;
    float listTop = 0, listLineH = 22.0f;
    int visibleRows = 12;
    float btn1Left = 0, btn1Top = 0, btn1Right = 0, btn1Bottom = 0;
    float btn2Left = 0, btn2Top = 0, btn2Right = 0, btn2Bottom = 0;
};

struct SampGameTextState {
    bool active = false;
    std::string text;
    int32_t style = 0;
    uint32_t expireMs = 0;
};

struct SampRuntime {
    SampConfig cfg;
    void *rakClient = nullptr;
    std::unique_ptr<samp_raknet_rpc_probe_snapshot> snap;

    bool initialised = false;
    bool connected = false;
    bool joinSent = false;
    bool manualDisconnect = false;
    bool webInputPaused = false;
    uint32_t lastWebStatusPushMs = 0;
    bool initGameHandled = false;
    bool inClassSelection = false;
    bool spawned = false;
    bool wasDead = false;
    bool controllable = true;
    bool cjClothesInitialized = false;
    bool cjClothesBuilt = false;
    uint16_t localPlayerId = 0xFFFF;
    std::string hostname;
    float nameTagDistance = 70.0f;
    bool showPlayerTags = true;

    uint32_t lastConnectAttemptMs = 0;
    uint32_t lastSyncSentMs = 0;
    uint32_t lastClassRequestMs = 0;
    uint16_t lastInVehicleId = 0xFFFF;
    uint16_t lastSentEnterVehId = 0xFFFF;
    uint16_t lastSentExitVehId = 0xFFFF;
    uint32_t lastVehDamageSentMs = 0;
    uint16_t lastDamageVehId = 0xFFFF;
    uint32_t lastSentVehPanels = 0;
    uint32_t lastSentVehDoors = 0;
    uint8_t lastSentVehLights = 0;
    uint8_t lastSentVehTyres = 0;

    // UI state
    int chatMode = 2;  // 2=normal, 1=with dark bg, 0=hidden
    int chatPageSize = 10;
    int chatScrollOffset = 0;
    bool showTimestamp = false;
    bool showVehicleDl = false;
    bool showNetStats = false;
    bool chatInputOpen = false;
    std::string chatInput;
    std::vector<std::string> chatHistory;
    int chatHistoryIndex = -1;
    std::deque<ChatLine> chatLines;
    std::deque<KillFeedEntry> killFeed;
    bool scoreboardOpen = false;
    SampDialogState dialog;
    SampClassicMenuState classicMenu;
    SampGameTextState gameText;

    // World pools
    std::unordered_map<uint16_t, PlayerPoolEntry> players;
    std::unordered_map<uint16_t, RemotePlayerEntity> remotePlayers;
    std::unordered_map<uint16_t, SampVehicleEntity> vehicles;
    std::unordered_map<uint16_t, SampObjectEntity> objects;
    std::unordered_map<uint16_t, std::array<SampAttachedObjectSlot, 10>> attachedObjects;
    std::map<uint16_t, SampTextDraw> textDraws;
    std::unordered_map<uint16_t, SampTextLabel3D> textLabels;
    std::unordered_map<int32_t, SampPickupEntity> pickups;
    std::unordered_map<uint16_t, SampActorEntity> actors;
    std::unordered_map<uint16_t, SampChatBubble> chatBubbles;
    std::unordered_map<uint8_t, int32_t> mapIconBlips;
    std::unordered_set<uint16_t> hiddenNameTags;
    std::vector<SampBulletTracer> bulletTracers;
    SampCheckpointState checkpoint;
    SampCheckpointState raceCheckpoint;

    // Camera interpolation / attachment / world bounds / gravity
    bool camInterpPosActive = false;
    bool camInterpLookActive = false;
    float camPosFrom[3] = {};
    float camPosTo[3] = {};
    uint32_t camPosStartMs = 0;
    uint32_t camPosDurationMs = 0;
    float camLookFrom[3] = {};
    float camLookTo[3] = {};
    uint32_t camLookStartMs = 0;
    uint32_t camLookDurationMs = 0;
    float camCurPos[3] = {};
    float camCurLook[3] = {};
    uint16_t camAttachedObjectId = 0xFFFF;
    bool worldBoundsActive = false;
    float worldBounds[4] = {};  // maxX, minX, maxY, minY
    float customGravity = 0.008f;
    uint32_t drunkLevel = 0;

    // Combat / Spectate / TextDraw selection / UI extras
    uint16_t lastDamagerId = 0xFFFF;
    uint8_t lastDamageWeapon = 54;
    uint32_t lastDamagerMs = 0;
    float prevLocalTotalHp = -1.0f;
    uint32_t suppressTakeDamageUntilMs = 0;
    uint32_t lastAimSyncMs = 0;
    bool spectating = false;
    uint16_t spectatePlayerId = 0xFFFF;
    uint16_t spectateVehicleId = 0xFFFF;
    bool selectTextDrawActive = false;
    bool selectObjectActive = false;
    uint8_t localTeam = 255;
    uint32_t selectTextDrawHoverColor = 0xFFFF00FFu;
    int mouseX = 0;
    int mouseY = 0;
    int chatFontSizeDelta = 0;
    bool headMove = true;
    bool showHelpOverlay = false;
    bool audioMsgEnabled = true;
    int fpsLimit = 60;
    bool disableRemoteVehCollisions = false;
    int32_t virtualWorld = 0;
    bool stuntBonusEnabled = true;
    std::string shopName;
    // Sandbox Living World (original GTA:SA NPCs, traffic, parked cars, trains, planes, police)
    bool livingWorldEnabled = false;
    bool sandboxAdoptEnabled = false;
    float livingWorldDensity = 0.0f;
    uint8_t livingWorldMaxWanted = 0;
    CVehicle *adoptPendingVeh = nullptr;
    uint32_t adoptSentMs = 0;
    uint8_t lastSentInterior = 0;
    uint32_t lastUnoccupiedSyncMs = 0;
    int screenshotCounter = 0;
    float classBtnPrev[4] = {};
    float classBtnSpawn[4] = {};
    float classBtnNext[4] = {};
    float sbBoxLeft = 0, sbBoxTop = 0, sbBoxW = 0, sbRowH = 22.0f;
    int sbScroll = 0;
    std::vector<uint16_t> sbVisibleIds;

    // Interactive EditObject / EditAttachedObject (RPC 116/117)
    struct EditState {
        bool active = false;
        bool isAttached = false;
        uint8_t playerObject = 0;
        uint16_t objectId = 0;
        uint32_t attachedIndex = 0;
        int mode = 0;  // 0=Move, 1=Rotate, 2=Scale(attached)
        float pos[3] = {};
        float rot[3] = {};
        float scale[3] = {1.0f, 1.0f, 1.0f};
        uint32_t lastUpdateSentMs = 0;
    } edit;

    // Cursors
    uint32_t lastClientMsgSeq = 0;
    uint32_t lastPlayerPoolSeq = 0;
    uint32_t lastRemotePlayerSeq = 0;
    uint32_t lastRemoteOnfootSeq = 0;
    uint32_t lastRemoteVehSeq = 0;
    uint32_t lastRemoteAimSeq = 0;
    uint32_t lastRemotePassSeq = 0;
    uint32_t lastRemoteUnoccSeq = 0;
    uint32_t lastRemoteTrailerSeq = 0;
    uint32_t lastRemoteBulletSeq = 0;
    uint32_t lastPickupEventSeq = 0;
    uint32_t lastActorEventSeq = 0;
    uint32_t lastChatBubbleSeq = 0;
    uint32_t lastAttachedObjectSeq = 0;
    uint32_t lastAnimEventSeq = 0;
    uint32_t lastApplyAnimSeq = 0;
    uint32_t lastClearAnimSeq = 0;
    uint32_t lastSpecialActionSeq = 0;
    int16_t lastSentAnimId = 0;
    uint8_t lastSentSpecialAction = 0;
    uint8_t localServerSpecialAction = 0;
    uint8_t localAppliedSpecialAction = 0;
    PendingPedAnim localPendingAnim;
    std::unordered_set<int32> referencedAnimBlocks;
    uint32_t lastCamInterpSeq = 0;
    uint32_t lastCamInterpPosSeq = 0;
    uint32_t lastCamInterpLookSeq = 0;
    uint32_t lastCamAttachObjSeq = 0;
    uint32_t lastTeamSeq = 0;
    uint32_t lastSkillRevs[11] = {};
    uint32_t lastPlaySoundSeq = 0;
    uint32_t lastVehVelSeq = 0;
    uint32_t lastWorldBoundsSeq = 0;
    uint32_t lastNameTagSeq = 0;
    uint32_t lastMenuEventSeq = 0;
    uint32_t lastFightStyleSeq = 0;
    uint32_t lastSkillSeq = 0;
    uint32_t lastDrunkSeq = 0;
    uint32_t lastRemoveBuildingSeq = 0;
    uint32_t lastExplosionSeq = 0;
    uint32_t lastMapIconSeq = 0;
    uint32_t lastCheckpointSeq = 0;
    uint32_t lastDisableCheckpointSeq = 0;
    uint32_t lastRaceCheckpointSeq = 0;
    uint32_t lastDisableRaceCheckpointSeq = 0;
    uint32_t lastGravitySeq = 0;
    uint32_t lastSpectateToggleSeq = 0;
    uint32_t lastSpectatePlayerSeq = 0;
    uint32_t lastSpectateVehicleSeq = 0;
    uint32_t lastPlayAudioStreamSeq = 0;
    uint32_t lastStopAudioStreamSeq = 0;
    bool prevSelectTextDraw = false;
    uint32_t lastVehicleEventSeq = 0;
    uint32_t lastObjectEventSeq = 0;
    uint32_t lastTextDrawSeq = 0;
    uint32_t lastTextLabelSeq = 0;
    uint32_t lastGameTextSeq = 0;
    uint32_t lastDeathWindowSeq = 0;
    uint32_t lastCameraEventSeq = 0;
    uint32_t lastCameraBehindSeq = 0;
    uint32_t lastPlayerPosSeq = 0;
    uint32_t lastPlayerPosFindZSeq = 0;
    uint32_t lastPlayerFacingSeq = 0;
    uint32_t lastPlayerHealthSeq = 0;
    uint32_t lastPlayerArmourSeq = 0;
    uint32_t lastPlayerSkinSeq = 0;
    uint32_t lastPlayerControllableSeq = 0;
    uint32_t lastGivenWeaponSeq = 0;
    uint32_t lastResetWeaponsSeq = 0;
    uint32_t lastGiveMoneySeq = 0;
    uint32_t lastResetMoneySeq = 0;
    uint32_t lastWeatherFlagSeen = 0;
    uint32_t lastWorldTimeFlagSeen = 0;
    uint32_t lastInteriorFlagSeen = 0;
    uint32_t lastSpawnInfoSeq = 0;
    uint32_t lastForceClassSeq = 0;
    uint32_t lastDialogIdSeen = 0xFFFFFFFFu;
    uint8_t lastDialogStyleSeen = 0xFFu;
    std::string lastDialogTitleSeen;
    std::string lastDialogInfoSeen;
    bool prevRequestClassReply = false;
    bool prevRequestSpawnReply = false;
    uint32_t lastWantedSeq = 0;
    uint32_t lastRemoveFromVehSeq = 0;
    uint32_t lastGameModeRestartSeq = 0;
    uint32_t lastRemoteVehColSeq = 0;
    uint32_t lastVirtualWorldSeq = 0;
    uint32_t lastPlayerVelocitySeq = 0;
    uint32_t lastPlayerAmmoSeq = 0;
    uint32_t lastPlayerArmedWeaponSeq = 0;
    uint32_t lastStuntBonusSeq = 0;
    uint32_t lastShopNameSeq = 0;
    uint32_t lastCrimeReportSeq = 0;
    uint32_t lastWidescreenSeq = 0;
    uint32_t lastLegacyDrunkSeq = 0;
    uint32_t lastEditEventSeq = 0;
    uint32_t lastCancelEditSeq = 0;
    uint16_t latchedSyncKeys = 0;
    uint8_t latchedAddKey = 0;
    uint16_t lastSentSyncKeys = 0;
    uint8_t lastSentAddKey = 0;
    uint32_t chatOpenedAtMs = 0;
};

SampRuntime g_samp;

uint32_t NowMs()
{
    return SDL_GetTicks();
}

std::string CurrentTimestampStr()
{
    std::time_t t = std::time(nullptr);
    std::tm lt{};
    localtime_r(&t, &lt);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "[%02d:%02d:%02d] ", lt.tm_hour, lt.tm_min, lt.tm_sec);
    return buf;
}

uint32_t NormalizeSampRgba(uint32_t rgba)
{
    if ((rgba & 0xFFu) == 0u)
        rgba |= 0xFFu;
    return rgba;
}

CRGBA RgbaFromAbgr(uint32_t abgr)
{
    uint8_t a = (uint8_t)((abgr >> 24) & 0xFF);
    uint8_t b = (uint8_t)((abgr >> 16) & 0xFF);
    uint8_t g = (uint8_t)((abgr >> 8) & 0xFF);
    uint8_t r = (uint8_t)(abgr & 0xFF);
    return CRGBA(r, g, b, a ? a : 255);
}

CRGBA TextDrawColorFromAbgr(uint32_t abgr)
{
    uint8_t a = (uint8_t)((abgr >> 24) & 0xFF);
    uint8_t b = (uint8_t)((abgr >> 16) & 0xFF);
    uint8_t g = (uint8_t)((abgr >> 8) & 0xFF);
    uint8_t r = (uint8_t)(abgr & 0xFF);
    return CRGBA(r, g, b, a);
}

std::unordered_map<std::string, RwTexture *> g_tdSpriteCache;

struct TexFindCtx {
    const char *target;
    RwTexture *found;
};

RwTexture *FindTexCaseInsensitiveCB(RwTexture *tex, void *data)
{
    TexFindCtx *ctx = static_cast<TexFindCtx *>(data);
    if (tex && tex->name[0] && strcasecmp(tex->name, ctx->target) == 0) {
        ctx->found = tex;
        return nullptr;
    }
    return tex;
}

RwTexture *FindTextureInTxd(RwTexDictionary *dict, const char *texName)
{
    if (!dict || !texName || !texName[0])
        return nullptr;
    TexFindCtx ctx{texName, nullptr};
    RwTexDictionaryForAllTextures(dict, FindTexCaseInsensitiveCB, &ctx);
    return ctx.found;
}

RwTexture *ResolveTextDrawSprite(const std::string &spec)
{
    size_t colon = spec.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= spec.size())
        return nullptr;

    std::string txdName = spec.substr(0, colon);
    std::string texName = spec.substr(colon + 1);
    while (!txdName.empty() && std::isspace((unsigned char)txdName.back())) txdName.pop_back();
    while (!txdName.empty() && std::isspace((unsigned char)txdName.front())) txdName.erase(txdName.begin());
    while (!texName.empty() && std::isspace((unsigned char)texName.back())) texName.pop_back();
    while (!texName.empty() && std::isspace((unsigned char)texName.front())) texName.erase(texName.begin());
    if (txdName.empty() || texName.empty())
        return nullptr;

    std::string txdLower = txdName, txdUpper = txdName, texLower = texName;
    for (char &c : txdLower) c = (char)std::tolower((unsigned char)c);
    for (char &c : txdUpper) c = (char)std::toupper((unsigned char)c);
    for (char &c : texLower) c = (char)std::tolower((unsigned char)c);

    std::string cacheKey = txdLower + ":" + texLower;
    auto cit = g_tdSpriteCache.find(cacheKey);
    if (cit != g_tdSpriteCache.end())
        return cit->second;

    int32 slot = CTxdStore::FindTxdSlot(txdName.c_str());
    if (slot < 0) slot = CTxdStore::FindTxdSlot(txdLower.c_str());
    if (slot < 0) slot = CTxdStore::FindTxdSlot(txdUpper.c_str());
    // R5 uses first 10 bytes as TXD slot key for custom libraries
    std::string txdSlotKey = txdLower.size() > 10 ? txdLower.substr(0, 10) : txdLower;
    if (slot < 0 && txdSlotKey != txdLower)
        slot = CTxdStore::FindTxdSlot(txdSlotKey.c_str());

    // Exact SA-MP 0.3.7-R5 special TXD libraries: hud, samaps, vehicleprev
    RwTexDictionary *dict = (slot >= 0 && CTxdStore::IsValidSlot(slot)) ? CTxdStore::GetTxd(slot) : nullptr;
    if (!dict && slot >= 0 && CTxdStore::IsValidSlot(slot)) {
        CStreaming::RequestModel(slot + RESOURCE_ID_TXD, STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(false);
        dict = CTxdStore::GetTxd(slot);
    }
    if (!dict) {
        std::vector<std::string> candidates;
        if (txdLower == "samaps") {
            candidates.push_back("SAMP/samaps.txd");
            candidates.push_back("samp/samaps.txd");
        } else if (txdLower == "vehicleprev") {
            candidates.push_back("SAMP/vehicles128.txd");
            candidates.push_back("samp/vehicles128.txd");
        }
        candidates.push_back("models/txd/" + txdLower + ".txd");
        candidates.push_back("models/txd/" + txdUpper + ".txd");
        candidates.push_back("models/txd/" + txdName + ".txd");
        candidates.push_back("SAMP/" + txdLower + ".txd");
        candidates.push_back("samp/" + txdLower + ".txd");
        candidates.push_back("models/" + txdLower + ".txd");
        candidates.push_back("models/" + txdUpper + ".txd");
        candidates.push_back("models/" + txdName + ".txd");
        for (const auto &path : candidates) {
            RwStream *stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, path.c_str());
            if (stream) {
                if (slot < 0)
                    slot = CTxdStore::AddTxdSlot(txdSlotKey.c_str());
                if (slot >= 0) {
                    if (CTxdStore::LoadTxd(slot, stream)) {
                        CTxdStore::AddRef(slot);
                        dict = CTxdStore::GetTxd(slot);
                    }
                }
                RwStreamClose(stream, nullptr);
                if (dict)
                    break;
            }
        }
    }

    RwTexture *tex = FindTextureInTxd(dict, texName.c_str());
    if (tex) {
        g_tdSpriteCache[cacheKey] = tex;
    }
    return tex;
}

void DrawTextDrawSprite(RwTexture *tex, float x1, float y1, float x2, float y2, CRGBA tint)
{
    if (!tex || tint.alpha == 0)
        return;
    RwCamera *cam = RwCameraGetCurrentCamera();
    if (!cam)
        return;
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(tex));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    RwIm2DVertex v[4];
    float recipZ = 1.0f / RwCameraGetNearClipPlane(cam);
    auto setV = [&](int i, float x, float y, float u, float tv) {
        RwIm2DVertexSetScreenX(&v[i], x);
        RwIm2DVertexSetScreenY(&v[i], y);
        RwIm2DVertexSetScreenZ(&v[i], 0.0f);
        RwIm2DVertexSetRecipCameraZ(&v[i], recipZ);
        RwIm2DVertexSetIntRGBA(&v[i], tint.red, tint.green, tint.blue, tint.alpha);
        RwIm2DVertexSetU(&v[i], u, recipZ);
        RwIm2DVertexSetV(&v[i], tv, recipZ);
    };
    setV(0, x1, y1, 0.0f, 0.0f);
    setV(1, x2, y1, 1.0f, 0.0f);
    setV(2, x2, y2, 1.0f, 1.0f);
    setV(3, x1, y2, 0.0f, 1.0f);
    RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, v, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
}

bool IsBoxOnlyTextDrawString(const std::string &s)
{
    if (s.empty())
        return true;
    for (size_t i = 0; i < s.size(); ) {
        if (s[i] == '~' && i + 2 < s.size() && s[i + 2] == '~') {
            i += 3;
            continue;
        }
        if (s[i] == '_' || s[i] == ' ' || s[i] == '\r' || s[i] == '\n') {
            ++i;
            continue;
        }
        return false;
    }
    return true;
}

void ComputeTextDrawHitRect(const SampTextDraw &td, float sw, float sh,
                            float &rx1, float &ry1, float &rx2, float &ry2)
{
    float fScaleX = sw / 640.0f;
    float fScaleY = sh / 448.0f;
    float fOffY = 0.0f;
    if (sw < sh && sw > 0.0f) {
        fScaleY = sw / 480.0f;
        fOffY = (sh - 448.0f * fScaleY) * 0.5f;
    }
    float x = td.tx.x * fScaleX;
    float y = td.tx.y * fScaleY + fOffY;

    if (td.tx.style == 4 || td.tx.style == 5) {
        float w = td.tx.line_width * fScaleX;
        float h = td.tx.line_height * fScaleY;
        rx1 = std::min(x, x + w);
        rx2 = std::max(x, x + w);
        ry1 = std::min(y, y + h);
        ry2 = std::max(y, y + h);
        return;
    }

    bool alignRight = (td.tx.flags & 4) != 0;
    bool alignCenter = (td.tx.flags & 8) != 0;
    float fallbackH = std::max(14.0f, td.tx.letter_height * 10.0f * fScaleY);
    float padX = 4.0f * fScaleX;
    float padY = 4.0f * fScaleY;

    if (alignCenter) {
        // SA-MP 0.3.7 center alignment: line_height = box width (may be negative in TDE/iTD), line_width = clickable height!
        float absLH = std::fabs(td.tx.line_height);
        float w = (absLH > 1.0f ? absLH : std::max(40.0f, (float)td.text.size() * std::max(0.2f, td.tx.letter_width) * 16.0f)) * fScaleX;
        float h = (td.tx.line_width > 1.0f && td.tx.line_width < 448.0f) ? (td.tx.line_width * fScaleY) : fallbackH;
        rx1 = x - w * 0.5f - padX;
        rx2 = x + w * 0.5f + padX;
        ry1 = y - padY;
        ry2 = y + h + padY;
    } else if (alignRight) {
        float leftX = td.tx.line_width * fScaleX;
        rx1 = ((leftX < x - 2.0f) ? leftX : (x - std::max(40.0f, (float)td.text.size() * std::max(0.2f, td.tx.letter_width) * 16.0f) * fScaleX)) - padX;
        rx2 = x + padX;
        ry1 = y - padY;
        ry2 = y + (td.tx.line_height > 1.0f ? (td.tx.line_height * fScaleY) : fallbackH) + padY;
    } else {
        float rightX = td.tx.line_width * fScaleX;
        rx1 = x - padX;
        rx2 = ((rightX > x + 2.0f) ? rightX : (x + std::max(40.0f, (float)td.text.size() * std::max(0.2f, td.tx.letter_width) * 16.0f) * fScaleX)) + padX;
        ry1 = y - padY;
        ry2 = y + (td.tx.line_height > 1.0f ? (td.tx.line_height * fScaleY) : fallbackH) + padY;
    }
}

void PushChatLine(const std::string &rawBytes, uint32_t rgba = 0xFFFFFFFFu)
{
    ChatLine line;
    line.text = Cp1251ToUtf8(rawBytes);
    line.timestamp = CurrentTimestampStr();
    line.rgba = NormalizeSampRgba(rgba);
    g_samp.chatLines.push_back(line);
    while (g_samp.chatLines.size() > 100)
        g_samp.chatLines.pop_front();
    fprintf(stderr, "[SA-MP] %s\n", line.text.c_str());
}

void DrawCrispText(float x, float y, float sizePx, const std::string &utf8Text,
                   uint32_t rgba, int align = 0, float maxWidthPx = 0.0f)
{
#if defined(__APPLE__) || defined(__EMSCRIPTEN__)
    SampFont_DrawText(x, y, sizePx, utf8Text.c_str(), NormalizeSampRgba(rgba), align, maxWidthPx);
#else
    char buf[512];
    size_t n = std::min(utf8Text.size(), sizeof(buf) - 1);
    std::memcpy(buf, utf8Text.data(), n);
    buf[n] = '\0';
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetScale(sizePx * 0.025f, sizePx * 0.05f);
    CFont::SetColor(CRGBA((rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF, rgba & 0xFF));
    CFont::SetDropShadowPosition(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 220));
    CFont::SetOrientation(align == 1 ? FO_CENTRE : (align == 2 ? FO_RIGHT : FO_LEFT));
    CFont::PrintString(x, y, buf);
#endif
}

bool EnsureModelLoaded(int32_t modelId)
{
    if (modelId < 0 || modelId >= 20000)
        return false;
    CBaseModelInfo *info = CModelInfo::GetModelInfo(modelId);
    if (!info)
        return false;
    if (info->GetRwObject() != nullptr)
        return true;
    CStreaming::RequestModel(modelId, STRFLAG_PRIORITY_LOAD);
    CStreaming::LoadAllRequestedModels(true);
    return info->GetRwObject() != nullptr;
}

static void LoadSceneForSamp(const CVector &pos)
{
#ifdef __EMSCRIPTEN__
    // On web streaming over real internet latency, synchronous CStreaming::LoadScene() freezes
    // the main render thread at 0 FPS while fetching ~200 sequential HTTP Range chunks.
    // LoadSceneCollision() makes the ground solid immediately while meshes/textures stream at 60 FPS.
    CStreaming::LoadSceneCollision(pos);
#else
    CStreaming::LoadScene(pos);
#endif
}

bool EnsurePedSkinLoaded(int32_t skinId)
{
    if (skinId < 0 || skinId > 311 || skinId == 74)
        return false;
    CBaseModelInfo *info = CModelInfo::GetModelInfo(skinId);
    if (!info || info->GetModelType() != MI_TYPE_PED)
        return false;
    return EnsureModelLoaded(skinId);
}

// ---- SA-MP 0.3.7-R5 Font 5 True 3D Offscreen Model Preview Renderer (256x256, Metal + WebGL2) ----
struct ModelPreviewKey {
    uint16_t model;
    int16_t rx, ry, rz;
    int16_t zoom;
    int16_t col1, col2;
    uint32_t bgColor;
    bool operator==(const ModelPreviewKey &o) const {
        return model == o.model && rx == o.rx && ry == o.ry && rz == o.rz &&
               zoom == o.zoom && col1 == o.col1 && col2 == o.col2 && bgColor == o.bgColor;
    }
};

struct ModelPreviewKeyHash {
    size_t operator()(const ModelPreviewKey &k) const {
        size_t h = (size_t)k.model * 2654435761u;
        h ^= ((size_t)(uint16_t)k.rx << 16) ^ (size_t)(uint16_t)k.ry;
        h = h * 16777619u ^ (size_t)(uint16_t)k.rz;
        h = h * 16777619u ^ (size_t)(uint16_t)k.zoom;
        h = h * 16777619u ^ (((size_t)(uint16_t)k.col1 << 16) | (size_t)(uint16_t)k.col2);
        h = h * 16777619u ^ (size_t)k.bgColor;
        return h;
    }
};

struct ModelPreviewEntry {
    RwTexture *tex = nullptr;
    uint32_t lastUsedFrame = 0;
};

static constexpr int kPreviewSize = 256;
static constexpr size_t kMaxPreviewCache = 128;
static RwCamera *g_previewCam = nullptr;
static RwRaster *g_previewZRaster = nullptr;
static RpLight *g_previewLight = nullptr;
static std::unordered_map<ModelPreviewKey, ModelPreviewEntry, ModelPreviewKeyHash> g_modelPreviewCache;
static uint32_t g_previewFrameCounter = 0;

static ModelPreviewKey MakeModelPreviewKey(const samp_raknet_textdraw_transmit &tx)
{
    ModelPreviewKey k{};
    k.model = tx.preview_model;
    k.rx = (int16_t)std::lround(tx.preview_rotation[0] * 10.0f);
    k.ry = (int16_t)std::lround(tx.preview_rotation[1] * 10.0f);
    k.rz = (int16_t)std::lround(tx.preview_rotation[2] * 10.0f);
    k.zoom = (int16_t)std::lround(tx.preview_zoom * 100.0f);
    k.col1 = tx.preview_color1;
    k.col2 = tx.preview_color2;
    k.bgColor = tx.background_color;
    return k;
}

static void DestroyModelPreviewCache()
{
    for (auto &kv : g_modelPreviewCache) {
        if (kv.second.tex) {
            RwTextureDestroy(kv.second.tex);
            kv.second.tex = nullptr;
        }
    }
    g_modelPreviewCache.clear();
    if (g_previewCam) {
        if (Scene.world)
            RpWorldRemoveCamera(Scene.world, g_previewCam);
        RwCameraSetRaster(g_previewCam, NULL);
        RwCameraSetZRaster(g_previewCam, NULL);
        RwFrame *fr = RwCameraGetFrame(g_previewCam);
        if (fr) {
            RwCameraSetFrame(g_previewCam, NULL);
            RwFrameDestroy(fr);
        }
        RwCameraDestroy(g_previewCam);
        g_previewCam = nullptr;
    }
    if (g_previewLight) {
        RpLightDestroy(g_previewLight);
        g_previewLight = nullptr;
    }
    if (g_previewZRaster) {
        RwRasterDestroy(g_previewZRaster);
        g_previewZRaster = nullptr;
    }
}

static bool EnsurePreviewCameraReady()
{
    if (g_previewCam && g_previewZRaster && g_previewLight)
        return true;
    if (!Scene.world)
        return false;
    if (!g_previewLight) {
        g_previewLight = RpLightCreate(rpLIGHTAMBIENT);
        if (!g_previewLight)
            return false;
        RwRGBAReal white = {1.0f, 1.0f, 1.0f, 1.0f};
        RpLightSetColor(g_previewLight, &white);
    }
    if (!g_previewZRaster) {
        g_previewZRaster = RwRasterCreate(kPreviewSize, kPreviewSize, 0, rwRASTERTYPEZBUFFER);
        if (!g_previewZRaster)
            return false;
    }
    if (!g_previewCam) {
        g_previewCam = RwCameraCreate();
        if (!g_previewCam)
            return false;
        // Exact SA-MP 0.3.7-R5 preview camera: at (0, 0, 50) rotated +90 deg around +X
        // so camera looks along -Y with +Z up (matching R5's negative-Y model offsets).
        RwFrame *camFrame = RwFrameCreate();
        RwV3d camPos = {0.0f, 0.0f, 50.0f};
        RwV3d xAxis = {1.0f, 0.0f, 0.0f};
        RwFrameTranslate(camFrame, &camPos, rwCOMBINEPRECONCAT);
        RwFrameRotate(camFrame, &xAxis, 90.0f, rwCOMBINEPRECONCAT);
        RwCameraSetFrame(g_previewCam, camFrame);
        RwCameraSetProjection(g_previewCam, rwPERSPECTIVE);
        RwCameraSetNearClipPlane(g_previewCam, 0.01f);
        RwCameraSetFarClipPlane(g_previewCam, 300.0f);
        RwV2d vw = {0.5f, 0.5f};
        RwCameraSetViewWindow(g_previewCam, &vw);
        RpWorldAddCamera(Scene.world, g_previewCam);
    }
    return true;
}

static RwTexture *BakeModelPreviewTexture(const samp_raknet_textdraw_transmit &tx)
{
    if (!EnsurePreviewCameraReady())
        return nullptr;

    // Exact SA-MP 0.3.7-R5 model remaps (textdraw_font45_r5_20260727.md)
    int32_t modelId = (int32_t)tx.preview_model;
    if (modelId == 570) modelId = 538;
    else if (modelId == 569) modelId = 537;
    else if (modelId == 1373 || modelId == 3118 || modelId == 3552 || modelId == 3553) modelId = 18631;

    if (modelId < 0 || modelId >= NUM_MODEL_INFOS)
        return nullptr;
    CBaseModelInfo *mi = CModelInfo::GetModelInfo(modelId);
    if (!mi)
        return nullptr;

    // Non-blocking stream request so opening a multi-car menu never stalls 60 FPS!
    if (mi->GetRwObject() == nullptr) {
        CStreaming::RequestModel(modelId, 0);
        return nullptr;
    }

    RwObject *rwObj = mi->CreateInstance();
    if (!rwObj)
        return nullptr;

    RwRaster *colorRaster =
        RwRasterCreate(kPreviewSize, kPreviewSize, 32, rwRASTERTYPECAMERATEXTURE | rwRASTERFORMAT8888);
    if (!colorRaster) {
        if (RwObjectGetType(rwObj) == rpCLUMP) RpClumpDestroy((RpClump *)rwObj);
        else if (RwObjectGetType(rwObj) == rpATOMIC) {
            RwFrame *f = RpAtomicGetFrame((RpAtomic *)rwObj);
            RpAtomicSetFrame((RpAtomic *)rwObj, NULL);
            RpAtomicDestroy((RpAtomic *)rwObj);
            if (f) RwFrameDestroy(f);
        }
        return nullptr;
    }

    RwTexture *tex = RwTextureCreate(colorRaster);
    if (!tex) {
        RwRasterDestroy(colorRaster);
        if (RwObjectGetType(rwObj) == rpCLUMP) RpClumpDestroy((RpClump *)rwObj);
        else if (RwObjectGetType(rwObj) == rpATOMIC) {
            RwFrame *f = RpAtomicGetFrame((RpAtomic *)rwObj);
            RpAtomicSetFrame((RpAtomic *)rwObj, NULL);
            RpAtomicDestroy((RpAtomic *)rwObj);
            if (f) RwFrameDestroy(f);
        }
        return nullptr;
    }
    RwTextureSetAddressing(tex, rwTEXTUREADDRESSCLAMP);
    RwTextureSetFilterMode(tex, rwFILTERLINEAR);

    // Exact SA-MP 0.3.7-R5 per-type framing & transform (camera at (0,0,50) looking along -Y)
    float rad = 1.0f;
    CVector center(0.0f, 0.0f, 0.0f);
    if (CColModel *col = &mi->GetColModel()) {
        float br = col->GetBoundRadius();
        if (std::isfinite(br) && br > 0.001f && br < 10000.0f) {
            rad = br;
            center = col->GetBoundOffset();
            if (!std::isfinite(center.x)) center.x = 0.0f;
            if (!std::isfinite(center.y)) center.y = 0.0f;
            if (!std::isfinite(center.z)) center.z = 0.0f;
        }
    }

    float zoom = (std::isfinite(tx.preview_zoom) && tx.preview_zoom >= 0.0f && tx.preview_zoom <= 100.0f)
                     ? tx.preview_zoom
                     : 1.0f;

    bool isVeh = (mi->GetModelType() == MI_TYPE_VEHICLE);
    bool isPed = (mi->GetModelType() == MI_TYPE_PED);
    RwV3d translation = {0.0f, 0.0f, 50.0f};
    if (isVeh) {
        CVehicleModelInfo *vmi = (CVehicleModelInfo *)mi;
        translation.x = 0.0f;
        if (vmi->GetVehicleClass() == VEHICLE_TYPE_TRAIN) {
            translation.y = -5.5f - (2.5f * rad);  // R5 train preview ignores zoom
        } else {
            translation.y = (-1.0f - (2.0f * rad)) * zoom;
        }
        translation.z = 50.0f;
    } else if (isPed) {
        translation.x = 0.0f;
        translation.y = -2.25f * zoom;
        translation.z = (tx.preview_model == 162u) ? 50.15f : 50.05f;
    } else {
        translation.x = -center.x;
        translation.y = (-0.1f - (2.25f * rad)) * zoom;
        translation.z = 50.0f - center.z;
    }

    // Orient temporary model frame using R5's exact rwCOMBINEPRECONCAT order: Translate -> RotX -> RotY -> RotZ
    RwFrame *objFrame = (RwObjectGetType(rwObj) == rpCLUMP)
                            ? RpClumpGetFrame((RpClump *)rwObj)
                            : RpAtomicGetFrame((RpAtomic *)rwObj);
    if (objFrame) {
        RwFrameSetIdentity(objFrame);
        RwFrameTranslate(objFrame, &translation, rwCOMBINEPRECONCAT);
        static const RwV3d axes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
        if (!isVeh && !isPed && modelId == 18631) {
            RwFrameRotate(objFrame, &axes[2], 180.0f, rwCOMBINEPRECONCAT);
        } else {
            for (int i = 0; i < 3; ++i) {
                float angle = tx.preview_rotation[i];
                if (std::isfinite(angle) && std::fabs(angle) > 0.0001f) {
                    RwFrameRotate(objFrame, &axes[i], angle, rwCOMBINEPRECONCAT);
                }
            }
        }
        RwFrameUpdateObjects(objFrame);
    }

    // Attach target raster + shared Z buffer
    RwCameraSetRaster(g_previewCam, colorRaster);
    RwCameraSetZRaster(g_previewCam, g_previewZRaster);

    CRGBA bg = TextDrawColorFromAbgr(tx.background_color);
    RwRGBA clearRgba = {bg.red, bg.green, bg.blue, bg.alpha};
    RwCameraClear(g_previewCam, &clearRgba, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);

    if (RwCameraBeginUpdate(g_previewCam)) {
        RpWorldAddLight(Scene.world, g_previewLight);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

        RwRGBAReal amb = {0.92f, 0.92f, 0.92f, 1.0f};
        SetAmbientColours(&amb);
        ActivateDirectional();

        if (isVeh && RwObjectGetType(rwObj) == rpCLUMP) {
            CVehicleModelInfo *vmi = (CVehicleModelInfo *)mi;
            uint8 c1 = 1, c2 = 1, c3 = 1, c4 = 1;
            vmi->ChooseVehicleColour(c1, c2, c3, c4, 0);
            if (tx.preview_color1 != -1 && tx.preview_color2 != -1) {
                c1 = (uint8)tx.preview_color1;
                c2 = (uint8)tx.preview_color2;
            }
            vmi->SetVehicleColour(c1, c2, c3, c4);
            CVehicleModelInfo::SetEditableMaterials((RpClump *)rwObj);
            RpClumpRender((RpClump *)rwObj);
            CVehicleModelInfo::ResetEditableMaterials((RpClump *)rwObj);
        } else if (RwObjectGetType(rwObj) == rpCLUMP) {
            RpClumpRender((RpClump *)rwObj);
        } else if (RwObjectGetType(rwObj) == rpATOMIC) {
            RpAtomicRender((RpAtomic *)rwObj);
        }

        RwCameraEndUpdate(g_previewCam);
        RpWorldRemoveLight(Scene.world, g_previewLight);
        SetLightsWithTimeOfDayColour(Scene.world);
    }

    RwCameraSetRaster(g_previewCam, NULL);
    RwCameraSetZRaster(g_previewCam, NULL);

    if (RwObjectGetType(rwObj) == rpCLUMP) {
        RpClumpDestroy((RpClump *)rwObj);
    } else if (RwObjectGetType(rwObj) == rpATOMIC) {
        RwFrame *f = RpAtomicGetFrame((RpAtomic *)rwObj);
        RpAtomicSetFrame((RpAtomic *)rwObj, NULL);
        RpAtomicDestroy((RpAtomic *)rwObj);
        if (f) RwFrameDestroy(f);
    }

    // Evict oldest entry if cache exceeds cap
    if (g_modelPreviewCache.size() >= kMaxPreviewCache) {
        auto oldest = g_modelPreviewCache.begin();
        for (auto it = g_modelPreviewCache.begin(); it != g_modelPreviewCache.end(); ++it) {
            if (it->second.lastUsedFrame < oldest->second.lastUsedFrame)
                oldest = it;
        }
        if (oldest != g_modelPreviewCache.end()) {
            if (oldest->second.tex) RwTextureDestroy(oldest->second.tex);
            g_modelPreviewCache.erase(oldest);
        }
    }
    return tex;
}

void MatrixToSampQuat(const CMatrix &m, float q[4])
{
    const CVector &r = m.GetRight();
    const CVector &f = m.GetForward();
    const CVector &u = m.GetUp();
    float m00 = r.x, m01 = r.y, m02 = r.z;
    float m10 = f.x, m11 = f.y, m12 = f.z;
    float m20 = u.x, m21 = u.y, m22 = u.z;

    float trace = m00 + m11 + m22;
    if (trace > 0.0f) {
        float s = std::sqrt(trace + 1.0f) * 2.0f;
        q[0] = 0.25f * s;
        q[1] = (m21 - m12) / s;
        q[2] = (m02 - m20) / s;
        q[3] = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q[0] = (m21 - m12) / s;
        q[1] = 0.25f * s;
        q[2] = (m01 + m10) / s;
        q[3] = (m02 + m20) / s;
    } else if (m11 > m22) {
        float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q[0] = (m02 - m20) / s;
        q[1] = (m01 + m10) / s;
        q[2] = 0.25f * s;
        q[3] = (m12 + m21) / s;
    } else {
        float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q[0] = (m10 - m01) / s;
        q[1] = (m02 + m20) / s;
        q[2] = (m12 + m21) / s;
        q[3] = 0.25f * s;
    }
}

void SampQuatToMatrix(const float q[4], CMatrix &m)
{
    float w = q[0], x = q[1], y = q[2], z = q[3];
    float len = std::sqrt(w * w + x * x + y * y + z * z);
    if (len < 1e-5f) {
        w = 1.0f; x = y = z = 0.0f;
    } else {
        w /= len; x /= len; y /= len; z /= len;
    }
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;

    CVector &r = m.GetRight();
    CVector &f = m.GetForward();
    CVector &u = m.GetUp();

    // Exact inverse of MatrixToSampQuat (SA-MP wire quaternion is conjugated GTA quat w,-x,-y,-z)
    r.x = 1.0f - 2.0f * (yy + zz);
    r.y = 2.0f * (xy - wz);
    r.z = 2.0f * (xz + wy);

    f.x = 2.0f * (xy + wz);
    f.y = 1.0f - 2.0f * (xx + zz);
    f.z = 2.0f * (yz - wx);

    u.x = 2.0f * (xz - wy);
    u.y = 2.0f * (yz + wx);
    u.z = 1.0f - 2.0f * (xx + yy);
}

void NormalizeSampQuat(const float in[4], float out[4])
{
    float w = in[0], x = in[1], y = in[2], z = in[3];
    if (!std::isfinite(w) || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
        out[0] = 1.0f; out[1] = out[2] = out[3] = 0.0f;
        return;
    }
    float len = std::sqrt(w * w + x * x + y * y + z * z);
    if (len < 1e-5f) {
        out[0] = 1.0f; out[1] = out[2] = out[3] = 0.0f;
        return;
    }
    out[0] = w / len;
    out[1] = x / len;
    out[2] = y / len;
    out[3] = z / len;
}

void SlerpSampQuat(const float qaIn[4], const float qbIn[4], float t, float out[4])
{
    float qa[4], qb[4];
    NormalizeSampQuat(qaIn, qa);
    NormalizeSampQuat(qbIn, qb);
    t = std::clamp(t, 0.0f, 1.0f);
    float dot = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3];
    if (dot < 0.0f) {
        dot = -dot;
        qb[0] = -qb[0]; qb[1] = -qb[1]; qb[2] = -qb[2]; qb[3] = -qb[3];
    }
    float tmp[4];
    if (dot > 0.9995f) {
        for (int i = 0; i < 4; ++i)
            tmp[i] = qa[i] + (qb[i] - qa[i]) * t;
    } else {
        float theta = std::acos(std::clamp(dot, -1.0f, 1.0f));
        float sinTheta = std::sin(theta);
        float w0 = std::sin((1.0f - t) * theta) / sinTheta;
        float w1 = std::sin(t * theta) / sinTheta;
        for (int i = 0; i < 4; ++i)
            tmp[i] = qa[i] * w0 + qb[i] * w1;
    }
    NormalizeSampQuat(tmp, out);
}

int32 SampSeatToCarDoor(const CVehicle *veh, uint8_t seatId)
{
    if (veh && (veh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || veh->UsesTandemSeating())) {
        return CAR_DOOR_RR;
    }
    if (seatId == 1u) return CAR_DOOR_RF;
    if (seatId == 2u) return CAR_DOOR_LR;
    return CAR_DOOR_RR;
}

bool IsPedLive(CPed *ped)
{
    return ped && CPools::ms_pPedPool && CPools::ms_pPedPool->IsValidPtr(ped);
}

bool IsVehicleLive(CVehicle *veh)
{
    return veh && CPools::ms_pVehiclePool && CPools::ms_pVehiclePool->IsValidPtr(veh);
}

bool IsObjectLive(CObject *obj)
{
    return obj && CPools::ms_pObjectPool && CPools::ms_pObjectPool->IsValidPtr(obj);
}

// In GTA:SA, CPed::m_pMyVehicle stays non-null even AFTER exiting a car (it remembers the last vehicle)!
// Always check bInVehicle + driver/passenger slot membership to know whether a ped is actually seated.
CVehicle *GetSeatedVehicle(CPed *ped, uint8_t *outSeatId = nullptr)
{
    if (outSeatId) *outSeatId = 0;
    if (!ped || !ped->m_nPedFlags.bInVehicle || !ped->m_pMyVehicle || !IsVehicleLive(ped->m_pMyVehicle))
        return nullptr;
    CVehicle *v = ped->m_pMyVehicle;
    if (v->pDriver == ped) {
        if (outSeatId) *outSeatId = 0;
        return v;
    }
    for (int i = 0; i < v->m_nMaxPassengers && i < 8; ++i) {
        if (v->pPassengers[i] == ped) {
            if (outSeatId) *outSeatId = (uint8_t)(i + 1);
            return v;
        }
    }
    return nullptr;
}

void UnlockRemoteVehiclePhysics(SampVehicleEntity &ve)
{
    if (ve.veh && IsVehicleLive(ve.veh)) {
        if (ve.remotePhysicsLocked) {
            ve.veh->m_nPhysicalFlags.bCoorsFrozenByScript = false;
            ve.veh->m_nPhysicalFlags.bDoGravity = true;
            if (ve.veh->pDriver == FindPlayerPed()) {
                ve.veh->SetStatus(STATUS_PLAYER);
            } else if (!ve.veh->pDriver) {
                ve.veh->SetStatus(STATUS_ABANDONED);
            }
        }
    }
    ve.remotePhysicsLocked = false;
    ve.hasRemoteSync = false;
    ve.isUnoccupiedSync = false;
    ve.remoteDriverId = 0xFFFF;
    ve.hasRenderedPose = false;
    ve.prevNetMs = 0;
    memset(ve.simVel, 0, sizeof(ve.simVel));
    ve.trace.Reset();
}

void DestroyRemotePlayerEntity(RemotePlayerEntity &rp)
{
    if (rp.seatedInVehicle && rp.seatedVehicleId != 0xFFFF) {
        auto vit = g_samp.vehicles.find(rp.seatedVehicleId);
        if (vit != g_samp.vehicles.end() && vit->second.veh && IsVehicleLive(vit->second.veh)) {
            if (rp.ped && IsPedLive(rp.ped) && rp.ped->m_pMyVehicle == vit->second.veh) {
                CTaskSimpleCarSetPedOut task(vit->second.veh, 0, false);
                task.SetIsWarpingPedOutOfCar();
                task.ProcessPed(rp.ped);
            }
            if (vit->second.veh->pDriver == nullptr || vit->second.veh->pDriver == rp.ped) {
                UnlockRemoteVehiclePhysics(vit->second);
            }
        }
        rp.seatedInVehicle = false;
        rp.seatedVehicleId = 0xFFFF;
    }
    if (rp.ped) {
        if (IsPedLive(rp.ped)) {
            CWorld::Remove(rp.ped);
            delete rp.ped;
        }
        rp.ped = nullptr;
    }
    rp.streamedIn = false;
    rp.inVehicle = false;
    rp.vehicleId = 0xFFFF;
}

void DestroyVehicleEntity(SampVehicleEntity &ve)
{
    if (ve.objectiveBlip != 0) {
        CRadar::ClearBlip(ve.objectiveBlip);
        ve.objectiveBlip = 0;
    }
    UnlockRemoteVehiclePhysics(ve);
    if (ve.veh) {
        if (IsVehicleLive(ve.veh)) {
            CWorld::Remove(ve.veh);
            delete ve.veh;
        }
        ve.veh = nullptr;
    }
    ve.active = false;
}

void DestroyAttachedObjectSlot(SampAttachedObjectSlot &slot)
{
    if (slot.obj) {
        if (IsObjectLive(slot.obj)) {
            CWorld::Remove(slot.obj);
            delete slot.obj;
        }
        slot.obj = nullptr;
    }
    slot.active = false;
}

void DestroyObjectEntity(SampObjectEntity &oe)
{
    bool live = IsObjectLive(oe.obj);
    // Restore any mutated RenderWare geometry materials before destroying owned textures
    if (live) {
        for (const auto &sm : oe.savedMaterials) {
            if (sm.mat) {
                RpMaterialSetTexture(sm.mat, sm.origTex);
                RpMaterialSetColor(sm.mat, &sm.origColor);
            }
        }
    }
    oe.savedMaterials.clear();

    for (uint32_t i = 0; i < SAMP_RAKNET_OBJECT_MATERIAL_SLOTS; ++i) {
        if (oe.ownedMaterialTextures[i]) {
            RwTextureDestroy(oe.ownedMaterialTextures[i]);
            oe.ownedMaterialTextures[i] = nullptr;
        }
        oe.materialRevisions[i] = 0;
    }

    if (oe.obj) {
        if (live) {
            CWorld::Remove(oe.obj);
            delete oe.obj;
        }
        oe.obj = nullptr;
    }
    oe.active = false;
    oe.generation = 0;
}

void DespawnAmbientWorldEntities()
{
    CPlayerPed *localPed = FindPlayerPed();
    CVehicle *localVeh = localPed ? GetSeatedVehicle(localPed) : nullptr;

    // Remove ambient GTA pedestrians (never touch local player, SA-MP remote players, or SA-MP actors!)
    CPedPool &pedPool = CPools::GetPedPool();
    for (int32 i = pedPool.GetSize() - 1; i >= 0; --i) {
        CPed *p = pedPool.GetSlot(i);
        if (!p || p == localPed)
            continue;
        if (p->GetCharCreatedBy() == MISSION_CHAR)
            continue;
        if (CVehicle *pv = GetSeatedVehicle(p)) {
            CTaskSimpleCarSetPedOut out(pv, 0, false);
            out.SetIsWarpingPedOutOfCar();
            out.ProcessPed(p);
        }
        CWorld::Remove(p);
        delete p;
    }

    // Remove ambient GTA traffic/parked vehicles (never touch SA-MP MISSION_VEHICLE or player's current car!)
    CVehiclePool &vehPool = CPools::GetVehiclePool();
    for (int32 i = vehPool.GetSize() - 1; i >= 0; --i) {
        CVehicle *v = vehPool.GetSlot(i);
        if (!v || v == localVeh)
            continue;
        if (v->GetVehicleCreatedBy() == MISSION_VEHICLE)
            continue;
        CWorld::Remove(v);
        delete v;
    }
}

void ApplyLivingWorldConfig(bool enabled, float density, uint8_t maxWanted, bool allowAdopt)
{
    bool wasEnabled = g_samp.livingWorldEnabled;
    g_samp.livingWorldEnabled = enabled;
    g_samp.livingWorldDensity = enabled ? std::clamp(density, 0.0f, 1.5f) : 0.0f;
    g_samp.livingWorldMaxWanted = enabled ? std::min<uint8_t>(maxWanted, 6u) : 0u;
    g_samp.sandboxAdoptEnabled = enabled && allowAdopt;

    if (enabled) {
        CCarCtrl::CarDensityMultiplier = g_samp.livingWorldDensity;
        CPopulation::PedDensityMultiplier = g_samp.livingWorldDensity;
        CPopulation::m_bDontCreateRandomCops = false;
        CPlane::SwitchAmbientPlanes(true);
        CEntryExitManager::DisableAllEntryExits(false);
        CWanted::SetMaximumWantedLevel(g_samp.livingWorldMaxWanted);
        if (!wasEnabled) {
            CTheCarGenerators::GenerateEvenIfPlayerIsCloseCounter = 12;
        }
        if (g_samp.livingWorldMaxWanted == 0) {
            if (CPlayerPed *lp = FindPlayerPed()) {
                if (lp->GetWantedLevel() > 0)
                    lp->CheatWantedLevel(0);
            }
        }
    } else {
        CCarCtrl::CarDensityMultiplier = 0.0f;
        CPopulation::PedDensityMultiplier = 0.0f;
        CPlane::SwitchAmbientPlanes(false);
        CWanted::SetMaximumWantedLevel(0);
        if (CPlayerPed *lp = FindPlayerPed()) {
            if (lp->GetWantedLevel() > 0)
                lp->CheatWantedLevel(0);
        }
        if (wasEnabled) {
            DespawnAmbientWorldEntities();
        }
    }
}

void CleanupWorldEntities()
{
    ApplyLivingWorldConfig(false, 0.0f, 0, false);
    g_samp.adoptPendingVeh = nullptr;
    for (int32 blkIdx : g_samp.referencedAnimBlocks) {
        if (blkIdx >= 0 && blkIdx < NUM_ANIM_BLOCKS)
            CAnimManager::RemoveAnimBlockRef(blkIdx);
    }
    g_samp.referencedAnimBlocks.clear();
    g_samp.localPendingAnim.active = false;
    g_samp.localServerSpecialAction = 0;
    g_samp.localAppliedSpecialAction = 0;

    for (auto &kv : g_samp.remotePlayers)
        DestroyRemotePlayerEntity(kv.second);
    g_samp.remotePlayers.clear();

    for (auto &kv : g_samp.vehicles)
        DestroyVehicleEntity(kv.second);
    g_samp.vehicles.clear();

    for (auto &kv : g_samp.objects)
        DestroyObjectEntity(kv.second);
    g_samp.objects.clear();

    for (auto &kv : g_samp.attachedObjects) {
        for (auto &slot : kv.second)
            DestroyAttachedObjectSlot(slot);
    }
    g_samp.attachedObjects.clear();

    for (auto &kv : g_samp.pickups) {
        if (kv.second.obj) {
            if (IsObjectLive(kv.second.obj)) {
                CWorld::Remove(kv.second.obj);
                delete kv.second.obj;
            }
            kv.second.obj = nullptr;
        }
    }
    g_samp.pickups.clear();

    for (auto &kv : g_samp.actors) {
        if (kv.second.ped) {
            if (IsPedLive(kv.second.ped)) {
                CWorld::Remove(kv.second.ped);
                delete kv.second.ped;
            }
            kv.second.ped = nullptr;
        }
    }
    g_samp.actors.clear();

    g_samp.chatBubbles.clear();
    g_samp.bulletTracers.clear();
    g_samp.textDraws.clear();
    g_tdSpriteCache.clear();
    g_samp.textLabels.clear();
    g_samp.players.clear();
    g_samp.hiddenNameTags.clear();
    g_samp.killFeed.clear();
    g_samp.dialog.active = false;
    g_samp.classicMenu.visible = false;
    g_samp.drunkLevel = 0;
    g_samp.camInterpPosActive = false;
    g_samp.camInterpLookActive = false;
    g_samp.camAttachedObjectId = 0xFFFF;
    g_samp.worldBoundsActive = false;
    g_samp.customGravity = 0.008f;
    g_samp.gameText.active = false;
}

void ResetCursors()
{
    g_samp.initGameHandled = false;
    g_samp.inClassSelection = false;
    g_samp.spawned = false;
    g_samp.wasDead = false;
    g_samp.spectating = false;
    g_samp.spectatePlayerId = 0xFFFF;
    g_samp.spectateVehicleId = 0xFFFF;
    g_samp.lastInVehicleId = 0xFFFF;
    g_samp.adoptPendingVeh = nullptr;
    g_samp.adoptSentMs = 0;
    g_samp.lastSentInterior = (uint8_t)CGame::currArea;
    g_samp.camInterpPosActive = false;
    g_samp.camInterpLookActive = false;
    g_samp.camAttachedObjectId = 0xFFFF;
    g_samp.worldBoundsActive = false;
    g_samp.lastClientMsgSeq = 0;
    g_samp.lastPlayerPoolSeq = 0;
    g_samp.lastRemotePlayerSeq = 0;
    g_samp.lastRemoteOnfootSeq = 0;
    g_samp.lastRemoteVehSeq = 0;
    g_samp.lastRemoteAimSeq = 0;
    g_samp.lastRemotePassSeq = 0;
    g_samp.lastRemoteUnoccSeq = 0;
    g_samp.lastRemoteTrailerSeq = 0;
    g_samp.lastRemoteBulletSeq = 0;
    g_samp.lastPickupEventSeq = 0;
    g_samp.lastActorEventSeq = 0;
    g_samp.lastChatBubbleSeq = 0;
    g_samp.lastAttachedObjectSeq = 0;
    g_samp.lastAnimEventSeq = 0;
    g_samp.lastApplyAnimSeq = 0;
    g_samp.lastClearAnimSeq = 0;
    g_samp.lastSpecialActionSeq = 0;
    g_samp.lastSentAnimId = 0;
    g_samp.lastSentSpecialAction = 0;
    g_samp.localServerSpecialAction = 0;
    g_samp.localAppliedSpecialAction = 0;
    g_samp.localPendingAnim.active = false;
    g_samp.lastCamInterpSeq = 0;
    g_samp.lastCamInterpPosSeq = 0;
    g_samp.lastCamInterpLookSeq = 0;
    g_samp.lastCamAttachObjSeq = 0;
    g_samp.lastTeamSeq = 0;
    g_samp.localTeam = 255;
    g_samp.selectObjectActive = false;
    g_samp.prevLocalTotalHp = -1.0f;
    g_samp.suppressTakeDamageUntilMs = NowMs() + 1000u;
    std::memset(g_samp.lastSkillRevs, 0, sizeof(g_samp.lastSkillRevs));
    g_samp.lastPlaySoundSeq = 0;
    g_samp.lastVehVelSeq = 0;
    g_samp.lastWorldBoundsSeq = 0;
    g_samp.lastNameTagSeq = 0;
    g_samp.lastMenuEventSeq = 0;
    g_samp.lastFightStyleSeq = 0;
    g_samp.lastSkillSeq = 0;
    g_samp.lastDrunkSeq = 0;
    g_samp.lastRemoveBuildingSeq = 0;
    g_samp.lastExplosionSeq = 0;
    g_samp.lastMapIconSeq = 0;
    g_samp.lastCheckpointSeq = 0;
    g_samp.lastDisableCheckpointSeq = 0;
    g_samp.lastRaceCheckpointSeq = 0;
    g_samp.lastDisableRaceCheckpointSeq = 0;
    g_samp.lastGravitySeq = 0;
    g_samp.lastSpectateToggleSeq = 0;
    g_samp.lastSpectatePlayerSeq = 0;
    g_samp.lastSpectateVehicleSeq = 0;
    g_samp.lastPlayAudioStreamSeq = 0;
    g_samp.lastStopAudioStreamSeq = 0;
    g_samp.prevSelectTextDraw = false;
    g_samp.lastVehicleEventSeq = 0;
    g_samp.lastObjectEventSeq = 0;
    g_samp.lastTextDrawSeq = 0;
    g_samp.lastTextLabelSeq = 0;
    g_samp.lastGameTextSeq = 0;
    g_samp.lastDeathWindowSeq = 0;
    g_samp.lastCameraEventSeq = 0;
    g_samp.lastCameraBehindSeq = 0;
    g_samp.lastPlayerPosSeq = 0;
    g_samp.lastPlayerPosFindZSeq = 0;
    g_samp.lastPlayerFacingSeq = 0;
    g_samp.lastPlayerHealthSeq = 0;
    g_samp.lastPlayerArmourSeq = 0;
    g_samp.lastPlayerSkinSeq = 0;
    g_samp.lastPlayerControllableSeq = 0;
    g_samp.lastGivenWeaponSeq = 0;
    g_samp.lastResetWeaponsSeq = 0;
    g_samp.lastGiveMoneySeq = 0;
    g_samp.lastResetMoneySeq = 0;
    g_samp.lastWeatherFlagSeen = 0;
    g_samp.lastWorldTimeFlagSeen = 0;
    g_samp.lastInteriorFlagSeen = 0;
    g_samp.lastSpawnInfoSeq = 0;
    g_samp.lastForceClassSeq = 0;
    g_samp.lastDialogIdSeen = 0xFFFFFFFFu;
    g_samp.lastDialogStyleSeen = 0xFFu;
    g_samp.lastDialogTitleSeen.clear();
    g_samp.lastDialogInfoSeen.clear();
    g_samp.prevRequestClassReply = false;
    g_samp.prevRequestSpawnReply = false;
    g_samp.lastWantedSeq = 0;
    g_samp.lastRemoveFromVehSeq = 0;
    g_samp.lastGameModeRestartSeq = 0;
    g_samp.lastRemoteVehColSeq = 0;
    g_samp.lastVirtualWorldSeq = 0;
    g_samp.lastPlayerVelocitySeq = 0;
    g_samp.lastPlayerAmmoSeq = 0;
    g_samp.lastPlayerArmedWeaponSeq = 0;
    g_samp.lastStuntBonusSeq = 0;
    g_samp.lastShopNameSeq = 0;
    g_samp.lastCrimeReportSeq = 0;
    g_samp.lastWidescreenSeq = 0;
    g_samp.lastLegacyDrunkSeq = 0;
    g_samp.lastEditEventSeq = 0;
    g_samp.lastCancelEditSeq = 0;
    g_samp.disableRemoteVehCollisions = false;
    g_samp.virtualWorld = 0;
    g_samp.stuntBonusEnabled = true;
    g_samp.shopName.clear();
    g_samp.edit = {};
    g_samp.latchedSyncKeys = 0;
    g_samp.latchedAddKey = 0;
    g_samp.lastSentSyncKeys = 0;
    g_samp.lastSentAddKey = 0;
    DestroyModelPreviewCache();
    SampAudioStream_Stop();
}

struct PendingWebCommands {
    bool connectPending = false;
    bool disconnectPending = false;
    bool inputPausedPending = false;
    bool inputPausedValue = false;
    bool audioVolPending = false;
    bool toggleGtaMenuPending = false;
    bool gameSettingsPending = false;
    bool waypointPending = false;
    bool clearWaypointPending = false;
    bool newGamePending = false;
    int loadSaveSlotPending = 0; // 1..8
    int sfxVolPct = 100;
    int musicVolPct = 100;
    int drawDistPct = 60;
    int mouseSensPct = 50;
    bool frameLimiter = false;
    bool subtitles = true;
    float waypointX = 0.0f;
    float waypointY = 0.0f;
    std::string host;
    uint16_t port = 7777;
    std::string nickname;
    std::string password;
    std::deque<std::string> chatQueue;
    std::deque<std::string> textInjectQueue;
};

static int32 g_webMapWaypointBlip = 0;

struct ModsTrainerState {
    uint32_t flags = 0; // bit0=God..16=CamHunt, 17=NeverWanted, 18=SlowMo, 19=FreezeTime, 20=Spider, 21=FreezeVehs, 22=AutoMoney
    int bttfTargetEpoch = 2015;
    uint32_t lastBttfJumpMs = 0;
    uint32_t lastFireTrailMs = 0;
    uint32_t lastAutoMoneyMs = 0;
    bool fpWasActive = false;
    bool camHuntActive = false;
    bool slowMoWasActive = false;
    float gameSpeed = 1.0f;
    bool customGameSpeed = false;
    int freezeWeatherId = -1;
    uint8 frozenHour = 12, frozenMin = 0;
    bool freezeTimeInit = false;
    CVector camHuntPos = CVector(0.0f, 0.0f, 0.0f);
    CVehicle *gravHeldVeh = nullptr;
    int pendingAction = 0;
    float actP1 = 0.0f, actP2 = 0.0f, actP3 = 0.0f;
};
static ModsTrainerState g_mods;
static pthread_mutex_t g_modsMu = PTHREAD_MUTEX_INITIALIZER;
extern "C" volatile float g_rqWinterSnowAmount;
extern "C" volatile float g_rqSkyGfxMode;
extern "C" volatile float g_s0bGravity;

static void TriggerBttfTimeJump(CPlayerPed *p, CVehicle *v, int epoch)
{
    uint32_t nowMs = CTimer::GetTimeInMilliseconds();
    g_mods.lastBttfJumpMs = nowMs;

    // Twin flaming tire tracks behind the DeLorean!
    CEntity *ent = v ? (CEntity *)v : (CEntity *)p;
    if (ent) {
        CVector pos = ent->GetPosition();
        float h = ent->GetHeading();
        CVector fwd(-std::sin(h), std::cos(h), 0.0f);
        CVector right(std::cos(h), std::sin(h), 0.0f);
        for (int i = 1; i <= 5; ++i) {
            float d = (float)i * 2.1f;
            CVector pL = pos - fwd * d - right * 0.85f;
            CVector pR = pos - fwd * d + right * 0.85f;
            pL.z -= 0.45f; pR.z -= 0.45f;
            gFireManager.StartFire(pL, 1.0f, true, NULL, 7500, 0, true);
            gFireManager.StartFire(pR, 1.0f, true, NULL, 7500, 0, true);
        }
    }

    // Apply era atmosphere (Clock + Weather + SkyGFX + Snow)
    if (epoch == 1955) {
        CClock::SetGameClock(16, 30, 1);
        CWeather::ForceWeatherNow(1);
        g_rqSkyGfxMode = 2.0f; // 1955 Retro Sepia Film
        g_rqWinterSnowAmount = 0.0f;
    } else if (epoch == 1985) {
        CClock::SetGameClock(1, 21, 1);
        CWeather::ForceWeatherNow(10);
        g_rqSkyGfxMode = 1.0f; // PS2 Warm Sunset/80s
        g_rqWinterSnowAmount = 0.0f;
    } else if (epoch == 2015) {
        CClock::SetGameClock(22, 15, 1);
        CWeather::ForceWeatherNow(10);
        g_rqSkyGfxMode = 3.0f; // 2015 Cyberpunk Neon
        g_rqWinterSnowAmount = 0.0f;
    } else {
        // 2027 Winter Sandbox Era
        CClock::SetGameClock(21, 0, 1);
        CWeather::ForceWeatherNow(10);
        g_rqSkyGfxMode = 4.0f; // Winter Frost
        g_rqWinterSnowAmount = 0.85f;
    }

#ifdef __EMSCRIPTEN__
    MAIN_THREAD_ASYNC_EM_ASM({
        if (typeof window.__onBttfTimeJump === 'function') window.__onBttfTimeJump($0);
    }, epoch);
#endif
}

static void ProcessModsAndTrainer()
{
    CPlayerPed *p = FindPlayerPed();
    if (!p) return;

    uint32_t f = 0;
    int act = 0;
    float p1 = 0, p2 = 0, p3 = 0;
    int bttfEpoch = 2015;
    pthread_mutex_lock(&g_modsMu);
    f = g_mods.flags;
    act = g_mods.pendingAction;
    p1 = g_mods.actP1; p2 = g_mods.actP2; p3 = g_mods.actP3;
    g_mods.pendingAction = 0;
    bttfEpoch = g_mods.bttfTargetEpoch;
    pthread_mutex_unlock(&g_modsMu);

    CVehicle *veh = (p->m_nPedFlags.bInVehicle && p->m_pMyVehicle && IsVehicleLive(p->m_pMyVehicle))
        ? p->m_pMyVehicle : nullptr;

    // 1. Instant Trainer / BTTF Actions
    if (act == 1) { // Client Click-TP
        CVector dst(p1, p2, p3);
        if (veh) {
            veh->Teleport(dst, false);
            veh->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        } else {
            p->Teleport(dst, false);
            p->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        }
    } else if (act == 2) { // FastWarp 16m forward
        CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        camFwd.Normalise();
        CEntity *ent = veh ? (CEntity *)veh : (CEntity *)p;
        CVector dst = ent->GetPosition() + camFwd * 16.0f;
        dst.z += 0.5f;
        if (veh) veh->Teleport(dst, false);
        else p->Teleport(dst, false);
    } else if (act == 3 && veh) { // Car Jump
        veh->m_vecMoveSpeed.z += 0.36f;
    } else if (act == 4 && veh) { // Flip & Repair
        CVector pos = veh->GetPosition();
        pos.z += 1.0f;
        float h = veh->GetHeading();
        veh->SetOrientation(0.0f, 0.0f, h);
        veh->Teleport(pos, false);
        veh->m_nHealth = 1000.0f;
        veh->Fix();
    } else if (act == 5 && veh) { // BTTF Turbo toward 88 MPH (~0.84 GTA units/frame)
        float h = veh->GetHeading();
        CVector fwd(-std::sin(h), std::cos(h), 0.0f);
        veh->m_vecMoveSpeed = fwd * 0.86f;
    } else if (act == 6) { // Manual BTTF Time Jump
        TriggerBttfTimeJump(p, veh, (int)p1);
    } else if (act == 8) { // Iron Man Repulsor / Missile Blast
        CVector camSrc = TheCamera.Cams[TheCamera.ActiveCam].Source;
        CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        camFwd.Normalise();
        CVector target = camSrc + camFwd * 55.0f;
        CColPoint colPt;
        CEntity *hitEnt = NULL;
        if (CWorld::ProcessLineOfSight(camSrc + camFwd * 2.5f, camSrc + camFwd * 120.0f, colPt, hitEnt, true, true, true, true, false, false, false, false)) {
            target = colPt.m_vecPosition;
        }
        CExplosion::AddExplosion(p, p, (eExplosionType)2, target, 0, true, 1.0f, false);
    } else if (act == 9 && !veh) { // Grappling Hook zip to crosshair
        CVector camSrc = TheCamera.Cams[TheCamera.ActiveCam].Source;
        CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        camFwd.Normalise();
        CColPoint colPt;
        CEntity *hitEnt = NULL;
        CVector dst = p->GetPosition() + camFwd * 32.0f + CVector(0.0f, 0.0f, 6.0f);
        if (CWorld::ProcessLineOfSight(camSrc + camFwd * 2.0f, camSrc + camFwd * 110.0f, colPt, hitEnt, true, true, false, true, false, false, false, false)) {
            dst = colPt.m_vecPosition - camFwd * 1.4f + CVector(0.0f, 0.0f, 1.2f);
        }
        CVector delta = dst - p->GetPosition();
        float dist = delta.Magnitude();
        if (dist > 3.0f) {
            delta.Normalise();
            p->m_vecMoveSpeed = delta * std::min(1.45f, 0.55f + dist * 0.015f);
            p->m_vecMoveSpeed.z += 0.25f;
        }
    } else if (act == 10) { // Gravity Gun Launch!
        if (g_mods.gravHeldVeh && IsVehicleLive(g_mods.gravHeldVeh)) {
            CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
            camFwd.Normalise();
            g_mods.gravHeldVeh->m_vecMoveSpeed = camFwd * 1.65f + CVector(0.0f, 0.0f, 0.28f);
            g_mods.gravHeldVeh = nullptr;
        }
    } else if (act == 11) { // Client Time & Weather Controller
        if (p1 >= 0.0f && p1 <= 23.0f) {
            CClock::SetGameClock((uint8)p1, 0, 1);
            g_mods.frozenHour = (uint8)p1; g_mods.frozenMin = 0;
        }
        if (p2 >= 0.0f && p2 <= 45.0f) {
            CWeather::ForceWeatherNow((Int16)p2);
        }
    } else if (act == 12) { // s0beit Direct Vehicle Spawner (works in Single Player Story!)
        int modelId = (int)p1;
        if (modelId >= 400 && modelId <= 611) {
            CStreaming::RequestModel(modelId, STRFLAG_PRIORITY_LOAD | STRFLAG_MISSION_REQUIRED);
            CStreaming::LoadAllRequestedModels(true);
            float h = p->GetHeading();
            CVector fwd(-std::sin(h), std::cos(h), 0.0f);
            CVector spawnPos = p->GetPosition() + fwd * 5.2f + CVector(0.0f, 0.0f, 1.0f);
            CVehicle *v = CCarCtrl::CreateCarForScript(modelId, spawnPos, false);
            if (v) {
                v->SetOrientation(0.0f, 0.0f, h);
                v->m_nHealth = 1000.0f;
            }
        }
    } else if (act == 13) { // s0beit Direct Weapon Spawner (works in Single Player Story!)
        int wid = (int)p1;
        int ammo = std::max(1, (int)p2);
        if (wid >= 1 && wid <= 46) {
            CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo((eWeaponType)wid, WEAPONSKILL_STD);
            int32 wModel = wi ? wi->GetModelId() : -1;
            if (wModel > 0) {
                CStreaming::RequestModel(wModel, STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
            }
            p->GiveWeapon((eWeaponType)wid, (UInt32)ammo, true);
            p->SetCurrentWeapon((eWeaponType)wid);
        }
    } else if (act == 14) { // s0beit Player Utilities (Money / Wanted / Jetpack / HP / Armor / Suicide)
        int sub = (int)p1;
        if (sub == 1) {
            CWorld::Players[0].Score += 100000;
        } else if (sub == 2) {
            if (CWanted *w = FindPlayerWanted()) w->CheatWantedLevel(0);
        } else if (sub == 3) {
            if (CWanted *w = FindPlayerWanted()) w->CheatWantedLevel(6);
        } else if (sub == 4 && !veh) {
            if (p->GetPedIntelligence()) {
                p->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskSimpleJetPack(nullptr, 10.0f, 0, nullptr), true);
            }
        } else if (sub == 5) {
            CWorld::Players[0].Score += (int32)p2;
        } else if (sub == 6) {
            p->m_nHealth = 100.0f;
            if (veh) veh->m_nHealth = 1000.0f;
        } else if (sub == 7) {
            p->m_nArmour = 100.0f;
        } else if (sub == 8) {
            p->m_nHealth = 0.0f;
        }
    } else if (act == 15) { // s0beit Gravity (default 0.0080)
        float g = std::max(0.0f, std::min(0.05f, p1));
        g_s0bGravity = g;
    } else if (act == 16) { // s0beit Game Speed (0.25x .. 2.50x)
        float spd = std::max(0.15f, std::min(2.5f, p1));
        g_mods.gameSpeed = spd;
        g_mods.customGameSpeed = (std::abs(spd - 1.0f) > 0.01f);
        CTimer::SetTimeScale(spd);
    } else if (act == 17 && veh) { // s0beit Vehicle Colors (p1=c1, p2=c2)
        if (p1 >= 0.0f && p1 <= 255.0f) veh->m_colour1 = (uint8)p1;
        if (p2 >= 0.0f && p2 <= 255.0f) veh->m_colour2 = (uint8)p2;
    } else if (act == 18 && veh) { // s0beit Instant Brake
        veh->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        veh->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    } else if (act == 19) { // s0beit Go to Nearest Empty Car
        CVehiclePool *vpool = CPools::ms_pVehiclePool;
        if (vpool) {
            CVector ppos = p->GetPosition();
            CVehicle *bestV = nullptr;
            float bestD = 200.0f;
            for (int i = 0; i < vpool->GetSize(); ++i) {
                CVehicle *cand = vpool->GetSlot(i);
                if (!cand || cand == veh || cand->pDriver != nullptr) continue;
                float d = (cand->GetPosition() - ppos).Magnitude();
                if (d < bestD) { bestD = d; bestV = cand; }
            }
            if (bestV) {
                CVector dst = bestV->GetPosition() + CVector(0.0f, 0.0f, 1.4f);
                p->Teleport(dst, false);
            }
        }
    } else if (act == 20) { // s0beit Skin Changer (Story Mode)
        int skin = (int)p1;
        if (skin >= 0 && skin <= 299) {
            CStreaming::RequestModel(skin, STRFLAG_PRIORITY_LOAD | STRFLAG_MISSION_REQUIRED);
            CStreaming::LoadAllRequestedModels(true);
            p->SetModelIndex(skin);
        }
    } else if (act == 21) { // s0beit Freeze Weather (-1 = off)
        g_mods.freezeWeatherId = (int)p1;
        if (g_mods.freezeWeatherId >= 0) {
            CWeather::ForceWeatherNow((Int16)g_mods.freezeWeatherId);
        }
    }

    // 2. GodMode (bit 0)
    if (f & 1u) {
        p->m_nHealth = 100.0f;
        if (p->m_nArmour < 100.0f) p->m_nArmour = 100.0f;
        if (veh) {
            veh->m_nHealth = 1000.0f;
        }
    }

    // 3. Auto-Repair Vehicle (bit 7)
    if ((f & 128u) && veh && veh->m_nHealth < 995.0f) {
        veh->m_nHealth = 1000.0f;
        veh->Fix();
    }

    // 4. Infinite Ammo & No Reload (bit 4)
    if (f & 16u) {
        CWeapon *w = p->GetWeapon();
        if (w && w->GetWeaponType() > WEAPONTYPE_BRASSKNUCKLE) {
            if (w->m_nAmmoTotal < 999) w->m_nAmmoTotal = 9999;
            if (w->m_nAmmoInClip < 30) w->m_nAmmoInClip = 99;
        }
    }

    // 5. No Bike Fall (bit 5)
    if (f & 32u) {
        p->m_nPedFlags.CantBeKnockedOffBike = 1;
    }

    // 6. Super Jump & Infinite Sprint (bit 6)
    if (f & 64u) {
        p->ResetSprintEnergy();
        if (!veh && p->m_vecMoveSpeed.z > 0.08f && p->m_vecMoveSpeed.z < 0.22f) {
            p->m_vecMoveSpeed.z = 0.34f;
        }
    }

    // 7. Airbreak / Noclip (bit 1)
    CPad *pad = CPad::GetPad(0);
    if ((f & 2u) && pad && !g_samp.webInputPaused) {
        CEntity *ent = veh ? (CEntity *)veh : (CEntity *)p;
        CVector pos = ent->GetPosition();
        CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        camFwd.Normalise();
        CVector camRight(camFwd.y, -camFwd.x, 0.0f);
        camRight.Normalise();
        float fwdIn = -(float)pad->NewState.LeftStickY / 128.0f;
        float strIn = (float)pad->NewState.LeftStickX / 128.0f;
        float upIn = (pad->GetJump() ? 1.0f : 0.0f) - (pad->GetDuck() ? 1.0f : 0.0f);
        float step = (pad->GetSprint() ? 1.85f : 0.72f);
        pos += camFwd * (fwdIn * step) + camRight * (strIn * step);
        pos.z += upIn * step;
        if (veh) {
            veh->Teleport(pos, false);
            veh->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        } else {
            p->Teleport(pos, false);
            p->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        }
    }

    // 8. Fly Car (bit 2) or BTTF Hover Mode (bit 12)
    if (((f & 4u) || (f & 4096u)) && veh && pad && !g_samp.webInputPaused) {
        CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        camFwd.Normalise();
        float accel = (float)pad->GetAccelerate() / 255.0f - (float)pad->GetBrake() / 255.0f;
        float steer = -(float)pad->NewState.LeftStickX / 128.0f;
        float up = (pad->GetHandBrake() ? 0.22f : 0.0f) - (pad->GetHorn() ? 0.18f : 0.0f);
        float h = veh->GetHeading() + steer * 0.045f;
        veh->SetOrientation(0.0f, 0.0f, h);
        CVector fwd(-std::sin(h), std::cos(h), 0.0f);
        veh->m_vecMoveSpeed = fwd * (accel * 0.62f) + CVector(0.0f, 0.0f, 0.016f + up);
    }

    // 9. SpeedHack / Turbo (bit 3)
    if ((f & 8u) && veh && pad && pad->GetAccelerate() > 100 && !g_samp.webInputPaused) {
        float spd = veh->m_vecMoveSpeed.Magnitude();
        if (spd > 0.05f && spd < 1.35f) {
            veh->m_vecMoveSpeed *= 1.032f;
        }
    }

    // 10. Drift Mode (bit 9)
    if ((f & 512u) && veh && pad && std::abs(pad->NewState.LeftStickX) > 40) {
        float steer = -(float)pad->NewState.LeftStickX / 128.0f;
        veh->m_vecTurnSpeed.z += steer * 0.0045f;
    }

    // 11. CamHunt FreeCam (bit 16) or First Person View (bit 10)
    if ((f & 65536u) && pad) {
        if (!g_mods.camHuntActive) {
            g_mods.camHuntPos = TheCamera.Cams[TheCamera.ActiveCam].Source;
            g_mods.camHuntActive = true;
        }
        CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        if (camFwd.Magnitude() < 0.01f) camFwd = CVector(0.0f, 1.0f, 0.0f);
        camFwd.Normalise();
        CVector camRight(camFwd.y, -camFwd.x, 0.0f);
        camRight.Normalise();
        if (!g_samp.webInputPaused) {
            float fwdIn = -(float)pad->NewState.LeftStickY / 128.0f;
            float strIn = (float)pad->NewState.LeftStickX / 128.0f;
            float upIn = (pad->GetJump() ? 1.0f : 0.0f) - (pad->GetDuck() ? 1.0f : 0.0f);
            float step = (pad->GetSprint() ? 1.4f : 0.45f);
            g_mods.camHuntPos += camFwd * (fwdIn * step) + camRight * (strIn * step);
            g_mods.camHuntPos.z += upIn * step;
        }
        TheCamera.SetCamPositionForFixedMode(g_mods.camHuntPos, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(g_mods.camHuntPos + camFwd * 12.0f, 2, 1);
    } else if (f & 1024u) {
        g_mods.camHuntActive = false;
        CVector eye = veh ? (veh->GetPosition() + CVector(0.0f, 0.0f, 0.62f))
                          : (p->GetPosition() + CVector(0.0f, 0.0f, 0.68f));
        CVector fwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        if (fwd.Magnitude() < 0.01f) {
            float h = p->GetHeading();
            fwd = CVector(-std::sin(h), std::cos(h), 0.0f);
        }
        fwd.Normalise();
        TheCamera.SetCamPositionForFixedMode(eye + fwd * 0.22f, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(eye + fwd * 12.0f, 2, 1);
        g_mods.fpWasActive = true;
    } else if (g_mods.fpWasActive || g_mods.camHuntActive) {
        TheCamera.RestoreWithJumpCut();
        g_mods.fpWasActive = false;
        g_mods.camHuntActive = false;
    }

    // 12. Iron Man Supersonic Flight + Repulsor Trails (bit 13)
    if ((f & 8192u) && !veh && pad && !g_samp.webInputPaused) {
        p->m_nHealth = 100.0f;
        CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
        camFwd.Normalise();
        CVector camRight(camFwd.y, -camFwd.x, 0.0f);
        camRight.Normalise();
        float fwdIn = -(float)pad->NewState.LeftStickY / 128.0f;
        float strIn = (float)pad->NewState.LeftStickX / 128.0f;
        float upIn = (pad->GetJump() ? 1.0f : 0.0f) - (pad->GetDuck() ? 1.0f : 0.0f);
        bool boost = pad->GetSprint() != 0;
        float spd = boost ? 2.15f : 0.90f;
        CVector pos = p->GetPosition() + camFwd * (fwdIn * spd) + camRight * (strIn * spd);
        pos.z += upIn * spd;
        p->Teleport(pos, false);
        p->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.02f);
        uint32_t nowMs = CTimer::GetTimeInMilliseconds();
        if ((std::abs(fwdIn) > 0.2f || boost) && nowMs - g_mods.lastFireTrailMs >= 140u) {
            g_mods.lastFireTrailMs = nowMs;
            CVector foot = pos - camFwd * 0.9f - CVector(0.0f, 0.0f, 0.6f);
            gFireManager.StartFire(foot, 0.6f, true, NULL, 900, 0, true);
        }
    }

    // 13. Gravity Gun Vehicle Levitation (bit 15)
    if ((f & 32768u) && !veh) {
        if (!g_mods.gravHeldVeh || !IsVehicleLive(g_mods.gravHeldVeh)) {
            g_mods.gravHeldVeh = nullptr;
            CVehiclePool *vpool = CPools::ms_pVehiclePool;
            if (vpool) {
                CVector ppos = p->GetPosition();
                float bestD = 26.0f;
                for (int i = 0; i < vpool->GetSize(); ++i) {
                    CVehicle *cand = vpool->GetSlot(i);
                    if (!cand) continue;
                    float d = (cand->GetPosition() - ppos).Magnitude();
                    if (d < bestD) { bestD = d; g_mods.gravHeldVeh = cand; }
                }
            }
        }
        if (g_mods.gravHeldVeh && IsVehicleLive(g_mods.gravHeldVeh)) {
            CVector camFwd = TheCamera.Cams[TheCamera.ActiveCam].Front;
            camFwd.Normalise();
            CVector holdPos = p->GetPosition() + camFwd * 8.5f + CVector(0.0f, 0.0f, 2.2f);
            g_mods.gravHeldVeh->Teleport(holdPos, false);
            g_mods.gravHeldVeh->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.02f);
        }
    } else {
        g_mods.gravHeldVeh = nullptr;
    }

    // 14. Never Wanted (bit 17), Slow-Mo (bit 18), Freeze Time (bit 19)
    if (f & 131072u) {
        if (CWanted *w = FindPlayerWanted()) {
            if (w->GetWantedLevel() > 0) w->CheatWantedLevel(0);
        }
    }
    if (f & 262144u) {
        CTimer::SetTimeScale(0.5f);
        g_mods.slowMoWasActive = true;
    } else if (g_mods.slowMoWasActive) {
        CTimer::SetTimeScale(g_mods.customGameSpeed ? g_mods.gameSpeed : 1.0f);
        g_mods.slowMoWasActive = false;
    }
    if (f & 524288u) {
        if (!g_mods.freezeTimeInit) {
            g_mods.frozenHour = CClock::GetGameClockHours();
            g_mods.frozenMin = CClock::GetGameClockMinutes();
            g_mods.freezeTimeInit = true;
        }
        CClock::SetGameClock(g_mods.frozenHour, g_mods.frozenMin, 1);
    } else {
        g_mods.freezeTimeInit = false;
    }
    if (g_mods.freezeWeatherId >= 0) {
        CWeather::ForceWeatherNow((Int16)g_mods.freezeWeatherId);
    }

    // 14b. s0beit SpiderWheels (bit 20) — ported from ananay/mod-s0beit-sa cheat_vehicle.cpp
    if ((f & 1048576u) && veh) {
        p->m_nPedFlags.CantBeKnockedOffBike = 1;
        CVector origin = veh->GetPosition();
        CVector upVec = veh->GetUp();
        upVec.Normalise();
        CVector target = origin - upVec * 10.0f;
        CColPoint colPt;
        CEntity *hitEnt = NULL;
        if (CWorld::ProcessLineOfSight(origin, target, colPt, hitEnt, true, false, false, true, true, false, false, false)) {
            CVector nrm = colPt.GetNormal();
            nrm.Normalise();
            // Cancel standard Z gravity and pull vehicle toward the surface normal
            veh->m_vecMoveSpeed.z += CTimer::GetTimeStep() * g_s0bGravity;
            veh->m_vecMoveSpeed -= nrm * (CTimer::GetTimeStep() * 0.011f);
        }
    }

    // 14c. s0beit Freeze Nearby Vehicles (bit 21)
    if (f & 2097152u) {
        CVehiclePool *vpool = CPools::ms_pVehiclePool;
        if (vpool) {
            for (int i = 0; i < vpool->GetSize(); ++i) {
                CVehicle *cand = vpool->GetSlot(i);
                if (!cand || cand == veh) continue;
                cand->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                cand->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            }
        }
    }

    // 14d. s0beit Auto-Money Generator (bit 22)
    if (f & 4194304u) {
        uint32_t nowMs = CTimer::GetTimeInMilliseconds();
        if (nowMs - g_mods.lastAutoMoneyMs >= 250u) {
            g_mods.lastAutoMoneyMs = nowMs;
            CWorld::Players[0].Score += 250;
        }
    }

    // 15. Back to the Future 88 MPH Auto Time-Travel Detector (bit 11)
    if ((f & 2048u) && veh) {
        float speedKmh = veh->m_vecMoveSpeed.Magnitude() * 180.0f;
        float mph = speedKmh * 0.621371f;
        uint32_t nowMs = CTimer::GetTimeInMilliseconds();
        if (mph >= 72.0f && nowMs - g_mods.lastFireTrailMs >= 160u) {
            g_mods.lastFireTrailMs = nowMs;
            CVector pos = veh->GetPosition();
            pos.z -= 0.45f;
            gFireManager.StartFire(pos, 0.8f, true, NULL, 2200, 0, true);
        }
        if (mph >= 88.0f && nowMs - g_mods.lastBttfJumpMs >= 6500u) {
            TriggerBttfTimeJump(p, veh, bttfEpoch);
        }
    }
}

pthread_mutex_t g_webCmdMu = PTHREAD_MUTEX_INITIALIZER;
PendingWebCommands g_webCmd;

void PushWebStatus(bool force)
{
#ifdef __EMSCRIPTEN__
    uint32_t now = NowMs();
    if (!force && (now - g_samp.lastWebStatusPushMs) < 200u)
        return;
    g_samp.lastWebStatusPushMs = now;

    int playerCount = 0;
    for (const auto &kv : g_samp.players) {
        if (kv.second.connected)
            ++playerCount;
    }
    int vehicleCount = 0;
    for (const auto &kv : g_samp.vehicles) {
        if (kv.second.active && kv.second.veh)
            ++vehicleCount;
    }

    char *hostDup = strdup(g_samp.cfg.host.c_str());
    char *nickDup = strdup(g_samp.cfg.name.c_str());
    char *titleDup = strdup(g_samp.hostname.c_str());
    std::string animDiag;
    {
        char buf[256];
        CPlayerPed *lped = FindPlayerPed();
        float lhdg = lped ? (lped->m_fCurrentHeading * (180.0f / kPi)) : 0.0f;
        CVector lpos = lped ? lped->GetPosition() : CVector(0, 0, 0);
        snprintf(buf, sizeof(buf), "local:anim=%d,sa=%u,hdg=%.1f,lp=%.2f,%.2f,%.2f",
                 (int)g_samp.lastSentAnimId, (unsigned)g_samp.lastSentSpecialAction, lhdg,
                 lpos.x, lpos.y, lpos.z);
        animDiag = buf;
        int shown = 0;
        for (const auto &kv : g_samp.remotePlayers) {
            if (!kv.second.streamedIn || !kv.second.ped || !IsPedLive(kv.second.ped))
                continue;
            const auto &rp = kv.second;
            CVector p = rp.ped->GetPosition();
            int topAid = -1;
            float topBlend = 0.0f;
            float topTime = 0.0f;
            if (rp.ped->GetRwObject()) {
                for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation((RpClump *)rp.ped->GetRwObject());
                     a != nullptr;
                     a = RpAnimBlendGetNextAssociation(a)) {
                    if (a->IsFlagSet(ABA_FLAG_FACIAL)) continue;
                    if (a->GetBlendAmount() > topBlend) {
                        topBlend = a->GetBlendAmount();
                        topAid = a->GetAnimId();
                        topTime = a->GetCurrentTime();
                    }
                }
            }
            snprintf(buf, sizeof(buf), "|rem%u:sync=%u,app=%u,aid=%d,b=%.2f,t=%.2f,sa=%u,hdg=%.1f,p=%.2f,%.2f,%.2f,raw=%.2f,%.2f,g=%d",
                     (unsigned)kv.first, (unsigned)rp.syncAnimId, (unsigned)rp.appliedSyncAnimId,
                     topAid, topBlend, topTime,
                     (unsigned)rp.appliedSpecialAction, rp.renderedHeadingDeg, p.x, p.y, p.z,
                     rp.pos[0], rp.pos[1], rp.ghostedForLocalOverlap ? 1 : 0);
            animDiag += buf;
            if (++shown >= 3)
                break;
        }
        int vshown = 0;
        for (const auto &kv : g_samp.vehicles) {
            const auto &ve = kv.second;
            if (!ve.active || !ve.veh || !IsVehicleLive(ve.veh))
                continue;
            float doorLF = 0.0f;
            float wheelPitch = 0.0f;
            if (ve.veh->GetVehicleType() == VEHICLE_TYPE_CAR) {
                CAutomobile *car = (CAutomobile *)ve.veh;
                doorLF = car->GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
                wheelPitch = car->m_aWheelPitchAngles[FRONT_LEFT_WHEEL];
            }
            if (!ve.hasRemoteSync && doorLF < 0.01f)
                continue;
            CVector vp = ve.veh->GetPosition();
            snprintf(buf, sizeof(buf), "|veh%u:drv=%u,p=%.2f,%.2f,%.2f,raw=%.2f,%.2f,st=%.2f,dr=%.2f,wh=%.2f",
                     (unsigned)kv.first, (unsigned)ve.remoteDriverId, vp.x, vp.y, vp.z,
                     ve.pos[0], ve.pos[1], ve.renderedSteer, doorLF, wheelPitch);
            animDiag += buf;
            if (++vshown >= 2)
                break;
        }
        // Append compact per-frame smoothness summary (maxStep, minStep, reversals, maxRot, maxErr over last 40 frames)
        auto appendTraceSummary = [&](const char *tag, const MotionTraceRing &tr) {
            if (tr.count < 4) return;
            float maxStep = 0.0f, minMovingStep = 999.0f, sumStep = 0.0f, maxRot = 0.0f, maxErr = 0.0f;
            int movingN = 0, revN = 0;
            for (int i = 0; i < tr.count; ++i) {
                const auto &sm = tr.samples[i];
                if (sm.stepM > maxStep) maxStep = sm.stepM;
                if (sm.rotDeg > maxRot) maxRot = sm.rotDeg;
                if (sm.errM > maxErr) maxErr = sm.errM;
                if (sm.stepM > 0.02f) {
                    if (sm.stepM < minMovingStep) minMovingStep = sm.stepM;
                    sumStep += sm.stepM;
                    ++movingN;
                    if (sm.dotPrev < -0.25f) ++revN;
                }
            }
            float avgStep = movingN > 0 ? (sumStep / (float)movingN) : 0.0f;
            if (minMovingStep > 900.0f) minMovingStep = 0.0f;
            snprintf(buf, sizeof(buf), "|%s:n=%d,avg=%.2f,min=%.2f,max=%.2f,rev=%d,rot=%.1f,err=%.2f",
                     tag, movingN, avgStep, minMovingStep, maxStep, revN, maxRot, maxErr);
            animDiag += buf;
        };
        const MotionTraceRing *bestPedTrace = nullptr;
        uint32_t bestPedSyncMs = 0;
        for (const auto &kv : g_samp.remotePlayers) {
            if (kv.second.streamedIn && kv.second.ped && !kv.second.seatedInVehicle && kv.second.trace.count >= 4) {
                if (!bestPedTrace || kv.second.lastSyncMs > bestPedSyncMs) {
                    bestPedTrace = &kv.second.trace;
                    bestPedSyncMs = kv.second.lastSyncMs;
                }
            }
        }
        if (bestPedTrace)
            appendTraceSummary("ptrace", *bestPedTrace);
        for (const auto &kv : g_samp.vehicles) {
            if (kv.second.active && kv.second.veh && kv.second.hasRemoteSync && kv.second.trace.count >= 4) {
                appendTraceSummary("vtrace", kv.second.trace);
                break;
            }
        }
        // Append ambient GTA Living World counts (peds, vehicles, actors)
        {
            int ambPeds = 0, ambVehs = 0, actCount = 0;
            CPedPool &pp = CPools::GetPedPool();
            for (int32 i = 0; i < pp.GetSize(); ++i) {
                CPed *p = pp.GetSlot(i);
                if (p && p != lped && p->GetCharCreatedBy() != MISSION_CHAR) ++ambPeds;
            }
            CVehiclePool &vp = CPools::GetVehiclePool();
            for (int32 i = 0; i < vp.GetSize(); ++i) {
                CVehicle *v = vp.GetSlot(i);
                if (v && v->GetVehicleCreatedBy() != MISSION_VEHICLE) ++ambVehs;
            }
            for (const auto &akv : g_samp.actors) {
                if (akv.second.active && akv.second.ped && IsPedLive(akv.second.ped)) ++actCount;
            }
            snprintf(buf, sizeof(buf), "|lw=%d,ambP=%d,ambV=%d,act=%d",
                     g_samp.livingWorldEnabled ? 1 : 0, ambPeds, ambVehs, actCount);
            animDiag += buf;
        }
    }
    char *diagDup = strdup(animDiag.c_str());
    int flags = (g_samp.cfg.enabled ? 1 : 0) |
                (g_samp.connected ? 2 : 0) |
                (g_samp.joinSent ? 4 : 0) |
                (g_samp.spawned ? 8 : 0) |
                (g_samp.inClassSelection ? 16 : 0) |
                (g_samp.dialog.active ? 32 : 0) |
                (g_samp.chatInputOpen ? 64 : 0) |
                (g_samp.manualDisconnect ? 128 : 0) |
                (g_samp.selectTextDrawActive ? 256 : 0) |
                (g_samp.scoreboardOpen ? 512 : 0) |
                (g_samp.initialised ? 1024 : 0) |
                (FrontEndMenuManager.m_field5c ? 2048 : 0) |
                (((int)(g_samp.dialog.style & 0x0Fu)) << 12) |
                (((int)(g_samp.dialog.id & 0xFFFFu)) << 16);

    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var flags = $0;
            var port = $1;
            var players = $2;
            var vehicles = $3;
            var hostPtr = $4;
            var nickPtr = $5;
            var titlePtr = $6;
            var diagPtr = $7;
            var host = hostPtr ? UTF8ToString(hostPtr) : "";
            var nick = nickPtr ? UTF8ToString(nickPtr) : "";
            var title = titlePtr ? UTF8ToString(titlePtr) : "";
            var animDiag = diagPtr ? UTF8ToString(diagPtr) : "";
            if (hostPtr) _free(hostPtr);
            if (nickPtr) _free(nickPtr);
            if (titlePtr) _free(titlePtr);
            if (diagPtr) _free(diagPtr);
            var st = {};
            st.enabled = (flags & 1) !== 0;
            st.connected = (flags & 2) !== 0;
            st.joinSent = (flags & 4) !== 0;
            st.spawned = (flags & 8) !== 0;
            st.inClassSelection = (flags & 16) !== 0;
            st.dialogActive = (flags & 32) !== 0;
            st.chatOpen = (flags & 64) !== 0;
            st.manualDisconnect = (flags & 128) !== 0;
            st.selectTextDraw = (flags & 256) !== 0;
            st.scoreboardOpen = (flags & 512) !== 0;
            st.initialised = (flags & 1024) !== 0;
            st.gtaMenuOpen = (flags & 2048) !== 0;
            st.dialogStyle = (flags >> 12) & 0xF;
            st.dialogId = (flags >>> 16) & 0xFFFF;
            st.uiInteractive = st.inClassSelection || st.dialogActive || st.chatOpen || st.selectTextDraw || st.scoreboardOpen || st.manualDisconnect || st.gtaMenuOpen;
            st.host = host;
            st.port = port;
            st.nickname = nick;
            st.hostname = title;
            st.players = players;
            st.vehicles = vehicles;
            st.animDiag = animDiag;
            st.updatedAt = Date.now();
            window.__sampStatus = st;
            if (st.uiInteractive && document.pointerLockElement) {
                try { document.exitPointerLock(); } catch (e) {}
            }
        },
        flags, (int)g_samp.cfg.port, playerCount, vehicleCount, hostDup, nickDup, titleDup, diagDup);
#else
    (void)force;
#endif
}

void StartConnection()
{
    if (g_samp.rakClient) {
        samp_raknet_client_disconnect(g_samp.rakClient, 100, 0);
        samp_raknet_client_destroy(g_samp.rakClient);
        g_samp.rakClient = nullptr;
#ifdef __EMSCRIPTEN__
        SampWebUdp_CloseAll();
#endif
    }

    CleanupWorldEntities();
    ResetCursors();
    if (FrontEndMenuManager.m_field5c) {
        FrontEndMenuManager.m_field5c = false;
        FrontEndMenuManager.m_field33 = false;
        FrontEndMenuManager.UnloadTextures();
        CTimer::EndUserPause();
    }
    g_samp.hostname.clear();
    g_samp.connected = false;
    g_samp.joinSent = false;
    g_samp.manualDisconnect = false;
    g_samp.chatInputOpen = false;
    g_samp.chatInput.clear();
    g_samp.scoreboardOpen = false;
    g_samp.selectTextDrawActive = false;
    g_samp.prevSelectTextDraw = false;
    g_samp.prevRequestClassReply = false;
    g_samp.prevRequestSpawnReply = false;
    g_samp.lastConnectAttemptMs = NowMs();

    if (samp_raknet_client_create(&g_samp.rakClient) != 0 || !g_samp.rakClient) {
        PushChatLine("SA-MP: Failed to initialize RakNet client!", 0xFF5555FFu);
        PushWebStatus(true);
        return;
    }

    if (!g_samp.cfg.password.empty()) {
        samp_raknet_client_set_password(g_samp.rakClient, g_samp.cfg.password.c_str());
    }

    char msg[256];
    snprintf(msg, sizeof(msg), "Connecting to %s:%u...",
             g_samp.cfg.host.c_str(), (unsigned)g_samp.cfg.port);
    PushChatLine(msg, 0xA9C4E4FFu);

    if (samp_raknet_client_connect(g_samp.rakClient, g_samp.cfg.host.c_str(), g_samp.cfg.port, 0, 5) != 0) {
        PushChatLine("SA-MP: Connection attempt failed.", 0xFF6666FFu);
    }
    PushWebStatus(true);
}

void EnsureCjClothesBuilt(CPlayerPed *ped)
{
    if (!ped || !IsPedLive(ped) || ped->GetModelIndex() != 0)
        return;
    if (!ped->GetPlayerData() || !ped->GetPlayerData()->m_pClothes)
        return;
    if (!g_samp.cjClothesInitialized) {
        CPedClothesDesc *cl = ped->GetPlayerData()->m_pClothes;
        cl->SetTextureAndModel("vest", "vest", CLOTHES_TEX_SHIRT);
        cl->SetTextureAndModel("player_face", "head", CLOTHES_TEX_HEAD);
        cl->SetTextureAndModel("jeansdenim", "jeans", CLOTHES_TEX_TROUSERS);
        cl->SetTextureAndModel("sneakerbincblk", "sneaker", CLOTHES_TEX_SHOES);
        g_samp.cjClothesInitialized = true;
    }
    if (!g_samp.cjClothesBuilt) {
        CClothes::RebuildPlayer(ped, false);
        g_samp.cjClothesBuilt = true;
    }
}

void SetPedSkinSafe(CPed *ped, int32_t skinId)
{
    if (!ped || !IsPedLive(ped))
        return;
    if (!EnsurePedSkinLoaded(skinId))
        return;
    if (ped->IsPlayer() && skinId == 0 && (int32_t)ped->GetModelIndex() == 0 && ped->m_pRwObject != NULL) {
        EnsureCjClothesBuilt((CPlayerPed *)ped);
        ped->SetIsVisible(true);
        return;
    }
    if ((int32_t)ped->GetModelIndex() == skinId && ped->m_pRwObject != NULL)
        return;

    // Follow GTA:SA COMMAND_SET_PLAYER_MODEL (script13.cpp:473): detach any held weapon
    // atomic and cleanly destroy the existing clump before SetModelIndex so no dangling
    // RpAtomic/RwFrame objects remain in RenderWare's dirtyFrameList.
    AssocGroupId savedAnimGrp = ped->m_motionAnimGroup;
    ped->RemoveWeaponModel(-1);
    ped->DeleteRwObject();
    ped->m_nModelIndex = -1;
    ped->SetModelIndex(skinId);
    if (ped->IsPlayer() && skinId == 0) {
        EnsureCjClothesBuilt((CPlayerPed *)ped);
    }
    if (savedAnimGrp != 0 && ped->m_pRwObject) {
        ped->m_motionAnimGroup = savedAnimGrp;
    }
    CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo(ped->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    int32 weapModel = wi ? wi->GetModelId() : -1;
    if (weapModel > 0 && EnsureModelLoaded(weapModel)) {
        ped->AddWeaponModel(weapModel);
    }
}

void SetPlayerSkinSafe(CPlayerPed *ped, int32_t skinId)
{
    SetPedSkinSafe(ped, skinId);
}

void PerformLocalSpawn(const samp_raknet_rpc_probe_snapshot &s)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return;

    g_samp.camInterpPosActive = false;
    g_samp.camInterpLookActive = false;
    g_samp.camAttachedObjectId = 0xFFFF;
    g_samp.spectating = false;
    g_samp.spectatePlayerId = 0xFFFF;
    g_samp.spectateVehicleId = 0xFFFF;

    CVector pos(s.spawn_pos[0], s.spawn_pos[1], s.spawn_pos[2]);
    LoadSceneForSamp(pos);
    SetPlayerSkinSafe(ped, s.spawn_skin);
    ped->SetIsVisible(true);
    ped->SetUsesCollision(true);
    ped->Teleport(pos, false);
    float rad = s.spawn_rotation * kDegToRad;
    ped->m_fCurrentHeading = rad;
    ped->m_fDesiredHeading = rad;
    ped->SetHeading(rad);
    ped->m_nHealth = 100.0f;
    ped->m_nArmour = 0.0f;
    ped->ClearWeapons();

    for (int i = 0; i < 3; ++i) {
        int32_t w = s.spawn_weapons[i];
        int32_t ammo = s.spawn_weapon_ammo[i];
        if (w > 0 && w < 47 && ammo > 0) {
            ped->GiveWeapon((eWeaponType)w, (UInt32)ammo, true);
        }
    }

    TheCamera.RestoreWithJumpCut();
    CWorld::Players[0].MakePlayerSafe(false, 0.0f);
    g_samp.controllable = true;
    g_samp.inClassSelection = false;
    g_samp.spawned = true;
    g_samp.wasDead = false;

    if (g_samp.rakClient) {
        samp_raknet_client_send_spawn_notification_for_seq(g_samp.rakClient, s.spawn_info_seq);
    }
}

inline bool IsValidSampPos(const float p[3])
{
    return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]) &&
           std::fabs(p[0]) < 20000.0f && std::fabs(p[1]) < 20000.0f &&
           p[2] > -2000.0f && p[2] < 20000.0f;
}

void SpawnOrUpdateVehicle(const samp_raknet_vehicle_event &ev)
{
    auto &ve = g_samp.vehicles[ev.vehicle_id];
    if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_CREATE) {
        DestroyVehicleEntity(ve);
        if (ev.model < 400 || ev.model > 611 || !IsValidSampPos(ev.pos))
            return;
        CBaseModelInfo *vmi = CModelInfo::GetModelInfo(ev.model);
        if (!vmi || vmi->GetModelType() != MI_TYPE_VEHICLE)
            return;
        if (!EnsureModelLoaded(ev.model))
            return;

        CVehicle *veh = CCarCtrl::GetNewVehicleDependingOnCarModel(ev.model, 2);
        if (!veh)
            return;
        if (veh->GetVehicleType() == VEHICLE_TYPE_TRAIN) {
            CTrain *tr = (CTrain *)veh;
            tr->m_nTrainFlags.bEngine = false;
            tr->m_nTrainFlags.bMissionTrain = true;
            tr->m_nTrainFlags.bDerailed = true;
            tr->SetIsStatic(true);
        }

        veh->m_colour1 = ev.color1;
        veh->m_colour2 = ev.color2;
        veh->m_nHealth = ev.health > 0.0f ? ev.health : 1000.0f;
        veh->SetAreaCode(ev.interior);
        veh->SetPosition(CVector(ev.pos[0], ev.pos[1], ev.pos[2]));
        veh->SetHeading(ev.rotation * kDegToRad);
        if (ev.paintjob < 3) {
            veh->SetRemap((int32)ev.paintjob);
        }
        for (uint32_t m = 0; m < SAMP_RAKNET_VEHICLE_MOD_SLOTS; ++m) {
            if (ev.mods[m] > 0) {
                int32 compId = 1000 + (int32)ev.mods[m];
                if (compId >= 1000 && compId <= 1193 && EnsureModelLoaded(compId)) {
                    int32 linkedId = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(compId);
                    if (linkedId == -1 || EnsureModelLoaded(linkedId)) {
                        veh->AddVehicleUpgrade(compId);
                    }
                }
            }
        }
        if (ev.siren != 0)
            veh->m_nVehicleFlags.bSirenOrAlarm = 1;
        if (veh->GetVehicleType() == VEHICLE_TYPE_CAR) {
            CAutomobile *car = (CAutomobile *)veh;
            if (ev.panel_damage != 0) {
                car->Damage.m_Panels = ev.panel_damage;
                for (int p = 0; p < (int)MAX_PANELS; ++p) {
                    if (p == (int)FRONT_BUMPER || p == (int)REAR_BUMPER)
                        car->SetBumperDamage((ePanels)p, true);
                    else
                        car->SetPanelDamage((ePanels)p, true);
                }
            }
            if (ev.light_damage != 0) car->Damage.m_Lights = ev.light_damage;
            if (ev.door_damage != 0) {
                car->Damage.SetDoorStatus(BONNET,           (uint8)(ev.door_damage & 0xFFu));
                car->Damage.SetDoorStatus(BOOT,             (uint8)((ev.door_damage >> 8) & 0xFFu));
                car->Damage.SetDoorStatus(FRONT_LEFT_DOOR,  (uint8)((ev.door_damage >> 16) & 0xFFu));
                car->Damage.SetDoorStatus(FRONT_RIGHT_DOOR, (uint8)((ev.door_damage >> 24) & 0xFFu));
                car->SetDoorDamage(BONNET, true);
                car->SetDoorDamage(BOOT, true);
                car->SetDoorDamage(FRONT_LEFT_DOOR, true);
                car->SetDoorDamage(FRONT_RIGHT_DOOR, true);
            }
            if (ev.tyre_damage != 0) {
                car->Damage.m_Wheel[REAR_RIGHT_WHEEL]  = (ev.tyre_damage & 1u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT;
                car->Damage.m_Wheel[FRONT_RIGHT_WHEEL] = (ev.tyre_damage & 2u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT;
                car->Damage.m_Wheel[REAR_LEFT_WHEEL]   = (ev.tyre_damage & 4u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT;
                car->Damage.m_Wheel[FRONT_LEFT_WHEEL]  = (ev.tyre_damage & 8u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT;
            }
        }
        CWorld::Add(veh);

        ve.active = true;
        ve.veh = veh;
        ve.model = ev.model;
        memcpy(ve.pos, ev.pos, sizeof(ve.pos));
        memcpy(ve.prevNetPos, ev.pos, sizeof(ve.prevNetPos));
        memcpy(ve.renderedPos, ev.pos, sizeof(ve.renderedPos));
        memset(ve.vel, 0, sizeof(ve.vel));
        memset(ve.simVel, 0, sizeof(ve.simVel));
        MatrixToSampQuat(veh->GetMatrix(), ve.quat);
        memcpy(ve.midQuat, ve.quat, sizeof(ve.midQuat));
        memcpy(ve.renderedQuat, ve.quat, sizeof(ve.renderedQuat));
        ve.hasRenderedPose = true;
        ve.prevNetMs = 0;
        ve.lrKeys = 0;
        ve.udKeys = 0;
        ve.keys = 0;
        ve.hasRemoteSync = false;
        ve.remotePhysicsLocked = false;
        ve.isUnoccupiedSync = false;
        ve.remoteDriverId = 0xFFFF;
        ve.renderedSteer = 0.0f;
        ve.trace.Reset();
        ve.headingDeg = ev.rotation;
        ve.health = veh->m_nHealth;
        ve.color1 = ev.color1;
        ve.color2 = ev.color2;
        ve.interior = ev.interior;
    } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_DESTROY) {
        DestroyVehicleEntity(ve);
    } else if (ve.active && ve.veh && IsVehicleLive(ve.veh)) {
        if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_HEALTH) {
            ve.veh->m_nHealth = ev.health;
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_POS) {
            ve.veh->Teleport(CVector(ev.pos[0], ev.pos[1], ev.pos[2]), false);
            memcpy(ve.pos, ev.pos, sizeof(ve.pos));
            memcpy(ve.prevNetPos, ev.pos, sizeof(ve.prevNetPos));
            memcpy(ve.renderedPos, ev.pos, sizeof(ve.renderedPos));
            memset(ve.simVel, 0, sizeof(ve.simVel));
            ve.prevNetMs = 0;
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_Z_ANGLE) {
            ve.veh->SetHeading(ev.rotation * kDegToRad);
            ve.veh->UpdateRwMatrix();
            ve.veh->UpdateRwFrame();
            MatrixToSampQuat(ve.veh->GetMatrix(), ve.quat);
            memcpy(ve.midQuat, ve.quat, sizeof(ve.midQuat));
            memcpy(ve.renderedQuat, ve.quat, sizeof(ve.renderedQuat));
            ve.headingDeg = ev.rotation;
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_LINK_INTERIOR) {
            ve.veh->SetAreaCode(ev.interior);
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_PUT_LOCAL_PLAYER) {
            UnlockRemoteVehiclePhysics(ve);
            CPlayerPed *ped = FindPlayerPed();
            if (ped && IsPedLive(ped)) {
                CVehicle *curV = GetSeatedVehicle(ped);
                bool adopting = (curV != nullptr && curV == g_samp.adoptPendingVeh &&
                                 curV != ve.veh && curV->GetVehicleCreatedBy() != MISSION_VEHICLE);
                CMatrix savedMat;
                CVector savedVel(0.0f, 0.0f, 0.0f);
                CVector savedTurn(0.0f, 0.0f, 0.0f);
                float savedHealth = 1000.0f;
                bool savedSiren = false;
                if (adopting) {
                    savedMat = curV->GetMatrix();
                    savedVel = curV->GetMoveSpeed();
                    savedTurn = curV->GetTurnSpeed();
                    savedHealth = curV->m_nHealth;
                    savedSiren = (curV->m_nVehicleFlags.bSirenOrAlarm != 0);
                }
                if (curV) {
                    CTaskSimpleCarSetPedOut outTask(curV, 0, false);
                    outTask.SetIsWarpingPedOutOfCar();
                    outTask.ProcessPed(ped);
                    if (adopting) {
                        for (int pi = 0; pi < curV->m_nMaxPassengers && pi < 8; ++pi) {
                            CPed *ap = curV->pPassengers[pi];
                            if (ap && IsPedLive(ap)) {
                                CTaskSimpleCarSetPedOut pOut(curV, 0, false);
                                pOut.SetIsWarpingPedOutOfCar();
                                pOut.ProcessPed(ap);
                            }
                        }
                        if (curV->pDriver && IsPedLive(curV->pDriver) && curV->pDriver != ped) {
                            CTaskSimpleCarSetPedOut dOut(curV, 0, false);
                            dOut.SetIsWarpingPedOutOfCar();
                            dOut.ProcessPed(curV->pDriver);
                        }
                        CWorld::Remove(curV);
                        delete curV;
                        g_samp.adoptPendingVeh = nullptr;
                        ve.veh->SetMatrix(savedMat);
                        ve.veh->UpdateRwMatrix();
                        ve.veh->UpdateRwFrame();
                        ve.veh->RemoveAndAdd();
                        ve.veh->SetMoveSpeed(savedVel);
                        ve.veh->SetTurnSpeed(savedTurn);
                        ve.veh->m_nHealth = savedHealth;
                        ve.veh->m_nVehicleFlags.bSirenOrAlarm = savedSiren ? 1 : 0;
                    }
                }
                if (ev.seat_id == 0) {
                    CTaskSimpleCarSetPedInAsDriver taskCarSetIn(ve.veh, NULL);
                    taskCarSetIn.SetIsWarpingPedIntoCar();
                    taskCarSetIn.ProcessPed(ped);
                } else {
                    int32 doorId = SampSeatToCarDoor(ve.veh, (uint8_t)ev.seat_id);
                    CTaskSimpleCarSetPedInAsPassenger taskCarSetIn(ve.veh, doorId, NULL);
                    taskCarSetIn.SetIsWarpingPedIntoCar();
                    taskCarSetIn.ProcessPed(ped);
                }
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_REMOVE_COMPONENT) {
            if (ev.component >= 1000 && ev.component <= 1193) {
                ve.veh->RemoveVehicleUpgrade(ev.component);
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_NUMBER_PLATE) {
            if (ev.number_plate[0] != '\0' && ve.veh->GetRwObject()) {
                char plateBuf[32];
                std::snprintf(plateBuf, sizeof(plateBuf), "%s", ev.number_plate);
                CCustomCarPlateMgr::SetupClump((RpClump *)ve.veh->GetRwObject(), plateBuf, 1);
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_PARAMS_EX) {
            // SA-MP 0.3.7 params[0..15]:
            // [0]=engine, [1]=lights, [2]=alarm, [3]=doors(lock), [4]=bonnet, [5]=boot, [6]=objective, [7]=siren,
            // [8..11]=doorDriver/Passenger/BackLeft/BackRight (0=closed, 1=open),
            // [12..15]=windowDriver/Passenger/BackLeft/BackRight (0=open, 1=closed)
            if (ev.params[0] != 255)
                ve.veh->m_nVehicleFlags.bEngineOn = (ev.params[0] == 1) ? 1 : 0;
            if (ev.params[1] != 255) {
                bool on = (ev.params[1] == 1);
                ve.veh->m_nVehicleFlags.bLightsOn = on ? 1 : 0;
                ve.veh->OverrideLights = on ? 2 : 1;
            }
            if (ev.params[2] != 255) {
                ve.veh->CarAlarmState = (ev.params[2] == 1) ? 60000u : 0u;
            }
            if (ev.params[3] != 255)
                ve.veh->SetCarDoorLocks((ev.params[3] == 1) ? CARLOCK_LOCKED : CARLOCK_UNLOCKED);
            if (ev.params[7] != 255)
                ve.veh->m_nVehicleFlags.bSirenOrAlarm = (ev.params[7] == 1) ? 1 : 0;
            if (ve.veh->GetVehicleType() == VEHICLE_TYPE_CAR) {
                CAutomobile *car = (CAutomobile *)ve.veh;
                if (ev.params[4] != 255)
                    car->OpenDoor(nullptr, CAR_BONNET, BONNET, (ev.params[4] == 1) ? 1.0f : 0.0f, true);
                if (ev.params[5] != 255)
                    car->OpenDoor(nullptr, CAR_BOOT, BOOT, (ev.params[5] == 1) ? 1.0f : 0.0f, true);
                static const int kDoorNodes[4] = {CAR_DOOR_LF, CAR_DOOR_RF, CAR_DOOR_LR, CAR_DOOR_RR};
                static const eDoors kDoorIds[4] = {FRONT_LEFT_DOOR, FRONT_RIGHT_DOOR, REAR_LEFT_DOOR, REAR_RIGHT_DOOR};
                for (int d = 0; d < 4; ++d) {
                    uint8_t ds = ev.params[8 + d];
                    if (ds == 0u || ds == 1u) {
                        car->OpenDoor(nullptr, kDoorNodes[d], kDoorIds[d], (ds == 1u) ? 1.0f : 0.0f, true);
                    }
                    uint8_t ws = ev.params[12 + d];
                    if (ws == 0u) {
                        ve.veh->SetWindowOpenFlag((uint8)kDoorNodes[d]);
                    } else if (ws == 1u) {
                        ve.veh->ClearWindowOpenFlag((uint8)kDoorNodes[d]);
                    }
                }
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_PARAMS_FOR_PLAYER) {
            // params[0] = objective marker (0=off, 1=on), params[1] = doors locked
            if (ev.params[0] == 1) {
                if (ve.objectiveBlip != 0) CRadar::ClearBlip(ve.objectiveBlip);
                int32 vref = CPools::GetVehiclePool().GetIndex(ve.veh);
                ve.objectiveBlip = CRadar::SetEntityBlip(BLIPTYPE_CAR, vref, 0, BLIPDISPLAY_BOTH, NULL);
                if (ve.objectiveBlip != 0) {
                    CRadar::ChangeBlipColour(ve.objectiveBlip, 0xFFFF00FFu);
                    CRadar::ChangeBlipScale(ve.objectiveBlip, 2);
                }
            } else if (ev.params[0] == 0 && ve.objectiveBlip != 0) {
                CRadar::ClearBlip(ve.objectiveBlip);
                ve.objectiveBlip = 0;
            }
            if (ev.params[1] != 255)
                ve.veh->SetCarDoorLocks((ev.params[1] == 1) ? CARLOCK_LOCKED : CARLOCK_UNLOCKED);
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_TYRE_STATUS) {
            if (ve.veh->GetVehicleType() == VEHICLE_TYPE_CAR) {
                CAutomobile *car = (CAutomobile *)ve.veh;
                car->Damage.SetWheelStatus(REAR_RIGHT_WHEEL,  (ev.tyre_damage & 1u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
                car->Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, (ev.tyre_damage & 2u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
                car->Damage.SetWheelStatus(REAR_LEFT_WHEEL,   (ev.tyre_damage & 4u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
                car->Damage.SetWheelStatus(FRONT_LEFT_WHEEL,  (ev.tyre_damage & 8u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SET_DAMAGE_STATUS) {
            if (ve.veh->GetVehicleType() == VEHICLE_TYPE_CAR) {
                CAutomobile *car = (CAutomobile *)ve.veh;
                if (ev.panel_damage == 0u && ev.door_damage == 0u &&
                    ev.light_damage == 0u && ev.tyre_damage == 0u) {
                    car->Fix();
                } else {
                    car->Damage.m_Panels = ev.panel_damage;
                    car->Damage.m_Lights = ev.light_damage;
                    car->Damage.SetDoorStatus(BONNET,           (uint8)(ev.door_damage & 0xFFu));
                    car->Damage.SetDoorStatus(BOOT,             (uint8)((ev.door_damage >> 8) & 0xFFu));
                    car->Damage.SetDoorStatus(FRONT_LEFT_DOOR,  (uint8)((ev.door_damage >> 16) & 0xFFu));
                    car->Damage.SetDoorStatus(FRONT_RIGHT_DOOR, (uint8)((ev.door_damage >> 24) & 0xFFu));
                    car->Damage.SetWheelStatus(REAR_RIGHT_WHEEL,  (ev.tyre_damage & 1u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
                    car->Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, (ev.tyre_damage & 2u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
                    car->Damage.SetWheelStatus(REAR_LEFT_WHEEL,   (ev.tyre_damage & 4u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
                    car->Damage.SetWheelStatus(FRONT_LEFT_WHEEL,  (ev.tyre_damage & 8u) ? DT_WHEEL_BURST : DT_WHEEL_INTACT);
                    // Rebuild deformed/detached door & bumper geometry without spawning debris spam
                    car->SetDoorDamage(BONNET, true);
                    car->SetDoorDamage(BOOT, true);
                    car->SetDoorDamage(FRONT_LEFT_DOOR, true);
                    car->SetDoorDamage(FRONT_RIGHT_DOOR, true);
                    for (int p = 0; p < (int)MAX_PANELS; ++p) {
                        if (p == (int)FRONT_BUMPER || p == (int)REAR_BUMPER)
                            car->SetBumperDamage((ePanels)p, true);
                        else
                            car->SetPanelDamage((ePanels)p, true);
                    }
                }
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_SCM_EVENT) {
            // SA-MP ScmEvent: 1=PAINTJOB, 2=CARCOMPONENT, 3=CARCOLOR
            uint8_t evType = ev.seat_id;
            if (evType == 1u) {
                int32 pj = (ev.component >= 0 && ev.component < 3) ? ev.component : -1;
                ve.veh->SetRemap(pj);
            } else if (evType == 2u) {
                if (ev.component >= 1000 && ev.component <= 1193) {
                    ve.veh->AddVehicleUpgrade(ev.component);
                }
            } else if (evType == 3u) {
                ve.veh->m_colour1 = (uint8)(ev.body_color1 & 0xFF);
                ve.veh->m_colour2 = (uint8)(ev.body_color2 & 0xFF);
                ve.color1 = ve.veh->m_colour1;
                ve.color2 = ve.veh->m_colour2;
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_ATTACH_TRAILER) {
            auto tit = g_samp.vehicles.find(ev.related_vehicle_id);
            if (tit != g_samp.vehicles.end() && tit->second.active && IsVehicleLive(tit->second.veh)) {
                tit->second.veh->SetTowLink(ve.veh, true);
            }
        } else if (ev.action == SAMP_RAKNET_VEHICLE_ACTION_DETACH_TRAILER) {
            if (CVehicle *tr = ve.veh->m_pVehicleBeingTowed) {
                tr->m_pTowingVehicle = NULL;
                ve.veh->m_pVehicleBeingTowed = NULL;
            }
        }
    }
}

void SampMaterialSizeToDims(uint8_t materialSize, int &w, int &h)
{
    switch (materialSize) {
        case 10:  w = 32;  h = 32;  return;
        case 20:  w = 64;  h = 32;  return;
        case 30:  w = 64;  h = 64;  return;
        case 40:  w = 128; h = 32;  return;
        case 50:  w = 128; h = 64;  return;
        case 60:  w = 128; h = 128; return;
        case 70:  w = 256; h = 32;  return;
        case 80:  w = 256; h = 64;  return;
        case 90:  w = 256; h = 128; return;
        case 100: w = 256; h = 256; return;
        case 110: w = 512; h = 64;  return;
        case 120: w = 512; h = 128; return;
        case 130: w = 512; h = 256; return;
        case 140: w = 512; h = 512; return;
        default:  w = 256; h = 128; return;
    }
}

struct ObjectMaterialApplyCtx {
    SampObjectEntity *oe = nullptr;
    uint8_t targetSlot = 0;
    uint8_t currentIdx = 0;
    RwTexture *newTex = nullptr;
    bool applyColor = false;
    RwRGBA color = {255, 255, 255, 255};
};

RpMaterial *ObjectMaterialReplaceCB(RpMaterial *mat, void *data)
{
    auto *ctx = (ObjectMaterialApplyCtx *)data;
    if (!mat || !ctx || !ctx->oe)
        return mat;
    if (ctx->currentIdx == ctx->targetSlot) {
        bool alreadySaved = false;
        for (const auto &sm : ctx->oe->savedMaterials) {
            if (sm.mat == mat) {
                alreadySaved = true;
                break;
            }
        }
        if (!alreadySaved) {
            SampSavedMaterial sm{};
            sm.mat = mat;
            sm.origTex = RpMaterialGetTexture(mat);
            const RwRGBA *c = RpMaterialGetColor(mat);
            if (c) sm.origColor = *c;
            ctx->oe->savedMaterials.push_back(sm);
        }
        if (ctx->newTex) {
            RpMaterialSetTexture(mat, ctx->newTex);
        }
        if (ctx->applyColor) {
            RpMaterialSetColor(mat, &ctx->color);
        }
    }
    ctx->currentIdx++;
    return mat;
}

RpAtomic *ObjectAtomicApplyMaterialCB(RpAtomic *atomic, void *data)
{
    if (atomic && RpAtomicGetGeometry(atomic)) {
        RpGeometryForAllMaterials(RpAtomicGetGeometry(atomic), ObjectMaterialReplaceCB, data);
    }
    return atomic;
}

void ApplyObjectMaterialSlot(uint16_t objectId, SampObjectEntity &oe, uint8_t slot)
{
    if (!g_samp.rakClient || !oe.active || !oe.obj || !oe.obj->m_pRwObject)
        return;
    if (slot >= SAMP_RAKNET_OBJECT_MATERIAL_SLOTS)
        return;

    samp_raknet_object_material mat{};
    uint32_t rev = 0;
    if (!samp_raknet_client_get_object_material(g_samp.rakClient, objectId, oe.generation, slot, 0, &mat, &rev))
        return;
    if (rev == 0 || rev == oe.materialRevisions[slot])
        return;

    RwTexture *newTex = nullptr;
    bool applyColor = false;
    RwRGBA rwColor = {255, 255, 255, 255};

    if (mat.type == SAMP_RAKNET_OBJECT_MATERIAL_TYPE_DEFAULT) {
        // Look up texture from TXD name or model's TXD
        int32 txdSlot = -1;
        if (mat.txd[0] && std::strcmp(mat.txd, "none") != 0) {
            txdSlot = CTxdStore::FindTxdSlot(mat.txd);
        }
        if (txdSlot < 0 && mat.model > 0 && mat.model < 20000) {
            CBaseModelInfo *mi = CModelInfo::GetModelInfo(mat.model);
            if (mi) txdSlot = mi->GetTexDictionary();
        }
        if (txdSlot >= 0 && mat.texture[0] && std::strcmp(mat.texture, "none") != 0) {
            if (!CTxdStore::GetTxd(txdSlot)) {
                CStreaming::RequestModel(txdSlot + RESOURCE_ID_TXD, STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
            }
            RwTexDictionary *txd = CTxdStore::GetTxd(txdSlot);
            if (txd) {
                newTex = RwTexDictionaryFindNamedTexture(txd, mat.texture);
            }
        }
        if (mat.material_color != 0) {
            applyColor = true;
            rwColor.alpha = (RwUInt8)((mat.material_color >> 24) & 0xFFu);
            rwColor.red   = (RwUInt8)((mat.material_color >> 16) & 0xFFu);
            rwColor.green = (RwUInt8)((mat.material_color >> 8) & 0xFFu);
            rwColor.blue  = (RwUInt8)(mat.material_color & 0xFFu);
        }
    } else if (mat.type == SAMP_RAKNET_OBJECT_MATERIAL_TYPE_TEXT) {
#if defined(__APPLE__) || defined(__EMSCRIPTEN__)
        int w = 256, h = 128;
        SampMaterialSizeToDims(mat.material_size, w, h);
        std::string utf8 = Cp1251ToUtf8(mat.text);
        RwTexture *textTex = SampFont_CreateMaterialTextTexture(
            w, h, mat.font, mat.font_size, mat.bold != 0,
            mat.material_color, mat.background_color, mat.alignment, utf8.c_str());
        if (textTex) {
            if (oe.ownedMaterialTextures[slot]) {
                RwTextureDestroy(oe.ownedMaterialTextures[slot]);
            }
            oe.ownedMaterialTextures[slot] = textTex;
            newTex = textTex;
            applyColor = true;
            rwColor = {255, 255, 255, 255};
        }
#endif
    }

    if (newTex || applyColor) {
        ObjectMaterialApplyCtx ctx{};
        ctx.oe = &oe;
        ctx.targetSlot = slot;
        ctx.currentIdx = 0;
        ctx.newTex = newTex;
        ctx.applyColor = applyColor;
        ctx.color = rwColor;

        RwObject *rwObj = oe.obj->m_pRwObject;
        if (RwObjectGetType(rwObj) == rpATOMIC) {
            ObjectAtomicApplyMaterialCB((RpAtomic *)rwObj, &ctx);
        } else if (RwObjectGetType(rwObj) == rpCLUMP) {
            RpClumpForAllAtomics((RpClump *)rwObj, ObjectAtomicApplyMaterialCB, &ctx);
        }
    }
    oe.materialRevisions[slot] = rev;
}

void ApplyAllObjectMaterials(uint16_t objectId, SampObjectEntity &oe)
{
    for (uint8_t slot = 0; slot < SAMP_RAKNET_OBJECT_MATERIAL_SLOTS; ++slot) {
        ApplyObjectMaterialSlot(objectId, oe, slot);
    }
}

int32 SampBoneToGtaBoneTag(uint32_t sampBone)
{
    switch (sampBone) {
        case 1:  return 3;   // Spine (BONETAG_SPINE1)
        case 2:  return 5;   // Head (BONETAG_HEAD)
        case 3:  return 32;  // Left upper arm
        case 4:  return 22;  // Right upper arm
        case 5:  return 34;  // Left hand
        case 6:  return 24;  // Right hand
        case 7:  return 41;  // Left thigh
        case 8:  return 51;  // Right thigh
        case 9:  return 43;  // Left foot
        case 10: return 53;  // Right foot
        case 11: return 52;  // Right calf
        case 12: return 42;  // Left calf
        case 13: return 33;  // Left forearm
        case 14: return 23;  // Right forearm
        case 15: return 31;  // Left clavicle
        case 16: return 21;  // Right clavicle
        case 17: return 4;   // Neck
        case 18: return 8;   // Jaw
        default: return 3;
    }
}

void HandleAttachedObjectEvent(const samp_raknet_attached_object_event &ev)
{
    if (ev.index >= 10u)
        return;
    auto &slots = g_samp.attachedObjects[ev.player_id];
    auto &slot = slots[ev.index];
    DestroyAttachedObjectSlot(slot);

    if (ev.action == SAMP_RAKNET_ATTACHED_OBJECT_ACTION_SET) {
        slot.active = true;
        slot.model = ev.model;
        slot.bone = ev.bone;
        std::memcpy(slot.offset, ev.offset, sizeof(slot.offset));
        std::memcpy(slot.rotation, ev.rotation, sizeof(slot.rotation));
        std::memcpy(slot.scale, ev.scale, sizeof(slot.scale));
        if (slot.scale[0] == 0.0f && slot.scale[1] == 0.0f && slot.scale[2] == 0.0f) {
            slot.scale[0] = slot.scale[1] = slot.scale[2] = 1.0f;
        }
        slot.color1 = ev.color1;
        slot.color2 = ev.color2;
    }
}

void UpdateAttachedObjects()
{
    for (auto &kv : g_samp.attachedObjects) {
        uint16_t playerId = kv.first;
        CPed *ped = nullptr;
        if (playerId == g_samp.localPlayerId) {
            ped = FindPlayerPed();
        } else {
            auto it = g_samp.remotePlayers.find(playerId);
            if (it != g_samp.remotePlayers.end() && it->second.streamedIn) {
                ped = it->second.ped;
            }
        }

        RpHAnimHierarchy *hier = nullptr;
        if (ped && ped->m_pRwObject && RwObjectGetType(ped->m_pRwObject) == rpCLUMP) {
            hier = GetAnimHierarchyFromSkinClump((RpClump *)ped->m_pRwObject);
        }

        for (auto &slot : kv.second) {
            if (!slot.active)
                continue;
            if (slot.obj && !IsObjectLive(slot.obj)) {
                slot.obj = nullptr;
            }
            if (!ped || !hier) {
                if (slot.obj) {
                    CWorld::Remove(slot.obj);
                    delete slot.obj;
                    slot.obj = nullptr;
                }
                continue;
            }

            if (!slot.obj) {
                if (!EnsureModelLoaded((int32_t)slot.model))
                    continue;
                CObject *obj = CObject::Create((int32_t)slot.model, true);
                if (!obj)
                    continue;
                obj->ObjectCreatedBy = MISSION_OBJECT;
                obj->SetIsStatic(true);
                obj->SetUsesCollision(false);
                obj->SetPosition(ped->GetPosition());
                CWorld::Add(obj);
                slot.obj = obj;
            }

            int32 boneTag = SampBoneToGtaBoneTag(slot.bone);
            int32 boneIdx = RpHAnimIDGetIndex(hier, boneTag);
            if (boneIdx < 0)
                boneIdx = 0;
            RwMatrix *boneMats = RpHAnimHierarchyGetMatrixArray(hier);
            if (!boneMats)
                continue;

            RwMatrix mat = boneMats[boneIdx];
            RwV3d off = {slot.offset[0], slot.offset[1], slot.offset[2]};
            RwV3d sc = {slot.scale[0], slot.scale[1], slot.scale[2]};
            RwV3d axX = {1.0f, 0.0f, 0.0f};
            RwV3d axY = {0.0f, 1.0f, 0.0f};
            RwV3d axZ = {0.0f, 0.0f, 1.0f};

            RwMatrixTranslate(&mat, &off, rwCOMBINEPRECONCAT);
            if (slot.rotation[0] != 0.0f) RwMatrixRotate(&mat, &axX, slot.rotation[0], rwCOMBINEPRECONCAT);
            if (slot.rotation[1] != 0.0f) RwMatrixRotate(&mat, &axY, slot.rotation[1], rwCOMBINEPRECONCAT);
            if (slot.rotation[2] != 0.0f) RwMatrixRotate(&mat, &axZ, slot.rotation[2], rwCOMBINEPRECONCAT);
            if (sc.x != 1.0f || sc.y != 1.0f || sc.z != 1.0f) {
                RwMatrixScale(&mat, &sc, rwCOMBINEPRECONCAT);
            }

            slot.obj->SetMatrix(CMatrix(&mat, false));
            slot.obj->UpdateRwMatrix();
            slot.obj->UpdateRwFrame();
            slot.obj->RemoveAndAdd();
        }
    }
}

// ---- SA-MP 0.3.7-R5 Bidirectional Animation Table (1..1812) & Playback Engine ----
static std::unordered_map<uint64_t, uint16_t> g_sampAnimReverseMap;
struct SampHierCacheEntry {
    uint32_t hashKey = 0;
    uint16_t animId = 0;
};
static std::unordered_map<const CAnimBlendHierarchy *, SampHierCacheEntry> g_sampHierToIdxCache;

void EnsureSampAnimReverseMap()
{
    if (!g_sampAnimReverseMap.empty())
        return;
    g_sampAnimReverseMap.reserve(kSampAnimCount * 2u);
    for (uint16_t i = 1; i <= kSampAnimCount; ++i) {
        const SampAnimEntry &e = kSampAnimTable[i];
        uint64_t key = ((uint64_t)CKeyGen::GetUppercaseKey(e.lib) << 32) |
                       (uint64_t)CKeyGen::GetUppercaseKey(e.name);
        g_sampAnimReverseMap.emplace(key, i);
    }
}

uint16_t FindSampAnimIndexForHierarchy(CAnimBlendHierarchy *hier)
{
    if (!hier)
        return 0;
    uint32_t hkey = hier->GetHashKey();
    auto cit = g_sampHierToIdxCache.find(hier);
    if (cit != g_sampHierToIdxCache.end() && cit->second.hashKey == hkey)
        return cit->second.animId;

    EnsureSampAnimReverseMap();
    int32 slot = (int32)(hier - CAnimManager::ms_aAnimations);
    uint16_t found = 0;
    if (slot >= 0 && slot < NUM_ANIMATIONS) {
        for (int32 b = 0; b < NUM_ANIM_BLOCKS; ++b) {
            const CAnimBlock &blk = CAnimManager::ms_aAnimBlocks[b];
            if (!blk.m_loaded || blk.m_numAnims <= 0)
                continue;
            if (slot >= blk.m_animIndex && slot < blk.m_animIndex + blk.m_numAnims) {
                uint64_t key = ((uint64_t)CKeyGen::GetUppercaseKey(blk.m_name) << 32) | (uint64_t)hkey;
                auto it = g_sampAnimReverseMap.find(key);
                if (it != g_sampAnimReverseMap.end())
                    found = it->second;
                break;
            }
        }
    }
    g_sampHierToIdxCache[hier] = SampHierCacheEntry{hkey, found};
    return found;
}

bool SampAnimIsLocomotion(uint16_t animId)
{
    if (animId < 1 || animId > kSampAnimCount)
        return false;
    const SampAnimEntry &e = kSampAnimTable[animId];
    if (std::strcmp(e.lib, "PED") != 0)
        return false;
    const char *n = e.name;
    return std::strcmp(n, "IDLE_STANCE") == 0 ||
           std::strncmp(n, "WALK_", 5) == 0 ||
           std::strncmp(n, "RUN_", 4) == 0 ||
           std::strncmp(n, "SPRINT_", 7) == 0 ||
           std::strncmp(n, "JOG_", 4) == 0 ||
           std::strncmp(n, "WOMAN_", 6) == 0 ||
           std::strncmp(n, "TURN_", 5) == 0 ||
           std::strncmp(n, "IDLESTANCE_", 11) == 0 ||
           std::strcmp(n, "PLAYER_SNEAK") == 0 ||
           std::strcmp(n, "PLAYER_SNEAK_WALKSTART") == 0;
}

bool SampAnimShouldDefaultLoop(uint16_t animId)
{
    if (animId < 1 || animId > kSampAnimCount)
        return false;
    const SampAnimEntry &e = kSampAnimTable[animId];
    const char *n = e.name;
    // One-shot locomotion transitions must NEVER default-loop (otherwise ped repeatedly brakes/starts in place)
    if (std::strstr(n, "_STOP") != nullptr ||
        std::strstr(n, "_START") != nullptr ||
        std::strstr(n, "WALKSTART") != nullptr ||
        std::strstr(n, "LAND") != nullptr ||
        std::strstr(n, "LAUNCH") != nullptr)
        return false;
    if (SampAnimIsLocomotion(animId))
        return true;
    if (std::strcmp(e.lib, "SWIM") == 0 || std::strcmp(e.lib, "DANCING") == 0)
        return true;
    return std::strstr(n, "LOOP") != nullptr ||
           std::strstr(n, "IDLE") != nullptr ||
           std::strstr(n, "GLIDE") != nullptr ||
           std::strstr(n, "FALL_FALL") != nullptr ||
           std::strstr(n, "FALL_SKYDIVE") != nullptr ||
           std::strstr(n, "CROUCH") != nullptr ||
           std::strstr(n, "DUCK") != nullptr ||
           std::strstr(n, "SPRINT") != nullptr ||
           std::strstr(n, "DRIVE") != nullptr ||
           std::strstr(n, "BIKE") != nullptr;
}

void GetLocalPedSampAnim(CPed *ped, int16_t &outAnimId, int16_t &outFlags)
{
    outAnimId = 1189;  // PED:IDLE_STANCE
    outFlags = (int16_t)0x8004u;
    if (!ped || !ped->m_pRwObject)
        return;

    CAnimBlendAssociation *bestAssoc = nullptr;
    uint16_t bestIdx = 0;
    float bestScore = -1.0f;

    RpClump *clump = (RpClump *)ped->m_pRwObject;
    for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(clump);
         a != nullptr;
         a = RpAnimBlendGetNextAssociation(a)) {
        if (a->IsFlagSet(ABA_FLAG_FACIAL))
            continue;
        float blend = a->GetBlendAmount();
        if (!std::isfinite(blend) || blend <= 0.05f)
            continue;
        if (!a->IsFlagSet(ABA_FLAG_ISPLAYING) && !a->IsFlagSet(ABA_FLAG_ISPARTIAL) && blend < 0.5f)
            continue;
        uint16_t idx = FindSampAnimIndexForHierarchy(a->GetAnimHierarchy());
        if (idx == 0)
            continue;

        float score = blend;
        if (idx != 1189u)
            score += 0.50f;  // Any active motion/action beats base idle as soon as it blends in
        if (!SampAnimIsLocomotion(idx))
            score += 1.00f;  // Jumps, falls, fights, shooting, swimming, /anim beat background walk/run
        if (a->IsFlagSet(ABA_FLAG_ISPARTIAL))
            score += 0.35f;  // Partial upper-body actions (shooting, reloading, carry, handsup) win

        if (score > bestScore) {
            bestScore = score;
            bestAssoc = a;
            bestIdx = idx;
        }
    }

    if (bestAssoc && bestIdx > 0) {
        outAnimId = (int16_t)bestIdx;
        float bd = std::fabs(bestAssoc->GetBlendDelta());
        uint16_t deltaByte = (std::isfinite(bd) && bd >= 1.0f && bd <= 64.0f) ? (uint16_t)std::lround(bd) : 4u;
        uint16_t flags = (uint16_t)(0x8000u | (deltaByte & 0xFFu));
        if (bestAssoc->IsFlagSet(ABA_FLAG_ISLOOPED))
            flags |= 0x1000u;
        if (bestAssoc->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
            flags |= 0x0100u;
        if (bestAssoc->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
            flags |= 0x0200u;
        if (!bestAssoc->IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE))
            flags |= 0x0400u;
        outFlags = (int16_t)flags;
        return;
    }

    // Fallback when no mapped association was active yet
    if (ped->GetMoveSpeed().MagnitudeSqr() > 0.0004f)
        outAnimId = 1231;  // PED:RUN_PLAYER
}

uint8_t GetLocalPedSpecialAction(CPed *ped)
{
    if (!ped)
        return 0;
    if (ped->GetPedIntelligence()) {
        if (ped->GetPedIntelligence()->GetTaskJetPack() != nullptr)
            return 2;  // SPECIAL_ACTION_USEJETPACK
        if (ped->m_nPedFlags.bIsDucking || ped->GetPedIntelligence()->GetTaskDuck(false) != nullptr)
            return 1;  // SPECIAL_ACTION_DUCK
    }
    return g_samp.localServerSpecialAction;
}

void EnsureSampAnimBlockRef(int32 blockIdx)
{
    if (blockIdx <= 0 || blockIdx >= NUM_ANIM_BLOCKS)
        return;
    if (g_samp.referencedAnimBlocks.insert(blockIdx).second) {
        CAnimManager::AddAnimBlockRef(blockIdx);
    }
}

void QueuePendingAnim(PendingPedAnim *slot, const char *lib, const char *name,
                      float delta, bool loop, bool lockX, bool lockY, bool freeze,
                      int32_t time, bool useTask, bool isPartial)
{
    if (!slot || !lib || !name)
        return;
    slot->active = true;
    slot->useTask = useTask;
    slot->isPartial = isPartial;
    snprintf(slot->lib, sizeof(slot->lib), "%s", lib);
    snprintf(slot->name, sizeof(slot->name), "%s", name);
    slot->delta = delta > 0.0f ? delta : 4.0f;
    slot->loop = loop;
    slot->lockX = lockX;
    slot->lockY = lockY;
    slot->freeze = freeze;
    slot->time = time;
    slot->requestedMs = NowMs();
}

bool ApplyPedAnimationEx(CPed *ped, const char *lib, const char *name,
                         float delta, bool loop, bool lockX, bool lockY, bool freeze,
                         int32_t time, bool useTask, bool isPartial, PendingPedAnim *pendingSlot)
{
    if (!ped || !ped->m_pRwObject || !lib || !lib[0] || !name || !name[0])
        return false;
    int32 blockIdx = CAnimManager::GetAnimationBlockIndex(lib);
    if (blockIdx < 0)
        return false;
    CAnimBlock *blk = CAnimManager::GetAnimationBlock(blockIdx);
    if (!blk)
        return false;
    if (!blk->m_loaded) {
        CStreaming::RequestAnimations(blockIdx, STRFLAG_PRIORITY_LOAD);
#ifndef __EMSCRIPTEN__
        CStreaming::LoadAllRequestedModels(true);
#endif
    }
    if (!blk->m_loaded) {
        QueuePendingAnim(pendingSlot, lib, name, delta, loop, lockX, lockY, freeze, time, useTask, isPartial);
        return false;
    }

    EnsureSampAnimBlockRef(blockIdx);
    CAnimBlendHierarchy *hier = CAnimManager::GetAnimation(name, blk);
    if (!hier || hier->GetAnimSequences() == nullptr)
        return false;

    if (pendingSlot)
        pendingSlot->active = false;

    float safeDelta = (std::isfinite(delta) && delta > 0.0f && delta <= 100.0f) ? delta : 4.0f;
    int32 flags = ABA_FLAG_ISPLAYING;
    if (isPartial)
        flags |= ABA_FLAG_ISPARTIAL;
    if (loop || (time > 0 && !freeze))
        flags |= ABA_FLAG_ISLOOPED;
    if (lockX)
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    if (lockY)
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    if (!freeze)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;

    if (useTask && ped->GetPedIntelligence() &&
        std::strlen(name) < ANIM_NAME_LENGTH && std::strlen(blk->m_name) < ANIM_BLOCK_NAME_LENGTH) {
        int32 taskFlags = ABA_FLAG_ISPARTIAL;
        if (loop || (time > 0 && !freeze))
            taskFlags |= ABA_FLAG_ISLOOPED;
        if (lockX)
            taskFlags |= ABA_FLAG_CANEXTRACTVELOCITY;
        if (lockY)
            taskFlags |= ABA_FLAG_CANEXTRACTXVELOCITY;
        if (!freeze)
            taskFlags |= ABA_FLAG_ISFINISHAUTOREMOVE;
        if (isPartial)
            taskFlags |= ABA_FLAG_USER3;

        CTaskSimpleRunNamedAnim *task = new CTaskSimpleRunNamedAnim(
            name, blk->m_name, taskFlags, safeDelta, time > 0 ? time : -1,
            /*bDontInterrupt=*/false, /*bRunInSequence=*/false,
            /*bOffsetAtEnd=*/false, /*bHoldLastFrame=*/freeze);
        if (isPartial) {
            ped->GetPedIntelligence()->AddTaskSecondaryPartialAnim(task);
        } else {
            ped->GetPedIntelligence()->AddTaskPrimary(task, true);
        }
        return true;
    }

    RpClump *clump = (RpClump *)ped->m_pRwObject;
    CAnimBlendAssociation *existing = RpAnimBlendClumpGetAssociation(clump, false, hier);
    if (existing && existing->GetBlendAmount() > 0.25f &&
        existing->IsFlagSet(ABA_FLAG_ISPLAYING) &&
        existing->IsFlagSet(ABA_FLAG_ISLOOPED) == ((flags & ABA_FLAG_ISLOOPED) != 0)) {
        // Keep current cycle smoothly running without popping back to frame 0
        if (existing->GetBlendDelta() < 0.0f) {
            existing->SetBlendDelta((1.0f - existing->GetBlendAmount()) * safeDelta);
            existing->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
        return true;
    }

    CAnimBlendAssociation *assoc = CAnimManager::BlendAnimation(clump, hier, flags, safeDelta);
    if (assoc) {
        if (loop)
            assoc->SetFlag(ABA_FLAG_ISLOOPED);
        else
            assoc->ClearFlag(ABA_FLAG_ISLOOPED);
        if (freeze)
            assoc->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    }
    return assoc != nullptr;
}

void ApplyPedAnimation(CPed *ped, const char *lib, const char *name, float delta, bool loop, bool freeze)
{
    ApplyPedAnimationEx(ped, lib, name, delta, loop, false, false, freeze, 0, true, false, nullptr);
}

void ClearPedAnimations(CPed *ped, PendingPedAnim *pendingSlot = nullptr)
{
    if (pendingSlot)
        pendingSlot->active = false;
    if (!ped || !ped->m_pRwObject)
        return;
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        CTask *primary = intel->GetTaskManager().GetTask(TASK_PRIORITY_PRIMARY);
        if (primary) {
            int ttype = primary->GetTaskType();
            if (ttype == CTaskTypes::TASK_SIMPLE_NAMED_ANIM ||
                ttype == CTaskTypes::TASK_SIMPLE_ANIM ||
                ttype == CTaskTypes::TASK_SIMPLE_JETPACK) {
                intel->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_PRIMARY, true);
            }
        }
        intel->GetTaskManager().SetTaskSecondary(nullptr, TASK_SECONDARY_PARTIAL_ANIM);
        intel->ClearTaskDuckSecondary();
    }
    RpClump *clump = (RpClump *)ped->m_pRwObject;
    RpAnimBlendClumpRemoveAssociations(clump, ABA_FLAG_ISPARTIAL);
    AssocGroupId grp = (ped->m_motionAnimGroup >= 0 && ped->m_motionAnimGroup < ANIM_NUM_ASSOCGROUPS)
                           ? ped->m_motionAnimGroup
                           : ANIM_STD_PED;
    CAnimManager::BlendAnimation(clump, grp, ANIM_STD_IDLE, 8.0f);
}

void ApplyPedSpecialAction(CPed *ped, uint8_t action, bool isLocal,
                           uint8_t &appliedAction, PendingPedAnim *pendingSlot)
{
    if (!ped || !ped->m_pRwObject)
        return;
    if (action == appliedAction)
        return;

    // Clean up previous special action before switching
    if (appliedAction == 1u && action != 1u) {
        if (ped->GetPedIntelligence())
            ped->GetPedIntelligence()->ClearTaskDuckSecondary();
    } else if (appliedAction == 2u && action != 2u) {
        if (ped->GetPedIntelligence() && ped->GetPedIntelligence()->GetTaskJetPack())
            ped->GetPedIntelligence()->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_PRIMARY, true);
    } else if (appliedAction != 0u && action == 0u) {
        ClearPedAnimations(ped, pendingSlot);
    }

    switch (action) {
        case 0:  // SPECIAL_ACTION_NONE
            if (appliedAction != 1u && appliedAction != 2u && appliedAction != 0u)
                ClearPedAnimations(ped, pendingSlot);
            break;
        case 1:  // SPECIAL_ACTION_DUCK
            if (ped->GetPedIntelligence() && !ped->GetPedIntelligence()->GetTaskDuck(false)) {
                ped->GetPedIntelligence()->AddTaskSecondaryDuck(
                    new CTaskSimpleDuck(DUCK_SCRIPT_CONTROLLED, 0, -1));
            }
            break;
        case 2:  // SPECIAL_ACTION_USEJETPACK
            if (ped->GetPedIntelligence() && !ped->GetPedIntelligence()->GetTaskJetPack()) {
                ped->GetPedIntelligence()->AddTaskPrimary(
                    new CTaskSimpleJetPack(nullptr, 10.0f, 0, nullptr), true);
            }
            break;
        case 5:  // SPECIAL_ACTION_DANCE1
            ApplyPedAnimationEx(ped, "DANCING", "dance_loop", 4.0f, true, false, false, false, 0, true, false, pendingSlot);
            break;
        case 6:  // SPECIAL_ACTION_DANCE2
            ApplyPedAnimationEx(ped, "DANCING", "DAN_Loop_A", 4.0f, true, false, false, false, 0, true, false, pendingSlot);
            break;
        case 7:  // SPECIAL_ACTION_DANCE3
            ApplyPedAnimationEx(ped, "DANCING", "dnce_M_a", 4.0f, true, false, false, false, 0, true, false, pendingSlot);
            break;
        case 8:  // SPECIAL_ACTION_DANCE4
            ApplyPedAnimationEx(ped, "DANCING", "dnce_M_b", 4.0f, true, false, false, false, 0, true, false, pendingSlot);
            break;
        case 10:  // SPECIAL_ACTION_HANDSUP
            ApplyPedAnimationEx(ped, "PED", "handsup", 4.0f, false, false, false, true, 0, true, false, pendingSlot);
            break;
        case 11:  // SPECIAL_ACTION_USECELLPHONE
            ApplyPedAnimationEx(ped, "PED", "phone_talk", 4.0f, true, false, false, false, 0, true, true, pendingSlot);
            break;
        case 13:  // SPECIAL_ACTION_STOPUSECELLPHONE
            ApplyPedAnimationEx(ped, "PED", "phone_out", 4.0f, false, false, false, false, 0, true, true, pendingSlot);
            break;
        case 20:  // SPECIAL_ACTION_DRINK_BEER
        case 22:  // SPECIAL_ACTION_DRINK_WINE
        case 23:  // SPECIAL_ACTION_DRINK_SPRUNK
            ApplyPedAnimationEx(ped, "BAR", "dnk_stndM_loop", 4.0f, false, false, false, false, 0, true, true, pendingSlot);
            break;
        case 21:  // SPECIAL_ACTION_SMOKE_CIGGY
            ApplyPedAnimationEx(ped, "SMOKING", "M_smk_in", 4.0f, false, false, false, false, 0, true, true, pendingSlot);
            break;
        case 24:  // SPECIAL_ACTION_CUFFED
            ApplyPedAnimationEx(ped, "PED", "handsup", 4.0f, false, false, false, true, 0, true, true, pendingSlot);
            break;
        case 25:  // SPECIAL_ACTION_CARRY
            ApplyPedAnimationEx(ped, "CARRY", "crry_prtial", 4.0f, false, false, false, true, 0, true, true, pendingSlot);
            break;
        case 68:  // SPECIAL_ACTION_PISSING
            ApplyPedAnimationEx(ped, "PAULNMAC", "Piss_loop", 4.0f, true, false, false, false, 0, true, false, pendingSlot);
            break;
        default:
            break;
    }

    appliedAction = action;
    if (isLocal) {
        g_samp.localServerSpecialAction = (action == 13u) ? 0u : action;
    }
}

void ProcessPendingAnimations()
{
    uint32_t now = NowMs();
    auto pump = [&](CPed *ped, PendingPedAnim &p) {
        if (!p.active)
            return;
        if (!ped || !IsPedLive(ped) || !ped->m_pRwObject || (now - p.requestedMs) > 6000u) {
            p.active = false;
            return;
        }
        int32 blkIdx = CAnimManager::GetAnimationBlockIndex(p.lib);
        if (blkIdx < 0) {
            p.active = false;
            return;
        }
        CAnimBlock *blk = CAnimManager::GetAnimationBlock(blkIdx);
        if (blk && blk->m_loaded) {
            PendingPedAnim copy = p;
            p.active = false;
            ApplyPedAnimationEx(ped, copy.lib, copy.name, copy.delta, copy.loop,
                                copy.lockX, copy.lockY, copy.freeze, copy.time,
                                copy.useTask, copy.isPartial, nullptr);
        }
    };

    pump(FindPlayerPed(), g_samp.localPendingAnim);
    for (auto &kv : g_samp.remotePlayers) {
        if (kv.second.streamedIn && kv.second.ped)
            pump(kv.second.ped, kv.second.pendingAnim);
    }
    for (auto &kv : g_samp.actors) {
        auto &ac = kv.second;
        if (!ac.active || !ac.ped)
            continue;
        if (!IsPedLive(ac.ped)) {
            ac.ped = nullptr;
            ac.active = false;
            continue;
        }
        ac.ped->m_nPedFlags.bStayInSamePlace = true;
        ac.ped->m_nPhysicalFlags.bCoorsFrozenByScript = true;
        ac.ped->m_nPhysicalFlags.bDoGravity = false;
        ac.ped->m_nPhysicalFlags.bInfiniteMass = true;
        ac.ped->m_nFlags.bOffscreen = false;
        ac.ped->SetPosition(CVector(ac.pos[0], ac.pos[1], ac.pos[2]));
        ac.ped->SetMoveSpeed(0.0f, 0.0f, 0.0f);
        ac.ped->m_extractedVelocity = CVector(0.0f, 0.0f, 0.0f);
        float rad = ac.headingDeg * kDegToRad;
        ac.ped->m_fCurrentHeading = rad;
        ac.ped->m_fDesiredHeading = rad;
        ac.ped->SetHeading(rad);
        ac.ped->UpdateRwMatrix();
        ac.ped->UpdateRwFrame();
        pump(ac.ped, ac.pendingAnim);
    }
}

void UpdateObjectAttachments()
{
    for (auto &kv : g_samp.objects) {
        auto &oe = kv.second;
        if (!oe.active || !oe.obj || !oe.hasAttachment)
            continue;
        if (!IsObjectLive(oe.obj)) {
            oe.obj = nullptr;
            oe.active = false;
            continue;
        }

        CEntity *parent = nullptr;
        if (oe.attachmentType == SAMP_RAKNET_OBJECT_ATTACH_VEHICLE) {
            auto vit = g_samp.vehicles.find(oe.attachmentParentId);
            if (vit != g_samp.vehicles.end() && vit->second.active && IsVehicleLive(vit->second.veh))
                parent = vit->second.veh;
        } else if (oe.attachmentType == SAMP_RAKNET_OBJECT_ATTACH_PLAYER) {
            if (oe.attachmentParentId == g_samp.localPlayerId) {
                parent = FindPlayerPed();
            } else {
                auto pit = g_samp.remotePlayers.find(oe.attachmentParentId);
                if (pit != g_samp.remotePlayers.end() && pit->second.streamedIn && IsPedLive(pit->second.ped))
                    parent = pit->second.ped;
            }
        } else if (oe.attachmentType == SAMP_RAKNET_OBJECT_ATTACH_OBJECT) {
            auto oit = g_samp.objects.find(oe.attachmentParentId);
            if (oit != g_samp.objects.end() && oit->second.active && IsObjectLive(oit->second.obj))
                parent = oit->second.obj;
        }
        if (!parent)
            continue;

        RwMatrix parentMat{};
        parent->GetMatrix().UpdateMatrix(&parentMat);
        RwV3d off = {oe.attachmentOffset[0], oe.attachmentOffset[1], oe.attachmentOffset[2]};
        RwV3d axX = {1.0f, 0.0f, 0.0f};
        RwV3d axY = {0.0f, 1.0f, 0.0f};
        RwV3d axZ = {0.0f, 0.0f, 1.0f};
        RwMatrixTranslate(&parentMat, &off, rwCOMBINEPRECONCAT);
        if (oe.attachmentRot[0] != 0.0f) RwMatrixRotate(&parentMat, &axX, oe.attachmentRot[0], rwCOMBINEPRECONCAT);
        if (oe.attachmentRot[1] != 0.0f) RwMatrixRotate(&parentMat, &axY, oe.attachmentRot[1], rwCOMBINEPRECONCAT);
        if (oe.attachmentRot[2] != 0.0f) RwMatrixRotate(&parentMat, &axZ, oe.attachmentRot[2], rwCOMBINEPRECONCAT);
        oe.obj->SetUsesCollision(false);
        oe.obj->SetMatrix(CMatrix(&parentMat, false));
        oe.obj->UpdateRwMatrix();
        oe.obj->UpdateRwFrame();
        oe.obj->RemoveAndAdd();
    }
}

void UpdateCameraInterpolationAndAttach()
{
    uint32_t now = NowMs();
    bool needUpdate = false;

    if (g_samp.camInterpPosActive) {
        float t = 1.0f;
        if (g_samp.camPosDurationMs > 0) {
            float elapsed = (float)(now - g_samp.camPosStartMs);
            t = std::clamp(elapsed / (float)g_samp.camPosDurationMs, 0.0f, 1.0f);
        }
        // Smoothstep easing for cinematic flyovers
        float s = t * t * (3.0f - 2.0f * t);
        for (int i = 0; i < 3; ++i)
            g_samp.camCurPos[i] = g_samp.camPosFrom[i] + (g_samp.camPosTo[i] - g_samp.camPosFrom[i]) * s;
        if (t >= 1.0f)
            g_samp.camInterpPosActive = false;
        needUpdate = true;
    }

    if (g_samp.camInterpLookActive) {
        float t = 1.0f;
        if (g_samp.camLookDurationMs > 0) {
            float elapsed = (float)(now - g_samp.camLookStartMs);
            t = std::clamp(elapsed / (float)g_samp.camLookDurationMs, 0.0f, 1.0f);
        }
        float s = t * t * (3.0f - 2.0f * t);
        for (int i = 0; i < 3; ++i)
            g_samp.camCurLook[i] = g_samp.camLookFrom[i] + (g_samp.camLookTo[i] - g_samp.camLookFrom[i]) * s;
        if (t >= 1.0f)
            g_samp.camInterpLookActive = false;
        needUpdate = true;
    }

    if (g_samp.camAttachedObjectId != 0xFFFF) {
        auto it = g_samp.objects.find(g_samp.camAttachedObjectId);
        if (it != g_samp.objects.end() && it->second.active && it->second.obj && IsObjectLive(it->second.obj)) {
            CVector p = it->second.obj->GetPosition();
            g_samp.camCurPos[0] = p.x;
            g_samp.camCurPos[1] = p.y;
            g_samp.camCurPos[2] = p.z;
            needUpdate = true;
        }
    }

    if (needUpdate) {
        CVector camPos(g_samp.camCurPos[0], g_samp.camCurPos[1], g_samp.camCurPos[2]);
        CVector lookAt(g_samp.camCurLook[0], g_samp.camCurLook[1], g_samp.camCurLook[2]);
        TheCamera.SetCamPositionForFixedMode(camPos, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(lookAt, 2, 1);
    }
}

void UpdateWorldBoundsAndGravity(float dt)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return;

    if (g_samp.worldBoundsActive) {
        float maxX = g_samp.worldBounds[0];
        float minX = g_samp.worldBounds[1];
        float maxY = g_samp.worldBounds[2];
        float minY = g_samp.worldBounds[3];
        if (maxX > minX && maxY > minY) {
            CVector pos = ped->GetPosition();
            bool clamped = false;
            if (pos.x > maxX) { pos.x = maxX - 0.5f; clamped = true; }
            if (pos.x < minX) { pos.x = minX + 0.5f; clamped = true; }
            if (pos.y > maxY) { pos.y = maxY - 0.5f; clamped = true; }
            if (pos.y < minY) { pos.y = minY + 0.5f; clamped = true; }
            if (clamped) {
                if (CVehicle *sv = GetSeatedVehicle(ped)) {
                    sv->Teleport(pos, false);
                } else {
                    ped->Teleport(pos, false);
                }
            }
        }
    }

    // Apply custom gravity delta if server changed SetGravity away from default 0.008
    if (std::fabs(g_samp.customGravity - 0.008f) > 0.0005f) {
        float diff = (0.008f - g_samp.customGravity) * (dt * 50.0f);
        CVehicle *sv = GetSeatedVehicle(ped);
        CPhysical *target = sv ? (CPhysical *)sv : (CPhysical *)ped;
        if (!target->m_nFlags.bIsStuck) {
            CVector spd = target->GetMoveSpeed();
            spd.z += diff;
            target->SetMoveSpeed(spd);
        }
    }
}

void HandleObjectEvent(const samp_raknet_object_event &ev)
{
    auto &oe = g_samp.objects[ev.object_id];
    if (ev.action == SAMP_RAKNET_OBJECT_ACTION_CREATE) {
        DestroyObjectEntity(oe);
        if (!EnsureModelLoaded(ev.model))
            return;
        CObject *obj = CObject::Create(ev.model, true);
        if (!obj)
            return;
        obj->ObjectCreatedBy = MISSION_OBJECT;
        obj->SetIsStatic(true);
        obj->SetPosition(CVector(ev.pos[0], ev.pos[1], ev.pos[2]));
        (void)obj->GetMatrix();
        obj->SetOrientation(ev.rot[0] * kDegToRad, ev.rot[1] * kDegToRad, ev.rot[2] * kDegToRad);
        CWorld::Add(obj);

        oe.active = true;
        oe.obj = obj;
        oe.model = ev.model;
        oe.generation = ev.object_generation;
        memcpy(oe.pos, ev.pos, sizeof(oe.pos));
        memcpy(oe.rot, ev.rot, sizeof(oe.rot));
        oe.moving = false;
        oe.hasAttachment = ev.has_attachment != 0;
        oe.attachmentType = ev.attachment_type;
        oe.attachmentParentId = ev.attachment_parent_id;
        memcpy(oe.attachmentOffset, ev.attachment_offset, sizeof(oe.attachmentOffset));
        memcpy(oe.attachmentRot, ev.attachment_rot, sizeof(oe.attachmentRot));
        if (ev.materials_count > 0) {
            ApplyAllObjectMaterials(ev.object_id, oe);
        }
    } else if (ev.action == SAMP_RAKNET_OBJECT_ACTION_DESTROY) {
        DestroyObjectEntity(oe);
    } else if (oe.active && oe.obj && IsObjectLive(oe.obj)) {
        if (ev.action == SAMP_RAKNET_OBJECT_ACTION_SET_POS) {
            memcpy(oe.pos, ev.pos, sizeof(oe.pos));
            oe.obj->Teleport(CVector(ev.pos[0], ev.pos[1], ev.pos[2]), false);
        } else if (ev.action == SAMP_RAKNET_OBJECT_ACTION_SET_ROT) {
            memcpy(oe.rot, ev.rot, sizeof(oe.rot));
            (void)oe.obj->GetMatrix();
            oe.obj->SetOrientation(ev.rot[0] * kDegToRad, ev.rot[1] * kDegToRad, ev.rot[2] * kDegToRad);
            oe.obj->UpdateRwMatrix();
            oe.obj->UpdateRwFrame();
            oe.obj->RemoveAndAdd();
        } else if (ev.action == SAMP_RAKNET_OBJECT_ACTION_MOVE) {
            memcpy(oe.moveTo, ev.move_to, sizeof(oe.moveTo));
            oe.moveSpeed = ev.move_speed;
            oe.moving = (ev.move_speed > 0.0001f);
        } else if (ev.action == SAMP_RAKNET_OBJECT_ACTION_STOP) {
            oe.moving = false;
        } else if (ev.action == SAMP_RAKNET_OBJECT_ACTION_ATTACH_PLAYER) {
            oe.hasAttachment = ev.has_attachment != 0;
            oe.attachmentType = ev.attachment_type;
            oe.attachmentParentId = ev.attachment_parent_id;
            memcpy(oe.attachmentOffset, ev.attachment_offset, sizeof(oe.attachmentOffset));
            memcpy(oe.attachmentRot, ev.attachment_rot, sizeof(oe.attachmentRot));
        } else if (ev.action == SAMP_RAKNET_OBJECT_ACTION_SET_MATERIAL) {
            oe.generation = ev.object_generation;
            ApplyObjectMaterialSlot(ev.object_id, oe, ev.material_slot);
        }
    }
}

void HandleRemotePlayerEvent(const samp_raknet_remote_player_event &ev)
{
    auto &rp = g_samp.remotePlayers[ev.player_id];
    if (ev.action == SAMP_RAKNET_REMOTE_PLAYER_ACTION_ADD) {
        DestroyRemotePlayerEntity(rp);
        int32_t skin = ev.skin;
        if (!EnsurePedSkinLoaded(skin)) {
            skin = 0;
            if (!EnsurePedSkinLoaded(0))
                return;
        }
        CCivilianPed *ped = new CCivilianPed(PEDTYPE_CIVMALE, (UInt32)skin);
        if (!ped)
            return;
        ped->SetCharCreatedBy(MISSION_CHAR);
        ped->m_nPedFlags.bStayInSamePlace = true;
        ped->m_nPedFlags.bNoCriticalHits = true;
        ped->m_nPedFlags.bUpdateAnimHeading = false;
        ped->m_eMoveState = PEDMOVE_NONE;
        ped->m_eMoveStateAnim = PEDMOVE_NONE;
        // Remote players are driven 100% by SA-MP network interpolation:
        // disable local physics velocity/gravity/knockback AND clear default CTaskSimpleStandStill
        // (which otherwise sets PEDMOVE_STILL -> BlendAnimation(ANIM_STD_IDLE) every single frame!).
        ped->m_nPhysicalFlags.bCoorsFrozenByScript = true;
        ped->m_nPhysicalFlags.bDoGravity = false;
        ped->m_nPhysicalFlags.bInfiniteMass = true;
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            intel->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_DEFAULT, true);
        }
        ped->SetPosition(CVector(ev.pos[0], ev.pos[1], ev.pos[2]));
        float rad = ev.rotation * kDegToRad;
        ped->m_fCurrentHeading = rad;
        ped->m_fDesiredHeading = rad;
        ped->SetHeading(rad);
        ped->SetIsStanding(true);
        ped->m_nHealth = 100.0f;
        bool overlapLocal = false;
        if (CPlayerPed *lped = FindPlayerPed()) {
            CVector lp = lped->GetPosition();
            if (std::hypot(ev.pos[0] - lp.x, ev.pos[1] - lp.y) < 0.95f && std::fabs(ev.pos[2] - lp.z) < 1.85f) {
                overlapLocal = true;
                ped->SetUsesCollision(false);
            }
        }
        CWorld::Add(ped);

        uint32_t nowMs = NowMs();
        rp.streamedIn = true;
        rp.ped = ped;
        rp.skin = skin;
        rp.fightingStyle = ev.fighting_style ? ev.fighting_style : 4;
        ped->m_nExtraMeleeCombo = rp.fightingStyle;
        memcpy(rp.pos, ev.pos, sizeof(rp.pos));
        memcpy(rp.prevNetPos, ev.pos, sizeof(rp.prevNetPos));
        memcpy(rp.renderedPos, ev.pos, sizeof(rp.renderedPos));
        rp.hasRenderedPos = true;
        memset(rp.vel, 0, sizeof(rp.vel));
        memset(rp.simVel, 0, sizeof(rp.simVel));
        rp.prevNetMs = 0;
        rp.headingDeg = ev.rotation;
        rp.midHeadingDeg = ev.rotation;
        rp.renderedHeadingDeg = ev.rotation;
        rp.obsSpeedMps = 0.0f;
        rp.ghostedForLocalOverlap = overlapLocal;
        rp.trace.Reset();
        rp.health = 100;
        rp.armour = 0;
        rp.specialAction = 0;
        rp.appliedSpecialAction = 0;
        rp.syncAnimId = 0;
        rp.syncAnimFlags = 0;
        rp.appliedSyncAnimId = 0;
        rp.appliedSyncAnimFlags = 0;
        rp.hasRpcAnim = false;
        rp.rpcAnimUntilMs = 0;
        rp.pendingAnim.active = false;
        rp.hasAimSync = false;
        rp.aimingApplied = false;
        rp.passengerDriveBy = false;
        rp.transitState = RemoteVehTransit::None;
        rp.transitVehId = 0xFFFF;
        rp.transitPassenger = false;
        rp.transitStartMs = 0;
        rp.exitIgnoreVehId = 0xFFFF;
        rp.exitIgnoreVehSyncUntilMs = 0;
        rp.surfingVehicleId = 0xFFFF;
        memset(rp.surfingOffsets, 0, sizeof(rp.surfingOffsets));
        rp.lastLocoAnim = -1;
        rp.lastSyncMs = nowMs;
    } else if (ev.action == SAMP_RAKNET_REMOTE_PLAYER_ACTION_REMOVE) {
        DestroyRemotePlayerEntity(rp);
    } else if (ev.action == SAMP_RAKNET_REMOTE_PLAYER_ACTION_DEATH) {
        if (rp.ped && IsPedLive(rp.ped))
            rp.ped->m_nHealth = 0.0f;
        rp.health = 0;
        rp.transitState = RemoteVehTransit::None;
        rp.transitVehId = 0xFFFF;
    } else if (ev.action == SAMP_RAKNET_REMOTE_PLAYER_ACTION_ENTER_VEHICLE) {
        // SA-MP RPC 26: play genuine GTA CTaskComplexEnterCar (walk to door -> open door + sound -> climb in -> close door!)
        if (!rp.streamedIn || !rp.ped || !IsPedLive(rp.ped))
            return;
        auto vit = g_samp.vehicles.find(ev.vehicle_id);
        if (vit == g_samp.vehicles.end() || !vit->second.active || !vit->second.veh || !IsVehicleLive(vit->second.veh))
            return;
        CVehicle *veh = vit->second.veh;
        if (GetSeatedVehicle(rp.ped) == veh)
            return;
        if (rp.transitState == RemoteVehTransit::Entering && rp.transitVehId == ev.vehicle_id)
            return;
        rp.transitState = RemoteVehTransit::Entering;
        rp.transitVehId = ev.vehicle_id;
        rp.transitPassenger = (ev.is_passenger != 0);
        rp.transitStartMs = NowMs();
        rp.exitIgnoreVehId = 0xFFFF;
        rp.exitIgnoreVehSyncUntilMs = 0;
        rp.ghostedForLocalOverlap = false;
        rp.ped->m_nPedFlags.bStayInSamePlace = false;
        rp.ped->m_nPedFlags.bUpdateAnimHeading = true;
        rp.ped->m_nPhysicalFlags.bCoorsFrozenByScript = false;
        rp.ped->m_nPhysicalFlags.bDoGravity = true;
        rp.ped->m_nPhysicalFlags.bInfiniteMass = false;
        rp.ped->SetUsesCollision(true);
        if (CPedIntelligence *intel = rp.ped->GetPedIntelligence()) {
            if (rp.appliedSpecialAction == 1u || intel->GetTaskDuck(false)) {
                intel->ClearTaskDuckSecondary();
                rp.appliedSpecialAction = 0;
            }
            CTask *enterTask = nullptr;
            if (!rp.transitPassenger) {
                enterTask = new CTaskComplexEnterCarAsDriver(veh);
            } else {
                enterTask = new CTaskComplexEnterCarAsPassenger(veh, 0, false);
            }
            intel->GetTaskManager().SetTask(enterTask, TASK_PRIORITY_PRIMARY, false);
        }
    } else if (ev.action == SAMP_RAKNET_REMOTE_PLAYER_ACTION_EXIT_VEHICLE) {
        // SA-MP RPC 154: play genuine GTA CTaskComplexLeaveCar (open door + sound -> step/jump out -> close door!)
        if (!rp.streamedIn || !rp.ped || !IsPedLive(rp.ped))
            return;
        uint32_t nowExit = NowMs();
        if (rp.transitState == RemoteVehTransit::Exiting ||
            (ev.vehicle_id == rp.exitIgnoreVehId && nowExit < rp.exitIgnoreVehSyncUntilMs))
            return;
        CVehicle *veh = GetSeatedVehicle(rp.ped);
        auto vit = g_samp.vehicles.find(ev.vehicle_id);
        if (!veh && vit != g_samp.vehicles.end() && vit->second.active && vit->second.veh && IsVehicleLive(vit->second.veh)) {
            veh = vit->second.veh;
        }
        if (!veh || !IsVehicleLive(veh) || !rp.ped->m_nPedFlags.bInVehicle)
            return;
        // If synced car velocity is near zero (< 2 m/s), zero residual simVel so CanPedStepOutCar() == true
        // and the ped calmly opens the door and steps out instead of diving/rolling out!
        if (vit != g_samp.vehicles.end()) {
            auto &ve = vit->second;
            if (std::hypot(ve.vel[0], ve.vel[1]) < 0.04f) {
                ve.simVel[0] = ve.simVel[1] = ve.simVel[2] = 0.0f;
                veh->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                veh->SetTurnSpeed(0.0f, 0.0f, 0.0f);
            }
        }
        rp.transitState = RemoteVehTransit::Exiting;
        rp.transitVehId = ev.vehicle_id;
        rp.transitStartMs = nowExit;
        rp.exitIgnoreVehId = ev.vehicle_id;
        rp.exitIgnoreVehSyncUntilMs = nowExit + 2400u;
        rp.ghostedForLocalOverlap = false;
        rp.ped->m_nPedFlags.bStayInSamePlace = false;
        rp.ped->m_nPedFlags.bUpdateAnimHeading = true;
        rp.ped->m_nPhysicalFlags.bCoorsFrozenByScript = false;
        rp.ped->m_nPhysicalFlags.bDoGravity = true;
        rp.ped->m_nPhysicalFlags.bInfiniteMass = false;
        rp.ped->SetUsesCollision(true);
        if (CPedIntelligence *intel = rp.ped->GetPedIntelligence()) {
            intel->GetTaskManager().SetTask(new CTaskComplexLeaveCar(veh, 0, 0, false, false),
                                            TASK_PRIORITY_PRIMARY, false);
        }
    }
}

void ApplyRemoteOnfootSync(const samp_raknet_remote_onfoot_sync &sync)
{
    auto it = g_samp.remotePlayers.find(sync.player_id);
    if (it == g_samp.remotePlayers.end() || !it->second.ped || !IsPedLive(it->second.ped))
        return;
    auto &rp = it->second;
    uint32_t now = NowMs();
    bool wasInVehicle = rp.inVehicle;
    uint16_t prevVehId = rp.vehicleId;
    rp.inVehicle = false;
    rp.vehicleId = 0xFFFF;
    rp.seatId = 0;
    rp.passengerDriveBy = false;
    if (wasInVehicle && prevVehId != 0xFFFF) {
        auto ovit = g_samp.vehicles.find(prevVehId);
        if (ovit != g_samp.vehicles.end() && ovit->second.remoteDriverId == sync.player_id) {
            ovit->second.remoteDriverId = 0xFFFF;
        }
    }
    // If remote player cancelled walking to a car door (moved far away from target car), abort Entering transit.
    if (rp.transitState == RemoteVehTransit::Entering) {
        auto vit = g_samp.vehicles.find(rp.transitVehId);
        if (vit == g_samp.vehicles.end() || !vit->second.active || !vit->second.veh || !IsVehicleLive(vit->second.veh)) {
            rp.transitState = RemoteVehTransit::None;
            rp.transitVehId = 0xFFFF;
        } else {
            CVector vp = vit->second.veh->GetPosition();
            float distSq = (sync.position[0] - vp.x) * (sync.position[0] - vp.x) +
                           (sync.position[1] - vp.y) * (sync.position[1] - vp.y);
            if (distSq > 49.0f && (now - rp.transitStartMs) > 600u) {
                rp.transitState = RemoteVehTransit::None;
                rp.transitVehId = 0xFFFF;
            }
        }
    }
    // Store SA-MP vehicle surfing attachment (standing on a streamed vehicle)
    if (sync.surfing_vehicle_id > 0 && sync.surfing_vehicle_id < SAMP_RAKNET_MAX_VEHICLES) {
        rp.surfingVehicleId = sync.surfing_vehicle_id;
        memcpy(rp.surfingOffsets, sync.surfing_offsets, sizeof(rp.surfingOffsets));
    } else {
        rp.surfingVehicleId = 0xFFFF;
    }

    float v[3] = {sync.move_speed[0], sync.move_speed[1], sync.move_speed[2]};
    float vMag = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (vMag < 0.004f && !wasInVehicle && rp.prevNetMs > 0 && now > rp.prevNetMs) {
        uint32_t gapMs = now - rp.prevNetMs;
        if (gapMs >= 15u && gapMs <= 260u) {
            float dx = sync.position[0] - rp.prevNetPos[0];
            float dy = sync.position[1] - rp.prevNetPos[1];
            float dz = sync.position[2] - rp.prevNetPos[2];
            float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (d > 0.06f && d < 6.0f) {
                float inv = 1.0f / ((float)gapMs * 0.05f);
                v[0] = std::clamp(dx * inv, -0.25f, 0.25f);
                v[1] = std::clamp(dy * inv, -0.25f, 0.25f);
                v[2] = std::clamp(dz * inv, -0.25f, 0.25f);
            }
        }
    }

    memcpy(rp.pos, sync.position, sizeof(rp.pos));
    memcpy(rp.vel, v, sizeof(rp.vel));
    memcpy(rp.prevNetPos, sync.position, sizeof(rp.prevNetPos));
    rp.prevNetMs = now;
    rp.headingDeg = sync.rotation;
    rp.health = sync.health;
    rp.armour = sync.armour;
    rp.weapon = sync.current_weapon;
    rp.lrKeys = sync.left_right_keys;
    rp.udKeys = sync.up_down_keys;
    rp.keys = sync.keys;
    rp.specialAction = sync.special_action;
    if (sync.has_animation && sync.animation_id > 0 && sync.animation_id <= kSampAnimCount) {
        rp.syncAnimId = sync.animation_id;
        rp.syncAnimFlags = sync.animation_flags;
    } else {
        // open.mp omits the animation fields (has_animation == 0) when animation_id == 0
        rp.syncAnimId = 0;
        rp.syncAnimFlags = 0;
    }

    if (wasInVehicle || !rp.hasRenderedPos) {
        memcpy(rp.renderedPos, sync.position, sizeof(rp.renderedPos));
        memcpy(rp.simVel, v, sizeof(rp.simVel));
        rp.midHeadingDeg = sync.rotation;
        rp.renderedHeadingDeg = sync.rotation;
        rp.hasRenderedPos = true;
        rp.trace.Reset();
    }
    rp.lastSyncMs = now;

    rp.ped->m_nHealth = (float)sync.health;
    rp.ped->m_nArmour = (float)sync.armour;
}

void ApplyRemoteAimSync(const samp_raknet_remote_aim_sync &aim)
{
    auto it = g_samp.remotePlayers.find(aim.player_id);
    if (it == g_samp.remotePlayers.end() || !it->second.ped || !IsPedLive(it->second.ped))
        return;
    auto &rp = it->second;
    rp.hasAimSync = true;
    rp.lastAimSyncMs = NowMs();
    rp.aimCameraMode = aim.camera_mode;
    rp.aimWeaponState = (uint8_t)((aim.zoom_weapon_state >> 6) & 0x03u);
    memcpy(rp.aimFront, aim.camera_front, sizeof(rp.aimFront));
    memcpy(rp.aimPos, aim.camera_position, sizeof(rp.aimPos));
    rp.aimZ = aim.aim_z;
}

void PushVehicleSnapshot(SampVehicleEntity &ve, uint32_t now,
                         const float pos[3], const float vel[3], const float quat[4],
                         int16_t lrKeys, int16_t udKeys, uint16_t keys, bool unoccupied)
{
    float nq[4];
    NormalizeSampQuat(quat, nq);

    float v[3] = {vel[0], vel[1], vel[2]};
    float vMag = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (vMag < 0.004f && ve.hasRemoteSync && ve.prevNetMs > 0 && now > ve.prevNetMs) {
        uint32_t gapMs = now - ve.prevNetMs;
        if (gapMs >= 15u && gapMs <= 260u) {
            float dx = pos[0] - ve.prevNetPos[0];
            float dy = pos[1] - ve.prevNetPos[1];
            float dz = pos[2] - ve.prevNetPos[2];
            float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (d > 0.08f && d < 18.0f) {
                float inv = 1.0f / ((float)gapMs * 0.05f);
                v[0] = std::clamp(dx * inv, -1.5f, 1.5f);
                v[1] = std::clamp(dy * inv, -1.5f, 1.5f);
                v[2] = std::clamp(dz * inv, -1.5f, 1.5f);
            }
        }
    }

    bool modeSwitch = (ve.isUnoccupiedSync != unoccupied);
    ve.isUnoccupiedSync = unoccupied;

    memcpy(ve.pos, pos, sizeof(ve.pos));
    memcpy(ve.vel, v, sizeof(ve.vel));
    memcpy(ve.quat, nq, sizeof(ve.quat));
    memcpy(ve.prevNetPos, pos, sizeof(ve.prevNetPos));
    ve.prevNetMs = now;
    ve.lrKeys = lrKeys;
    ve.udKeys = udKeys;
    ve.keys = keys;

    if (!ve.hasRemoteSync || modeSwitch || !ve.hasRenderedPose) {
        if (ve.veh && IsVehicleLive(ve.veh)) {
            CVector cp = ve.veh->GetPosition();
            ve.renderedPos[0] = cp.x;
            ve.renderedPos[1] = cp.y;
            ve.renderedPos[2] = cp.z;
            MatrixToSampQuat(ve.veh->GetMatrix(), ve.renderedQuat);
            memcpy(ve.midQuat, ve.renderedQuat, sizeof(ve.midQuat));
            memcpy(ve.simVel, v, sizeof(ve.simVel));
            ve.hasRenderedPose = true;
            ve.trace.Reset();
        }
    }
    ve.hasRemoteSync = true;
    ve.lastRemoteSyncMs = now;
}

void ApplyRemoteVehicleSync(const samp_raknet_remote_vehicle_sync &sync)
{
    uint32_t now = NowMs();
    auto vit = g_samp.vehicles.find(sync.vehicle_id);
    if (vit != g_samp.vehicles.end() && vit->second.veh && IsVehicleLive(vit->second.veh)) {
        auto &ve = vit->second;
        if (ve.veh->pDriver != FindPlayerPed()) {
            PushVehicleSnapshot(ve, now, sync.position, sync.move_speed, sync.rotation,
                                (int16_t)sync.left_right_keys, (int16_t)sync.up_down_keys, sync.keys, false);
            ve.remoteDriverId = sync.player_id;
            if (sync.vehicle_health > 0) {
                ve.health = (float)sync.vehicle_health;
                ve.veh->m_nHealth = (float)sync.vehicle_health;
            }
            ve.veh->m_nVehicleFlags.bSirenOrAlarm = sync.siren ? 1 : 0;
        }
    }

    auto pit = g_samp.remotePlayers.find(sync.player_id);
    if (pit != g_samp.remotePlayers.end() && pit->second.ped && IsPedLive(pit->second.ped)) {
        auto &rp = pit->second;
        // During & right after RPC 154 CTaskComplexLeaveCar, ignore trailing ID_VEHICLE_SYNC for that vehicle
        // so the exiting remote ped is NEVER snapped back into the driver seat before OnFootSync arrives!
        bool exitingSameCar = (sync.vehicle_id == rp.exitIgnoreVehId && now < rp.exitIgnoreVehSyncUntilMs) ||
                              (rp.transitState == RemoteVehTransit::Exiting &&
                               rp.transitVehId == sync.vehicle_id &&
                               (now - rp.transitStartMs) < 2500u);
        if (!exitingSameCar) {
            rp.inVehicle = true;
            rp.vehicleId = sync.vehicle_id;
            rp.seatId = 0;
            rp.passengerDriveBy = false;
            rp.surfingVehicleId = 0xFFFF;
        }
        memcpy(rp.pos, sync.position, sizeof(rp.pos));
        rp.health = sync.health;
        rp.armour = sync.armour;
        rp.lastSyncMs = now;
    }
}

void ApplyRemotePassengerSync(const samp_raknet_remote_passenger_sync &ps)
{
    auto pit = g_samp.remotePlayers.find(ps.player_id);
    if (pit == g_samp.remotePlayers.end() || !pit->second.ped || !IsPedLive(pit->second.ped))
        return;
    auto &rp = pit->second;
    uint32_t now = NowMs();
    bool exitingSameCar = (ps.sync.vehicle_id == rp.exitIgnoreVehId && now < rp.exitIgnoreVehSyncUntilMs) ||
                          (rp.transitState == RemoteVehTransit::Exiting &&
                           rp.transitVehId == ps.sync.vehicle_id &&
                           (now - rp.transitStartMs) < 2500u);
    if (!exitingSameCar) {
        rp.inVehicle = true;
        rp.vehicleId = ps.sync.vehicle_id;
        rp.seatId = (uint8_t)(ps.sync.seat_flags & 0x3Fu);
        if (rp.seatId == 0) rp.seatId = 1;
        rp.passengerDriveBy = ((ps.sync.seat_flags & 0x40u) != 0u);
        rp.surfingVehicleId = 0xFFFF;
    }
    memcpy(rp.pos, ps.sync.position, sizeof(rp.pos));
    rp.health = ps.sync.health;
    rp.armour = ps.sync.armour;
    rp.weapon = (uint8_t)(ps.sync.additional_key_weapon & 0x3Fu);
    rp.lastSyncMs = now;
}

void ApplyRemoteUnoccupiedSync(const samp_raknet_remote_unoccupied_sync &us)
{
    auto vit = g_samp.vehicles.find(us.sync.vehicle_id);
    if (vit == g_samp.vehicles.end() || !vit->second.veh || !IsVehicleLive(vit->second.veh))
        return;
    auto &ve = vit->second;
    CVehicle *veh = ve.veh;
    if (veh->pDriver == FindPlayerPed())
        return;
    // Don't let unoccupied sync fight an active remote driver (but DO accept it immediately once that driver exits!)
    if (ve.hasRemoteSync && !ve.isUnoccupiedSync && ve.remoteDriverId != 0xFFFF &&
        (NowMs() - ve.lastRemoteSyncMs) < 900u)
        return;
    CVector r(us.sync.roll[0], us.sync.roll[1], us.sync.roll[2]);
    CVector f(us.sync.rotation[0], us.sync.rotation[1], us.sync.rotation[2]);
    float q[4];
    if (r.MagnitudeSqr() > 0.25f && f.MagnitudeSqr() > 0.25f) {
        r.Normalise();
        f.Normalise();
        CVector u = CrossProduct(r, f);
        if (u.MagnitudeSqr() > 0.01f) {
            u.Normalise();
            r = CrossProduct(f, u);
            r.Normalise();
            CMatrix m;
            m.GetRight() = r;
            m.GetForward() = f;
            m.GetUp() = u;
            MatrixToSampQuat(m, q);
        } else {
            MatrixToSampQuat(veh->GetMatrix(), q);
        }
    } else {
        MatrixToSampQuat(veh->GetMatrix(), q);
    }
    PushVehicleSnapshot(ve, NowMs(), us.sync.position, us.sync.move_speed, q, 0, 0, 0, true);
    if (us.sync.vehicle_health > 0.0f) {
        ve.health = us.sync.vehicle_health;
        veh->m_nHealth = us.sync.vehicle_health;
    }
}

void ApplyRemoteTrailerSync(const samp_raknet_remote_trailer_sync &ts)
{
    auto vit = g_samp.vehicles.find(ts.sync.vehicle_id);
    if (vit == g_samp.vehicles.end() || !vit->second.veh || !IsVehicleLive(vit->second.veh))
        return;
    auto &ve = vit->second;
    if (ve.veh->pDriver == FindPlayerPed())
        return;
    PushVehicleSnapshot(ve, NowMs(), ts.sync.position, ts.sync.move_speed, ts.sync.quaternion, 0, 0, 0, false);
}

void ApplyRemoteBulletSync(const samp_raknet_remote_bullet_sync &bs)
{
    SampBulletTracer tr{};
    memcpy(tr.origin, bs.origin, sizeof(tr.origin));
    memcpy(tr.hit, bs.hit_position, sizeof(tr.hit));
    tr.expireMs = NowMs() + 180u;
    g_samp.bulletTracers.push_back(tr);
    if (g_samp.bulletTracers.size() > 32)
        g_samp.bulletTracers.erase(g_samp.bulletTracers.begin());

    if (bs.hit_type == 1 && bs.hit_id == g_samp.localPlayerId) {
        g_samp.lastDamagerId = bs.player_id;
        g_samp.lastDamageWeapon = bs.weapon_id;
        g_samp.lastDamagerMs = NowMs();
    }

    // 1:1 SA-MP 0.3.7-R5 remote gunshot dispatch (samp.dll+0xAFA70):
    // Fire real GTA CWeapon::FireInstantHit / FireSniper from shooter bone 24 + fireOffset
    // for authentic muzzle flash, 3D gunshot audio, shell casings, sparks, glass shatter, and blood!
    auto pit = g_samp.remotePlayers.find(bs.player_id);
    if (pit == g_samp.remotePlayers.end() || !pit->second.streamedIn ||
        !pit->second.ped || !IsPedLive(pit->second.ped) || !pit->second.ped->m_pRwObject)
        return;
    CPed *shooter = pit->second.ped;
    if (bs.weapon_id < 22 || bs.weapon_id > 38)
        return;

    eWeaponType wType = (eWeaponType)bs.weapon_id;
    CVector origin(bs.origin[0], bs.origin[1], bs.origin[2]);
    CVector targetPos(bs.hit_position[0], bs.hit_position[1], bs.hit_position[2]);
    CVector barrelPos = origin;
    RwV3d bonePos = {0.0f, 0.0f, 0.0f};
    shooter->GetBonePosition(bonePos, 24u, false);  // BONE_RIGHTHAND (SA-MP R5 samp.dll+0xAF9C0)
    if (std::isfinite(bonePos.x) && std::isfinite(bonePos.y) && std::isfinite(bonePos.z) &&
        (bonePos.x != 0.0f || bonePos.y != 0.0f || bonePos.z != 0.0f)) {
        CVector off(0.0f, 0.0f, 0.15f);
        if (CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo(wType, 1)) {
            CVector fo = wi->GetWeaponFireOffset();
            off = shooter->GetMatrix().GetRight() * fo.x +
                  shooter->GetMatrix().GetForward() * fo.y +
                  shooter->GetMatrix().GetUp() * (fo.z + 0.15f);
        }
        barrelPos = CVector(bonePos.x + off.x, bonePos.y + off.y, bonePos.z + off.z);
    }

    // Resolve target entity (player or vehicle) when hit_type specifies one
    CEntity *targetEnt = nullptr;
    if (bs.hit_type == 1) {
        if (bs.hit_id == g_samp.localPlayerId) {
            targetEnt = FindPlayerPed();
        } else {
            auto tit = g_samp.remotePlayers.find(bs.hit_id);
            if (tit != g_samp.remotePlayers.end() && tit->second.ped && IsPedLive(tit->second.ped))
                targetEnt = tit->second.ped;
        }
    } else if (bs.hit_type == 2) {
        auto vit = g_samp.vehicles.find(bs.hit_id);
        if (vit != g_samp.vehicles.end() && vit->second.veh && IsVehicleLive(vit->second.veh))
            targetEnt = vit->second.veh;
    }

    // Keep local player damage authoritative via server RPC 115 (GiveTakeDamage) if hit_type != 1 on local
    CPlayerPed *lped = FindPlayerPed();
    bool savedProof = false;
    bool guardLocal = (lped != nullptr && !(bs.hit_type == 1 && bs.hit_id == g_samp.localPlayerId));
    if (guardLocal) {
        savedProof = lped->m_nPhysicalFlags.bNotDamagedByBullets;
        lped->m_nPhysicalFlags.bNotDamagedByBullets = true;
    }

    CWeapon tempWeapon(wType, 9999);
    if (wType == WEAPONTYPE_SNIPERRIFLE) {
        tempWeapon.FireSniper(shooter, targetEnt, &targetPos);
    } else {
        tempWeapon.FireInstantHit(shooter, &origin, &barrelPos, targetEnt, &targetPos, nullptr, false, true);
    }

    if (guardLocal) {
        lped->m_nPhysicalFlags.bNotDamagedByBullets = savedProof;
    }
}

void InterpolateRemoteVehicles()
{
    uint32_t now = NowMs();
    CPlayerPed *localPed = FindPlayerPed();
    // Lock dt strictly to GTA's own frame timestep so remote cars stay 100% phase-locked to the camera!
    float dt = std::clamp(CTimer::GetTimeStep() / 50.0f, 0.001f, 0.10f);

    for (auto &kv : g_samp.vehicles) {
        auto &ve = kv.second;
        if (!ve.active || !ve.veh)
            continue;
        if (!IsVehicleLive(ve.veh)) {
            ve.veh = nullptr;
            ve.active = false;
            ve.remotePhysicsLocked = false;
            ve.hasRemoteSync = false;
            continue;
        }
        // Always release physics lock immediately if local player takes the driver seat
        if (localPed && ve.veh->pDriver == localPed) {
            UnlockRemoteVehiclePhysics(ve);
            continue;
        }
        if (!ve.hasRemoteSync) {
            if (ve.remotePhysicsLocked)
                UnlockRemoteVehiclePhysics(ve);
            continue;
        }
        uint32_t timeoutMs = ve.isUnoccupiedSync ? 650u : 1800u;
        if (now - ve.lastRemoteSyncMs > timeoutMs) {
            UnlockRemoteVehiclePhysics(ve);
            continue;
        }

        // Lock remote-synced vehicle out of GTA traffic AI (CCarAI/SteerAICarWithPhysics) and
        // local gravity/braking/suspension physics so network simulation never fights GTA physics.
        ve.veh->SetStatus(STATUS_PLAYER_DISABLED);
        ve.veh->m_nPhysicalFlags.bCoorsFrozenByScript = true;
        ve.veh->m_nPhysicalFlags.bDoGravity = false;
        ve.veh->m_nFlags.bOffscreen = false;
        if (!ve.isUnoccupiedSync)
            ve.veh->m_nVehicleFlags.bEngineOn = true;
        ve.remotePhysicsLocked = true;

        // ---- C1-Continuous Velocity-Guided Kinematic Simulation + 2-Pole Quaternion SLERP ----
        // Exact 1:1 dead reckoning across normal 0..100ms packet cadence (zero step jump when packets arrive!),
        // smoothly C1-capped past 100ms so brief TCP stalls coast gently without overshoot.
        float ageSec = std::clamp((float)(now - ve.lastRemoteSyncMs) / 1000.0f, 0.0f, 0.40f);
        float leadSec = (ageSec <= 0.10f)
                            ? ageSec
                            : (0.10f + (1.0f - std::exp(-8.0f * (ageSec - 0.10f))) / 8.0f);
        float velDecay = (ageSec > 0.12f) ? std::exp(-5.5f * (ageSec - 0.12f)) : 1.0f;
        CVector effVel(ve.vel[0] * velDecay, ve.vel[1] * velDecay, ve.vel[2] * velDecay);
        CVector goalPos(
            ve.pos[0] + ve.vel[0] * (50.0f * leadSec),
            ve.pos[1] + ve.vel[1] * (50.0f * leadSec),
            ve.pos[2] + ve.vel[2] * (50.0f * leadSec));
        float targetQuat[4];
        NormalizeSampQuat(ve.quat, targetQuat);

        CVector prevPos = ve.hasRenderedPose
                              ? CVector(ve.renderedPos[0], ve.renderedPos[1], ve.renderedPos[2])
                              : ve.veh->GetPosition();
        float prevQuat[4];
        memcpy(prevQuat, ve.renderedQuat, sizeof(prevQuat));
        CVector simVel(ve.simVel[0], ve.simVel[1], ve.simVel[2]);

        float velAlpha = 1.0f - std::exp(-12.0f * dt);
        simVel += (effVel - simVel) * velAlpha;

        CVector integrated = prevPos + simVel * (50.0f * dt);
        CVector err = goalPos - integrated;
        float errDist = err.Magnitude();
        float movedDist = 0.0f;

        if (!ve.hasRenderedPose || errDist > 18.0f) {
            ve.renderedPos[0] = goalPos.x;
            ve.renderedPos[1] = goalPos.y;
            ve.renderedPos[2] = goalPos.z;
            ve.simVel[0] = effVel.x;
            ve.simVel[1] = effVel.y;
            ve.simVel[2] = effVel.z;
            memcpy(ve.midQuat, targetQuat, sizeof(ve.midQuat));
            memcpy(ve.renderedQuat, targetQuat, sizeof(ve.renderedQuat));
            ve.hasRenderedPose = true;
            ve.veh->Teleport(goalPos, false);
            SampQuatToMatrix(ve.renderedQuat, ve.veh->GetMatrix());
        } else {
            CVector corr(0.0f, 0.0f, 0.0f);
            float effXY = std::hypot(effVel.x, effVel.y);
            if (effXY > 0.025f) {
                float dirX = effVel.x / effXY;
                float dirY = effVel.y / effXY;
                float errPar = err.x * dirX + err.y * dirY;
                float errPerpX = err.x - errPar * dirX;
                float errPerpY = err.y - errPar * dirY;
                float fwdStep = std::max(0.0f, (simVel.x * dirX + simVel.y * dirY) * 50.0f * dt);
                float corrPar;
                if (errPar < 0.0f && -errPar < 4.5f) {
                    // Delayed packet slightly behind forward trajectory: gently absorb without stepping backwards!
                    corrPar = std::max(errPar * (1.0f - std::exp(-4.5f * dt)), -0.45f * fwdStep);
                } else {
                    corrPar = errPar * (1.0f - std::exp(-9.0f * dt));
                }
                float perpPull = 1.0f - std::exp(-9.0f * dt);
                float zPull = 1.0f - std::exp(-12.0f * dt);
                corr.x = corrPar * dirX + errPerpX * perpPull;
                corr.y = corrPar * dirY + errPerpY * perpPull;
                corr.z = err.z * zPull;
            } else {
                float pull = 1.0f - std::exp(-11.0f * dt);
                corr = err * pull;
            }
            CVector nextPos = integrated + corr;
            ve.renderedPos[0] = nextPos.x;
            ve.renderedPos[1] = nextPos.y;
            ve.renderedPos[2] = nextPos.z;
            ve.simVel[0] = simVel.x;
            ve.simVel[1] = simVel.y;
            ve.simVel[2] = simVel.z;

            // 2-pole C1-smooth Quaternion SLERP (eliminates angular stair-stepping during turns/drifts)
            float qAlpha = 1.0f - std::exp(-14.0f * dt);
            SlerpSampQuat(ve.midQuat, targetQuat, qAlpha, ve.midQuat);
            SlerpSampQuat(ve.renderedQuat, ve.midQuat, qAlpha, ve.renderedQuat);

            ve.veh->SetPosition(nextPos);
            SampQuatToMatrix(ve.renderedQuat, ve.veh->GetMatrix());
            movedDist = (nextPos - prevPos).Magnitude();

            float qDot = std::fabs(prevQuat[0] * ve.renderedQuat[0] + prevQuat[1] * ve.renderedQuat[1] +
                                   prevQuat[2] * ve.renderedQuat[2] + prevQuat[3] * ve.renderedQuat[3]);
            float rotDeg = 2.0f * std::acos(std::clamp(qDot, 0.0f, 1.0f)) * (180.0f / kPi);
            ve.trace.Push(dt * 1000.0f, nextPos.x - prevPos.x, nextPos.y - prevPos.y, nextPos.z - prevPos.z, rotDeg, errDist);
        }
        ve.veh->UpdateRwMatrix();
        ve.veh->UpdateRwFrame();
        if (movedDist > 0.002f && movedDist <= 18.0f) {
            ve.veh->RemoveAndAdd();
        }

        // Feed smooth velocity (for wheel rolling & engine audio — ApplyMoveSpeed is a no-op under bCoorsFrozenByScript),
        // front wheel steering, gas/brake lights, spinning wheel pitch angles, bike lean, and handbrake.
        ve.veh->SetMoveSpeed(ve.simVel[0], ve.simVel[1], ve.simVel[2]);
        ve.veh->SetTurnSpeed(0.0f, 0.0f, 0.0f);
        if (!ve.isUnoccupiedSync) {
            float targetSteer = std::clamp(-(float)ve.lrKeys / 128.0f, -1.0f, 1.0f) * 0.55f;
            float steerAlpha = 1.0f - std::exp(-12.0f * dt);
            ve.renderedSteer += (targetSteer - ve.renderedSteer) * steerAlpha;
            ve.veh->SetSteerAngle(ve.renderedSteer);
            ve.veh->SetGasPedal((ve.keys & 8u) ? 1.0f : 0.0f);
            ve.veh->SetBrakePedal((ve.keys & 32u) ? 1.0f : 0.0f);
            ve.veh->SetIsHandbrakeOn((ve.keys & 128u) != 0u);
            ve.veh->m_cHorn = (ve.keys & 2u) ? 1 : 0;
        }
        // Advance wheel rolling angles & reverse gear (under bCoorsFrozenByScript GTA skips suspension ground contact
        // so m_aWheelCounts[i] == 0 and PreRender would otherwise render frozen sliding wheels!).
        {
            CVector vVel(ve.simVel[0], ve.simVel[1], ve.simVel[2]);
            CVector vFwd = ve.veh->GetMatrix().GetForward();
            float fwdDot = DotProduct(vVel, vFwd);
            ve.veh->m_nCurrentGear = (fwdDot < -0.015f) ? 0 : 1;
            float timeStep = CTimer::GetTimeStep();
            if (ve.veh->GetVehicleType() == VEHICLE_TYPE_CAR) {
                CAutomobile *car = (CAutomobile *)ve.veh;
                CVehicleModelInfo *vmi = (CVehicleModelInfo *)CModelInfo::GetModelInfo(car->GetModelIndex());
                float rFront = (vmi && vmi->GetWheelScale(true) > 0.1f) ? (vmi->GetWheelScale(true) * 0.5f) : 0.35f;
                float rRear = (vmi && vmi->GetWheelScale(false) > 0.1f) ? (vmi->GetWheelScale(false) * 0.5f) : 0.35f;
                float wFront = car->ProcessWheelRotation(WS_ROLLING, vFwd, vVel, rFront);
                float wRear = car->ProcessWheelRotation(WS_ROLLING, vFwd, vVel, rRear);
                car->m_aWheelAngularVelocity[FRONT_LEFT_WHEEL] = wFront;
                car->m_aWheelAngularVelocity[FRONT_RIGHT_WHEEL] = wFront;
                car->m_aWheelAngularVelocity[REAR_LEFT_WHEEL] = wRear;
                car->m_aWheelAngularVelocity[REAR_RIGHT_WHEEL] = wRear;
                car->m_aWheelPitchAngles[FRONT_LEFT_WHEEL] += wFront * timeStep;
                car->m_aWheelPitchAngles[FRONT_RIGHT_WHEEL] += wFront * timeStep;
                car->m_aWheelPitchAngles[REAR_LEFT_WHEEL] += wRear * timeStep;
                car->m_aWheelPitchAngles[REAR_RIGHT_WHEEL] += wRear * timeStep;
            } else if (ve.veh->GetVehicleType() == VEHICLE_TYPE_BIKE) {
                CBike *bike = (CBike *)ve.veh;
                float wBike = bike->ProcessWheelRotation(WS_ROLLING, vFwd, vVel, 0.32f);
                bike->m_aWheelPitchAngles[0] += wBike * timeStep;
                bike->m_aWheelPitchAngles[1] += wBike * timeStep;
                if (!ve.isUnoccupiedSync) {
                    float spd2d = std::hypot(vVel.x, vVel.y);
                    float targetLean = std::clamp(ve.renderedSteer * 1.4f * std::min(1.0f, spd2d * 8.0f), -0.7f, 0.7f);
                    bike->RideAnimData.m_fAnimLeanLeft +=
                        (targetLean - bike->RideAnimData.m_fAnimLeanLeft) * (1.0f - std::exp(-10.0f * dt));
                }
            }
        }

        // Keep seated driver & passengers locked to the updated vehicle matrix on the same frame
        // (SKIP while an occupant is running CTaskComplexLeaveCar so we never snap them back into the seat!)
        auto isLeavingCar = [](CPed *p) -> bool {
            if (!p || !p->GetPedIntelligence()) return false;
            return p->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) != nullptr ||
                   p->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE) != nullptr;
        };
        if (ve.veh->pDriver && IsPedLive(ve.veh->pDriver) && !isLeavingCar(ve.veh->pDriver)) {
            ve.veh->pDriver->SetPedPositionInCar();
            ve.veh->pDriver->UpdateRwMatrix();
            ve.veh->pDriver->UpdateRwFrame();
        }
        for (int s = 0; s < ve.veh->m_nMaxPassengers && s < 8; ++s) {
            CPed *pass = ve.veh->pPassengers[s];
            if (pass && IsPedLive(pass) && !isLeavingCar(pass)) {
                pass->SetPedPositionInCar();
                pass->UpdateRwMatrix();
                pass->UpdateRwFrame();
            }
        }
    }
}

void InterpolateRemotePlayers()
{
    uint32_t now = NowMs();
    // Lock dt strictly to GTA's own frame timestep so remote players stay 100% phase-locked to the camera!
    float dt = std::clamp(CTimer::GetTimeStep() / 50.0f, 0.001f, 0.10f);
    auto stepAngleDeg = [](float cur, float tgt, float alpha) -> float {
        float d = tgt - cur;
        while (d > 180.0f) d -= 360.0f;
        while (d < -180.0f) d += 360.0f;
        if (std::fabs(d) <= 0.05f) return tgt;
        float out = cur + d * alpha;
        while (out < 0.0f) out += 360.0f;
        while (out >= 360.0f) out -= 360.0f;
        return out;
    };

    for (auto &kv : g_samp.remotePlayers) {
        auto &rp = kv.second;
        if (!rp.streamedIn || !rp.ped)
            continue;
        if (!IsPedLive(rp.ped)) {
            rp.ped = nullptr;
            rp.streamedIn = false;
            continue;
        }

        // Sync weapon & fighting style
        rp.ped->m_nExtraMeleeCombo = rp.fightingStyle;
        if (rp.weapon != rp.appliedWeapon) {
            if (rp.weapon > 0 && rp.weapon < 47) {
                rp.ped->GiveWeapon((eWeaponType)rp.weapon, 9999, true);
                rp.ped->SetCurrentWeapon((eWeaponType)rp.weapon);
            } else {
                rp.ped->SetCurrentWeapon(WEAPONTYPE_UNARMED);
            }
            rp.appliedWeapon = rp.weapon;
        }

        // ---- Genuine 1:1 SA-MP Vehicle Enter/Exit Door Animation Supervision (RPC 26 & RPC 154) ----
        // While GTA's real CTaskComplexEnterCar or CTaskComplexLeaveCar is running on this remote ped,
        // do NOT lock bCoorsFrozenByScript, clear tasks, or overwrite position/animations — let GTA walk
        // to the door, swing the door open with sound, climb in/out, and slam the door shut!
        if (rp.transitState == RemoteVehTransit::Entering) {
            auto tvit = g_samp.vehicles.find(rp.transitVehId);
            CVehicle *tveh = (tvit != g_samp.vehicles.end() && tvit->second.active &&
                              tvit->second.veh && IsVehicleLive(tvit->second.veh))
                                 ? tvit->second.veh
                                 : nullptr;
            CPedIntelligence *intel = rp.ped->GetPedIntelligence();
            bool hasEnterTask = intel && (
                intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) != nullptr ||
                intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER) != nullptr ||
                intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER) != nullptr);
            CVehicle *seatedNow = GetSeatedVehicle(rp.ped);
            if (tveh && seatedNow == tveh) {
                // Immediately protect remote driver's car from CCarAI the instant SetPedInAsDriver fires,
                // while still letting CTaskSimpleCarCloseDoorFromInside finish shutting the door!
                if (tveh->pDriver == rp.ped && tveh->pDriver != FindPlayerPed()) {
                    tveh->SetStatus(STATUS_PLAYER_DISABLED);
                    tveh->m_nPhysicalFlags.bCoorsFrozenByScript = true;
                    tveh->m_nPhysicalFlags.bDoGravity = false;
                }
                rp.seatedInVehicle = true;
                rp.seatedVehicleId = rp.transitVehId;
                if (!hasEnterTask || (now - rp.transitStartMs) > 3500u) {
                    rp.transitState = RemoteVehTransit::None;
                    rp.transitVehId = 0xFFFF;
                } else {
                    continue;
                }
            } else if (tveh && hasEnterTask && (now - rp.transitStartMs) < 3500u) {
                rp.ped->m_nPedFlags.bStayInSamePlace = false;
                rp.ped->m_nPedFlags.bUpdateAnimHeading = true;
                rp.ped->m_nPhysicalFlags.bCoorsFrozenByScript = false;
                rp.ped->m_nPhysicalFlags.bDoGravity = true;
                rp.ped->m_nPhysicalFlags.bInfiniteMass = false;
                rp.ped->SetUsesCollision(true);
                CVector cp = rp.ped->GetPosition();
                rp.renderedPos[0] = cp.x;
                rp.renderedPos[1] = cp.y;
                rp.renderedPos[2] = cp.z;
                rp.hasRenderedPos = true;
                continue;
            } else {
                // Enter task finished or timed out -> clear transit and fall through cleanly
                rp.transitState = RemoteVehTransit::None;
                rp.transitVehId = 0xFFFF;
                CVector cp = rp.ped->GetPosition();
                rp.renderedPos[0] = cp.x;
                rp.renderedPos[1] = cp.y;
                rp.renderedPos[2] = cp.z;
                rp.hasRenderedPos = true;
            }
        } else if (rp.transitState == RemoteVehTransit::Exiting) {
            CPedIntelligence *intel = rp.ped->GetPedIntelligence();
            bool hasLeaveTask = intel && (
                intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) != nullptr ||
                intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE) != nullptr ||
                intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_BOAT) != nullptr);
            bool stillInCar = (GetSeatedVehicle(rp.ped) != nullptr);
            // If remote player already stepped out AND already started running away (synced > 1.5m from door),
            // hand off immediately to smooth on-foot tracking without waiting for the door-close idle beat.
            bool alreadyRunningAway = false;
            if (!stillInCar && !rp.inVehicle) {
                CVector cp = rp.ped->GetPosition();
                float distSq = (rp.pos[0] - cp.x) * (rp.pos[0] - cp.x) +
                               (rp.pos[1] - cp.y) * (rp.pos[1] - cp.y);
                if (distSq > 1.0f || std::hypot(rp.vel[0], rp.vel[1]) > 0.03f)
                    alreadyRunningAway = true;
            }
            if (hasLeaveTask && !alreadyRunningAway && (now - rp.transitStartMs) < 2500u) {
                rp.ped->m_nPedFlags.bStayInSamePlace = false;
                rp.ped->m_nPedFlags.bUpdateAnimHeading = true;
                rp.ped->m_nPhysicalFlags.bCoorsFrozenByScript = false;
                rp.ped->m_nPhysicalFlags.bDoGravity = true;
                rp.ped->m_nPhysicalFlags.bInfiniteMass = false;
                rp.ped->SetUsesCollision(true);
                continue;
            }
            // Exit animation finished (or timed out) — cleanly finalize exit and unlock parked vehicle!
            if (CVehicle *stillV = GetSeatedVehicle(rp.ped)) {
                CTaskSimpleCarSetPedOut outTask(stillV, 0, false);
                outTask.SetIsWarpingPedOutOfCar();
                outTask.ProcessPed(rp.ped);
            }
            uint16_t unlockVid = (rp.transitVehId != 0xFFFF) ? rp.transitVehId : rp.seatedVehicleId;
            if (unlockVid != 0xFFFF) {
                auto ovit = g_samp.vehicles.find(unlockVid);
                if (ovit != g_samp.vehicles.end() &&
                    (ovit->second.remoteDriverId == kv.first ||
                     (ovit->second.remoteDriverId == 0xFFFF && !ovit->second.isUnoccupiedSync))) {
                    UnlockRemoteVehiclePhysics(ovit->second);
                }
            }
            rp.ped->m_nPedFlags.bInVehicle = false;
            rp.ped->SetPedState(PED_NONE);
            if (intel) {
                intel->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_DEFAULT, true);
                intel->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_PRIMARY, true);
            }
            rp.transitState = RemoteVehTransit::None;
            rp.transitVehId = 0xFFFF;
            rp.seatedInVehicle = false;
            rp.seatedVehicleId = 0xFFFF;
            rp.inVehicle = false;
            rp.vehicleId = 0xFFFF;
            rp.appliedSyncAnimId = 0;
            rp.lastLocoAnim = -1;
            CVector exitP = rp.ped->GetPosition();
            rp.renderedPos[0] = exitP.x;
            rp.renderedPos[1] = exitP.y;
            rp.renderedPos[2] = exitP.z;
            rp.hasRenderedPos = true;
            rp.trace.Reset();
        }

        // Keep GTA civilian AI / CPed::SetMoveAnim from fighting SA-MP synced animations
        rp.ped->m_nPedFlags.bStayInSamePlace = true;
        rp.ped->m_nPedFlags.bUpdateAnimHeading = false;
        rp.ped->m_eMoveState = PEDMOVE_NONE;
        rp.ped->m_eMoveStateAnim = PEDMOVE_NONE;

        // Sync vehicle seating (driver or passenger) cleanly instead of floating above roof
        if (rp.inVehicle && rp.vehicleId != 0xFFFF) {
            auto vit = g_samp.vehicles.find(rp.vehicleId);
            CVehicle *veh = (vit != g_samp.vehicles.end() && vit->second.veh && IsVehicleLive(vit->second.veh))
                                ? vit->second.veh
                                : nullptr;
            if (veh) {
                rp.ped->m_nPhysicalFlags.bCoorsFrozenByScript = false;
                rp.ghostedForLocalOverlap = false;
                if (!rp.seatedInVehicle || rp.seatedVehicleId != rp.vehicleId) {
                    if (rp.seatedInVehicle) {
                        CVehicle *oldVeh = GetSeatedVehicle(rp.ped);
                        if (!oldVeh && rp.seatedVehicleId != 0xFFFF) {
                            auto ov = g_samp.vehicles.find(rp.seatedVehicleId);
                            if (ov != g_samp.vehicles.end() && ov->second.veh && IsVehicleLive(ov->second.veh))
                                oldVeh = ov->second.veh;
                        }
                        if (oldVeh && oldVeh != veh) {
                            CTaskSimpleCarSetPedOut outTask(oldVeh, 0, false);
                            outTask.SetIsWarpingPedOutOfCar();
                            outTask.ProcessPed(rp.ped);
                            auto ovit = g_samp.vehicles.find(rp.seatedVehicleId);
                            if (ovit != g_samp.vehicles.end() && ovit->second.remoteDriverId == kv.first) {
                                UnlockRemoteVehiclePhysics(ovit->second);
                            }
                        }
                    }
                    if (rp.seatId == 0) {
                        CTaskSimpleCarSetPedInAsDriver task(veh, NULL);
                        task.SetIsWarpingPedIntoCar();
                        task.ProcessPed(rp.ped);
                        // Immediately override STATUS_PHYSICS set by CarSetPedInAsDriver so GTA traffic AI
                        // never grabs control of a remote player's car!
                        if (veh->pDriver != FindPlayerPed()) {
                            veh->SetStatus(STATUS_PLAYER_DISABLED);
                            veh->m_nPhysicalFlags.bCoorsFrozenByScript = true;
                            veh->m_nPhysicalFlags.bDoGravity = false;
                        }
                    } else {
                        int32 doorId = SampSeatToCarDoor(veh, rp.seatId);
                        CTaskSimpleCarSetPedInAsPassenger task(veh, doorId, NULL);
                        task.SetIsWarpingPedIntoCar();
                        task.ProcessPed(rp.ped);
                    }
                    rp.seatedInVehicle = true;
                    rp.seatedVehicleId = rp.vehicleId;
                }
                // Prevent GTA civilian AI events (scare/bump/threat) from EVER making a seated remote ped
                // spawn a phantom CTaskComplexLeaveCar and bail out of their car while driving!
                if (CPedIntelligence *sintel = rp.ped->GetPedIntelligence()) {
                    auto &stm = sintel->GetTaskManager();
                    if (stm.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE))
                        stm.SetTask(nullptr, TASK_PRIORITY_PHYSICAL_RESPONSE, true);
                    if (stm.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP))
                        stm.SetTask(nullptr, TASK_PRIORITY_EVENT_RESPONSE_TEMP, true);
                    if (stm.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP))
                        stm.SetTask(nullptr, TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, true);
                    if (CTask *sprim = stm.GetTask(TASK_PRIORITY_PRIMARY)) {
                        int stt = sprim->GetTaskType();
                        if (stt == CTaskTypes::TASK_COMPLEX_LEAVE_CAR ||
                            stt == CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE ||
                            stt == CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_FLEE) {
                            stm.SetTask(nullptr, TASK_PRIORITY_PRIMARY, true);
                        }
                    }
                }
                continue;
            }
        } else if (rp.seatedInVehicle) {
            CVehicle *oldVeh = GetSeatedVehicle(rp.ped);
            if (!oldVeh && rp.seatedVehicleId != 0xFFFF) {
                auto ov = g_samp.vehicles.find(rp.seatedVehicleId);
                if (ov != g_samp.vehicles.end() && ov->second.veh && IsVehicleLive(ov->second.veh))
                    oldVeh = ov->second.veh;
            }
            if (oldVeh && IsVehicleLive(oldVeh)) {
                CTaskSimpleCarSetPedOut task(oldVeh, 0, false);
                task.SetIsWarpingPedOutOfCar();
                task.ProcessPed(rp.ped);
            }
            if (rp.seatedVehicleId != 0xFFFF) {
                auto ovit = g_samp.vehicles.find(rp.seatedVehicleId);
                if (ovit != g_samp.vehicles.end() &&
                    (ovit->second.remoteDriverId == kv.first ||
                     (ovit->second.remoteDriverId == 0xFFFF && !ovit->second.isUnoccupiedSync))) {
                    UnlockRemoteVehiclePhysics(ovit->second);
                }
            }
            // Clear CTaskSimpleCarDrive and driving pose immediately so ped switches cleanly to on-foot anims!
            rp.ped->m_nPedFlags.bInVehicle = false;
            rp.ped->SetPedState(PED_NONE);
            if (CPedIntelligence *intel = rp.ped->GetPedIntelligence()) {
                intel->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_DEFAULT, true);
                intel->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_PRIMARY, true);
            }
            rp.seatedInVehicle = false;
            rp.seatedVehicleId = 0xFFFF;
            rp.appliedSyncAnimId = 0;
            rp.lastLocoAnim = -1;
            rp.hasRenderedPos = false;
        }

        // Lock remote ped out of local GTA physics velocity/gravity/knockback (still keeps 60 FPS UpdateAnim & hitboxes!)
        rp.ped->m_nPhysicalFlags.bCoorsFrozenByScript = true;
        rp.ped->m_nPhysicalFlags.bDoGravity = false;
        rp.ped->m_nPhysicalFlags.bInfiniteMass = true;
        rp.ped->m_nFlags.bOffscreen = false;

        // ---- C1-Continuous Velocity-Guided Kinematic Simulation + Vehicle Surfing + 2-Pole Heading Filter ----
        float ageSec = std::clamp((float)(now - rp.lastSyncMs) / 1000.0f, 0.0f, 0.40f);
        float leadSec = (ageSec <= 0.09f)
                            ? ageSec
                            : (0.09f + (1.0f - std::exp(-9.0f * (ageSec - 0.09f))) / 9.0f);
        float velDecay = (ageSec > 0.10f) ? std::exp(-6.0f * (ageSec - 0.10f)) : 1.0f;
        CVector effVel(rp.vel[0] * velDecay, rp.vel[1] * velDecay, rp.vel[2] * velDecay);
        CVector goalPos(
            rp.pos[0] + rp.vel[0] * (50.0f * leadSec),
            rp.pos[1] + rp.vel[1] * (50.0f * leadSec),
            rp.pos[2] + rp.vel[2] * (50.0f * leadSec));
        // SA-MP vehicle surfing: lock ped directly onto the streamed vehicle's live rendered position + offset!
        if (rp.surfingVehicleId != 0xFFFF) {
            auto svit = g_samp.vehicles.find(rp.surfingVehicleId);
            if (svit != g_samp.vehicles.end() && svit->second.active &&
                svit->second.veh && IsVehicleLive(svit->second.veh)) {
                CVector svPos = svit->second.veh->GetPosition();
                CVector svVel = svit->second.veh->GetMoveSpeed();
                goalPos = CVector(svPos.x + rp.surfingOffsets[0],
                                  svPos.y + rp.surfingOffsets[1],
                                  svPos.z + rp.surfingOffsets[2]);
                effVel = svVel;
            }
        }
        float targetHeadingDeg = rp.headingDeg;
        float sampleVel[3] = {effVel.x, effVel.y, effVel.z};

        CVector prevPos = rp.hasRenderedPos
                              ? CVector(rp.renderedPos[0], rp.renderedPos[1], rp.renderedPos[2])
                              : rp.ped->GetPosition();
        CVector simVel(rp.simVel[0], rp.simVel[1], rp.simVel[2]);
        float velAlpha = 1.0f - std::exp(-14.0f * dt);
        simVel += (effVel - simVel) * velAlpha;

        CVector integrated = prevPos + simVel * (50.0f * dt);
        CVector err = goalPos - integrated;
        float errDist = err.Magnitude();
        float movedDist = 0.0f;
        bool airborne = (std::fabs(sampleVel[2]) >= 0.04f) || (rp.specialAction == 2u);

        if (!rp.hasRenderedPos || errDist > 10.0f) {
            rp.renderedPos[0] = goalPos.x;
            rp.renderedPos[1] = goalPos.y;
            rp.renderedPos[2] = goalPos.z;
            rp.simVel[0] = effVel.x;
            rp.simVel[1] = effVel.y;
            rp.simVel[2] = effVel.z;
            rp.hasRenderedPos = true;
            rp.ped->Teleport(goalPos, false);
            rp.ped->SetIsStanding(!airborne);
        } else {
            CVector corr(0.0f, 0.0f, 0.0f);
            float effXY = std::hypot(effVel.x, effVel.y);
            if (effXY > 0.02f) {
                float dirX = effVel.x / effXY;
                float dirY = effVel.y / effXY;
                float errPar = err.x * dirX + err.y * dirY;
                float errPerpX = err.x - errPar * dirX;
                float errPerpY = err.y - errPar * dirY;
                float fwdStep = std::max(0.0f, (simVel.x * dirX + simVel.y * dirY) * 50.0f * dt);
                float corrPar;
                if (errPar < 0.0f && -errPar < 3.5f) {
                    // Delayed packet slightly behind forward stride: absorb gently without stepping backwards!
                    corrPar = std::max(errPar * (1.0f - std::exp(-4.0f * dt)), -0.45f * fwdStep);
                } else {
                    corrPar = errPar * (1.0f - std::exp(-9.0f * dt));
                }
                float perpPull = 1.0f - std::exp(-9.5f * dt);
                float zPull = 1.0f - std::exp(-12.0f * dt);
                corr.x = corrPar * dirX + errPerpX * perpPull;
                corr.y = corrPar * dirY + errPerpY * perpPull;
                corr.z = err.z * zPull;
            } else {
                float pull = 1.0f - std::exp(-11.0f * dt);
                corr = err * pull;
            }
            CVector nextPos = integrated + corr;
            rp.renderedPos[0] = nextPos.x;
            rp.renderedPos[1] = nextPos.y;
            rp.renderedPos[2] = nextPos.z;
            rp.simVel[0] = simVel.x;
            rp.simVel[1] = simVel.y;
            rp.simVel[2] = simVel.z;
            rp.ped->SetPosition(nextPos);
            rp.ped->SetIsStanding(!airborne);
            movedDist = (nextPos - prevPos).Magnitude();
            rp.trace.Push(dt * 1000.0f, nextPos.x - prevPos.x, nextPos.y - prevPos.y, nextPos.z - prevPos.z, 0.0f, errDist);
        }
        rp.obsSpeedMps = std::hypot(rp.simVel[0], rp.simVel[1]) * 50.0f;
        rp.ped->SetMoveSpeed(0.0f, 0.0f, 0.0f);
        rp.ped->SetTurnSpeed(0.0f, 0.0f, 0.0f);
        rp.ped->m_extractedVelocity = CVector(0.0f, 0.0f, 0.0f);

        // Prevent two players spawning or interpolating on top of each other from getting
        // collision-trapped inside an immovable bCoorsFrozenByScript/bInfiniteMass capsule.
        if (CPlayerPed *lped = FindPlayerPed()) {
            if (!GetSeatedVehicle(lped)) {
                CVector lp = lped->GetPosition();
                float lxy = std::hypot(rp.renderedPos[0] - lp.x, rp.renderedPos[1] - lp.y);
                float lz = std::fabs(rp.renderedPos[2] - lp.z);
                if (!rp.ghostedForLocalOverlap && lxy < 0.90f && lz < 1.85f) {
                    rp.ghostedForLocalOverlap = true;
                } else if (rp.ghostedForLocalOverlap && (lxy > 1.15f || lz > 2.2f)) {
                    rp.ghostedForLocalOverlap = false;
                }
            } else {
                rp.ghostedForLocalOverlap = false;
            }
            rp.ped->SetUsesCollision(!rp.ghostedForLocalOverlap);
        }

        // 2-pole C1 shortest-arc heading filter (or face camera_front while aiming/firing)
        bool firearmAimOrFire = (rp.weapon >= 22 && rp.weapon <= 38) &&
                                ((rp.keys & (4u | 128u)) != 0u);
        if (firearmAimOrFire && rp.hasAimSync && (now - rp.lastAimSyncMs) < 1500u) {
            float fxy = std::hypot(rp.aimFront[0], rp.aimFront[1]);
            if (fxy > 0.05f) {
                targetHeadingDeg = std::atan2(-rp.aimFront[0], rp.aimFront[1]) * (180.0f / kPi);
                if (targetHeadingDeg < 0.0f) targetHeadingDeg += 360.0f;
            }
        }
        float rotAlpha = 1.0f - std::exp(-15.0f * dt);
        rp.midHeadingDeg = stepAngleDeg(rp.midHeadingDeg, targetHeadingDeg, rotAlpha);
        rp.renderedHeadingDeg = stepAngleDeg(rp.renderedHeadingDeg, rp.midHeadingDeg, rotAlpha);
        float rad = rp.renderedHeadingDeg * kDegToRad;
        rp.ped->m_fCurrentHeading = rad;
        rp.ped->m_fDesiredHeading = rad;
        rp.ped->SetHeading(rad);
        rp.ped->UpdateRwMatrix();
        rp.ped->UpdateRwFrame();
        if (movedDist > 0.002f && movedDist <= 10.0f) {
            rp.ped->RemoveAndAdd();
        }

        // ---- 4-Tier Remote Player Animation Playback Engine ----
        if (!rp.ped->GetRwObject())
            continue;
        RpClump *clump = (RpClump *)rp.ped->GetRwObject();

        // Abort ALL GTA civilian AI tasks INCLUDING TASK_PRIORITY_DEFAULT (CTaskSimpleStandStill!),
        // which otherwise forces m_eMoveState = PEDMOVE_STILL -> BlendAnimation(ANIM_STD_IDLE) every frame!
        if (CPedIntelligence *intel = rp.ped->GetPedIntelligence()) {
            auto &tm = intel->GetTaskManager();
            if (tm.GetTask(TASK_PRIORITY_DEFAULT))
                tm.SetTask(nullptr, TASK_PRIORITY_DEFAULT, true);
            if (tm.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE))
                tm.SetTask(nullptr, TASK_PRIORITY_PHYSICAL_RESPONSE, true);
            if (tm.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP))
                tm.SetTask(nullptr, TASK_PRIORITY_EVENT_RESPONSE_TEMP, true);
            if (tm.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP))
                tm.SetTask(nullptr, TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, true);
            CTask *prim = tm.GetTask(TASK_PRIORITY_PRIMARY);
            if (prim) {
                int tt = prim->GetTaskType();
                if (tt != CTaskTypes::TASK_SIMPLE_NAMED_ANIM &&
                    tt != CTaskTypes::TASK_SIMPLE_JETPACK) {
                    tm.SetTask(nullptr, TASK_PRIORITY_PRIMARY, true);
                }
            }
        }

        // Tier 1: Special Actions (DUCK, JETPACK, DANCING, HANDSUP, CELLPHONE, CARRY, etc.)
        uint8_t prevAppliedSA = rp.appliedSpecialAction;
        ApplyPedSpecialAction(rp.ped, rp.specialAction, false, rp.appliedSpecialAction, &rp.pendingAnim);
        if (prevAppliedSA == 1u && rp.appliedSpecialAction != 1u) {
            rp.appliedSyncAnimId = 0;
            rp.lastLocoAnim = -1;
        }
        bool fullBodySpecialAction = (rp.appliedSpecialAction == 2u ||
                                      (rp.appliedSpecialAction >= 5u && rp.appliedSpecialAction <= 8u) ||
                                      rp.appliedSpecialAction == 10u ||
                                      rp.appliedSpecialAction == 68u);
        bool partialSpecialAction = (rp.appliedSpecialAction == 11u ||
                                     rp.appliedSpecialAction == 13u ||
                                     (rp.appliedSpecialAction >= 20u && rp.appliedSpecialAction <= 25u));

        // Tier 2: Active explicit RPC 86 ApplyAnimation
        if (rp.hasRpcAnim) {
            bool taskRunning = false;
            if (CPedIntelligence *intel = rp.ped->GetPedIntelligence()) {
                CTask *prim = intel->GetTaskManager().GetTask(TASK_PRIORITY_PRIMARY);
                if (prim && prim->GetTaskType() == CTaskTypes::TASK_SIMPLE_NAMED_ANIM)
                    taskRunning = true;
            }
            if (!taskRunning && !rp.pendingAnim.active && now > rp.rpcAnimUntilMs) {
                rp.hasRpcAnim = false;
            }
        }

        // Tier 3: Weapon Aiming / Firing upper-body partial sync (from ID_AIM_SYNC + keys)
        if (firearmAimOrFire && !rp.hasRpcAnim && !fullBodySpecialAction) {
            CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo((eWeaponType)rp.weapon, 1);
            AssocGroupId wGrp = wi ? wi->GetAnimGroup() : ANIM_STD_PED;
            AnimationId wAnim = (rp.appliedSpecialAction == 1u) ? ANIM_WEAPON_ATTACK_CROUCH : ANIM_WEAPON_ATTACK;
            if (wGrp >= 0 && wGrp < ANIM_NUM_ASSOCGROUPS &&
                CAnimManager::GetAnimAssociation(wGrp, wAnim) != nullptr) {
                CAnimBlendAssociation *wa = RpAnimBlendClumpGetAssociation(clump, (uint32)wAnim);
                if (!wa) {
                    wa = CAnimManager::BlendAnimation(clump, wGrp, wAnim, 8.0f);
                }
                if (wa) {
                    wa->SetFlag(ABA_FLAG_ISPARTIAL);
                    wa->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE | ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY);
                    if (rp.keys & 4u) {
                        wa->SetFlag(ABA_FLAG_ISPLAYING | ABA_FLAG_ISLOOPED);
                    } else {
                        wa->ClearFlag(ABA_FLAG_ISPLAYING | ABA_FLAG_ISLOOPED);
                        wa->SetCurrentTime(0.0f);
                    }
                    rp.aimingApplied = true;
                }
            }
        } else if (rp.aimingApplied) {
            for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(clump, ABA_FLAG_ISPARTIAL);
                 a != nullptr;
                 a = RpAnimBlendGetNextAssociation(a, ABA_FLAG_ISPARTIAL)) {
                int aid = a->GetAnimId();
                if (aid == ANIM_WEAPON_ATTACK || aid == ANIM_WEAPON_ATTACK_CROUCH) {
                    a->SetBlendDelta(-6.0f);
                    a->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                }
            }
            rp.aimingApplied = false;
        }

        // Clear any leftover GTA partial associations (e.g., KO_FRONT / FLOOR_HIT knockdowns)
        if (!rp.hasRpcAnim && !rp.aimingApplied && !partialSpecialAction && rp.appliedSpecialAction != 1u) {
            for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(clump, ABA_FLAG_ISPARTIAL);
                 a != nullptr;
                 a = RpAnimBlendGetNextAssociation(a, ABA_FLAG_ISPARTIAL)) {
                if (!a->IsFlagSet(ABA_FLAG_ISBLENDAUTOREMOVE)) {
                    a->SetBlendDelta(-8.0f);
                    a->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                }
            }
        }

        // SET ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY on all full-body remote ped
        // associations! In GTA:SA (AnimBlendUpdate.cpp:416-417), these flags SUBTRACT the animation's
        // baked XY root-bone translation from pStdKeyFrame->t so the skeleton stays rock-solid centered
        // on the interpolated world position (no 1.5m forward lurch + loop-wrap snapback!) while keeping
        // vertical Z motion (jumping, crouching, bobbing) 100% intact. Because bCoorsFrozenByScript=true
        // and m_extractedVelocity is zeroed every frame, extracted velocity never fights network position.
        auto lockRemoteRootMotionInPlace = [](RpClump *c) {
            for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(c);
                 a != nullptr;
                 a = RpAnimBlendGetNextAssociation(a)) {
                if (!a->IsFlagSet(ABA_FLAG_ISPARTIAL) && !a->IsFlagSet(ABA_FLAG_FACIAL)) {
                    a->SetFlag(ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY);
                    a->ClearFlag(ABA_FLAG_IGNORE_ROOT_TRANSLATION);
                }
            }
        };

        if (rp.appliedSpecialAction == 1u) {
            // CTaskSimpleDuck already owns ANIM_STD_WEAPON_CROUCH & crouch locomotion; feed synced
            // velocity into ControlDuckMove and skip Tier 4 so WEAPON_CROUCH is never double-stacked!
            if (CPedIntelligence *intel = rp.ped->GetPedIntelligence()) {
                if (CTaskSimpleDuck *duck = intel->GetTaskDuck(false)) {
                    const CMatrix &pm = rp.ped->GetMatrix();
                    float fwd = sampleVel[0] * pm.GetForward().x + sampleVel[1] * pm.GetForward().y;
                    float rgt = sampleVel[0] * pm.GetRight().x + sampleVel[1] * pm.GetRight().y;
                    float mx = (std::fabs(rgt) > 0.01f) ? std::clamp(rgt * 18.0f, -1.0f, 1.0f) : 0.0f;
                    float my = (std::fabs(fwd) > 0.01f) ? std::clamp(fwd * 18.0f, -1.0f, 1.0f) : 0.0f;
                    if (mx != 0.0f || my != 0.0f)
                        duck->ControlDuckMove(CVector2D(mx, my));
                    else
                        duck->ForceStopMove();
                }
            }
            lockRemoteRootMotionInPlace(clump);
            continue;
        }

        if (rp.hasRpcAnim || fullBodySpecialAction) {
            lockRemoteRootMotionInPlace(clump);
            continue;
        }

        // Compute true horizontal motion speed (m/s) from both network velocity and interpolated displacement
        float velSpeedMps = std::hypot(sampleVel[0], sampleVel[1]) * 50.0f;
        float moveSpeedMps = std::max(velSpeedMps, rp.obsSpeedMps);

        // Tier 4: Exact SA-MP OnFootSync Animation ID (1..1812) + Flags
        // Ignore stale car enter/exit anims in on-foot sync (real RPC 26/154 tasks handle doors cleanly),
        // and if a remote client reports IDLE (1189) or 0 while clearly running, drive locomotion from true speed!
        bool staleCarTransitAnim = false;
        if (rp.syncAnimId > 0u && rp.syncAnimId <= kSampAnimCount) {
            const char *an = kSampAnimTable[rp.syncAnimId].name;
            if (std::strncmp(an, "CAR_GETOUT", 10) == 0 || std::strncmp(an, "CAR_GETIN", 9) == 0 ||
                std::strncmp(an, "CAR_OPEN", 8) == 0 || std::strncmp(an, "CAR_CLOSE", 9) == 0 ||
                std::strncmp(an, "CAR_ALIGN", 9) == 0 || std::strncmp(an, "CAR_PULLOUT", 11) == 0) {
                staleCarTransitAnim = true;
            }
        }
        bool useVelFallback = (rp.syncAnimId == 0u || rp.syncAnimId > kSampAnimCount || staleCarTransitAnim) ||
                              (rp.syncAnimId == 1189u && moveSpeedMps > 1.35f && rp.appliedSpecialAction == 0u);

        if (!useVelFallback) {
            const SampAnimEntry &ae = kSampAnimTable[rp.syncAnimId];
            uint8_t rawDelta = (uint8_t)(rp.syncAnimFlags & 0xFFu);
            float delta = (rawDelta >= 1u && rawDelta <= 64u) ? (float)rawDelta : 6.0f;

            // Core locomotion anims use GTA's own AssocGroup (phase-synchronized stride transitions!)
            AnimationId stdLoco = ANIM_STD_NUM;
            if (rp.syncAnimId == 1189u) stdLoco = ANIM_STD_IDLE;
            else if (rp.syncAnimId == 1266u || rp.syncAnimId == 1257u || rp.syncAnimId == 1262u || rp.syncAnimId == 1263u)
                stdLoco = ANIM_STD_WALK;
            else if (rp.syncAnimId == 1231u || rp.syncAnimId == 1224u || rp.syncAnimId == 1226u || rp.syncAnimId == 1228u)
                stdLoco = ANIM_STD_RUN;
            else if (rp.syncAnimId == 1246u || rp.syncAnimId == 1247u || rp.syncAnimId == 1248u)
                stdLoco = ANIM_STD_RUNFAST;

            if (stdLoco != ANIM_STD_NUM) {
                AssocGroupId grp = (rp.ped->m_motionAnimGroup >= 0 && rp.ped->m_motionAnimGroup < ANIM_NUM_ASSOCGROUPS)
                                       ? rp.ped->m_motionAnimGroup
                                       : ANIM_STD_PED;
                CAnimBlendAssociation *curA = RpAnimBlendClumpGetAssociation(clump, (uint32)stdLoco);
                bool deadOrFading = (!curA || curA->IsFlagSet(ABA_FLAG_ISBLENDAUTOREMOVE) ||
                                     curA->GetBlendDelta() < 0.0f || !curA->IsFlagSet(ABA_FLAG_ISPLAYING));
                if (rp.syncAnimId != rp.appliedSyncAnimId || deadOrFading) {
                    CAnimBlendAssociation *na = CAnimManager::BlendAnimation(clump, grp, stdLoco, delta);
                    if (na) {
                        na->SetFlag(ABA_FLAG_ISPLAYING | ABA_FLAG_ISLOOPED |
                                    ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY);
                        na->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE | ABA_FLAG_IGNORE_ROOT_TRANSLATION);
                        na->SetSpeed(1.0f);
                    }
                    rp.appliedSyncAnimId = rp.syncAnimId;
                    rp.appliedSyncAnimFlags = rp.syncAnimFlags;
                    rp.lastLocoAnim = (int)stdLoco;
                }
                lockRemoteRootMotionInPlace(clump);
                continue;
            }

            bool isLoco = SampAnimIsLocomotion(rp.syncAnimId);
            bool oneShotTransition = (std::strstr(ae.name, "_STOP") != nullptr ||
                                      std::strstr(ae.name, "_START") != nullptr ||
                                      std::strstr(ae.name, "WALKSTART") != nullptr ||
                                      std::strstr(ae.name, "LAND") != nullptr ||
                                      std::strstr(ae.name, "LAUNCH") != nullptr ||
                                      std::strstr(ae.name, "FIGHT") != nullptr ||
                                      std::strstr(ae.name, "BAT_") != nullptr ||
                                      std::strstr(ae.name, "SWORD_") != nullptr ||
                                      std::strstr(ae.name, "KNIFE_") != nullptr);
            bool loop = !oneShotTransition &&
                        (((rp.syncAnimFlags & 0x1000u) != 0u) || SampAnimShouldDefaultLoop(rp.syncAnimId));
            bool freeze = ((rp.syncAnimFlags & 0x0400u) != 0u) && !loop && !isLoco && !oneShotTransition;

            bool needApply = (rp.syncAnimId != rp.appliedSyncAnimId);
            if (!needApply && loop) {
                int32 blkIdx = CAnimManager::GetAnimationBlockIndex(ae.lib);
                CAnimBlock *blk = (blkIdx >= 0) ? CAnimManager::GetAnimationBlock(blkIdx) : nullptr;
                CAnimBlendHierarchy *hier = (blk && blk->m_loaded) ? CAnimManager::GetAnimation(ae.name, blk) : nullptr;
                CAnimBlendAssociation *ca = hier ? RpAnimBlendClumpGetAssociation(clump, false, hier) : nullptr;
                if (!ca || ca->IsFlagSet(ABA_FLAG_ISBLENDAUTOREMOVE) || ca->GetBlendDelta() < 0.0f)
                    needApply = true;
            }
            if (needApply) {
                if (ApplyPedAnimationEx(rp.ped, ae.lib, ae.name, delta, loop,
                                        /*lockX=*/true, /*lockY=*/true, freeze, 0,
                                        /*useTask=*/false, /*isPartial=*/false, &rp.pendingAnim)) {
                    rp.appliedSyncAnimId = rp.syncAnimId;
                    rp.appliedSyncAnimFlags = rp.syncAnimFlags;
                    rp.lastLocoAnim = -1;
                }
            }
            // If a non-looping one-shot anim (e.g. RUN_STOP / JUMP_LAND) finished and auto-removed
            // while syncAnimId hasn't switched yet, restore IDLE so the ped never freezes in an empty clump.
            bool hasFullBody = false;
            for (CAnimBlendAssociation *a = RpAnimBlendClumpGetFirstAssociation(clump);
                 a != nullptr;
                 a = RpAnimBlendGetNextAssociation(a)) {
                if (!a->IsFlagSet(ABA_FLAG_ISPARTIAL) && !a->IsFlagSet(ABA_FLAG_FACIAL)) {
                    hasFullBody = true;
                    break;
                }
            }
            if (!hasFullBody) {
                AssocGroupId grp = (rp.ped->m_motionAnimGroup >= 0 && rp.ped->m_motionAnimGroup < ANIM_NUM_ASSOCGROUPS)
                                       ? rp.ped->m_motionAnimGroup
                                       : ANIM_STD_PED;
                CAnimBlendAssociation *na = CAnimManager::BlendAnimation(clump, grp, ANIM_STD_IDLE, 6.0f);
                if (na) {
                    na->SetFlag(ABA_FLAG_ISPLAYING | ABA_FLAG_ISLOOPED |
                                ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY);
                    na->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE | ABA_FLAG_IGNORE_ROOT_TRANSLATION);
                }
            }
            lockRemoteRootMotionInPlace(clump);
            continue;
        }

        // Velocity-driven locomotion fallback (animId == 0 or moving while reporting stale idle)
        int desiredAnim = rp.lastLocoAnim;
        if (desiredAnim < 0) desiredAnim = (int)ANIM_STD_IDLE;
        if (moveSpeedMps > 5.8f) {
            desiredAnim = (int)ANIM_STD_RUNFAST;
        } else if (moveSpeedMps > 2.4f) {
            if (desiredAnim != (int)ANIM_STD_RUNFAST || moveSpeedMps < 5.0f)
                desiredAnim = (int)ANIM_STD_RUN;
        } else if (moveSpeedMps > 0.55f) {
            if (desiredAnim != (int)ANIM_STD_RUN || moveSpeedMps < 1.9f)
                desiredAnim = (int)ANIM_STD_WALK;
        } else if (moveSpeedMps < 0.35f) {
            desiredAnim = (int)ANIM_STD_IDLE;
        }
        AssocGroupId grp = (rp.ped->m_motionAnimGroup >= 0 && rp.ped->m_motionAnimGroup < ANIM_NUM_ASSOCGROUPS)
                               ? rp.ped->m_motionAnimGroup
                               : ANIM_STD_PED;
        CAnimBlendAssociation *curA = RpAnimBlendClumpGetAssociation(clump, (uint32)desiredAnim);
        bool deadOrFading = (!curA || curA->IsFlagSet(ABA_FLAG_ISBLENDAUTOREMOVE) ||
                             curA->GetBlendDelta() < 0.0f || !curA->IsFlagSet(ABA_FLAG_ISPLAYING));
        if (desiredAnim != rp.lastLocoAnim || deadOrFading) {
            CAnimBlendAssociation *na = CAnimManager::BlendAnimation(clump, grp, (AnimationId)desiredAnim, 6.0f);
            if (na) {
                na->SetFlag(ABA_FLAG_ISPLAYING | ABA_FLAG_ISLOOPED |
                            ABA_FLAG_CANEXTRACTVELOCITY | ABA_FLAG_CANEXTRACTXVELOCITY);
                na->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE | ABA_FLAG_IGNORE_ROOT_TRANSLATION);
                na->SetSpeed(1.0f);
            }
            rp.lastLocoAnim = desiredAnim;
            rp.appliedSyncAnimId = 0;
        }
        lockRemoteRootMotionInPlace(clump);
    }
}

void HandlePickupEvent(const samp_raknet_pickup_event &ev)
{
    if (ev.action == SAMP_RAKNET_PICKUP_ACTION_DESTROY) {
        auto it = g_samp.pickups.find(ev.pickup_id);
        if (it != g_samp.pickups.end()) {
            if (it->second.obj) {
                if (IsObjectLive(it->second.obj)) {
                    CWorld::Remove(it->second.obj);
                    delete it->second.obj;
                }
                it->second.obj = nullptr;
            }
            g_samp.pickups.erase(it);
        }
        return;
    }
    if (ev.action == SAMP_RAKNET_PICKUP_ACTION_CREATE) {
        auto &pk = g_samp.pickups[ev.pickup_id];
        if (pk.obj) {
            if (IsObjectLive(pk.obj)) {
                CWorld::Remove(pk.obj);
                delete pk.obj;
            }
            pk.obj = nullptr;
        }
        pk.active = true;
        pk.pickupId = ev.pickup_id;
        pk.model = ev.model;
        pk.type = ev.type;
        memcpy(pk.pos, ev.pos, sizeof(pk.pos));
        if (ev.model > 0 && EnsureModelLoaded(ev.model)) {
            CObject *obj = CObject::Create(ev.model, true);
            if (obj) {
                obj->ObjectCreatedBy = MISSION_OBJECT;
                obj->SetIsStatic(true);
                obj->SetUsesCollision(false);
                obj->SetPosition(CVector(ev.pos[0], ev.pos[1], ev.pos[2]));
                CWorld::Add(obj);
                pk.obj = obj;
            }
        }
    }
}

void HandleActorEvent(const samp_raknet_actor_event &ev)
{
    auto &ac = g_samp.actors[ev.actor_id];
    if (ev.action == SAMP_RAKNET_ACTOR_ACTION_DESTROY) {
        if (ac.ped) {
            if (IsPedLive(ac.ped)) {
                CWorld::Remove(ac.ped);
                delete ac.ped;
            }
            ac.ped = nullptr;
        }
        ac.active = false;
        return;
    }
    if (ev.action == SAMP_RAKNET_ACTOR_ACTION_CREATE) {
        if (ac.ped) {
            if (IsPedLive(ac.ped)) {
                CWorld::Remove(ac.ped);
                delete ac.ped;
            }
            ac.ped = nullptr;
        }
        int32_t skin = ev.skin;
        if (!EnsurePedSkinLoaded(skin)) {
            skin = 0;
            if (!EnsurePedSkinLoaded(0))
                return;
        }
        CCivilianPed *ped = new CCivilianPed(PEDTYPE_CIVMALE, (UInt32)skin);
        if (!ped) return;
        ped->SetCharCreatedBy(MISSION_CHAR);
        ped->m_nPedFlags.bStayInSamePlace = true;
        ped->m_nPhysicalFlags.bCoorsFrozenByScript = true;
        ped->m_nPhysicalFlags.bDoGravity = false;
        ped->m_nPhysicalFlags.bInfiniteMass = true;
        ped->m_nFlags.bOffscreen = false;
        bool invuln = (ev.invulnerable != 0);
        ped->m_nPhysicalFlags.bNotDamagedByBullets = invuln;
        ped->m_nPhysicalFlags.bNotDamagedByFlames = invuln;
        ped->m_nPhysicalFlags.bNotDamagedByCollisions = invuln;
        ped->m_nPhysicalFlags.bNotDamagedByMelee = invuln;
        ped->SetPosition(CVector(ev.pos[0], ev.pos[1], ev.pos[2]));
        float rad = ev.rotation * kDegToRad;
        ped->m_fCurrentHeading = rad;
        ped->m_fDesiredHeading = rad;
        ped->SetHeading(rad);
        ped->m_nHealth = ev.health > 0.0f ? ev.health : 100.0f;
        CWorld::Add(ped);
        ped->UpdateRwMatrix();
        ped->UpdateRwFrame();
        ac.active = true;
        ac.ped = ped;
        ac.skin = skin;
        memcpy(ac.pos, ev.pos, sizeof(ac.pos));
        ac.headingDeg = ev.rotation;
        ac.health = ped->m_nHealth;
        ac.invulnerable = invuln;
        ac.pendingAnim.active = false;
    } else if (ac.ped && IsPedLive(ac.ped)) {
        if (ev.action == SAMP_RAKNET_ACTOR_ACTION_SET_POSITION) {
            memcpy(ac.pos, ev.pos, sizeof(ac.pos));
            ac.ped->Teleport(CVector(ev.pos[0], ev.pos[1], ev.pos[2]), false);
        } else if (ev.action == SAMP_RAKNET_ACTOR_ACTION_SET_FACING) {
            ac.headingDeg = ev.rotation;
            float rad = ev.rotation * kDegToRad;
            ac.ped->m_fCurrentHeading = rad;
            ac.ped->m_fDesiredHeading = rad;
            ac.ped->SetHeading(rad);
        } else if (ev.action == SAMP_RAKNET_ACTOR_ACTION_SET_HEALTH) {
            ac.ped->m_nHealth = ev.health;
            ac.health = ev.health;
        } else if (ev.action == SAMP_RAKNET_ACTOR_ACTION_SET_INVULNERABLE) {
            ac.invulnerable = ev.invulnerable != 0;
            ac.ped->m_nPhysicalFlags.bNotDamagedByBullets = ac.invulnerable;
            ac.ped->m_nPhysicalFlags.bNotDamagedByFlames = ac.invulnerable;
            ac.ped->m_nPhysicalFlags.bNotDamagedByCollisions = ac.invulnerable;
            ac.ped->m_nPhysicalFlags.bNotDamagedByMelee = ac.invulnerable;
        } else if (ev.action == SAMP_RAKNET_ACTOR_ACTION_APPLY_ANIMATION) {
            ApplyPedAnimationEx(ac.ped, ev.animation_lib, ev.animation_name,
                                ev.animation_delta > 0.0f ? ev.animation_delta : 4.0f,
                                ev.animation_loop != 0, /*lockX=*/true,
                                /*lockY=*/true, ev.animation_freeze != 0,
                                ev.animation_time, true, false, &ac.pendingAnim);
        } else if (ev.action == SAMP_RAKNET_ACTOR_ACTION_CLEAR_ANIMATIONS) {
            ClearPedAnimations(ac.ped, &ac.pendingAnim);
        }
    }
}

void HandleRemoveBuildingEvent(const samp_raknet_remove_building_event &ev)
{
    CVector center(ev.position[0], ev.position[1], ev.position[2]);
    float rSq = ev.radius * ev.radius;
    CBuildingPool &bpool = CPools::GetBuildingPool();
    for (int32 i = 0; i < bpool.GetSize(); i++) {
        CBuilding *b = bpool.GetSlot(i);
        if (!b) continue;
        if (ev.model != -1 && b->GetModelIndex() != ev.model) continue;
        CVector diff = b->GetPosition() - center;
        if (diff.MagnitudeSqr() <= rSq) {
            CEntity *lod = b->GetLod();
            if (lod && lod != b) {
                CWorld::Remove(lod);
                lod->SetIsVisible(false);
                lod->SetUsesCollision(false);
            }
            CWorld::Remove(b);
            b->SetIsVisible(false);
            b->SetUsesCollision(false);
        }
    }
}

void HandleMapIconEvent(const samp_raknet_map_icon_event &ev)
{
    auto it = g_samp.mapIconBlips.find(ev.index);
    if (it != g_samp.mapIconBlips.end()) {
        if (it->second != 0)
            CRadar::ClearBlip(it->second);
        g_samp.mapIconBlips.erase(it);
    }
    if (ev.action == SAMP_RAKNET_MAP_ICON_ACTION_SET) {
        int32 blip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(ev.pos[0], ev.pos[1], ev.pos[2]),
                                          (UInt32)ev.color, BLIPDISPLAY_BOTH, NULL);
        if (ev.icon > 0 && ev.icon < 64) {
            CRadar::SetBlipSprite(blip, (int32)ev.icon);
        }
        g_samp.mapIconBlips[ev.index] = blip;
    }
}

void UpdatePickupsAndCheckpoints()
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped) return;
    CVector ppos = ped->GetPosition();
    uint32_t now = NowMs();

    // Rotate pickups and check proximity
    float rotZ = (float)(now % 3600u) * (2.0f * kPi / 3600.0f);
    for (auto &kv : g_samp.pickups) {
        auto &pk = kv.second;
        if (!pk.active) continue;
        if (pk.obj) {
            pk.obj->SetHeading(rotZ);
        }
        if (g_samp.rakClient && g_samp.connected && (now - pk.lastTriggeredMs) > 2000u) {
            float dx = ppos.x - pk.pos[0];
            float dy = ppos.y - pk.pos[1];
            float dz = ppos.z - pk.pos[2];
            if (dx * dx + dy * dy + dz * dz < 3.24f) {  // 1.8m
                pk.lastTriggeredMs = now;
                samp_raknet_client_send_pickup_notification(g_samp.rakClient, pk.pickupId);
            }
        }
    }
}

void UpdateSpectateCamera()
{
    if (!g_samp.spectating) return;
    CVector target(0, 0, 0);
    bool haveTarget = false;
    if (g_samp.spectatePlayerId != 0xFFFF) {
        auto it = g_samp.remotePlayers.find(g_samp.spectatePlayerId);
        if (it != g_samp.remotePlayers.end() && it->second.ped) {
            target = it->second.ped->GetPosition();
            haveTarget = true;
        }
    } else if (g_samp.spectateVehicleId != 0xFFFF) {
        auto it = g_samp.vehicles.find(g_samp.spectateVehicleId);
        if (it != g_samp.vehicles.end() && it->second.veh) {
            target = it->second.veh->GetPosition();
            haveTarget = true;
        }
    }
    if (haveTarget) {
        CVector camPos(target.x - 6.0f, target.y - 6.0f, target.z + 3.0f);
        TheCamera.SetCamPositionForFixedMode(camPos, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(target, 2, 1);
    }
}

void TryEnterNearestVehicleAsPassenger()
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped || GetSeatedVehicle(ped)) return;
    CVector ppos = ped->GetPosition();
    CVehicle *bestVeh = nullptr;
    uint16_t bestId = 0xFFFF;
    float bestDistSq = 100.0f;  // 10m radius
    for (const auto &kv : g_samp.vehicles) {
        if (!kv.second.active || !kv.second.veh) continue;
        CVector diff = kv.second.veh->GetPosition() - ppos;
        float d2 = diff.MagnitudeSqr();
        if (d2 < bestDistSq) {
            bestDistSq = d2;
            bestVeh = kv.second.veh;
            bestId = kv.first;
        }
    }
    if (bestVeh && ped->GetPedIntelligence()) {
        ped->GetPedIntelligence()->GetTaskManager().SetTask(
            new CTaskComplexEnterCarAsPassenger(bestVeh, 0, false), TASK_PRIORITY_PRIMARY, false);
        if (g_samp.rakClient && g_samp.connected && bestId != 0xFFFF) {
            samp_raknet_client_send_enter_vehicle(g_samp.rakClient, bestId, 1);
            g_samp.lastSentEnterVehId = bestId;
        }
    }
}

void OpenDialogFromSnapshot(const samp_raknet_rpc_probe_snapshot &s)
{
    g_samp.dialog.id = s.last_dialog_id;
    g_samp.dialog.style = s.last_dialog_style;
    g_samp.dialog.title = Cp1251ToUtf8(s.dialog_title);
    g_samp.dialog.info = Cp1251ToUtf8(s.dialog_info);
    g_samp.dialog.button1 = Cp1251ToUtf8(s.dialog_button1);
    g_samp.dialog.button2 = Cp1251ToUtf8(s.dialog_button2);
    g_samp.dialog.inputText.clear();
    g_samp.dialog.selectedItem = 0;
    g_samp.dialog.scrollOffset = 0;
    g_samp.dialog.listItems.clear();

    if (s.last_dialog_id == 0xFFFFu) {
        g_samp.dialog.active = false;
        return;
    }

    const std::string &info = g_samp.dialog.info;
    size_t start = 0;
    while (start <= info.size()) {
        size_t nl = info.find('\n', start);
        std::string line = (nl == std::string::npos) ? info.substr(start) : info.substr(start, nl - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        // Expand tabs nicely for TABLIST
        std::string expanded;
        for (char ch : line) {
            if (ch == '\t')
                expanded.append("    ");
            else
                expanded.push_back(ch);
        }
        g_samp.dialog.listItems.push_back(expanded);
        if (nl == std::string::npos)
            break;
        start = nl + 1;
    }
    g_samp.dialog.active = true;
}

void SendDialogResponse(uint8_t button)
{
    if (!g_samp.dialog.active)
        return;
    int16_t listitem = -1;
    if (g_samp.dialog.style == 2 || g_samp.dialog.style == 4 || g_samp.dialog.style == 5) {
        listitem = (int16_t)g_samp.dialog.selectedItem;
    }
    std::string wireInput = Utf8ToCp1251(g_samp.dialog.inputText);
    if (g_samp.rakClient) {
        samp_raknet_client_queue_dialog_response(
            g_samp.rakClient, g_samp.dialog.id, button, listitem, wireInput.c_str());
    }
    g_samp.dialog.active = false;
}

void ProcessSnapshotEvents(const samp_raknet_rpc_probe_snapshot &s)
{
    // 1. InitGame
    if ((s.flags & SAMP_RAKNET_RPC_FLAG_INIT_GAME) && !g_samp.initGameHandled) {
        g_samp.initGameHandled = true;
        if (g_samp.rakClient) {
            samp_raknet_client_mark_logged_on(g_samp.rakClient);
        }
        g_samp.localPlayerId = s.init_local_player_id;
        g_samp.hostname = Cp1251ToUtf8(s.init_hostname);
        g_samp.nameTagDistance = s.init_name_tag_draw_distance > 1.0f ? s.init_name_tag_draw_distance : 70.0f;
        g_samp.showPlayerTags = s.init_show_player_tags != 0;

        // Default Living World OFF on standard SA-MP servers; auto-enable on openSAMP Sandbox rooms
        // (and allow live server override via OSB:W<0|1>:D<0..150>:P<0..6> in SetShopName RPC 33).
        bool isSandboxHost = (g_samp.hostname.find("openSAMP Sandbox") != std::string::npos);
        ApplyLivingWorldConfig(isSandboxHost, isSandboxHost ? 0.85f : 0.0f, 0u, isSandboxHost);

        CWeather::ForceWeatherNow((Int16)s.init_weather);
        CClock::SetGameClock(s.init_world_time, 0, 1);

        auto &me = g_samp.players[g_samp.localPlayerId];
        me.connected = true;
        me.name = g_samp.cfg.name;

        PushChatLine("Connected. Joining the game...", 0xA9C4E4FFu);
        PushChatLine("Connected to {FFFFFF}" + g_samp.hostname, 0xA9C4E4FFu);

        if (!g_samp.spawned) {
            g_samp.inClassSelection = true;
            if (g_samp.rakClient) {
                samp_raknet_client_request_class_delta(g_samp.rakClient, 0);
            }
        }
    }

    // 2. Client Messages (Chat)
    {
        uint32_t maxSeq = g_samp.lastClientMsgSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_CLIENT_MESSAGE_RING; ++i) {
            const auto &m = s.client_messages[i];
            if (m.seq > g_samp.lastClientMsgSeq) {
                PushChatLine(m.text, m.color);
                if (m.seq > maxSeq)
                    maxSeq = m.seq;
            }
        }
        g_samp.lastClientMsgSeq = maxSeq;
    }

    // 3. Player Pool events
    {
        uint32_t maxSeq = g_samp.lastPlayerPoolSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_PLAYER_POOL_EVENT_RING; ++i) {
            const auto &ev = s.player_pool_events[i];
            if (ev.seq <= g_samp.lastPlayerPoolSeq)
                continue;
            if (ev.seq > maxSeq)
                maxSeq = ev.seq;
            auto &p = g_samp.players[ev.player_id];
            if (ev.action == SAMP_RAKNET_PLAYER_POOL_ACTION_JOIN) {
                p.connected = true;
                p.isNpc = ev.is_npc != 0;
                p.name = Cp1251ToUtf8(ev.name);
                p.color = ev.color;
            } else if (ev.action == SAMP_RAKNET_PLAYER_POOL_ACTION_QUIT) {
                p.connected = false;
                auto rit = g_samp.remotePlayers.find(ev.player_id);
                if (rit != g_samp.remotePlayers.end())
                    DestroyRemotePlayerEntity(rit->second);
            } else if (ev.action == SAMP_RAKNET_PLAYER_POOL_ACTION_RENAME) {
                p.name = Cp1251ToUtf8(ev.name);
            } else if (ev.action == SAMP_RAKNET_PLAYER_POOL_ACTION_COLOR) {
                p.color = ev.color;
            } else if (ev.action == SAMP_RAKNET_PLAYER_POOL_ACTION_TEAM) {
                p.team = ev.reason;
            }
        }
        g_samp.lastPlayerPoolSeq = maxSeq;
    }

    // 4. Score/Ping
    for (uint32_t i = 0; i < s.score_ping_count && i < SAMP_RAKNET_SCORE_PING_MAX_ENTRIES; ++i) {
        const auto &sp = s.score_ping_entries[i];
        auto it = g_samp.players.find(sp.player_id);
        if (it != g_samp.players.end()) {
            it->second.score = sp.score;
            it->second.ping = sp.ping;
        }
    }

    // 5. Death Window (Kill feed)
    {
        uint32_t maxSeq = g_samp.lastDeathWindowSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_DEATH_WINDOW_EVENT_RING; ++i) {
            const auto &ev = s.death_window_events[i];
            if (ev.seq <= g_samp.lastDeathWindowSeq)
                continue;
            if (ev.seq > maxSeq)
                maxSeq = ev.seq;
            if (ev.action == SAMP_RAKNET_DEATH_WINDOW_ACTION_CLEAR) {
                g_samp.killFeed.clear();
            } else if (ev.action == SAMP_RAKNET_DEATH_WINDOW_ACTION_ADD) {
                KillFeedEntry ke;
                ke.reason = ev.reason;
                auto kit = g_samp.players.find(ev.killer_id);
                if (kit != g_samp.players.end()) {
                    ke.killer = kit->second.name;
                    ke.killerColor = NormalizeSampRgba(kit->second.color);
                }
                auto vit = g_samp.players.find(ev.killee_id);
                if (vit != g_samp.players.end()) {
                    ke.killee = vit->second.name;
                    ke.killeeColor = NormalizeSampRgba(vit->second.color);
                }
                g_samp.killFeed.push_back(ke);
                while (g_samp.killFeed.size() > 5)
                    g_samp.killFeed.pop_front();
            }
        }
        g_samp.lastDeathWindowSeq = maxSeq;
    }

    // 6. Dialogs
    if (s.flags & SAMP_RAKNET_RPC_FLAG_DIALOG) {
        if (s.last_dialog_id != g_samp.lastDialogIdSeen ||
            s.last_dialog_style != g_samp.lastDialogStyleSeen ||
            g_samp.lastDialogTitleSeen != s.dialog_title ||
            g_samp.lastDialogInfoSeen != s.dialog_info) {
            g_samp.lastDialogIdSeen = s.last_dialog_id;
            g_samp.lastDialogStyleSeen = s.last_dialog_style;
            g_samp.lastDialogTitleSeen = s.dialog_title;
            g_samp.lastDialogInfoSeen = s.dialog_info;
            OpenDialogFromSnapshot(s);
        }
    }

    // 7. Class selection & Spawn
    if (s.force_class_selection_seq > g_samp.lastForceClassSeq) {
        g_samp.lastForceClassSeq = s.force_class_selection_seq;
        g_samp.inClassSelection = true;
        g_samp.spawned = false;
    }

    bool hasClassReply = (s.flags & SAMP_RAKNET_RPC_FLAG_REQUEST_CLASS_REPLY) != 0;
    if (hasClassReply && (!g_samp.prevRequestClassReply || s.spawn_info_seq != g_samp.lastSpawnInfoSeq)) {
        if (g_samp.inClassSelection && s.request_class_outcome) {
            CPlayerPed *ped = FindPlayerPed();
            if (ped) {
                SetPlayerSkinSafe(ped, s.spawn_skin);
                ped->Teleport(CVector(s.spawn_pos[0], s.spawn_pos[1], s.spawn_pos[2]), false);
                ped->SetHeading(s.spawn_rotation * kDegToRad);
            }
        }
    }
    g_samp.prevRequestClassReply = hasClassReply;

    bool hasSpawnReply = (s.flags & SAMP_RAKNET_RPC_FLAG_REQUEST_SPAWN_REPLY) != 0;
    if (hasSpawnReply && (!g_samp.prevRequestSpawnReply || (s.request_spawn_outcome && (g_samp.inClassSelection || !g_samp.spawned)))) {
        if (s.request_spawn_outcome == 2u ||
            (s.request_spawn_outcome == 1u && (g_samp.inClassSelection || !g_samp.spawned))) {
            PerformLocalSpawn(s);
        }
    }
    g_samp.prevRequestSpawnReply = hasSpawnReply;

    if (s.spawn_info_seq > g_samp.lastSpawnInfoSeq) {
        g_samp.lastSpawnInfoSeq = s.spawn_info_seq;
        if (!g_samp.inClassSelection && !g_samp.spawned && !g_samp.spectating && g_samp.initGameHandled) {
            PerformLocalSpawn(s);
        }
    }

    // 8. Local Player RPCs
    CPlayerPed *ped = FindPlayerPed();
    if (ped) {
        if (s.player_pos_seq > g_samp.lastPlayerPosSeq) {
            g_samp.lastPlayerPosSeq = s.player_pos_seq;
            CVector pos(s.player_pos[0], s.player_pos[1], s.player_pos[2]);
            LoadSceneForSamp(pos);
            ped->Teleport(pos, false);
        }
        if (s.player_pos_find_z_seq > g_samp.lastPlayerPosFindZSeq) {
            g_samp.lastPlayerPosFindZSeq = s.player_pos_find_z_seq;
            CVector pos(s.player_pos_find_z[0], s.player_pos_find_z[1], s.player_pos_find_z[2]);
            LoadSceneForSamp(pos);
            float gz = CWorld::FindGroundZForCoord(pos.x, pos.y);
            pos.z = gz + 0.5f;
            ped->Teleport(pos, false);
        }
        if (s.player_facing_seq > g_samp.lastPlayerFacingSeq) {
            g_samp.lastPlayerFacingSeq = s.player_facing_seq;
            float rad = s.player_facing_angle * kDegToRad;
            ped->m_fCurrentHeading = rad;
            ped->m_fDesiredHeading = rad;
            ped->SetHeading(rad);
        }
        if (s.player_health_seq > g_samp.lastPlayerHealthSeq) {
            g_samp.lastPlayerHealthSeq = s.player_health_seq;
            ped->m_nHealth = s.player_health;
            g_samp.suppressTakeDamageUntilMs = NowMs() + 350u;
            g_samp.prevLocalTotalHp = std::max(0.0f, ped->m_nHealth) + std::max(0.0f, ped->m_nArmour);
        }
        if (s.player_armour_seq > g_samp.lastPlayerArmourSeq) {
            g_samp.lastPlayerArmourSeq = s.player_armour_seq;
            ped->m_nArmour = s.player_armour;
            g_samp.suppressTakeDamageUntilMs = NowMs() + 350u;
            g_samp.prevLocalTotalHp = std::max(0.0f, ped->m_nHealth) + std::max(0.0f, ped->m_nArmour);
        }
        if (s.player_skin_seq > g_samp.lastPlayerSkinSeq) {
            g_samp.lastPlayerSkinSeq = s.player_skin_seq;
            if (s.player_skin_player_id == g_samp.localPlayerId) {
                SetPlayerSkinSafe(ped, s.player_skin);
            } else {
                auto rit = g_samp.remotePlayers.find((uint16_t)s.player_skin_player_id);
                if (rit != g_samp.remotePlayers.end() && rit->second.ped && IsPedLive(rit->second.ped)) {
                    SetPedSkinSafe(rit->second.ped, s.player_skin);
                    rit->second.skin = s.player_skin;
                }
            }
        }
        if (s.player_controllable_seq > g_samp.lastPlayerControllableSeq) {
            g_samp.lastPlayerControllableSeq = s.player_controllable_seq;
            g_samp.controllable = (s.player_controllable != 0);
            CWorld::Players[0].MakePlayerSafe(!g_samp.controllable, 0.0f);
        }
        if (s.reset_player_weapons_seq > g_samp.lastResetWeaponsSeq) {
            g_samp.lastResetWeaponsSeq = s.reset_player_weapons_seq;
            ped->ClearWeapons();
        }
        {
            uint32_t maxSeq = g_samp.lastGivenWeaponSeq;
            for (uint32_t i = 0; i < SAMP_RAKNET_GIVE_WEAPON_EVENT_RING; ++i) {
                const auto &w = s.given_weapon_events[i];
                if (w.seq > g_samp.lastGivenWeaponSeq) {
                    if (w.weapon > 0 && w.weapon < 47)
                        ped->GiveWeapon((eWeaponType)w.weapon, w.ammo, true);
                    if (w.seq > maxSeq)
                        maxSeq = w.seq;
                }
            }
            g_samp.lastGivenWeaponSeq = maxSeq;
        }
        if (s.reset_player_money_seq > g_samp.lastResetMoneySeq) {
            g_samp.lastResetMoneySeq = s.reset_player_money_seq;
            CWorld::Players[0].Score = 0;
        }
        {
            uint32_t maxSeq = g_samp.lastGiveMoneySeq;
            for (uint32_t i = 0; i < SAMP_RAKNET_GIVE_MONEY_EVENT_RING; ++i) {
                const auto &m = s.give_money_events[i];
                if (m.seq > g_samp.lastGiveMoneySeq) {
                    CWorld::Players[0].Score += m.amount;
                    if (m.seq > maxSeq)
                        maxSeq = m.seq;
                }
            }
            g_samp.lastGiveMoneySeq = maxSeq;
        }
        if (s.player_wanted_level_seq > g_samp.lastWantedSeq) {
            g_samp.lastWantedSeq = s.player_wanted_level_seq;
            uint8_t wl = std::min<uint8_t>(s.player_wanted_level, 6u);
            if (wl > 0 && g_samp.livingWorldEnabled && wl > g_samp.livingWorldMaxWanted) {
                g_samp.livingWorldMaxWanted = wl;
            }
            CWanted::SetMaximumWantedLevel(std::max<uint8_t>(g_samp.livingWorldMaxWanted, wl));
            ped->CheatWantedLevel((Int32)wl);
        }
        if (s.remove_player_from_vehicle_seq > g_samp.lastRemoveFromVehSeq) {
            g_samp.lastRemoveFromVehSeq = s.remove_player_from_vehicle_seq;
            if (CVehicle *sv = GetSeatedVehicle(ped)) {
                CTaskSimpleCarSetPedOut outTask(sv, 0, false);
                outTask.SetIsWarpingPedOutOfCar();
                outTask.ProcessPed(ped);
            }
        }
    }

    // 9. World & Camera RPCs
    if ((s.flags & SAMP_RAKNET_RPC_FLAG_WEATHER) && g_samp.lastWeatherFlagSeen != s.weather + 1u) {
        g_samp.lastWeatherFlagSeen = s.weather + 1u;
        CWeather::ForceWeatherNow((Int16)s.weather);
    }
    if ((s.flags & (SAMP_RAKNET_RPC_FLAG_WORLD_TIME | SAMP_RAKNET_RPC_FLAG_SET_TIME_EX))) {
        uint32_t packed = ((uint32_t)s.world_time_hour << 8) | s.world_time_minute | 0x10000u;
        if (packed != g_samp.lastWorldTimeFlagSeen) {
            g_samp.lastWorldTimeFlagSeen = packed;
            CClock::SetGameClock(s.world_time_hour, s.world_time_minute, 1);
        }
    }
    if ((s.flags & SAMP_RAKNET_RPC_FLAG_INTERIOR) && g_samp.lastInteriorFlagSeen != s.interior + 1u) {
        g_samp.lastInteriorFlagSeen = s.interior + 1u;
        CGame::currArea = s.interior;
        CStreaming::RemoveBuildingsNotInArea(s.interior);
        if (ped)
            ped->SetAreaCode(s.interior);
    }
    if (s.camera_event_seq > g_samp.lastCameraEventSeq) {
        g_samp.lastCameraEventSeq = s.camera_event_seq;
        g_samp.camInterpPosActive = false;
        g_samp.camInterpLookActive = false;
        g_samp.camAttachedObjectId = 0xFFFF;
        std::memcpy(g_samp.camCurPos, s.camera_pos, sizeof(g_samp.camCurPos));
        std::memcpy(g_samp.camCurLook, s.camera_look_at, sizeof(g_samp.camCurLook));
        CVector camPos(s.camera_pos[0], s.camera_pos[1], s.camera_pos[2]);
        CVector lookAt(s.camera_look_at[0], s.camera_look_at[1], s.camera_look_at[2]);
        TheCamera.SetCamPositionForFixedMode(camPos, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(lookAt, 2, 1);
    }
    // Update ClientCheck type=2 entity physical flags (SA-MP 0.3.7 saco/net/netrpc.cpp:958)
    if (ped && IsPedLive(ped)) {
        CVehicle *curVeh = GetSeatedVehicle(ped);
        if (curVeh && IsVehicleLive(curVeh)) {
            uint32_t vf = 0;
            std::memcpy(&vf, &curVeh->m_nPhysicalFlags, std::min(sizeof(vf), sizeof(curVeh->m_nPhysicalFlags)));
            samp_raknet_client_set_local_phys_flags(vf, 1);
        } else {
            uint32_t pf = 0;
            std::memcpy(&pf, &ped->m_nPhysicalFlags, std::min(sizeof(pf), sizeof(ped->m_nPhysicalFlags)));
            samp_raknet_client_set_local_phys_flags(pf, 0);
        }
    }

    // Separate Pos and LookAt interpolation cursors so simultaneous InterpolateCameraPos + LookAt never overwrite each other
    if (s.camera_interp_pos_seq > g_samp.lastCamInterpPosSeq) {
        g_samp.lastCamInterpPosSeq = s.camera_interp_pos_seq;
        g_samp.lastCamInterpSeq = s.camera_interpolate_seq;
        g_samp.camAttachedObjectId = 0xFFFF;
        uint32_t now = NowMs();
        uint32_t dur = s.camera_interp_pos_time_ms > 0 ? (uint32_t)s.camera_interp_pos_time_ms : 0u;
        std::memcpy(g_samp.camPosFrom, s.camera_interp_pos_from, sizeof(g_samp.camPosFrom));
        std::memcpy(g_samp.camPosTo, s.camera_interp_pos_to, sizeof(g_samp.camPosTo));
        std::memcpy(g_samp.camCurPos, s.camera_interp_pos_from, sizeof(g_samp.camCurPos));
        g_samp.camPosStartMs = now;
        g_samp.camPosDurationMs = dur;
        g_samp.camInterpPosActive = true;
    }
    if (s.camera_interp_look_seq > g_samp.lastCamInterpLookSeq) {
        g_samp.lastCamInterpLookSeq = s.camera_interp_look_seq;
        g_samp.lastCamInterpSeq = s.camera_interpolate_seq;
        g_samp.camAttachedObjectId = 0xFFFF;
        uint32_t now = NowMs();
        uint32_t dur = s.camera_interp_look_time_ms > 0 ? (uint32_t)s.camera_interp_look_time_ms : 0u;
        std::memcpy(g_samp.camLookFrom, s.camera_interp_look_from, sizeof(g_samp.camLookFrom));
        std::memcpy(g_samp.camLookTo, s.camera_interp_look_to, sizeof(g_samp.camLookTo));
        std::memcpy(g_samp.camCurLook, s.camera_interp_look_from, sizeof(g_samp.camCurLook));
        g_samp.camLookStartMs = now;
        g_samp.camLookDurationMs = dur;
        g_samp.camInterpLookActive = true;
    }
    if (s.camera_attach_object_seq > g_samp.lastCamAttachObjSeq) {
        g_samp.lastCamAttachObjSeq = s.camera_attach_object_seq;
        g_samp.camInterpPosActive = false;
        g_samp.camAttachedObjectId = s.camera_object_id;
    }
    if (s.camera_behind_seq > g_samp.lastCameraBehindSeq) {
        g_samp.lastCameraBehindSeq = s.camera_behind_seq;
        g_samp.camInterpPosActive = false;
        g_samp.camInterpLookActive = false;
        g_samp.camAttachedObjectId = 0xFFFF;
        TheCamera.RestoreWithJumpCut();
    }

    // 9b. Animations, Special Actions (ring buffer so simultaneous RPCs for multiple players never overwrite each other)
    {
        uint32_t maxSeq = g_samp.lastAnimEventSeq;
        for (uint32_t i = 0; i < s.anim_event_count && i < SAMP_RAKNET_ANIM_EVENT_RING; ++i) {
            const auto &ev = s.anim_events[i];
            if (ev.seq <= g_samp.lastAnimEventSeq)
                continue;
            if (ev.seq > maxSeq)
                maxSeq = ev.seq;

            bool isLocal = (ev.player_id == g_samp.localPlayerId || ev.player_id == 0xFFFFu);
            CPed *targetPed = nullptr;
            RemotePlayerEntity *targetRp = nullptr;
            PendingPedAnim *pendingSlot = nullptr;
            if (isLocal) {
                targetPed = ped;
                pendingSlot = &g_samp.localPendingAnim;
            } else {
                auto pit = g_samp.remotePlayers.find(ev.player_id);
                if (pit != g_samp.remotePlayers.end() && pit->second.streamedIn && IsPedLive(pit->second.ped)) {
                    targetRp = &pit->second;
                    targetPed = targetRp->ped;
                    pendingSlot = &targetRp->pendingAnim;
                }
            }

            if (ev.action == SAMP_RAKNET_ANIM_ACTION_APPLY) {
                if (targetPed) {
                    ApplyPedAnimationEx(targetPed, ev.lib, ev.name, ev.delta,
                                        ev.loop != 0, ev.lock_x != 0, ev.lock_y != 0,
                                        ev.freeze != 0, ev.time,
                                        /*useTask=*/true, /*isPartial=*/false, pendingSlot);
                    if (targetRp) {
                        targetRp->hasRpcAnim = true;
                        targetRp->rpcAnimUntilMs = NowMs() + (ev.time > 0 ? (uint32_t)ev.time : 600u);
                        targetRp->appliedSyncAnimId = 0;
                    }
                }
            } else if (ev.action == SAMP_RAKNET_ANIM_ACTION_CLEAR) {
                if (targetPed) {
                    ClearPedAnimations(targetPed, pendingSlot);
                    if (isLocal) {
                        g_samp.localServerSpecialAction = 0;
                        g_samp.localAppliedSpecialAction = 0;
                    } else if (targetRp) {
                        targetRp->hasRpcAnim = false;
                        targetRp->appliedSyncAnimId = 0;
                    }
                }
            } else if (ev.action == SAMP_RAKNET_ANIM_ACTION_SPECIAL) {
                if (ped) {
                    ApplyPedSpecialAction(ped, ev.special_action, true,
                                          g_samp.localAppliedSpecialAction, &g_samp.localPendingAnim);
                }
            }
        }
        g_samp.lastAnimEventSeq = maxSeq;
        g_samp.lastApplyAnimSeq = s.apply_animation_seq;
        g_samp.lastClearAnimSeq = s.clear_animations_seq;
        g_samp.lastSpecialActionSeq = s.special_action_seq;
    }
    if (s.play_sound_seq > g_samp.lastPlaySoundSeq) {
        g_samp.lastPlaySoundSeq = s.play_sound_seq;
        if (s.play_sound_id > 0) {
            if (s.play_sound_pos[0] == 0.0f && s.play_sound_pos[1] == 0.0f && s.play_sound_pos[2] == 0.0f) {
                AudioEngine.ReportFrontendAudioEvent((tAudioEvent)s.play_sound_id, 0.0f, 1.0f);
            } else {
                CVector sp(s.play_sound_pos[0], s.play_sound_pos[1], s.play_sound_pos[2]);
                AudioEngine.ReportMissionAudioEvent((UInt16)s.play_sound_id, sp);
            }
        }
    }
    if (s.gravity_seq > g_samp.lastGravitySeq) {
        g_samp.lastGravitySeq = s.gravity_seq;
        g_samp.customGravity = s.gravity;
    }
    if (s.vehicle_velocity_seq > g_samp.lastVehVelSeq) {
        g_samp.lastVehVelSeq = s.vehicle_velocity_seq;
        if (CVehicle *sv = GetSeatedVehicle(ped)) {
            if (s.vehicle_velocity_turn) {
                sv->SetTurnSpeed(s.vehicle_velocity[0], s.vehicle_velocity[1], s.vehicle_velocity[2]);
            } else {
                sv->SetMoveSpeed(s.vehicle_velocity[0], s.vehicle_velocity[1], s.vehicle_velocity[2]);
            }
        }
    }
    if (s.world_bounds_seq > g_samp.lastWorldBoundsSeq) {
        g_samp.lastWorldBoundsSeq = s.world_bounds_seq;
        std::memcpy(g_samp.worldBounds, s.world_bounds, sizeof(g_samp.worldBounds));
        g_samp.worldBoundsActive = (s.world_bounds[0] > s.world_bounds[1] && s.world_bounds[2] > s.world_bounds[3]);
    }
    {
        uint32_t maxSeq = g_samp.lastNameTagSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_NAME_TAG_EVENT_RING; ++i) {
            const auto &ev = s.name_tag_events[i];
            if (ev.seq > g_samp.lastNameTagSeq) {
                if (ev.show)
                    g_samp.hiddenNameTags.erase(ev.player_id);
                else
                    g_samp.hiddenNameTags.insert(ev.player_id);
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastNameTagSeq = maxSeq;
    }

    // 9c. Classic Menus, Fighting Styles, Weapon Skills, Drunk Level
    if (s.menu_event_seq > g_samp.lastMenuEventSeq) {
        g_samp.lastMenuEventSeq = s.menu_event_seq;
        if (s.menu_event_action == SAMP_RAKNET_MENU_ACTION_HIDE) {
            g_samp.classicMenu.visible = false;
        } else if ((s.menu_event_action == SAMP_RAKNET_MENU_ACTION_SHOW ||
                    s.menu_event_action == SAMP_RAKNET_MENU_ACTION_INIT) && s.menu.valid) {
            auto &m = g_samp.classicMenu;
            m.menuId = s.menu.menu_id;
            m.columns = std::clamp<uint8_t>(s.menu.columns, 1, SAMP_RAKNET_MENU_MAX_COLUMNS);
            m.interactionEnabled = s.menu.interaction_enabled != 0;
            m.title = Cp1251ToUtf8(s.menu.title);
            m.rowCount = (int)std::min<uint8_t>(s.menu.column_item_count[0], SAMP_RAKNET_MENU_MAX_ITEMS);
            for (int c = 0; c < m.columns; ++c) {
                m.colHeaders[c] = Cp1251ToUtf8(s.menu.column_header[c]);
                for (int r = 0; r < m.rowCount; ++r) {
                    m.items[c][r] = Cp1251ToUtf8(s.menu.items[c][r]);
                }
            }
            for (int r = 0; r < SAMP_RAKNET_MENU_MAX_ITEMS; ++r) {
                m.rowEnabled[r] = s.menu.row_enabled[r] != 0;
            }
            if (s.menu_event_action == SAMP_RAKNET_MENU_ACTION_SHOW) {
                m.visible = true;
                m.selectedRow = 0;
            }
        }
    }
    if (s.player_fighting_style_seq > g_samp.lastFightStyleSeq) {
        g_samp.lastFightStyleSeq = s.player_fighting_style_seq;
        CPed *targetPed = nullptr;
        if (s.player_fighting_style_player_id == g_samp.localPlayerId ||
            s.player_fighting_style_player_id == 0xFFFF) {
            targetPed = ped;
        } else {
            auto pit = g_samp.remotePlayers.find(s.player_fighting_style_player_id);
            if (pit != g_samp.remotePlayers.end() && pit->second.streamedIn) {
                pit->second.fightingStyle = s.player_fighting_style;
                targetPed = pit->second.ped;
            }
        }
        if (targetPed) {
            targetPed->m_nExtraMeleeCombo = s.player_fighting_style;
        }
    }
    for (uint32_t sk = 0; sk < 11u; ++sk) {
        if (s.player_skill_revs[sk] > g_samp.lastSkillRevs[sk]) {
            g_samp.lastSkillRevs[sk] = s.player_skill_revs[sk];
            CStats::SetStatValue((UInt16)(WEAPONTYPE_PISTOL_SKILL + sk), (float)s.player_skills[sk]);
        }
    }
    if (s.player_skill_seq > g_samp.lastSkillSeq) {
        g_samp.lastSkillSeq = s.player_skill_seq;
        if ((s.player_skill_player_id == g_samp.localPlayerId || s.player_skill_player_id == 0xFFFF) &&
            s.player_skill < 11u) {
            CStats::SetStatValue((UInt16)(WEAPONTYPE_PISTOL_SKILL + s.player_skill), (float)s.player_skill_level);
        }
    }
    if (s.player_team_seq > g_samp.lastTeamSeq) {
        g_samp.lastTeamSeq = s.player_team_seq;
        if (s.player_team_player_id == g_samp.localPlayerId || s.player_team_player_id == 0xFFFF) {
            g_samp.localTeam = s.player_team;
        } else {
            auto pit = g_samp.remotePlayers.find(s.player_team_player_id);
            if (pit != g_samp.remotePlayers.end()) {
                pit->second.team = s.player_team;
            }
        }
    }
    if (s.player_drunk_seq > g_samp.lastDrunkSeq) {
        g_samp.lastDrunkSeq = s.player_drunk_seq;
        g_samp.drunkLevel = s.player_drunk_level;
    }

    // 10. Vehicles
    {
        uint32_t maxSeq = g_samp.lastVehicleEventSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_VEHICLE_EVENT_RING; ++i) {
            const auto &ev = s.vehicle_events[i];
            if (ev.seq > g_samp.lastVehicleEventSeq) {
                SpawnOrUpdateVehicle(ev);
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastVehicleEventSeq = maxSeq;
    }

    // 11. Objects
    {
        uint32_t maxSeq = g_samp.lastObjectEventSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_OBJECT_EVENT_RING; ++i) {
            const auto &ev = s.object_events[i];
            if (ev.seq > g_samp.lastObjectEventSeq) {
                HandleObjectEvent(ev);
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastObjectEventSeq = maxSeq;
    }

    // 11b. Player Attached Objects (accessories)
    {
        uint32_t maxSeq = g_samp.lastAttachedObjectSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_ATTACHED_OBJECT_EVENT_RING; ++i) {
            const auto &ev = s.attached_object_events[i];
            if (ev.seq > g_samp.lastAttachedObjectSeq) {
                HandleAttachedObjectEvent(ev);
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastAttachedObjectSeq = maxSeq;
    }

    // 12. Remote Players & Sync
    {
        uint32_t maxSeq = g_samp.lastRemotePlayerSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_EVENT_RING; ++i) {
            const auto &ev = s.remote_player_events[i];
            if (ev.seq > g_samp.lastRemotePlayerSeq) {
                HandleRemotePlayerEvent(ev);
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastRemotePlayerSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastRemoteOnfootSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_SYNC_RING; ++i) {
            const auto &sy = s.remote_player_syncs[i];
            if (sy.seq > g_samp.lastRemoteOnfootSeq) {
                ApplyRemoteOnfootSync(sy);
                if (sy.seq > maxSeq)
                    maxSeq = sy.seq;
            }
        }
        g_samp.lastRemoteOnfootSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastRemoteVehSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_SYNC_RING; ++i) {
            const auto &sy = s.remote_vehicle_syncs[i];
            if (sy.seq > g_samp.lastRemoteVehSeq) {
                ApplyRemoteVehicleSync(sy);
                if (sy.seq > maxSeq)
                    maxSeq = sy.seq;
            }
        }
        g_samp.lastRemoteVehSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastRemoteAimSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_SYNC_RING; ++i) {
            const auto &aim = s.remote_aim_syncs[i];
            if (aim.seq > g_samp.lastRemoteAimSeq) {
                ApplyRemoteAimSync(aim);
                if (aim.seq > maxSeq)
                    maxSeq = aim.seq;
            }
        }
        g_samp.lastRemoteAimSeq = maxSeq;
    }

    // 13. TextDraws
    {
        uint32_t maxSeq = g_samp.lastTextDrawSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_TEXTDRAW_EVENT_RING; ++i) {
            const auto &ev = s.textdraw_events[i];
            if (ev.seq > g_samp.lastTextDrawSeq) {
                auto &td = g_samp.textDraws[ev.textdraw_id];
                if (ev.action == SAMP_RAKNET_TEXTDRAW_ACTION_SHOW) {
                    td.visible = true;
                    td.tx = ev.transmit;
                    td.text = ev.text;
                    if (getenv("SAMP_TD_TRACE") != nullptr) {
                        fprintf(stderr, "[TD-SHOW] id=%u st=%u fl=0x%02x sel=%u pos=(%.2f,%.2f) lsz=(%.3f,%.3f) tsz=(%.2f,%.2f) box=0x%08x col=0x%08x bg=0x%08x txt='%s'\n",
                                (unsigned)ev.textdraw_id, (unsigned)td.tx.style, (unsigned)td.tx.flags,
                                (unsigned)td.tx.selectable, td.tx.x, td.tx.y,
                                td.tx.letter_width, td.tx.letter_height,
                                td.tx.line_width, td.tx.line_height,
                                td.tx.box_color, td.tx.letter_color, td.tx.background_color, td.text.c_str());
                    }
                } else if (ev.action == SAMP_RAKNET_TEXTDRAW_ACTION_HIDE) {
                    td.visible = false;
                } else if (ev.action == SAMP_RAKNET_TEXTDRAW_ACTION_EDIT) {
                    td.text = ev.text;
                }
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastTextDrawSeq = maxSeq;
    }

    // 14. 3D Text Labels
    {
        uint32_t maxSeq = g_samp.lastTextLabelSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_3D_TEXT_LABEL_EVENT_RING; ++i) {
            const auto &ev = s.text_label_events[i];
            if (ev.seq > g_samp.lastTextLabelSeq) {
                auto &lbl = g_samp.textLabels[ev.label_id];
                if (ev.action == SAMP_RAKNET_3D_TEXT_LABEL_ACTION_DELETE) {
                    lbl.active = false;
                } else {
                    lbl.active = true;
                    lbl.color = ev.color;
                    memcpy(lbl.pos, ev.pos, sizeof(lbl.pos));
                    lbl.drawDistance = ev.draw_distance;
                    lbl.attachedPlayerId = ev.attached_player_id;
                    lbl.attachedVehicleId = ev.attached_vehicle_id;
                    lbl.text = Cp1251ToUtf8(ev.text);
                }
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastTextLabelSeq = maxSeq;
    }

    // 15. GameText
    {
        uint32_t maxSeq = g_samp.lastGameTextSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_GAMETEXT_EVENT_RING; ++i) {
            const auto &ev = s.game_text_events[i];
            if (ev.seq > g_samp.lastGameTextSeq) {
                if (ev.action == SAMP_RAKNET_GAMETEXT_ACTION_SHOW) {
                    g_samp.gameText.active = true;
                    g_samp.gameText.text = ev.text;
                    g_samp.gameText.style = ev.style;
                    g_samp.gameText.expireMs = NowMs() + (uint32_t)(ev.time_ms > 0 ? ev.time_ms : 3000);
                } else {
                    g_samp.gameText.active = false;
                }
                if (ev.seq > maxSeq)
                    maxSeq = ev.seq;
            }
        }
        g_samp.lastGameTextSeq = maxSeq;
    }

    // 16. Passenger / Unoccupied / Trailer / Bullet syncs
    {
        uint32_t maxSeq = g_samp.lastRemotePassSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_SYNC_RING; ++i) {
            const auto &ps = s.remote_passenger_syncs[i];
            if (ps.seq > g_samp.lastRemotePassSeq) {
                ApplyRemotePassengerSync(ps);
                if (ps.seq > maxSeq) maxSeq = ps.seq;
            }
        }
        g_samp.lastRemotePassSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastRemoteUnoccSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_SYNC_RING; ++i) {
            const auto &us = s.remote_unoccupied_syncs[i];
            if (us.seq > g_samp.lastRemoteUnoccSeq) {
                ApplyRemoteUnoccupiedSync(us);
                if (us.seq > maxSeq) maxSeq = us.seq;
            }
        }
        g_samp.lastRemoteUnoccSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastRemoteTrailerSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_SYNC_RING; ++i) {
            const auto &ts = s.remote_trailer_syncs[i];
            if (ts.seq > g_samp.lastRemoteTrailerSeq) {
                ApplyRemoteTrailerSync(ts);
                if (ts.seq > maxSeq) maxSeq = ts.seq;
            }
        }
        g_samp.lastRemoteTrailerSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastRemoteBulletSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOTE_PLAYER_SYNC_RING; ++i) {
            const auto &bs = s.remote_bullet_syncs[i];
            if (bs.seq > g_samp.lastRemoteBulletSeq) {
                ApplyRemoteBulletSync(bs);
                if (bs.seq > maxSeq) maxSeq = bs.seq;
            }
        }
        g_samp.lastRemoteBulletSeq = maxSeq;
    }

    // 17. Pickups, Actors, RemoveBuilding, MapIcons, ChatBubbles, Explosions
    {
        uint32_t maxSeq = g_samp.lastPickupEventSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_PICKUP_EVENT_RING; ++i) {
            const auto &ev = s.pickup_events[i];
            if (ev.seq > g_samp.lastPickupEventSeq) {
                HandlePickupEvent(ev);
                if (ev.seq > maxSeq) maxSeq = ev.seq;
            }
        }
        g_samp.lastPickupEventSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastActorEventSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_ACTOR_EVENT_RING; ++i) {
            const auto &ev = s.actor_events[i];
            if (ev.seq > g_samp.lastActorEventSeq) {
                HandleActorEvent(ev);
                if (ev.seq > maxSeq) maxSeq = ev.seq;
            }
        }
        g_samp.lastActorEventSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastRemoveBuildingSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_REMOVE_BUILDING_EVENT_RING; ++i) {
            const auto &ev = s.remove_building_events[i];
            if (ev.seq > g_samp.lastRemoveBuildingSeq) {
                HandleRemoveBuildingEvent(ev);
                if (ev.seq > maxSeq) maxSeq = ev.seq;
            }
        }
        g_samp.lastRemoveBuildingSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastMapIconSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_MAP_ICON_EVENT_RING; ++i) {
            const auto &ev = s.map_icon_events[i];
            if (ev.seq > g_samp.lastMapIconSeq) {
                HandleMapIconEvent(ev);
                if (ev.seq > maxSeq) maxSeq = ev.seq;
            }
        }
        g_samp.lastMapIconSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastChatBubbleSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_CHAT_BUBBLE_EVENT_RING; ++i) {
            const auto &ev = s.chat_bubble_events[i];
            if (ev.seq > g_samp.lastChatBubbleSeq) {
                auto &cb = g_samp.chatBubbles[ev.player_id];
                cb.active = true;
                cb.text = Cp1251ToUtf8(ev.text);
                cb.color = ev.color;
                cb.drawDistance = ev.draw_distance > 1.0f ? ev.draw_distance : 35.0f;
                cb.expireMs = NowMs() + (ev.duration_ms > 0 ? ev.duration_ms : 5000u);
                if (ev.seq > maxSeq) maxSeq = ev.seq;
            }
        }
        g_samp.lastChatBubbleSeq = maxSeq;
    }
    {
        uint32_t maxSeq = g_samp.lastExplosionSeq;
        for (uint32_t i = 0; i < SAMP_RAKNET_EXPLOSION_EVENT_RING; ++i) {
            const auto &ev = s.explosion_events[i];
            if (ev.seq > g_samp.lastExplosionSeq) {
                CExplosion::AddExplosion(NULL, NULL, (eExplosionType)ev.type,
                                         CVector(ev.pos[0], ev.pos[1], ev.pos[2]), 0, 1, -1.0f, 0);
                if (ev.seq > maxSeq) maxSeq = ev.seq;
            }
        }
        g_samp.lastExplosionSeq = maxSeq;
    }

    // 18. Checkpoints, Race Checkpoints, Spectate, AudioStream, SelectTextDraw
    if (s.checkpoint_seq > g_samp.lastCheckpointSeq) {
        g_samp.lastCheckpointSeq = s.checkpoint_seq;
        if (g_samp.checkpoint.blip) CRadar::ClearBlip(g_samp.checkpoint.blip);
        g_samp.checkpoint.active = true;
        memcpy(g_samp.checkpoint.pos, s.checkpoint_pos, sizeof(g_samp.checkpoint.pos));
        g_samp.checkpoint.size = s.checkpoint_size;
        g_samp.checkpoint.blip = CRadar::SetCoordBlip(
            BLIPTYPE_COORDS, CVector(s.checkpoint_pos[0], s.checkpoint_pos[1], s.checkpoint_pos[2]),
            0, BLIPDISPLAY_BOTH, NULL);
    }
    if (s.disable_checkpoint_seq > g_samp.lastDisableCheckpointSeq) {
        g_samp.lastDisableCheckpointSeq = s.disable_checkpoint_seq;
        if (g_samp.checkpoint.blip) CRadar::ClearBlip(g_samp.checkpoint.blip);
        g_samp.checkpoint.blip = 0;
        g_samp.checkpoint.active = false;
    }
    if (s.race_checkpoint_seq > g_samp.lastRaceCheckpointSeq) {
        g_samp.lastRaceCheckpointSeq = s.race_checkpoint_seq;
        if (g_samp.raceCheckpoint.blip) CRadar::ClearBlip(g_samp.raceCheckpoint.blip);
        g_samp.raceCheckpoint.active = true;
        g_samp.raceCheckpoint.type = s.race_checkpoint_type;
        memcpy(g_samp.raceCheckpoint.pos, s.race_checkpoint_pos, sizeof(g_samp.raceCheckpoint.pos));
        memcpy(g_samp.raceCheckpoint.nextPos, s.race_checkpoint_next, sizeof(g_samp.raceCheckpoint.nextPos));
        g_samp.raceCheckpoint.size = s.race_checkpoint_size;
        g_samp.raceCheckpoint.blip = CRadar::SetCoordBlip(
            BLIPTYPE_COORDS, CVector(s.race_checkpoint_pos[0], s.race_checkpoint_pos[1], s.race_checkpoint_pos[2]),
            0, BLIPDISPLAY_BOTH, NULL);
    }
    if (s.disable_race_checkpoint_seq > g_samp.lastDisableRaceCheckpointSeq) {
        g_samp.lastDisableRaceCheckpointSeq = s.disable_race_checkpoint_seq;
        if (g_samp.raceCheckpoint.blip) CRadar::ClearBlip(g_samp.raceCheckpoint.blip);
        g_samp.raceCheckpoint.blip = 0;
        g_samp.raceCheckpoint.active = false;
    }
    if (s.spectate_toggle_seq > g_samp.lastSpectateToggleSeq) {
        g_samp.lastSpectateToggleSeq = s.spectate_toggle_seq;
        g_samp.spectating = (s.spectate_toggle != 0);
        if (g_samp.spectating) {
            g_samp.inClassSelection = false;
        } else {
            g_samp.spectatePlayerId = 0xFFFF;
            g_samp.spectateVehicleId = 0xFFFF;
            g_samp.camInterpPosActive = false;
            g_samp.camInterpLookActive = false;
            g_samp.camAttachedObjectId = 0xFFFF;
            if (s.flags & SAMP_RAKNET_RPC_FLAG_SPAWN_INFO) {
                PerformLocalSpawn(s);
            } else {
                TheCamera.RestoreWithJumpCut();
                if (!g_samp.spawned) {
                    g_samp.inClassSelection = true;
                }
            }
        }
    }
    if (s.spectate_player_seq > g_samp.lastSpectatePlayerSeq) {
        g_samp.lastSpectatePlayerSeq = s.spectate_player_seq;
        g_samp.spectatePlayerId = s.spectate_player_id;
        g_samp.spectateVehicleId = 0xFFFF;
    }
    if (s.spectate_vehicle_seq > g_samp.lastSpectateVehicleSeq) {
        g_samp.lastSpectateVehicleSeq = s.spectate_vehicle_seq;
        g_samp.spectateVehicleId = s.spectate_vehicle_id;
        g_samp.spectatePlayerId = 0xFFFF;
    }
    if (s.play_audio_stream_seq > g_samp.lastPlayAudioStreamSeq) {
        g_samp.lastPlayAudioStreamSeq = s.play_audio_stream_seq;
        if (g_samp.audioMsgEnabled && s.audio_stream_url[0]) {
            PushChatLine(std::string("Audio stream: ") + s.audio_stream_url, 0xA9C4E4FFu);
        }
        SampAudioStream_Play(s.audio_stream_url, s.audio_stream_pos[0], s.audio_stream_pos[1],
                             s.audio_stream_pos[2], s.audio_stream_distance, s.audio_stream_use_pos != 0);
    }
    if (s.stop_audio_stream_seq > g_samp.lastStopAudioStreamSeq) {
        g_samp.lastStopAudioStreamSeq = s.stop_audio_stream_seq;
        SampAudioStream_Stop();
    }
    {
        bool selNow = (s.flags & SAMP_RAKNET_RPC_FLAG_TEXTDRAW_SELECT) != 0 || (s.textdraw_select_active != 0);
        if (selNow != g_samp.prevSelectTextDraw) {
            g_samp.prevSelectTextDraw = selNow;
            g_samp.selectTextDrawActive = selNow;
        }
        if (selNow && s.textdraw_select_color != 0u) {
            g_samp.selectTextDrawHoverColor = s.textdraw_select_color;
        }
    }

    // 19. R5 Parity RPCs: GMX, RemoteVehCollisions (167), VirtualWorld (48), Velocity (90),
    //     Ammo (145), ArmedWeapon (67), StuntBonus (104), ShopName (33), Widescreen, Drunk (150),
    //     CrimeReport (112), EditObject / EditAttachedObject (116/117)
    if (s.game_mode_restart_seq > g_samp.lastGameModeRestartSeq) {
        g_samp.lastGameModeRestartSeq = s.game_mode_restart_seq;
        PushChatLine("The server is restarting..", 0xA9C4E4FFu);
        CleanupWorldEntities();
        g_samp.textDraws.clear();
        g_samp.textLabels.clear();
        g_samp.dialog.active = false;
        g_samp.classicMenu.visible = false;
        g_samp.selectTextDrawActive = false;
        g_samp.prevSelectTextDraw = false;
        g_samp.spawned = false;
        g_samp.inClassSelection = false;
        g_samp.spectating = false;
        g_samp.edit = {};
        DestroyModelPreviewCache();
        SampAudioStream_Stop();
    }
    if (s.remote_vehicle_collisions_disabled_seq > g_samp.lastRemoteVehColSeq) {
        g_samp.lastRemoteVehColSeq = s.remote_vehicle_collisions_disabled_seq;
        g_samp.disableRemoteVehCollisions = (s.remote_vehicle_collisions_disabled != 0);
    }
    if (s.virtual_world_seq > g_samp.lastVirtualWorldSeq) {
        g_samp.lastVirtualWorldSeq = s.virtual_world_seq;
        g_samp.virtualWorld = s.virtual_world;
    }
    if (s.player_velocity_seq > g_samp.lastPlayerVelocitySeq) {
        g_samp.lastPlayerVelocitySeq = s.player_velocity_seq;
        if (CPlayerPed *ped = FindPlayerPed()) {
            ped->SetMoveSpeed(CVector(s.player_velocity[0], s.player_velocity[1], s.player_velocity[2]));
        }
    }
    if (s.player_ammo_seq > g_samp.lastPlayerAmmoSeq) {
        g_samp.lastPlayerAmmoSeq = s.player_ammo_seq;
        if (CPlayerPed *ped = FindPlayerPed()) {
            for (int w = 0; w < NUM_WEAPON_SLOTS; ++w) {
                if ((uint8_t)ped->m_WeaponSlots[w].m_eWeaponType == s.player_ammo_weapon) {
                    ped->m_WeaponSlots[w].SetWeaponAmmoTotal(s.player_ammo);
                    if (ped->m_WeaponSlots[w].GetWeaponAmmoInClip() > s.player_ammo)
                        ped->m_WeaponSlots[w].SetWeaponAmmoInClip(s.player_ammo);
                    break;
                }
            }
        }
    }
    if (s.player_armed_weapon_seq > g_samp.lastPlayerArmedWeaponSeq) {
        g_samp.lastPlayerArmedWeaponSeq = s.player_armed_weapon_seq;
        if (CPlayerPed *ped = FindPlayerPed()) {
            for (int w = 0; w < NUM_WEAPON_SLOTS; ++w) {
                if ((uint32_t)ped->m_WeaponSlots[w].m_eWeaponType == s.player_armed_weapon) {
                    ped->SetCurrentWeapon((eWeaponType)s.player_armed_weapon);
                    break;
                }
            }
        }
    }
    if (s.stunt_bonus_seq > g_samp.lastStuntBonusSeq) {
        g_samp.lastStuntBonusSeq = s.stunt_bonus_seq;
        g_samp.stuntBonusEnabled = (s.stunt_bonus_enabled != 0);
    }
    if (s.shop_name_seq > g_samp.lastShopNameSeq) {
        g_samp.lastShopNameSeq = s.shop_name_seq;
        g_samp.shopName = s.shop_name;
        if (std::strncmp(s.shop_name, "OSB:", 4) == 0) {
            int wOn = 0, densPct = 85, maxPol = 0;
            if (std::sscanf(s.shop_name, "OSB:W%d:D%d:P%d", &wOn, &densPct, &maxPol) >= 1) {
                ApplyLivingWorldConfig(wOn != 0,
                                       std::clamp(densPct, 0, 150) / 100.0f,
                                       (uint8_t)std::clamp(maxPol, 0, 6),
                                       true);
            }
        }
    }
    if (s.widescreen_seq > g_samp.lastWidescreenSeq) {
        g_samp.lastWidescreenSeq = s.widescreen_seq;
        TheCamera.m_WideScreenOn = (s.widescreen_enabled != 0);
    }
    if (s.legacy_drunk_handling_seq > g_samp.lastLegacyDrunkSeq) {
        g_samp.lastLegacyDrunkSeq = s.legacy_drunk_handling_seq;
        g_samp.drunkLevel = s.legacy_drunk_handling_level;
    }
    if (s.crime_report_event_seq > g_samp.lastCrimeReportSeq) {
        g_samp.lastCrimeReportSeq = s.crime_report_event_seq;
        AudioEngine.ReportFrontendAudioEvent(27, 0.0f, 1.0f);
    }
    if (s.edit_event_seq > g_samp.lastEditEventSeq) {
        g_samp.lastEditEventSeq = s.edit_event_seq;
        const auto &ee = s.edit_event;
        if (ee.action == SAMP_RAKNET_EDIT_ACTION_CANCEL) {
            g_samp.edit.active = false;
            g_samp.selectObjectActive = false;
        } else if (ee.action == SAMP_RAKNET_EDIT_ACTION_SELECT) {
            g_samp.edit.active = false;
            g_samp.selectObjectActive = true;
        } else if (ee.action == SAMP_RAKNET_EDIT_ACTION_OBJECT) {
            auto oit = g_samp.objects.find(ee.object_id);
            if (oit != g_samp.objects.end() && oit->second.active) {
                g_samp.edit = {};
                g_samp.edit.active = true;
                g_samp.edit.isAttached = false;
                g_samp.edit.playerObject = ee.player_object;
                g_samp.edit.objectId = ee.object_id;
                memcpy(g_samp.edit.pos, oit->second.pos, sizeof(g_samp.edit.pos));
                memcpy(g_samp.edit.rot, oit->second.rot, sizeof(g_samp.edit.rot));
            }
        } else if (ee.action == SAMP_RAKNET_EDIT_ACTION_ATTACHED_OBJECT) {
            auto ait = g_samp.attachedObjects.find(g_samp.localPlayerId);
            if (ait != g_samp.attachedObjects.end() && ee.attached_index < 10u) {
                const auto &sl = ait->second[ee.attached_index];
                g_samp.edit = {};
                g_samp.edit.active = true;
                g_samp.edit.isAttached = true;
                g_samp.edit.attachedIndex = ee.attached_index;
                memcpy(g_samp.edit.pos, sl.offset, sizeof(g_samp.edit.pos));
                memcpy(g_samp.edit.rot, sl.rotation, sizeof(g_samp.edit.rot));
                memcpy(g_samp.edit.scale, sl.scale, sizeof(g_samp.edit.scale));
            }
        }
    }
    if (s.cancel_edit_seq > g_samp.lastCancelEditSeq) {
        g_samp.lastCancelEditSeq = s.cancel_edit_seq;
        g_samp.edit.active = false;
        g_samp.selectObjectActive = false;
    }
}

void UpdateMovingObjects()
{
    float dt = CTimer::GetTimeStep() / 50.0f;
    if (dt <= 0.0f || dt > 0.5f)
        dt = 0.016f;
    for (auto &kv : g_samp.objects) {
        auto &oe = kv.second;
        if (!oe.active || !oe.obj || !oe.moving)
            continue;
        if (!IsObjectLive(oe.obj)) {
            oe.obj = nullptr;
            oe.active = false;
            oe.moving = false;
            continue;
        }
        CVector cur = oe.obj->GetPosition();
        CVector dst(oe.moveTo[0], oe.moveTo[1], oe.moveTo[2]);
        CVector diff = dst - cur;
        float dist = diff.Magnitude();
        float step = oe.moveSpeed * dt;
        if (dist <= step || dist < 0.001f) {
            oe.obj->Teleport(dst, false);
            oe.moving = false;
        } else {
            cur.x += (diff.x / dist) * step;
            cur.y += (diff.y / dist) * step;
            cur.z += (diff.z / dist) * step;
            oe.obj->Teleport(cur, false);
        }
    }

    UpdateObjectAttachments();
    UpdateAttachedObjects();
    UpdateCameraInterpolationAndAttach();
    UpdateWorldBoundsAndGravity(dt);
}

uint16_t FindSampVehicleId(CVehicle *veh)
{
    if (!veh)
        return 0xFFFF;
    for (const auto &kv : g_samp.vehicles) {
        if (kv.second.active && kv.second.veh == veh)
            return kv.first;
    }
    return 0xFFFF;
}

void SendLocalSync()
{
    if (!g_samp.rakClient || !g_samp.connected || !g_samp.spawned)
        return;

    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return;

    uint32_t now = NowMs();

    // 1:1 SA-MP 0.3.7 OnPlayerTakeDamage (RPC 115, taking=1) for environmental & collision damage
    {
        float curTotalHp = std::max(0.0f, ped->m_nHealth) + std::max(0.0f, ped->m_nArmour);
        if (g_samp.prevLocalTotalHp < 0.0f || now < g_samp.suppressTakeDamageUntilMs || curTotalHp > g_samp.prevLocalTotalHp) {
            g_samp.prevLocalTotalHp = curTotalHp;
        } else if (g_samp.prevLocalTotalHp - curTotalHp >= 1.0f) {
            float delta = g_samp.prevLocalTotalHp - curTotalHp;
            g_samp.prevLocalTotalHp = curTotalHp;
            bool recentShooter = (g_samp.lastDamagerId != 0xFFFF && (now - g_samp.lastDamagerMs) < 1200u);
            uint16_t issuer = recentShooter ? g_samp.lastDamagerId : 0xFFFFu;
            uint32_t reason = recentShooter ? (uint32_t)g_samp.lastDamageWeapon : 54u; // 54 = collision/fall
            if (!recentShooter) {
                if (ped->m_pFire) reason = 37u; // fire
                else if (ped->m_nPhysicalFlags.bIsInWater) reason = 53u; // drown
            }
            samp_raknet_client_send_give_take_damage(g_samp.rakClient, 1, issuer, delta, reason, 3u);
        }
    }

    if (ped->m_nHealth <= 0.0f) {
        if (!g_samp.wasDead) {
            g_samp.wasDead = true;
            samp_raknet_client_send_death_notification(
                g_samp.rakClient, g_samp.lastDamageWeapon, g_samp.lastDamagerId);
            g_samp.lastDamagerId = 0xFFFF;
            g_samp.lastDamageWeapon = 54;
            g_samp.spawned = false;
            g_samp.inClassSelection = true;
        }
        return;
    }

    if (g_samp.spectating) {
        if (now - g_samp.lastSyncSentMs < 50u)
            return;
        g_samp.lastSyncSentMs = now;
        samp_raknet_spectator_sync ss{};
        CVector cpos = TheCamera.GetPosition();
        ss.position[0] = cpos.x; ss.position[1] = cpos.y; ss.position[2] = cpos.z;
        samp_raknet_client_send_spectator_sync(g_samp.rakClient, &ss);
        return;
    }

    uint8_t curArea = (uint8_t)CGame::currArea;
    if (curArea != g_samp.lastSentInterior) {
        g_samp.lastSentInterior = curArea;
        samp_raknet_client_send_interior_change(g_samp.rakClient, curArea);
    }

    uint8_t localSeatId = 0;
    CVehicle *veh = GetSeatedVehicle(ped, &localSeatId);
    uint16_t sampVehId = veh ? FindSampVehicleId(veh) : 0xFFFF;
    bool inVehicle = (veh != nullptr && sampVehId != 0xFFFF);

    // Sandbox Living World: if local player jacks/enters a local ambient GTA traffic/parked vehicle,
    // seamlessly adopt it into an authoritative server-synced SA-MP vehicle so all players see it!
    if (g_samp.sandboxAdoptEnabled && veh != nullptr && sampVehId == 0xFFFF && localSeatId == 0 &&
        veh->GetVehicleCreatedBy() != MISSION_VEHICLE && veh->GetVehicleType() != VEHICLE_TYPE_TRAIN) {
        int modelId = (int)veh->GetModelIndex();
        if (modelId >= 400 && modelId <= 611 &&
            modelId != 537 && modelId != 538 && modelId != 569 && modelId != 570 && modelId != 590) {
            if (g_samp.adoptPendingVeh != veh || (now - g_samp.adoptSentMs) > 2500u) {
                CVector vp = veh->GetPosition();
                CVector vf = veh->GetMatrix().GetForward();
                float hdgDeg = std::atan2(-vf.x, vf.y) * (180.0f / kPi);
                if (hdgDeg < 0.0f) hdgDeg += 360.0f;
                char adoptCmd[128];
                snprintf(adoptCmd, sizeof(adoptCmd), "/__adoptveh %d %.2f %.2f %.2f %.1f %d %d",
                         modelId, vp.x, vp.y, vp.z, hdgDeg, (int)veh->m_colour1, (int)veh->m_colour2);
                samp_raknet_client_send_server_command(g_samp.rakClient, adoptCmd);
                g_samp.adoptPendingVeh = veh;
                g_samp.adoptSentMs = now;
            }
        }
    } else if (veh == nullptr || sampVehId != 0xFFFF) {
        if (g_samp.adoptPendingVeh && (now - g_samp.adoptSentMs) > 4000u)
            g_samp.adoptPendingVeh = nullptr;
    }

    // 1:1 SA-MP RPC 26 (EnterVehicle) & RPC 154 (ExitVehicle) immediate task-start notification!
    // Fires on the VERY FIRST FRAME F/Enter/G starts CTaskComplexEnterCar / CTaskComplexLeaveCar,
    // so remote clients play the real door-opening & stepping in/out animations in real time!
    if (CPedIntelligence *lintel = ped->GetPedIntelligence()) {
        if (!inVehicle) {
            CTask *et = lintel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            uint8_t isPass = 0;
            if (!et) {
                et = lintel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                isPass = 1;
            }
            if (et) {
                CVehicle *targetV = ((CTaskComplexEnterCar *)et)->GetTargetVehicle();
                uint16_t tvid = FindSampVehicleId(targetV);
                if (tvid != 0xFFFF && tvid != g_samp.lastSentEnterVehId) {
                    samp_raknet_client_send_enter_vehicle(g_samp.rakClient, tvid, isPass);
                    g_samp.lastSentEnterVehId = tvid;
                }
            } else if (g_samp.lastSentEnterVehId != 0xFFFF) {
                // Player cancelled walking to door before entering
                g_samp.lastSentEnterVehId = 0xFFFF;
            }
            if (g_samp.lastInVehicleId == 0xFFFF)
                g_samp.lastSentExitVehId = 0xFFFF;
        } else {
            CTask *lt = lintel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
            if (!lt)
                lt = lintel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE);
            if (lt) {
                if (sampVehId != g_samp.lastSentExitVehId) {
                    samp_raknet_client_send_exit_vehicle(g_samp.rakClient, sampVehId);
                    g_samp.lastSentExitVehId = sampVehId;
                }
            } else if (g_samp.lastSentExitVehId != 0xFFFF) {
                g_samp.lastSentExitVehId = 0xFFFF;
            }
        }
    }

    CPad *pad = CPad::GetPad(0);
    bool uiBlocksKeys = g_samp.chatInputOpen || g_samp.dialog.active || g_samp.scoreboardOpen ||
                        g_samp.webInputPaused || g_samp.inClassSelection;
    uint16_t lr = (!uiBlocksKeys && pad) ? (uint16_t)pad->NewState.LeftStickX : 0;
    uint16_t ud = (!uiBlocksKeys && pad) ? (uint16_t)pad->NewState.LeftStickY : 0;
    uint16_t keys = 0;
    uint8_t addKey = 0;

    if (!uiBlocksKeys) {
        if (pad) {
            if (pad->NewState.ButtonCircle) keys |= 4;      // KEY_FIRE
            if (pad->NewState.ButtonCross) keys |= 8;       // KEY_SPRINT / accelerate
            if (pad->NewState.ButtonTriangle) keys |= 16;   // KEY_SECONDARY_ATTACK
            if (pad->NewState.ButtonSquare) keys |= 32;     // KEY_JUMP / brake
            if (pad->NewState.RightShoulder1) keys |= 128;  // KEY_HANDBRAKE / aim
            if (pad->NewState.ShockButtonL) keys |= 2;      // KEY_CROUCH / horn
            if (pad->NewState.ShockButtonR) keys |= 512;    // KEY_SUBMISSION
            if (pad->NewState.LeftShoulder2) keys |= 256;   // KEY_LOOK_LEFT
            if (pad->NewState.RightShoulder2) keys |= 64;   // KEY_LOOK_RIGHT
            if (pad->NewState.LeftShoulder1) keys |= 1;     // KEY_ACTION
        }
        int numKeys = 0;
        const Uint8 *ks = SDL_GetKeyboardState(&numKeys);
        auto held = [&](SDL_Scancode sc) -> bool {
            return (ks && (int)sc < numKeys && ks[sc] != 0) || PortWindowIsWebTouchKeyHeld((int)sc);
        };
        if (inVehicle) {
            if (held(SDL_SCANCODE_W) || held(SDL_SCANCODE_UP)) keys |= 8;        // KEY_SPRINT (gas)
            if (held(SDL_SCANCODE_S) || held(SDL_SCANCODE_DOWN)) keys |= 32;     // KEY_JUMP (brake/reverse)
            if (held(SDL_SCANCODE_SPACE)) keys |= 128;                           // KEY_HANDBRAKE
            if (held(SDL_SCANCODE_LCTRL)) keys |= 1;                             // KEY_ACTION (alt fire/nitro)
            if (held(SDL_SCANCODE_LALT)) keys |= 4;                              // KEY_FIRE (nitro/fire)
            if (held(SDL_SCANCODE_H) || held(SDL_SCANCODE_CAPSLOCK)) keys |= 2;  // KEY_CROUCH (horn)
            if (held(SDL_SCANCODE_2) || held(SDL_SCANCODE_KP_PLUS)) keys |= 512; // KEY_SUBMISSION (server car menu)
            if (held(SDL_SCANCODE_Q)) keys |= 256;                               // KEY_LOOK_LEFT
            if (held(SDL_SCANCODE_E)) keys |= 64;                                // KEY_LOOK_RIGHT
            if (held(SDL_SCANCODE_F) || held(SDL_SCANCODE_RETURN)) keys |= 16;   // KEY_SECONDARY_ATTACK
            if (lr == 0) {
                if (held(SDL_SCANCODE_A) || held(SDL_SCANCODE_LEFT)) lr = (uint16_t)(int16_t)-128;
                else if (held(SDL_SCANCODE_D) || held(SDL_SCANCODE_RIGHT)) lr = 128;
            }
        } else {
            if (held(SDL_SCANCODE_LALT)) keys |= 1024;                           // KEY_WALK (RDS /mm, RP doors)
            if (held(SDL_SCANCODE_C)) keys |= 2;                                 // KEY_CROUCH
            if (held(SDL_SCANCODE_SPACE)) keys |= 8;                             // KEY_SPRINT
            if (held(SDL_SCANCODE_LSHIFT)) keys |= 32;                           // KEY_JUMP
            if (held(SDL_SCANCODE_LCTRL)) keys |= (1 | 4);                       // KEY_ACTION | KEY_FIRE
            if (held(SDL_SCANCODE_F) || held(SDL_SCANCODE_RETURN)) keys |= 16;   // KEY_SECONDARY_ATTACK
            if (held(SDL_SCANCODE_2) || held(SDL_SCANCODE_KP_PLUS)) keys |= 512; // KEY_SUBMISSION
            if (held(SDL_SCANCODE_Q)) keys |= 256;                               // KEY_LOOK_LEFT
            if (held(SDL_SCANCODE_E)) keys |= 64;                                // KEY_LOOK_RIGHT
        }
        if (held(SDL_SCANCODE_KP_8)) keys |= 2048;   // KEY_ANALOG_UP
        if (held(SDL_SCANCODE_KP_2)) keys |= 4096;   // KEY_ANALOG_DOWN
        if (held(SDL_SCANCODE_KP_4)) keys |= 8192;   // KEY_ANALOG_LEFT
        if (held(SDL_SCANCODE_KP_6)) keys |= 16384;  // KEY_ANALOG_RIGHT
        if (held(SDL_SCANCODE_Y)) addKey = 1;        // KEY_YES
        else if (held(SDL_SCANCODE_N)) addKey = 2;   // KEY_NO
        else if (held(SDL_SCANCODE_H)) addKey = 3;   // KEY_CTRL_BACK

        // Merge edge-latched taps so short key presses (<50ms) are never dropped between sync ticks.
        keys |= g_samp.latchedSyncKeys;
        if (addKey == 0 && g_samp.latchedAddKey != 0)
            addKey = g_samp.latchedAddKey;
    }

    int16_t curAnimId = 1189;
    int16_t curAnimFlags = (int16_t)0x8004u;
    uint8_t curSpecialAction = 0;
    if (!inVehicle) {
        GetLocalPedSampAnim(ped, curAnimId, curAnimFlags);
        curSpecialAction = GetLocalPedSpecialAction(ped);
    }

    bool isMoving = (inVehicle && veh) ? (veh->GetMoveSpeed().MagnitudeSqr() > 0.0004f)
                                       : (ped->GetMoveSpeed().MagnitudeSqr() > 0.0004f);
    bool vehChanged = (sampVehId != g_samp.lastInVehicleId);
    bool stateChanged = (vehChanged || keys != g_samp.lastSentSyncKeys || addKey != g_samp.lastSentAddKey ||
                         g_samp.latchedSyncKeys != 0 || g_samp.latchedAddKey != 0 ||
                         curAnimId != g_samp.lastSentAnimId || curSpecialAction != g_samp.lastSentSpecialAction);
    uint32_t minInterval = vehChanged ? 0u : (stateChanged ? 16u : (isMoving ? 28u : 65u));
    if (now - g_samp.lastSyncSentMs < minInterval)
        return;
    g_samp.lastSyncSentMs = now;
    g_samp.latchedSyncKeys = 0;
    g_samp.latchedAddKey = 0;
    g_samp.lastSentSyncKeys = keys;
    g_samp.lastSentAddKey = addKey;
    g_samp.lastSentAnimId = curAnimId;
    g_samp.lastSentSpecialAction = curSpecialAction;

    uint8_t curWeapon = 0;
    if (ped->m_nCurrentWeapon >= 0 && ped->m_nCurrentWeapon < NUM_WEAPON_SLOTS) {
        curWeapon = (uint8_t)ped->m_WeaponSlots[ped->m_nCurrentWeapon].m_eWeaponType;
    }
    uint8_t packedWeapon = (uint8_t)((curWeapon & 0x3Fu) | ((addKey & 0x03u) << 6));

    if (sampVehId != g_samp.lastInVehicleId) {
        if (g_samp.lastInVehicleId != 0xFFFF && sampVehId == 0xFFFF) {
            if (g_samp.lastSentExitVehId != g_samp.lastInVehicleId) {
                samp_raknet_client_send_exit_vehicle(g_samp.rakClient, g_samp.lastInVehicleId);
            }
            g_samp.lastSentExitVehId = 0xFFFF;
            g_samp.lastSentEnterVehId = 0xFFFF;
            auto ovit = g_samp.vehicles.find(g_samp.lastInVehicleId);
            if (ovit != g_samp.vehicles.end() && ovit->second.veh && IsVehicleLive(ovit->second.veh)) {
                CVehicle *ov = ovit->second.veh;
                samp_raknet_unoccupied_sync us{};
                us.vehicle_id = g_samp.lastInVehicleId;
                us.seat_id = 0;
                const CMatrix &om = ov->GetMatrix();
                us.roll[0] = om.GetRight().x; us.roll[1] = om.GetRight().y; us.roll[2] = om.GetRight().z;
                us.rotation[0] = om.GetForward().x; us.rotation[1] = om.GetForward().y; us.rotation[2] = om.GetForward().z;
                CVector op = ov->GetPosition();
                CVector ovel = ov->GetMoveSpeed();
                CVector oturn = ov->GetTurnSpeed();
                us.position[0] = op.x; us.position[1] = op.y; us.position[2] = op.z;
                us.move_speed[0] = ovel.x; us.move_speed[1] = ovel.y; us.move_speed[2] = ovel.z;
                us.turn_speed[0] = oturn.x; us.turn_speed[1] = oturn.y; us.turn_speed[2] = oturn.z;
                us.vehicle_health = ov->m_nHealth;
                samp_raknet_client_send_unoccupied_sync(g_samp.rakClient, &us);
            }
        } else if (sampVehId != 0xFFFF) {
            // Do NOT send RPC 26 here: server-forced PutPlayerInVehicle (RPC 70) teleports straight into the seat
            // without walking/opening doors, whereas player-initiated F/Enter/G already sent RPC 26 at task start!
            g_samp.lastSentEnterVehId = sampVehId;
            g_samp.lastSentExitVehId = 0xFFFF;
        }
        g_samp.lastInVehicleId = sampVehId;
    }

    if (veh && sampVehId != 0xFFFF && veh->pDriver == ped) {
        samp_raknet_incar_sync sync{};
        sync.vehicle_id = sampVehId;
        sync.left_right_keys = lr;
        sync.up_down_keys = ud;
        sync.keys = keys;
        MatrixToSampQuat(veh->GetMatrix(), sync.quaternion);
        CVector pos = veh->GetPosition();
        sync.position[0] = pos.x;
        sync.position[1] = pos.y;
        sync.position[2] = pos.z;
        CVector vel = veh->GetMoveSpeed();
        sync.move_speed[0] = vel.x;
        sync.move_speed[1] = vel.y;
        sync.move_speed[2] = vel.z;
        sync.vehicle_health = veh->m_nHealth;
        sync.player_health = (uint8_t)std::clamp(ped->m_nHealth, 0.0f, 255.0f);
        sync.player_armour = (uint8_t)std::clamp(ped->m_nArmour, 0.0f, 255.0f);
        sync.additional_key_weapon = packedWeapon;
        sync.siren = veh->m_nVehicleFlags.bSirenOrAlarm ? 1 : 0;
        uint16_t trailerId = 0xFFFF;
        CVehicle *trailerVeh = veh->m_pVehicleBeingTowed;
        if (trailerVeh && IsVehicleLive(trailerVeh)) {
            trailerId = FindSampVehicleId(trailerVeh);
        }
        sync.trailer_id = trailerId;
        samp_raknet_client_send_incar_sync(g_samp.rakClient, &sync);

        // Outgoing RPC 106 (DamageVehicle): sync smashed panels, doors, headlights, and burst tyres to server!
        if (veh->GetVehicleType() == VEHICLE_TYPE_CAR && (now - g_samp.lastVehDamageSentMs) >= 200u) {
            CAutomobile *car = (CAutomobile *)veh;
            uint32_t panels = car->Damage.m_Panels;
            uint32_t doors = (uint32_t)car->Damage.GetDoorStatus(BONNET) |
                             ((uint32_t)car->Damage.GetDoorStatus(BOOT) << 8) |
                             ((uint32_t)car->Damage.GetDoorStatus(FRONT_LEFT_DOOR) << 16) |
                             ((uint32_t)car->Damage.GetDoorStatus(FRONT_RIGHT_DOOR) << 24);
            uint8_t lights = (uint8_t)(car->Damage.m_Lights & 0xFFu);
            uint8_t tyres = ((car->Damage.GetWheelStatus(REAR_RIGHT_WHEEL) != DT_WHEEL_INTACT) ? 1u : 0u) |
                            ((car->Damage.GetWheelStatus(FRONT_RIGHT_WHEEL) != DT_WHEEL_INTACT) ? 2u : 0u) |
                            ((car->Damage.GetWheelStatus(REAR_LEFT_WHEEL) != DT_WHEEL_INTACT) ? 4u : 0u) |
                            ((car->Damage.GetWheelStatus(FRONT_LEFT_WHEEL) != DT_WHEEL_INTACT) ? 8u : 0u);
            if (g_samp.lastDamageVehId != sampVehId) {
                g_samp.lastDamageVehId = sampVehId;
                g_samp.lastSentVehPanels = panels;
                g_samp.lastSentVehDoors = doors;
                g_samp.lastSentVehLights = lights;
                g_samp.lastSentVehTyres = tyres;
            } else if (panels != g_samp.lastSentVehPanels || doors != g_samp.lastSentVehDoors ||
                       lights != g_samp.lastSentVehLights || tyres != g_samp.lastSentVehTyres) {
                g_samp.lastVehDamageSentMs = now;
                g_samp.lastSentVehPanels = panels;
                g_samp.lastSentVehDoors = doors;
                g_samp.lastSentVehLights = lights;
                g_samp.lastSentVehTyres = tyres;
                samp_raknet_client_send_damage_vehicle(g_samp.rakClient, sampVehId, panels, doors, lights, tyres);
            }
        }
        if (trailerId != 0xFFFF && trailerVeh) {
            samp_raknet_trailer_sync ts{};
            ts.vehicle_id = trailerId;
            CVector tpos = trailerVeh->GetPosition();
            CVector tvel = trailerVeh->GetMoveSpeed();
            CVector tturn = trailerVeh->GetTurnSpeed();
            ts.position[0] = tpos.x; ts.position[1] = tpos.y; ts.position[2] = tpos.z;
            MatrixToSampQuat(trailerVeh->GetMatrix(), ts.quaternion);
            ts.move_speed[0] = tvel.x; ts.move_speed[1] = tvel.y; ts.move_speed[2] = tvel.z;
            ts.turn_speed[0] = tturn.x; ts.turn_speed[1] = tturn.y; ts.turn_speed[2] = tturn.z;
            samp_raknet_client_send_trailer_sync(g_samp.rakClient, &ts);
        }
    } else if (veh && sampVehId != 0xFFFF) {
        samp_raknet_passenger_sync sync{};
        sync.vehicle_id = sampVehId;
        uint8_t seatFlags = localSeatId > 0 ? (localSeatId & 0x3Fu) : 1u;
        if (CPedIntelligence *pintel = ped->GetPedIntelligence()) {
            if (pintel->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY) != nullptr)
                seatFlags |= 0x40u;
        }
        sync.seat_flags = seatFlags;
        sync.additional_key_weapon = packedWeapon;
        sync.health = (uint8_t)std::clamp(ped->m_nHealth, 0.0f, 255.0f);
        sync.armour = (uint8_t)std::clamp(ped->m_nArmour, 0.0f, 255.0f);
        sync.left_right_keys = lr;
        sync.up_down_keys = ud;
        sync.keys = keys;
        CVector pos = veh->GetPosition();
        sync.position[0] = pos.x;
        sync.position[1] = pos.y;
        sync.position[2] = pos.z;
        samp_raknet_client_send_passenger_sync(g_samp.rakClient, &sync);
    } else {
        samp_raknet_onfoot_sync sync{};
        sync.left_right_keys = lr;
        sync.up_down_keys = ud;
        sync.keys = keys;
        CVector pos = ped->GetPosition();
        sync.position[0] = pos.x;
        sync.position[1] = pos.y;
        sync.position[2] = pos.z;
        // Exact SA-MP 0.3.7 wire quaternion (w, -x, -y, -z) directly from GTA ped matrix
        MatrixToSampQuat(ped->GetMatrix(), sync.quaternion);
        sync.health = (uint8_t)std::clamp(ped->m_nHealth, 0.0f, 255.0f);
        sync.armour = (uint8_t)std::clamp(ped->m_nArmour, 0.0f, 255.0f);
        sync.current_weapon = packedWeapon;
        sync.special_action = curSpecialAction;
        CVector vel = ped->GetMoveSpeed();
        sync.move_speed[0] = vel.x;
        sync.move_speed[1] = vel.y;
        sync.move_speed[2] = vel.z;
        // SA-MP 0.3.7 vehicle surfing detection (standing on a streamed SA-MP vehicle)
        if (ped->m_pEntityStandingOn && ped->m_pEntityStandingOn->GetType() == ENTITY_TYPE_VEHICLE) {
            CVehicle *surfVeh = (CVehicle *)ped->m_pEntityStandingOn;
            uint16_t surfId = FindSampVehicleId(surfVeh);
            if (surfId != 0xFFFF && IsVehicleLive(surfVeh)) {
                CVector sPos = surfVeh->GetPosition();
                CVector diff = pos - sPos;
                if (diff.MagnitudeSqr() < 144.0f) {
                    sync.surfing_vehicle_id = surfId;
                    sync.surfing_offsets[0] = diff.x;
                    sync.surfing_offsets[1] = diff.y;
                    sync.surfing_offsets[2] = diff.z;
                }
            }
        }
        // Real SA-MP 0.3.7-R5 animation index (1..1812) and flags from local ped CAnimBlendAssociation
        sync.current_animation_id = curAnimId;
        sync.animation_flags = curAnimFlags;
        samp_raknet_client_send_onfoot_sync(g_samp.rakClient, &sync);

        // Send Unoccupied Sync (Packet 209) at 10 Hz for nearby moving unoccupied vehicles we pushed/touched
        if (now - g_samp.lastUnoccupiedSyncMs >= 100u) {
            for (const auto &kv : g_samp.vehicles) {
                if (!kv.second.active || !kv.second.veh || !IsVehicleLive(kv.second.veh))
                    continue;
                CVehicle *uv = kv.second.veh;
                if (uv->pDriver != NULL)
                    continue;
                CVector upos = uv->GetPosition();
                if ((upos - pos).MagnitudeSqr() > 100.0f)
                    continue;
                CVector uvel = uv->GetMoveSpeed();
                if (uvel.MagnitudeSqr() < 0.0025f)
                    continue;
                g_samp.lastUnoccupiedSyncMs = now;
                samp_raknet_unoccupied_sync us{};
                us.vehicle_id = kv.first;
                us.seat_id = 1;
                const CMatrix &um = uv->GetMatrix();
                us.roll[0] = um.GetRight().x;     us.roll[1] = um.GetRight().y;     us.roll[2] = um.GetRight().z;
                us.rotation[0] = um.GetForward().x; us.rotation[1] = um.GetForward().y; us.rotation[2] = um.GetForward().z;
                us.position[0] = upos.x;          us.position[1] = upos.y;          us.position[2] = upos.z;
                us.move_speed[0] = uvel.x;        us.move_speed[1] = uvel.y;        us.move_speed[2] = uvel.z;
                CVector uturn = uv->GetTurnSpeed();
                us.turn_speed[0] = uturn.x;       us.turn_speed[1] = uturn.y;       us.turn_speed[2] = uturn.z;
                us.vehicle_health = uv->m_nHealth;
                samp_raknet_client_send_unoccupied_sync(g_samp.rakClient, &us);
                break;
            }
        }
    }

    // Send ID_AIM_SYNC at ~10 Hz when aiming/firing or holding a weapon
    if ((keys & (4 | 128)) || (now - g_samp.lastAimSyncMs > 250u)) {
        g_samp.lastAimSyncMs = now;
        samp_raknet_aim_sync aim{};
        aim.camera_mode = (uint8_t)TheCamera.Cams[TheCamera.ActiveCam].Mode;
        CVector cfront = TheCamera.Cams[TheCamera.ActiveCam].Front;
        CVector cpos = TheCamera.Cams[TheCamera.ActiveCam].Source;
        aim.camera_front[0] = cfront.x; aim.camera_front[1] = cfront.y; aim.camera_front[2] = cfront.z;
        aim.camera_position[0] = cpos.x; aim.camera_position[1] = cpos.y; aim.camera_position[2] = cpos.z;
        aim.aim_z = std::clamp(std::asin(std::clamp(cfront.z, -1.0f, 1.0f)), -1.5f, 1.5f);
        aim.zoom_weapon_state = (keys & 4) ? 0xC0 : 0x00;
        aim.aspect_ratio = 0x55;
        samp_raknet_client_send_aim_sync(g_samp.rakClient, &aim);
    }
}

void ExecuteChatSubmission(const std::string &utf8Text)
{
    if (utf8Text.empty())
        return;

    if (g_samp.chatHistory.empty() || g_samp.chatHistory.back() != utf8Text) {
        g_samp.chatHistory.push_back(utf8Text);
        if (g_samp.chatHistory.size() > 32)
            g_samp.chatHistory.erase(g_samp.chatHistory.begin());
    }
    g_samp.chatHistoryIndex = -1;

    if (utf8Text[0] == '/') {
        if (utf8Text == "/q" || utf8Text == "/quit") {
            RsGlobal.quit = TRUE;
            return;
        }
        if (utf8Text == "/reconnect") {
            PushChatLine("Reconnecting...", 0xA9C4E4FFu);
            StartConnection();
            return;
        }
        if (utf8Text == "/timestamp") {
            g_samp.showTimestamp = !g_samp.showTimestamp;
            PushChatLine(g_samp.showTimestamp ? "Timestamps enabled." : "Timestamps disabled.", 0xA9C4E4FFu);
            return;
        }
        if (utf8Text == "/dl") {
            g_samp.showVehicleDl = !g_samp.showVehicleDl;
            return;
        }
        if (utf8Text.rfind("/connect ", 0) == 0) {
            char hostBuf[128] = {};
            int portVal = 7777;
            char nickBuf[32] = {};
            int n = sscanf(utf8Text.c_str() + 9, "%127s %d %31s", hostBuf, &portVal, nickBuf);
            if (n >= 1) {
                std::string hp = hostBuf;
                size_t colon = hp.rfind(':');
                if (colon != std::string::npos) {
                    g_samp.cfg.host = hp.substr(0, colon);
                    int pv = atoi(hp.substr(colon + 1).c_str());
                    if (pv > 0 && pv <= 65535)
                        g_samp.cfg.port = (uint16_t)pv;
                } else {
                    g_samp.cfg.host = hp;
                    if (n >= 2 && portVal > 0 && portVal <= 65535)
                        g_samp.cfg.port = (uint16_t)portVal;
                }
                if (n >= 3)
                    g_samp.cfg.name = nickBuf;
                StartConnection();
            }
            return;
        }
        if (utf8Text.rfind("/pagesize ", 0) == 0) {
            int ps = atoi(utf8Text.c_str() + 10);
            g_samp.chatPageSize = std::clamp(ps, 10, 20);
            return;
        }
        if (utf8Text == "/servers" || utf8Text == "/browser") {
            SampBrowser_SetOpen(true);
            return;
        }
        if (utf8Text.rfind("/fontsize ", 0) == 0) {
            g_samp.chatFontSizeDelta = std::clamp(atoi(utf8Text.c_str() + 10), -3, 5);
            PushChatLine("Font size updated.", 0xA9C4E4FFu);
            return;
        }
        if (utf8Text == "/headmove") {
            g_samp.headMove = !g_samp.headMove;
            PushChatLine(g_samp.headMove ? "Head movement enabled." : "Head movement disabled.", 0xA9C4E4FFu);
            return;
        }
        if (utf8Text.rfind("/fpslimit ", 0) == 0) {
            int lim = std::clamp(atoi(utf8Text.c_str() + 10), 20, 90);
            g_samp.fpsLimit = lim;
            char msg[96];
            snprintf(msg, sizeof(msg), "-> Frame limiter: %d", lim);
            PushChatLine(msg, 0xA9C4E4FFu);
            return;
        }
        if (utf8Text == "/audiomsg") {
            g_samp.audioMsgEnabled = !g_samp.audioMsgEnabled;
            PushChatLine(g_samp.audioMsgEnabled ? "Audio stream messages enabled." : "Audio stream messages disabled.", 0xA9C4E4FFu);
            return;
        }
        if (utf8Text == "/nametagstatus") {
            g_samp.showPlayerTags = !g_samp.showPlayerTags;
            PushChatLine(g_samp.showPlayerTags ? "Nametags enabled." : "Nametags disabled.", 0xA9C4E4FFu);
            return;
        }
        if (utf8Text == "/interior") {
            CPlayerPed *ped = FindPlayerPed();
            int intr = ped ? (int)ped->GetAreaCode() : (int)CGame::currArea;
            char msg[96];
            snprintf(msg, sizeof(msg), "-> Current Interior: %d  |  Virtual World: %d", intr, (int)g_samp.virtualWorld);
            PushChatLine(msg, 0xA9C4E4FFu);
            return;
        }
        if (utf8Text == "/mem") {
            char msg[160];
            snprintf(msg, sizeof(msg),
                     "-> Streaming budget: %.1f MB | Objects: %zu | Vehicles: %zu | TextDraws: %zu | 3D Previews: %zu",
                     (float)CStreaming::ms_memoryAvailable / 1048576.0f,
                     g_samp.objects.size(), g_samp.vehicles.size(),
                     g_samp.textDraws.size(), g_modelPreviewCache.size());
            PushChatLine(msg, 0xA9C4E4FFu);
            return;
        }
        if (utf8Text == "/rs" || utf8Text.rfind("/rs ", 0) == 0) {
            CPlayerPed *ped = FindPlayerPed();
            if (ped) {
                std::string comment = utf8Text.size() > 4 ? utf8Text.substr(4) : "";
                CVector p = ped->GetPosition();
                float deg = ped->m_fCurrentHeading / kDegToRad;
                std::string path = std::string(PortUserDirectory()) + "/rawpositions.txt";
                FILE *f = fopen(path.c_str(), "a");
                if (f) {
                    fprintf(f, "%.4f, %.4f, %.4f, %.4f // %s\n", p.x, p.y, p.z, deg, comment.c_str());
                    fclose(f);
                }
                char msg[160];
                snprintf(msg, sizeof(msg), "-> Onfoot pos saved: %.2f, %.2f, %.2f, %.1f", p.x, p.y, p.z, deg);
                PushChatLine(msg, 0xA9C4E4FFu);
            }
            return;
        }
        if (utf8Text == "/save" || utf8Text.rfind("/save ", 0) == 0) {
            CPlayerPed *ped = FindPlayerPed();
            if (ped) {
                std::string comment = utf8Text.size() > 6 ? utf8Text.substr(6) : "";
                std::string path = std::string(PortUserDirectory()) + "/savedpositions.txt";
                FILE *f = fopen(path.c_str(), "a");
                if (f) {
                    if (CVehicle *sv = GetSeatedVehicle(ped)) {
                        CVector p = sv->GetPosition();
                        fprintf(f, "AddStaticVehicle(%d, %.4f, %.4f, %.4f, %.4f, -1, -1); // %s\n",
                                sv->GetModelIndex(), p.x, p.y, p.z, 0.0f, comment.c_str());
                    } else {
                        CVector p = ped->GetPosition();
                        float deg = ped->m_fCurrentHeading / kDegToRad;
                        fprintf(f, "AddPlayerClass(%d, %.4f, %.4f, %.4f, %.4f, 0, 0, 0, 0, 0, 0); // %s\n",
                                ped->GetModelIndex(), p.x, p.y, p.z, deg, comment.c_str());
                    }
                    fclose(f);
                    PushChatLine("-> Position saved to savedpositions.txt", 0xA9C4E4FFu);
                }
            }
            return;
        }
        if (utf8Text.rfind("/rcon ", 0) == 0 && g_samp.rakClient && g_samp.connected) {
            std::string cmd = Utf8ToCp1251(utf8Text.substr(6));
            samp_raknet_client_send_rcon_command(g_samp.rakClient, cmd.c_str());
            return;
        }
        if (g_samp.rakClient && g_samp.connected) {
            std::string wire = Utf8ToCp1251(utf8Text);
            samp_raknet_client_send_server_command(g_samp.rakClient, wire.c_str());
        }
    } else {
        if (g_samp.rakClient && g_samp.connected) {
            std::string wire = Utf8ToCp1251(utf8Text);
            samp_raknet_client_send_chat(g_samp.rakClient, wire.c_str());
        }
    }
}

// ---- 2D HUD Rendering (CoreText crisp font + RenderWare rects) ----

void RenderChat()
{
    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);
    float fontPx = std::clamp((15.0f + (float)g_samp.chatFontSizeDelta * 1.6f) * scale, 10.0f, 36.0f);
    float lineH = fontPx * 1.33f;
    float startX = 24.0f * scale;
    float startY = 16.0f * scale;
    float chatW = std::min(sw * 0.65f, 680.0f * scale);

    if (g_samp.chatMode > 0) {
        int total = (int)g_samp.chatLines.size();
        int maxScroll = std::max(0, total - g_samp.chatPageSize);
        g_samp.chatScrollOffset = std::clamp(g_samp.chatScrollOffset, 0, maxScroll);

        int endIdx = total - g_samp.chatScrollOffset;
        int startIdx = std::max(0, endIdx - g_samp.chatPageSize);
        int visibleCount = endIdx - startIdx;

        if (g_samp.chatMode == 1 && visibleCount > 0) {
            CSprite2d::DrawRect(
                CRect(startX - 6.0f, startY - 4.0f, startX + chatW, startY + visibleCount * lineH + 6.0f),
                CRGBA(0, 0, 0, 145));
        }

        for (int i = 0; i < visibleCount; ++i) {
            const auto &line = g_samp.chatLines[(size_t)(startIdx + i)];
            std::string display = g_samp.showTimestamp ? (line.timestamp + line.text) : line.text;
            DrawCrispText(startX, startY + i * lineH, fontPx, display, line.rgba, 0, chatW);
        }
    }

    if (g_samp.chatInputOpen) {
        float boxY = startY + g_samp.chatPageSize * lineH + 10.0f * scale;
        float boxH = lineH + 10.0f * scale;
        CSprite2d::DrawRect(CRect(startX - 6.0f, boxY - 2.0f, startX + chatW, boxY + boxH),
                            CRGBA(0, 0, 0, 195));
        CSprite2d::DrawRect(CRect(startX - 6.0f, boxY - 2.0f, startX + chatW, boxY),
                            CRGBA(90, 145, 220, 220));
        std::string prompt = g_samp.chatInput + "|";
        DrawCrispText(startX + 4.0f, boxY + 2.0f, fontPx, prompt, 0xFFFFFFFFu, 0, chatW - 12.0f);
    }
}

void RenderKillFeed()
{
    if (g_samp.killFeed.empty())
        return;
    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);
    float fontPx = 13.5f * scale;
    float lineH = 19.0f * scale;
    float rightX = sw - 18.0f * scale;
    float startY = sh * 0.28f;

    for (size_t i = 0; i < g_samp.killFeed.size(); ++i) {
        const auto &k = g_samp.killFeed[i];
        std::string text;
        if (!k.killer.empty())
            text = k.killer + "  [x]  " + k.killee;
        else
            text = "[x]  " + k.killee;
        DrawCrispText(rightX, startY + i * lineH, fontPx, text, k.killeeColor, 2, 360.0f * scale);
    }
}

void RenderDialog()
{
    if (!g_samp.dialog.active)
        return;
    auto &d = g_samp.dialog;
    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);
    float fontPx = 14.5f * scale;
    float lineH = 22.0f * scale;

    bool isList = (d.style == 2 || d.style == 4 || d.style == 5);
    int headerOffset = (d.style == 5) ? 1 : 0;
    int maxVisible = 12;
    int totalLines = (int)d.listItems.size();
    int visibleRows = std::min(totalLines, maxVisible);

    float boxW = std::min(sw * 0.64f, 640.0f * scale);
    float inputExtra = (d.style == 1 || d.style == 3) ? (lineH + 22.0f * scale) : 0.0f;
    float boxH = std::max(150.0f * scale, (visibleRows + 2) * lineH + 74.0f * scale + inputExtra);
    float left = (sw - boxW) * 0.5f;
    float top = (sh - boxH) * 0.5f;

    d.boxLeft = left;
    d.boxTop = top;
    d.boxW = boxW;
    d.boxH = boxH;
    d.listTop = top + lineH + 18.0f * scale;
    d.listLineH = lineH;
    d.visibleRows = visibleRows;

    // Outer border + background
    CSprite2d::DrawRect(CRect(left - 2.0f, top - 2.0f, left + boxW + 2.0f, top + boxH + 2.0f),
                        CRGBA(70, 95, 135, 220));
    CSprite2d::DrawRect(CRect(left, top, left + boxW, top + boxH), CRGBA(14, 16, 22, 235));
    CSprite2d::DrawRect(CRect(left, top, left + boxW, top + lineH + 10.0f * scale), CRGBA(24, 42, 72, 245));
    DrawCrispText(left + 12.0f * scale, top + 4.0f * scale, fontPx, d.title, 0xFFFFFFFFu, 0, boxW - 24.0f * scale);

    // Ensure scroll keeps selectedItem visible
    int selectableCount = std::max(0, totalLines - headerOffset);
    int visibleSelectable = std::max(1, maxVisible - headerOffset);
    if (isList && selectableCount > 0) {
        d.selectedItem = std::clamp(d.selectedItem, 0, selectableCount - 1);
        if (d.selectedItem < d.scrollOffset)
            d.scrollOffset = d.selectedItem;
        if (d.selectedItem >= d.scrollOffset + visibleSelectable)
            d.scrollOffset = d.selectedItem - visibleSelectable + 1;
    }

    bool isTablist = (d.style == 4 || d.style == 5);
    // Compute proportional column widths across all rows (matches SA-MP 0.3.7 TABLIST alignment)
    float colWidths[4] = {boxW - 28.0f * scale, 0, 0, 0};
    int maxCols = 1;
    if (isTablist) {
        int maxLens[4] = {1, 0, 0, 0};
        auto strippedLen = [](const std::string &s) -> int {
            int n = 0;
            for (size_t i = 0; i < s.size(); ++i) {
                if (s[i] == '{' && i + 7 < s.size() && s[i + 7] == '}') {
                    i += 7;
                    continue;
                }
                if (((unsigned char)s[i] & 0xC0u) != 0x80u) ++n;
            }
            return std::max(1, n);
        };
        for (const auto &row : d.listItems) {
            size_t pos = 0;
            int c = 0;
            while (pos <= row.size() && c < 4) {
                size_t tab = row.find('\t', pos);
                std::string cell = (tab == std::string::npos || c == 3) ? row.substr(pos) : row.substr(pos, tab - pos);
                int len = strippedLen(cell);
                if (len > maxLens[c]) maxLens[c] = len;
                ++c;
                if (tab == std::string::npos || c >= 4) break;
                pos = tab + 1;
            }
            if (c > maxCols) maxCols = c;
        }
        float usableW = boxW - 28.0f * scale;
        float totalW = 0.0f;
        for (int c = 0; c < maxCols; ++c) {
            colWidths[c] = (float)std::max(3, maxLens[c] + 2);
            totalW += colWidths[c];
        }
        for (int c = 0; c < maxCols; ++c) {
            colWidths[c] = usableW * (colWidths[c] / std::max(1.0f, totalW));
        }
    }

    auto drawDialogRow = [&](float rowY, const std::string &rowText, uint32_t colRgba) {
        if (!isTablist) {
            DrawCrispText(left + 14.0f * scale, rowY, fontPx, rowText, colRgba, 0, boxW - 28.0f * scale);
            return;
        }
        std::vector<std::string> cols;
        size_t pos = 0;
        while (pos <= rowText.size()) {
            size_t tab = rowText.find('\t', pos);
            if (tab == std::string::npos || cols.size() >= 3) {
                cols.push_back(rowText.substr(pos));
                break;
            }
            cols.push_back(rowText.substr(pos, tab - pos));
            pos = tab + 1;
        }
        float cx = left + 14.0f * scale;
        for (size_t c = 0; c < cols.size() && (int)c < maxCols; ++c) {
            DrawCrispText(cx, rowY, fontPx, cols[c], colRgba, 0, colWidths[c] - 6.0f * scale);
            cx += colWidths[c];
        }
    };

    float y = d.listTop;
    if (d.style == 5 && !d.listItems.empty()) {
        drawDialogRow(y, d.listItems[0], 0xB8D4FFFFu);
        CSprite2d::DrawRect(CRect(left + 10.0f, y + lineH - 2.0f, left + boxW - 10.0f, y + lineH - 1.0f),
                            CRGBA(90, 120, 165, 160));
        y += lineH;
    }

    int startItem = isList ? (headerOffset + d.scrollOffset) : d.scrollOffset;
    int endItem = std::min(totalLines, startItem + (d.style == 5 ? visibleSelectable : maxVisible));
    for (int i = startItem; i < endItem; ++i) {
        bool selected = isList && ((i - headerOffset) == d.selectedItem);
        if (selected) {
            CSprite2d::DrawRect(CRect(left + 8.0f, y - 1.0f, left + boxW - 8.0f, y + lineH - 1.0f),
                                CRGBA(175, 42, 42, 200));
        }
        drawDialogRow(y, d.listItems[(size_t)i], 0xECECECFFu);
        y += lineH;
    }

    // Input box
    if (d.style == 1 || d.style == 3) {
        float iy = top + boxH - 46.0f * scale - lineH - 12.0f * scale;
        CSprite2d::DrawRect(CRect(left + 14.0f * scale, iy, left + boxW - 14.0f * scale, iy + lineH + 8.0f * scale),
                            CRGBA(0, 0, 0, 230));
        std::string shown = (d.style == 3) ? std::string(d.inputText.size(), '*') : d.inputText;
        shown.push_back('|');
        DrawCrispText(left + 20.0f * scale, iy + 3.0f * scale, fontPx, shown, 0xFFFFFFFFu, 0, boxW - 40.0f * scale);
    }

    // Clickable buttons
    float btnW = 128.0f * scale;
    float btnH = 28.0f * scale;
    float btnY = top + boxH - btnH - 12.0f * scale;
    bool hasBtn2 = !d.button2.empty();

    if (hasBtn2) {
        d.btn1Left = sw * 0.5f - btnW - 10.0f * scale;
        d.btn2Left = sw * 0.5f + 10.0f * scale;
    } else {
        d.btn1Left = sw * 0.5f - btnW * 0.5f;
        d.btn2Left = 0;
    }
    d.btn1Top = btnY;
    d.btn1Right = d.btn1Left + btnW;
    d.btn1Bottom = btnY + btnH;

    CSprite2d::DrawRect(CRect(d.btn1Left, d.btn1Top, d.btn1Right, d.btn1Bottom), CRGBA(45, 78, 125, 240));
    DrawCrispText((d.btn1Left + d.btn1Right) * 0.5f, btnY + 4.0f * scale, fontPx,
                  d.button1.empty() ? "OK" : d.button1, 0xFFFFFFFFu, 1, btnW - 8.0f);

    if (hasBtn2) {
        d.btn2Top = btnY;
        d.btn2Right = d.btn2Left + btnW;
        d.btn2Bottom = btnY + btnH;
        CSprite2d::DrawRect(CRect(d.btn2Left, d.btn2Top, d.btn2Right, d.btn2Bottom), CRGBA(75, 45, 50, 240));
        DrawCrispText((d.btn2Left + d.btn2Right) * 0.5f, btnY + 4.0f * scale, fontPx,
                      d.button2, 0xFFFFFFFFu, 1, btnW - 8.0f);
    } else {
        d.btn2Right = d.btn2Bottom = 0;
    }
}

void RenderClassicMenu()
{
    if (!g_samp.classicMenu.visible)
        return;
    const auto &m = g_samp.classicMenu;
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);
    float fontPx = 14.5f * scale;
    float lineH = 22.0f * scale;

    float boxW = (m.columns > 1 ? 380.0f : 260.0f) * scale;
    bool hasHeader = !m.colHeaders[0].empty() || (m.columns > 1 && !m.colHeaders[1].empty());
    float boxH = (float)(m.rowCount + (hasHeader ? 2 : 1)) * lineH + 24.0f * scale;
    float left = 36.0f * scale;
    float top = sh * 0.28f;

    CSprite2d::DrawRect(CRect(left - 2.0f, top - 2.0f, left + boxW + 2.0f, top + boxH + 2.0f),
                        CRGBA(70, 95, 135, 220));
    CSprite2d::DrawRect(CRect(left, top, left + boxW, top + boxH), CRGBA(12, 14, 20, 225));
    CSprite2d::DrawRect(CRect(left, top, left + boxW, top + lineH + 8.0f * scale), CRGBA(24, 42, 72, 240));
    DrawCrispText(left + 10.0f * scale, top + 3.0f * scale, fontPx, m.title.empty() ? "Menu" : m.title,
                  0xFFFFFFFFu, 0, boxW - 20.0f * scale);

    float y = top + lineH + 14.0f * scale;
    float colW = (boxW - 20.0f * scale) / (float)m.columns;
    if (hasHeader) {
        for (int c = 0; c < m.columns; ++c) {
            DrawCrispText(left + 10.0f * scale + colW * (float)c, y, fontPx, m.colHeaders[c],
                          0xB8D4FFFFu, 0, colW - 6.0f * scale);
        }
        y += lineH;
    }

    for (int r = 0; r < m.rowCount; ++r) {
        if (r == m.selectedRow) {
            CSprite2d::DrawRect(CRect(left + 6.0f, y - 1.0f, left + boxW - 6.0f, y + lineH - 1.0f),
                                CRGBA(175, 42, 42, 200));
        }
        uint32_t col = m.rowEnabled[r] ? 0xF0F0F0FFu : 0x808080FFu;
        for (int c = 0; c < m.columns; ++c) {
            DrawCrispText(left + 10.0f * scale + colW * (float)c, y, fontPx, m.items[c][r],
                          col, 0, colW - 6.0f * scale);
        }
        y += lineH;
    }
}

void RenderScoreboard()
{
    if (!g_samp.scoreboardOpen)
        return;
    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);
    float fontPx = 14.0f * scale;
    float lineH = 20.0f * scale;

    float boxW = std::min(sw * 0.68f, 680.0f * scale);
    float boxH = sh * 0.68f;
    float left = (sw - boxW) * 0.5f;
    float top = (sh - boxH) * 0.5f;

    CSprite2d::DrawRect(CRect(left - 2.0f, top - 2.0f, left + boxW + 2.0f, top + boxH + 2.0f),
                        CRGBA(65, 95, 140, 210));
    CSprite2d::DrawRect(CRect(left, top, left + boxW, top + boxH), CRGBA(10, 12, 18, 225));
    CSprite2d::DrawRect(CRect(left, top, left + boxW, top + lineH + 10.0f * scale), CRGBA(22, 40, 72, 240));

    int online = 0;
    for (const auto &kv : g_samp.players)
        if (kv.second.connected)
            ++online;

    char hdr[320];
    snprintf(hdr, sizeof(hdr), "%.200s   (Players: %d)",
             g_samp.hostname.empty() ? "SA-MP 0.3.7" : g_samp.hostname.c_str(), online);
    DrawCrispText(left + 12.0f * scale, top + 4.0f * scale, fontPx, hdr, 0xFFFFFFFFu, 0, boxW - 24.0f * scale);

    float y = top + lineH + 16.0f * scale;
    DrawCrispText(left + 14.0f * scale, y, fontPx, "ID", 0xA8C8F0FFu);
    DrawCrispText(left + 72.0f * scale, y, fontPx, "Name", 0xA8C8F0FFu);
    DrawCrispText(left + boxW - 150.0f * scale, y, fontPx, "Score", 0xA8C8F0FFu);
    DrawCrispText(left + boxW - 68.0f * scale, y, fontPx, "Ping", 0xA8C8F0FFu);
    y += lineH + 4.0f * scale;

    g_samp.sbBoxLeft = left;
    g_samp.sbBoxTop = y;
    g_samp.sbBoxW = boxW;
    g_samp.sbRowH = lineH;
    g_samp.sbVisibleIds.clear();

    std::vector<uint16_t> sortedIds;
    sortedIds.reserve(g_samp.players.size());
    for (const auto &kv : g_samp.players) {
        if (kv.second.connected)
            sortedIds.push_back(kv.first);
    }
    std::sort(sortedIds.begin(), sortedIds.end());

    int maxRows = std::max(1, (int)((top + boxH - 8.0f - y) / lineH));
    int maxScroll = std::max(0, (int)sortedIds.size() - maxRows);
    g_samp.sbScroll = std::clamp(g_samp.sbScroll, 0, maxScroll);

    for (int idx = g_samp.sbScroll; idx < (int)sortedIds.size() && (int)g_samp.sbVisibleIds.size() < maxRows; ++idx) {
        uint16_t pid = sortedIds[(size_t)idx];
        const auto &p = g_samp.players[pid];
        bool rowHover = (g_samp.mouseX >= left + 6.0f && g_samp.mouseX <= left + boxW - 6.0f &&
                         g_samp.mouseY >= y && g_samp.mouseY < y + lineH);
        if (rowHover) {
            CSprite2d::DrawRect(CRect(left + 6.0f, y - 1.0f, left + boxW - 6.0f, y + lineH - 1.0f),
                                CRGBA(65, 110, 175, 120));
        }
        uint32_t col = NormalizeSampRgba(p.color);
        uint32_t cr = (col >> 24) & 0xFFu;
        uint32_t cg = (col >> 16) & 0xFFu;
        uint32_t cb = (col >> 8) & 0xFFu;
        if (cr + cg + cb < 90u)
            col = 0xCBD5E1FFu;
        char num[32];
        snprintf(num, sizeof(num), "%u", (unsigned)pid);
        DrawCrispText(left + 14.0f * scale, y, fontPx, num, col);
        DrawCrispText(left + 72.0f * scale, y, fontPx, p.name, col, 0, boxW - 235.0f * scale);
        snprintf(num, sizeof(num), "%d", (int)p.score);
        DrawCrispText(left + boxW - 150.0f * scale, y, fontPx, num, col);
        snprintf(num, sizeof(num), "%u", (unsigned)p.ping);
        DrawCrispText(left + boxW - 68.0f * scale, y, fontPx, num, col);
        g_samp.sbVisibleIds.push_back(pid);
        y += lineH;
    }
}

void RenderNametagsAndLabels()
{
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);
    float fontPx = 13.0f * scale;

    CPlayerPed *localPed = FindPlayerPed();
    CVector localPos = localPed ? localPed->GetPosition() : CVector(0, 0, 0);

    if (g_samp.showPlayerTags) {
        for (const auto &kv : g_samp.remotePlayers) {
            const auto &rp = kv.second;
            if (!rp.streamedIn || !rp.ped)
                continue;
            if (g_samp.hiddenNameTags.count(kv.first) > 0)
                continue;
            CVector p = rp.ped->GetPosition();
            if ((p - localPos).Magnitude() > g_samp.nameTagDistance)
                continue;
            RwV3d world = {p.x, p.y, p.z + 1.05f};
            RwV3d screen{};
            float scX = 0.0f, scY = 0.0f;
            if (!CSprite::CalcScreenCoors(world, &screen, &scX, &scY, true, true))
                continue;

            std::string label = "Player";
            uint32_t col = 0xFFFFFFFFu;
            auto pit = g_samp.players.find(kv.first);
            if (pit != g_samp.players.end()) {
                label = pit->second.name + " (" + std::to_string(kv.first) + ")";
                col = NormalizeSampRgba(pit->second.color);
            }
            DrawCrispText(screen.x, screen.y - 22.0f * scale, fontPx, label, col, 1);

            float barW = 54.0f * scale;
            float barH = 5.0f * scale;
            float hpFrac = std::clamp((float)rp.health / 100.0f, 0.0f, 1.0f);
            CSprite2d::DrawRect(CRect(screen.x - barW * 0.5f - 1.0f, screen.y - 1.0f,
                                      screen.x + barW * 0.5f + 1.0f, screen.y + barH + 1.0f),
                                CRGBA(0, 0, 0, 210));
            CSprite2d::DrawRect(CRect(screen.x - barW * 0.5f, screen.y,
                                      screen.x - barW * 0.5f + barW * hpFrac, screen.y + barH),
                                CRGBA(215, 45, 45, 245));
            if (rp.armour > 0) {
                float arFrac = std::clamp((float)rp.armour / 100.0f, 0.0f, 1.0f);
                float ay = screen.y - barH - 3.0f;
                CSprite2d::DrawRect(CRect(screen.x - barW * 0.5f - 1.0f, ay - 1.0f,
                                          screen.x + barW * 0.5f + 1.0f, ay + barH + 1.0f),
                                    CRGBA(0, 0, 0, 210));
                CSprite2d::DrawRect(CRect(screen.x - barW * 0.5f, ay,
                                          screen.x - barW * 0.5f + barW * arFrac, ay + barH),
                                    CRGBA(225, 225, 235, 245));
            }
        }
    }

    for (const auto &kv : g_samp.textLabels) {
        const auto &lbl = kv.second;
        if (!lbl.active || lbl.text.empty())
            continue;
        CVector p(lbl.pos[0], lbl.pos[1], lbl.pos[2]);
        if ((p - localPos).Magnitude() > lbl.drawDistance)
            continue;
        RwV3d world = {p.x, p.y, p.z};
        RwV3d screen{};
        float scX = 0.0f, scY = 0.0f;
        if (!CSprite::CalcScreenCoors(world, &screen, &scX, &scY, true, true))
            continue;
        DrawCrispText(screen.x, screen.y, fontPx, lbl.text, lbl.color, 1);
    }

    if (g_samp.showVehicleDl) {
        for (const auto &kv : g_samp.vehicles) {
            const auto &ve = kv.second;
            if (!ve.active || !ve.veh)
                continue;
            CVector p = ve.veh->GetPosition();
            if ((p - localPos).Magnitude() > 40.0f)
                continue;
            RwV3d world = {p.x, p.y, p.z + 1.0f};
            RwV3d screen{};
            float scX = 0.0f, scY = 0.0f;
            if (!CSprite::CalcScreenCoors(world, &screen, &scX, &scY, true, true))
                continue;
            char buf[96];
            snprintf(buf, sizeof(buf), "[id: %u, type: %d, hp: %.1f]",
                     (unsigned)kv.first, (int)ve.model, ve.veh->m_nHealth);
            DrawCrispText(screen.x, screen.y, fontPx * 0.9f, buf, 0xC8E0FFFFu, 1);
        }
    }
}

void RenderTextDrawsAndGameText()
{
    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float fScaleX = sw / 640.0f;
    float fScaleY = sh / 448.0f;
    float fOffY = 0.0f;
    if (sw < sh && sw > 0.0f) {
        fScaleY = sw / 480.0f;
        fOffY = (sh - 448.0f * fScaleY) * 0.5f;
    }

    int rawMx = 0, rawMy = 0;
    SDL_GetMouseState(&rawMx, &rawMy);
    float mx = (float)rawMx;
    float my = (float)rawMy;
    if (SDL_Window *win = SDL_GetMouseFocus()) {
        int ww = 0, wh = 0;
        SDL_GetWindowSize(win, &ww, &wh);
        if (ww > 0 && wh > 0 && (ww != (int)sw || wh != (int)sh)) {
            mx = (float)rawMx * sw / (float)ww;
            my = (float)rawMy * sh / (float)wh;
        }
    }
    g_samp.mouseX = (int)mx;
    g_samp.mouseY = (int)my;

    // R5 hover semantics: every overlapping selectable TextDraw receives hover highlight
    // (while click still picks the highest overlapping ID).
    std::unordered_set<uint16_t> hoveredIds;
    if (g_samp.selectTextDrawActive && !g_samp.dialog.active && !g_samp.chatInputOpen) {
        for (const auto &kv : g_samp.textDraws) {
            const auto &td = kv.second;
            if (!td.visible || !td.tx.selectable)
                continue;
            float rx1, ry1, rx2, ry2;
            ComputeTextDrawHitRect(td, sw, sh, rx1, ry1, rx2, ry2);
            if (mx >= rx1 && mx <= rx2 && my >= ry1 && my <= ry2) {
                hoveredIds.insert(kv.first);
            }
        }
    }

    for (const auto &kv : g_samp.textDraws) {
        const auto &td = kv.second;
        if (!td.visible)
            continue;

        float x = td.tx.x * fScaleX;
        float y = td.tx.y * fScaleY + fOffY;
        bool hovered = (hoveredIds.find(kv.first) != hoveredIds.end());

        // Style 4: TXD Sprite TextDraw (exact R5 rule: missing texture draws nothing!)
        if (td.tx.style == 4) {
            float w = td.tx.line_width * fScaleX;
            float h = td.tx.line_height * fScaleY;
            CRGBA tint = hovered ? TextDrawColorFromAbgr(g_samp.selectTextDrawHoverColor)
                                 : TextDrawColorFromAbgr(td.tx.letter_color);
            RwTexture *tex = ResolveTextDrawSprite(td.text);
            if (tex) {
                DrawTextDrawSprite(tex, x, y, x + w, y + h, tint);
            }
            continue;
        }

        // Style 5: Model Preview TextDraw (real 256x256 3D RenderWare preview + streaming fallback label)
        if (td.tx.style == 5) {
            float w = td.tx.line_width * fScaleX;
            float h = td.tx.line_height * fScaleY;
            float x1 = std::min(x, x + w), x2 = std::max(x, x + w);
            float y1 = std::min(y, y + h), y2 = std::max(y, y + h);
            ModelPreviewKey pk = MakeModelPreviewKey(td.tx);
            auto pit = g_modelPreviewCache.find(pk);
            if (pit != g_modelPreviewCache.end() && pit->second.tex) {
                pit->second.lastUsedFrame = g_previewFrameCounter;
                CRGBA tint = hovered ? TextDrawColorFromAbgr(g_samp.selectTextDrawHoverColor)
                                     : TextDrawColorFromAbgr(td.tx.letter_color);
                if (tint.alpha == 0) tint = CRGBA(255, 255, 255, 255);
                DrawTextDrawSprite(pit->second.tex, x1, y1, x2, y2, tint);
                continue;
            }
            CRGBA bg = TextDrawColorFromAbgr(td.tx.background_color);
            if (bg.alpha > 0)
                CSprite2d::DrawRect(CRect(x1, y1, x2, y2), bg);
            if (hovered) {
                CRGBA hc = TextDrawColorFromAbgr(g_samp.selectTextDrawHoverColor);
                hc.alpha = std::min<uint8_t>(hc.alpha, 90);
                CSprite2d::DrawRect(CRect(x1, y1, x2, y2), hc);
            }
            if (td.tx.preview_model > 0 && (x2 - x1) >= 36.0f && (y2 - y1) >= 22.0f) {
                std::string label;
                if (td.tx.preview_model >= 400 && td.tx.preview_model <= 611) {
                    CBaseModelInfo *mi = CModelInfo::GetModelInfo(td.tx.preview_model);
                    if (mi && mi->GetModelType() == MI_TYPE_VEHICLE) {
                        const char *gn = ((CVehicleModelInfo *)mi)->GetGameName();
                        if (gn && gn[0]) {
                            char tmp[16];
                            snprintf(tmp, sizeof(tmp), "%.8s", gn);
                            label = tmp;
                        }
                    }
                }
                if (label.empty()) {
                    char tmp[24];
                    snprintf(tmp, sizeof(tmp), "#%u", (unsigned)td.tx.preview_model);
                    label = tmp;
                }
                float slotScale = std::clamp((y2 - y1) * 0.19f, 10.0f, 15.0f);
                DrawCrispText((x1 + x2) * 0.5f, (y1 + y2 - slotScale) * 0.5f, slotScale,
                              label, hovered ? 0xFFF3B0FFu : 0xE2E8F0FFu, 1, (x2 - x1) - 8.0f);
            }
            continue;
        }

        // Styles 0..3: Standard GTA:SA CFont TextDraws (official SA-MP 0.3.7 flag bits & scaling)
        bool useBox = (td.tx.flags & 1) != 0;
        bool alignRight = (td.tx.flags & 4) != 0;
        bool alignCenter = (td.tx.flags & 8) != 0;
        bool proportional = (td.tx.flags & 16) != 0;

        char buf[512];
        size_t n = std::min(td.text.size(), sizeof(buf) - 1);
        memcpy(buf, td.text.data(), n);
        buf[n] = '\0';

        // In vanilla GTA:SA fonts.txd (and SA-MP 0.3.7), '_' renders as a blank glyph that still counts
        // toward line height in CFont::GetNumberLines(). Keep '_' intact for boxOnly TextDraws (with
        // transparent text color & zero shadow/edge) so "_" boxes compute full letter_height instead of
        // collapsing to 0 lines; replace '_' with space only for visible text strings.
        bool boxOnly = IsBoxOnlyTextDrawString(td.text) || (useBox && std::fabs(td.tx.letter_width) < 0.0001f);
        if (!boxOnly) {
            for (size_t i = 0; i < n; ++i) {
                if (buf[i] == '~' && i + 2 < n && buf[i + 2] == '~') {
                    i += 2;
                    continue;
                }
                if (buf[i] == '_')
                    buf[i] = ' ';
            }
        }
        if (buf[0] == '\0' && useBox) {
            buf[0] = '_';
            buf[1] = '\0';
            boxOnly = true;
        }
        if (buf[0] == '\0')
            continue;

        CFont::SetScale(td.tx.letter_width * fScaleX, td.tx.letter_height * fScaleY * 0.5f);
        CFont::SetProportional(proportional);
        CFont::SetJustify(false);
        CFont::SetFontStyle(td.tx.style <= 3 ? td.tx.style : FO_FONT_STYLE_STANDARD);

        if (alignRight) {
            CFont::SetOrientation(FO_RIGHT);
            CFont::SetRightJustifyWrap(td.tx.line_width * fScaleX);
        } else if (alignCenter) {
            CFont::SetOrientation(FO_CENTRE);
            if (td.tx.line_height > 0.0f) {
                CFont::SetCentreSize(td.tx.line_height * fScaleX);
            } else if (td.tx.line_height < 0.0f) {
                // SA-MP servers (e.g. TDE/iTD rounded pills & off-screen boxes) pass negative line_height
                // where vanilla CFont::GetTextRect subtracts MarginX instead of adding it; compensate so
                // positive-winding quads match exact pill widths without exploding to full-screen 640.0.
                CFont::SetCentreSize(std::max(0.0f, -td.tx.line_height - 5.0f) * fScaleX);
            } else {
                CFont::SetCentreSize(useBox ? 0.0f : (640.0f * fScaleX));
            }
        } else {
            CFont::SetOrientation(FO_LEFT);
            if (td.tx.line_width > 0.0f) {
                CFont::SetWrapx(td.tx.line_width * fScaleX);
            } else {
                CFont::SetWrapx(useBox ? x : (640.0f * fScaleX));
            }
        }

        CFont::SetBackground(useBox, false);
        CFont::SetBackgroundColor(TextDrawColorFromAbgr(td.tx.box_color));
        CFont::SetDropColor(TextDrawColorFromAbgr(td.tx.background_color));
        if (boxOnly) {
            CFont::SetEdge(0);
            CFont::SetDropShadowPosition(0);
            CFont::SetColor(CRGBA(0, 0, 0, 0));
        } else {
            if (td.tx.outline > 0) {
                CFont::SetEdge(td.tx.outline);
                CFont::SetDropShadowPosition(0);
            } else {
                CFont::SetEdge(0);
                CFont::SetDropShadowPosition(td.tx.shadow);
            }
            CFont::SetColor(hovered ? TextDrawColorFromAbgr(g_samp.selectTextDrawHoverColor)
                                    : TextDrawColorFromAbgr(td.tx.letter_color));
        }

        CFont::PrintString(x, y, buf);
        // Flush font buffer immediately so boxes, sprites, and text composite in exact SA-MP ID Z-order!
        CFont::RenderFontBuffer();

        CFont::SetBackground(false, false);
        CFont::SetEdge(0);
        CFont::SetDropShadowPosition(0);
        CFont::SetWrapx(sw);
        CFont::SetCentreSize(sw);
    }

    // Chat bubbles above remote players
    uint32_t now = NowMs();
    CVector camPos = TheCamera.GetPosition();
    for (auto &kv : g_samp.chatBubbles) {
        auto &cb = kv.second;
        if (!cb.active) continue;
        if (now >= cb.expireMs) { cb.active = false; continue; }
        auto pit = g_samp.remotePlayers.find(kv.first);
        if (pit == g_samp.remotePlayers.end() || !pit->second.ped) continue;
        CVector pos = pit->second.ped->GetPosition();
        pos.z += 1.35f;
        if ((pos - camPos).Magnitude() > cb.drawDistance) continue;
        CVector out;
        float w = 0.0f, h = 0.0f;
        if (CSprite::CalcScreenCoors(pos, &out, &w, &h, false, true) && out.z > 0.1f) {
            DrawCrispText(out.x, out.y, 13.0f, cb.text, cb.color, 1);
        }
    }

    // Active Checkpoint / Race Checkpoint 3D HUD indicator
    auto drawCp = [&](const SampCheckpointState &cp, const char *label) {
        if (!cp.active) return;
        CVector pos(cp.pos[0], cp.pos[1], cp.pos[2] + 1.0f);
        CVector out;
        float w = 0.0f, h = 0.0f;
        if (CSprite::CalcScreenCoors(pos, &out, &w, &h, false, true) && out.z > 0.1f) {
            float dist = (pos - camPos).Magnitude();
            char buf[64];
            snprintf(buf, sizeof(buf), "%s (%.0fm)", label, dist);
            CSprite2d::DrawRect(CRect(out.x - 8.0f, out.y - 8.0f, out.x + 8.0f, out.y + 8.0f), CRGBA(220, 40, 40, 210));
            DrawCrispText(out.x, out.y - 24.0f, 13.0f, buf, 0xFF5555FFu, 1);
        }
    };
    drawCp(g_samp.checkpoint, "CHECKPOINT");
    drawCp(g_samp.raceCheckpoint, "RACE CP");

    // Bullet tracer flashes
    for (size_t i = 0; i < g_samp.bulletTracers.size(); ) {
        if (now >= g_samp.bulletTracers[i].expireMs) {
            g_samp.bulletTracers.erase(g_samp.bulletTracers.begin() + (ptrdiff_t)i);
        } else {
            CVector hp(g_samp.bulletTracers[i].hit[0], g_samp.bulletTracers[i].hit[1], g_samp.bulletTracers[i].hit[2]);
            CVector out;
            float w = 0.0f, h = 0.0f;
            if (CSprite::CalcScreenCoors(hp, &out, &w, &h, false, true) && out.z > 0.1f) {
                CSprite2d::DrawRect(CRect(out.x - 3.0f, out.y - 3.0f, out.x + 3.0f, out.y + 3.0f), CRGBA(255, 220, 90, 220));
            }
            ++i;
        }
    }

    if (g_samp.gameText.active) {
        if (NowMs() >= g_samp.gameText.expireMs) {
            g_samp.gameText.active = false;
        } else {
            float sx = (sw / 1280.0f) * 0.85f;
            float sy = (sh / 720.0f) * 1.6f;
            char buf[512];
            size_t n = std::min(g_samp.gameText.text.size(), sizeof(buf) - 1);
            memcpy(buf, g_samp.gameText.text.data(), n);
            buf[n] = '\0';
            CFont::SetBackground(false, false);
            CFont::SetProportional(true);
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetScale(sx, sy);
            CFont::SetColor(CRGBA(255, 255, 255, 255));
            CFont::SetDropShadowPosition(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 230));
            CFont::SetOrientation(FO_CENTRE);
            CFont::PrintString(sw * 0.5f, sh * 0.42f, buf);
        }
    }
}

void RenderNetStatsOverlay()
{
    if (!g_samp.showNetStats || !g_samp.rakClient)
        return;
    char stats[4096] = {};
    double dl = 0.0, ul = 0.0;
    if (samp_raknet_client_format_transport_statistics(g_samp.rakClient, stats, sizeof(stats), &dl, &ul) != 0)
        return;

    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);
    float fontPx = 12.0f * scale;
    float lineH = 15.5f * scale;
    float x = 22.0f * scale;
    float y = 210.0f * scale;

    std::vector<std::pair<std::string, std::string>> rows;
    std::string text(stats);
    size_t pos = 0;
    while (pos < text.size() && rows.size() < 22) {
        size_t nl = text.find('\n', pos);
        std::string line = (nl == std::string::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        if (!line.empty()) {
            size_t tFirst = line.find('\t');
            if (tFirst != std::string::npos) {
                size_t tEnd = line.find_first_not_of('\t', tFirst);
                std::string k = line.substr(0, tFirst);
                std::string v = (tEnd != std::string::npos) ? line.substr(tEnd) : std::string();
                rows.emplace_back(std::move(k), std::move(v));
            } else {
                rows.emplace_back(std::move(line), std::string());
            }
        }
        if (nl == std::string::npos)
            break;
        pos = nl + 1;
    }

    float boxW = std::min(sw * 0.56f, 520.0f * scale);
    float headerH = lineH + 8.0f * scale;
    float boxH = headerH + (float)rows.size() * lineH + 14.0f * scale;
    if (y + boxH > sh - 16.0f)
        y = std::max(16.0f, sh - boxH - 16.0f);

    CSprite2d::DrawRect(CRect(x - 2.0f, y - 2.0f, x + boxW + 2.0f, y + boxH + 2.0f), CRGBA(65, 95, 140, 210));
    CSprite2d::DrawRect(CRect(x, y, x + boxW, y + boxH), CRGBA(10, 14, 22, 222));
    CSprite2d::DrawRect(CRect(x, y, x + boxW, y + headerH), CRGBA(22, 42, 74, 240));

    char hdr[160];
    snprintf(hdr, sizeof(hdr), "SA-MP 0.3.7-R5 NetStats   |   DL: %.2f KB/s   UL: %.2f KB/s", dl, ul);
    DrawCrispText(x + 10.0f * scale, y + 3.0f * scale, fontPx * 1.04f, hdr, 0xFFFFFFFFu, 0, boxW - 20.0f * scale);

    float ry = y + headerH + 6.0f * scale;
    float valColX = x + 285.0f * scale;
    for (const auto &kv : rows) {
        DrawCrispText(x + 10.0f * scale, ry, fontPx, kv.first, 0xA8C8F0FFu, 0, 270.0f * scale);
        if (!kv.second.empty())
            DrawCrispText(valColX, ry, fontPx, kv.second, 0xE8F4FFFFu, 0, boxW - 295.0f * scale);
        ry += lineH;
    }
}

void RenderClassSelectionAndStatus()
{
    float sw = (float)RsGlobal.screenWidth;
    float sh = (float)RsGlobal.screenHeight;
    float scale = std::clamp(sh / 720.0f, 0.75f, 1.8f);

    if (g_samp.inClassSelection && !g_samp.dialog.active && !g_samp.selectTextDrawActive) {
        float y = sh - 66.0f * scale;
        float btnH = 34.0f * scale;
        float btnW = 90.0f * scale;
        float spW = 140.0f * scale;
        float gap = 16.0f * scale;
        float totalW = btnW * 2.0f + spW + gap * 2.0f;
        float startX = (sw - totalW) * 0.5f;

        g_samp.classBtnPrev[0] = startX; g_samp.classBtnPrev[1] = y;
        g_samp.classBtnPrev[2] = startX + btnW; g_samp.classBtnPrev[3] = y + btnH;
        g_samp.classBtnSpawn[0] = startX + btnW + gap; g_samp.classBtnSpawn[1] = y;
        g_samp.classBtnSpawn[2] = startX + btnW + gap + spW; g_samp.classBtnSpawn[3] = y + btnH;
        g_samp.classBtnNext[0] = g_samp.classBtnSpawn[2] + gap; g_samp.classBtnNext[1] = y;
        g_samp.classBtnNext[2] = g_samp.classBtnNext[0] + btnW; g_samp.classBtnNext[3] = y + btnH;

        CSprite2d::DrawRect(CRect(g_samp.classBtnPrev[0], g_samp.classBtnPrev[1], g_samp.classBtnPrev[2], g_samp.classBtnPrev[3]), CRGBA(20, 28, 42, 220));
        CSprite2d::DrawRect(CRect(g_samp.classBtnSpawn[0], g_samp.classBtnSpawn[1], g_samp.classBtnSpawn[2], g_samp.classBtnSpawn[3]), CRGBA(34, 118, 66, 235));
        CSprite2d::DrawRect(CRect(g_samp.classBtnNext[0], g_samp.classBtnNext[1], g_samp.classBtnNext[2], g_samp.classBtnNext[3]), CRGBA(20, 28, 42, 220));

        DrawCrispText((g_samp.classBtnPrev[0] + g_samp.classBtnPrev[2]) * 0.5f, y + 7.0f * scale, 16.0f * scale, "<<", 0xFFFFFFFFu, 1);
        DrawCrispText((g_samp.classBtnSpawn[0] + g_samp.classBtnSpawn[2]) * 0.5f, y + 7.0f * scale, 16.0f * scale, "SPAWN", 0xFFFFFFFFu, 1);
        DrawCrispText((g_samp.classBtnNext[0] + g_samp.classBtnNext[2]) * 0.5f, y + 7.0f * scale, 16.0f * scale, ">>", 0xFFFFFFFFu, 1);
    }

    if (!g_samp.connected) {
        float y = sh - 30.0f * scale;
        char status[256];
        snprintf(status, sizeof(status), "SA-MP 0.3.7 | Connecting to %s:%u...",
                 g_samp.cfg.host.c_str(), (unsigned)g_samp.cfg.port);
        DrawCrispText(sw - 16.0f * scale, y, 13.5f * scale, status, 0xFFC878EEu, 2);
    }

    // F1 Help Overlay (matches SA-MP 0.3.7-R5 F1 reference)
    if (g_samp.showHelpOverlay) {
        float boxW = std::min(sw * 0.62f, 540.0f * scale);
        float lineH = 20.0f * scale;
        float fontPx = 13.5f * scale;
        static const char *kHelpLines[] = {
            "F1 - Toggle this Help dialog   |   F4 - Class selection after death",
            "F5 - Network stats (hold)      |   F6 / T - Open chat input",
            "F7 - Toggle chat (3 modes)     |   F8 - Save screenshot (PNG)",
            "F10 - Server Browser           |   TAB - Player scoreboard (2x click)",
            "G - Enter vehicle as passenger |   H - Drive-by / Horn",
            "Commands: /q  /reconnect  /pagesize <10-20>  /fontsize <-3..5>",
            "          /timestamp  /headmove  /dl  /fpslimit <20-90>",
            "          /save [text]  /rs [text]  /interior  /mem  /audiomsg",
        };
        int nLines = (int)(sizeof(kHelpLines) / sizeof(kHelpLines[0]));
        float boxH = (nLines + 2) * lineH + 20.0f * scale;
        float left = (sw - boxW) * 0.5f;
        float top = (sh - boxH) * 0.5f;
        CSprite2d::DrawRect(CRect(left - 2.0f, top - 2.0f, left + boxW + 2.0f, top + boxH + 2.0f), CRGBA(70, 95, 135, 220));
        CSprite2d::DrawRect(CRect(left, top, left + boxW, top + boxH), CRGBA(12, 16, 24, 236));
        CSprite2d::DrawRect(CRect(left, top, left + boxW, top + lineH + 10.0f * scale), CRGBA(24, 42, 72, 245));
        DrawCrispText(left + 12.0f * scale, top + 4.0f * scale, fontPx, "SA-MP 0.3.7-R5 Help (F1 to close)", 0xFFFFFFFFu, 0, boxW - 24.0f);
        float y = top + lineH + 16.0f * scale;
        for (int i = 0; i < nLines; ++i) {
            DrawCrispText(left + 14.0f * scale, y, fontPx * 0.94f, kHelpLines[i], 0xE2E8F0FFu, 0, boxW - 28.0f);
            y += lineH;
        }
    }

    // Interactive EditObject / EditAttachedObject HUD bar (RPC 116/117)
    if (g_samp.edit.active) {
        const char *modeName = (g_samp.edit.mode == 0) ? "MOVE" : (g_samp.edit.mode == 1 ? "ROTATE" : "SCALE");
        char info[256];
        snprintf(info, sizeof(info),
                 "[EDIT %s #%u | %s]  Pos: %.2f, %.2f, %.2f  Rot: %.1f, %.1f, %.1f  |  Arrows/PgUp/PgDn: Adjust  Tab: Mode  Enter: Save  Esc: Cancel",
                 g_samp.edit.isAttached ? "ATTACHED" : "OBJECT",
                 g_samp.edit.isAttached ? (unsigned)g_samp.edit.attachedIndex : (unsigned)g_samp.edit.objectId,
                 modeName,
                 g_samp.edit.pos[0], g_samp.edit.pos[1], g_samp.edit.pos[2],
                 g_samp.edit.rot[0], g_samp.edit.rot[1], g_samp.edit.rot[2]);
        float barH = 28.0f * scale;
        float barY = sh - barH - 12.0f * scale;
        CSprite2d::DrawRect(CRect(18.0f * scale, barY, sw - 18.0f * scale, barY + barH), CRGBA(14, 22, 36, 225));
        DrawCrispText(sw * 0.5f, barY + 6.0f * scale, 12.5f * scale, info, 0xFDE68AFFu, 1, sw - 48.0f * scale);
    }
}

}  // namespace

extern "C" {

void Samp_ParseArgs(int *argc, char **argv)
{
    if (const char *h = getenv("SAMP_HOST")) {
        g_samp.cfg.host = h;
        g_samp.cfg.enabled = !g_samp.cfg.host.empty();
    }
    if (const char *p = getenv("SAMP_PORT")) {
        int pv = atoi(p);
        if (pv > 0 && pv <= 65535)
            g_samp.cfg.port = (uint16_t)pv;
    }
    if (const char *n = getenv("SAMP_NAME")) {
        if (n[0])
            g_samp.cfg.name = n;
    }
    if (const char *pw = getenv("SAMP_PASSWORD")) {
        g_samp.cfg.password = pw;
    }

    if (!argc || !argv)
        return;

    int writeIdx = 1;
    for (int i = 1; i < *argc; ++i) {
        const char *arg = argv[i];
        if (strcmp(arg, "--samp") == 0 && i + 1 < *argc) {
            std::string hp = argv[++i];
            size_t colon = hp.rfind(':');
            if (colon != std::string::npos) {
                g_samp.cfg.host = hp.substr(0, colon);
                int pv = atoi(hp.substr(colon + 1).c_str());
                if (pv > 0 && pv <= 65535)
                    g_samp.cfg.port = (uint16_t)pv;
            } else {
                g_samp.cfg.host = hp;
            }
            g_samp.cfg.enabled = !g_samp.cfg.host.empty();
        } else if (strcmp(arg, "--samp-host") == 0 && i + 1 < *argc) {
            g_samp.cfg.host = argv[++i];
            g_samp.cfg.enabled = !g_samp.cfg.host.empty();
        } else if (strcmp(arg, "--samp-port") == 0 && i + 1 < *argc) {
            int pv = atoi(argv[++i]);
            if (pv > 0 && pv <= 65535)
                g_samp.cfg.port = (uint16_t)pv;
        } else if (strcmp(arg, "--samp-name") == 0 && i + 1 < *argc) {
            g_samp.cfg.name = argv[++i];
        } else if (strcmp(arg, "--samp-password") == 0 && i + 1 < *argc) {
            g_samp.cfg.password = argv[++i];
        } else {
            argv[writeIdx++] = argv[i];
        }
    }
    *argc = writeIdx;
    argv[writeIdx] = nullptr;
}

bool Samp_IsEnabled(void)
{
    return g_samp.cfg.enabled;
}

bool Samp_IsLivingWorldEnabled(void)
{
    return g_samp.cfg.enabled && g_samp.livingWorldEnabled && g_samp.spawned;
}

void Samp_OnGameInit(void)
{
    if (!g_samp.cfg.enabled)
        return;

    g_samp.snap.reset(new samp_raknet_rpc_probe_snapshot{});
    g_samp.initialised = true;

    CWanted::SetMaximumWantedLevel(0);
    CCarCtrl::CarDensityMultiplier = g_samp.livingWorldEnabled ? g_samp.livingWorldDensity : 0.0f;
    CPopulation::PedDensityMultiplier = g_samp.livingWorldEnabled ? g_samp.livingWorldDensity : 0.0f;
    CHud::SetHelpMessage(NULL, true, false, false);
    TheCamera.Fade(0.0f, CCamera::FADE_IN);
    EnsureCjClothesBuilt(FindPlayerPed());

    CVector camPos(1093.0f, -2036.0f, 90.0f);
    CVector lookAt(1100.0f, -2010.0f, 82.0f);
    TheCamera.SetCamPositionForFixedMode(camPos, CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(lookAt, 2, 1);

#if defined(__EMSCRIPTEN__)
    PushChatLine("SA-MP 0.3.7-R5 Started (openSAMP WebGL2)", 0xA9C4E4FFu);
#elif defined(__APPLE__)
    PushChatLine("SA-MP 0.3.7-R5 Started (openSAMP macOS)", 0xA9C4E4FFu);
#else
    PushChatLine("SA-MP 0.3.7-R5 Started (openSAMP Linux)", 0xA9C4E4FFu);
#endif
    StartConnection();
}

void Samp_Tick(void)
{
    Samp_ProcessPendingCommands(false);
    SampBrowser_Tick();
    if (!g_samp.cfg.enabled || !g_samp.initialised) {
        PushWebStatus(false);
        return;
    }

    CCarCtrl::CarDensityMultiplier = g_samp.livingWorldEnabled ? g_samp.livingWorldDensity : 0.0f;
    CPopulation::PedDensityMultiplier = g_samp.livingWorldEnabled ? g_samp.livingWorldDensity : 0.0f;
    CHud::SetHelpMessage(NULL, true, false, false);

    if (g_samp.rakClient) {
        samp_raknet_join_profile profile{};
        snprintf(profile.nickname, sizeof(profile.nickname), "%s", g_samp.cfg.name.c_str());
        snprintf(profile.client_version, sizeof(profile.client_version), "%s", kSampClientVersion);
        profile.netgame_version = kSampNetGameVersion;
        profile.mod_byte = kSampModByte;

        int isConn = 0;
        int isJoinSent = 0;
        int lastPacketId = 0;
        samp_raknet_client_drain_packets_autojoin(
            g_samp.rakClient, 64, &profile, &isConn, &isJoinSent, &lastPacketId);

        bool wasConn = g_samp.connected;
        g_samp.connected = (isConn != 0) || (samp_raknet_client_is_connected(g_samp.rakClient) != 0);
        g_samp.joinSent = (isJoinSent != 0);

        if (wasConn && !g_samp.connected) {
            PushChatLine("Lost connection to the server. Reconnecting...", 0xFF8C64FFu);
            g_samp.lastConnectAttemptMs = NowMs();
            PushWebStatus(true);
        } else if (!wasConn && g_samp.connected) {
            PushWebStatus(true);
        }

        if (g_samp.snap && samp_raknet_client_get_rpc_probe_snapshot(g_samp.rakClient, g_samp.snap.get()) == 0) {
            ProcessSnapshotEvents(*g_samp.snap);
        }
    }

    if (!g_samp.connected && !g_samp.manualDisconnect && (NowMs() - g_samp.lastConnectAttemptMs) > 15000u) {
        StartConnection();
    }

    UpdateMovingObjects();
    ProcessPendingAnimations();
    InterpolateRemotePlayers();
    InterpolateRemoteVehicles();
    UpdatePickupsAndCheckpoints();
    UpdateSpectateCamera();
    if (CPlayerPed *ped = FindPlayerPed()) {
        CVector p = ped->GetPosition();
        SampAudioStream_UpdateListener(p.x, p.y, p.z);
    }
    SendLocalSync();
    PushWebStatus(false);
}

void Samp_PreRender(void)
{
    if (!g_samp.cfg.enabled || !g_samp.initialised)
        return;
    ++g_previewFrameCounter;
    int bakedThisFrame = 0;
    for (const auto &kv : g_samp.textDraws) {
        if (bakedThisFrame >= 4)
            break;
        const auto &td = kv.second;
        if (!td.visible || td.tx.style != 5 || td.tx.preview_model == 0)
            continue;
        ModelPreviewKey key = MakeModelPreviewKey(td.tx);
        auto it = g_modelPreviewCache.find(key);
        if (it != g_modelPreviewCache.end()) {
            it->second.lastUsedFrame = g_previewFrameCounter;
            continue;
        }
        RwTexture *tex = BakeModelPreviewTexture(td.tx);
        if (tex) {
            g_modelPreviewCache[key] = ModelPreviewEntry{tex, g_previewFrameCounter};
            ++bakedThisFrame;
        }
    }
}

void Samp_Render2D(void)
{
    if (g_samp.cfg.enabled && g_samp.initialised && !FrontEndMenuManager.m_field5c) {
        RenderNametagsAndLabels();
        RenderTextDrawsAndGameText();
        RenderChat();
        RenderKillFeed();
        RenderNetStatsOverlay();
        RenderClassSelectionAndStatus();
        RenderClassicMenu();
        RenderDialog();
        RenderScoreboard();
    }
    SampBrowser_Render2D();
}

void Samp_Shutdown(void)
{
    DestroyModelPreviewCache();
    SampBrowser_Shutdown();
    SampAudioStream_Shutdown();
    // Leave GTA entity cleanup to CGame::Shutdown() to avoid double-freeing RpClump on exit.
    g_samp.remotePlayers.clear();
    g_samp.vehicles.clear();
    g_samp.objects.clear();
    g_samp.pickups.clear();
    g_samp.actors.clear();
    g_samp.chatBubbles.clear();
    g_samp.mapIconBlips.clear();
    g_samp.bulletTracers.clear();
    g_samp.textDraws.clear();
    g_tdSpriteCache.clear();
    g_samp.textLabels.clear();
    g_samp.players.clear();
    g_samp.killFeed.clear();
#if defined(__APPLE__) || defined(__EMSCRIPTEN__)
    SampFont_Shutdown();
#endif
    if (g_samp.rakClient) {
        samp_raknet_client_disconnect(g_samp.rakClient, 100, 0);
        samp_raknet_client_destroy(g_samp.rakClient);
        g_samp.rakClient = nullptr;
#ifdef __EMSCRIPTEN__
        SampWebUdp_CloseAll();
#endif
    }
    g_samp.snap.reset();
    g_samp.initialised = false;
}

bool Samp_HandleKeyEvent(int sdlSym, int sdlScancode, int sdlMod, bool down, bool repeat)
{
    if (g_samp.webInputPaused)
        return true;

    if (SampBrowser_IsOpen())
        return SampBrowser_HandleKeyEvent(sdlSym, sdlMod, down, repeat);

    // F10 opens the SA-MP Server Browser anytime
    if (down && !repeat && sdlSym == SDLK_F10) {
        SampBrowser_SetOpen(true);
        return true;
    }

    if (!g_samp.cfg.enabled || !g_samp.initialised)
        return false;

    static bool s_swallowEscUp = false;
    if (!down && sdlSym == SDLK_ESCAPE && s_swallowEscUp) {
        s_swallowEscUp = false;
        return true;
    }

    // F1 toggles SA-MP Help dialog (exact SA-MP 0.3.7-R5 shortcut)
    if (down && !repeat && sdlSym == SDLK_F1 && !g_samp.chatInputOpen && !g_samp.dialog.active) {
        g_samp.showHelpOverlay = !g_samp.showHelpOverlay;
        return true;
    }
    if (down && !repeat && sdlSym == SDLK_ESCAPE && g_samp.showHelpOverlay) {
        g_samp.showHelpOverlay = false;
        s_swallowEscUp = true;
        return true;
    }

    if (down && !repeat && sdlSym == SDLK_ESCAPE && g_samp.selectObjectActive) {
        g_samp.selectObjectActive = false;
        s_swallowEscUp = true;
        return true;
    }

    // Interactive EditObject / EditAttachedObject key handling (RPC 116/117)
    if (g_samp.edit.active && down && !g_samp.chatInputOpen && !g_samp.dialog.active) {
        auto sendEditResp = [&](uint32_t resp) {
            if (!g_samp.rakClient || !g_samp.connected) return;
            if (!g_samp.edit.isAttached) {
                samp_raknet_client_send_edit_object_response(
                    g_samp.rakClient, g_samp.edit.playerObject, g_samp.edit.objectId,
                    resp, g_samp.edit.pos, g_samp.edit.rot);
            } else {
                uint32_t model = 0, bone = 1;
                auto ait = g_samp.attachedObjects.find(g_samp.localPlayerId);
                if (ait != g_samp.attachedObjects.end() && g_samp.edit.attachedIndex < 10u) {
                    model = ait->second[g_samp.edit.attachedIndex].model;
                    bone = ait->second[g_samp.edit.attachedIndex].bone;
                }
                samp_raknet_client_send_edit_attached_object_response(
                    g_samp.rakClient, resp, g_samp.edit.attachedIndex, model, bone,
                    g_samp.edit.pos, g_samp.edit.rot, g_samp.edit.scale, 0, 0);
            }
        };
        if (sdlSym == SDLK_ESCAPE) {
            sendEditResp(SAMP_RAKNET_EDIT_RESPONSE_CANCEL);
            g_samp.edit.active = false;
            s_swallowEscUp = true;
            return true;
        }
        if (sdlSym == SDLK_RETURN || sdlSym == SDLK_KP_ENTER) {
            sendEditResp(SAMP_RAKNET_EDIT_RESPONSE_FINAL);
            g_samp.edit.active = false;
            return true;
        }
        if (sdlSym == SDLK_TAB && !repeat) {
            g_samp.edit.mode = (g_samp.edit.mode + 1) % (g_samp.edit.isAttached ? 3 : 2);
            return true;
        }
        float stepPos = (sdlMod & KMOD_SHIFT) ? 0.02f : 0.12f;
        float stepRot = (sdlMod & KMOD_SHIFT) ? 1.0f : 5.0f;
        float stepScale = 0.05f;
        bool moved = false;
        float *target = (g_samp.edit.mode == 0) ? g_samp.edit.pos : (g_samp.edit.mode == 1 ? g_samp.edit.rot : g_samp.edit.scale);
        float step = (g_samp.edit.mode == 0) ? stepPos : (g_samp.edit.mode == 1 ? stepRot : stepScale);
        if (sdlSym == SDLK_LEFT)     { target[0] -= step; moved = true; }
        if (sdlSym == SDLK_RIGHT)    { target[0] += step; moved = true; }
        if (sdlSym == SDLK_UP)       { target[1] += step; moved = true; }
        if (sdlSym == SDLK_DOWN)     { target[1] -= step; moved = true; }
        if (sdlSym == SDLK_PAGEUP)   { target[2] += step; moved = true; }
        if (sdlSym == SDLK_PAGEDOWN) { target[2] -= step; moved = true; }
        if (moved) {
            if (!g_samp.edit.isAttached) {
                auto oit = g_samp.objects.find(g_samp.edit.objectId);
                if (oit != g_samp.objects.end() && oit->second.active && IsObjectLive(oit->second.obj)) {
                    memcpy(oit->second.pos, g_samp.edit.pos, sizeof(oit->second.pos));
                    memcpy(oit->second.rot, g_samp.edit.rot, sizeof(oit->second.rot));
                    oit->second.obj->Teleport(CVector(g_samp.edit.pos[0], g_samp.edit.pos[1], g_samp.edit.pos[2]), false);
                    oit->second.obj->SetOrientation(g_samp.edit.rot[0] * kDegToRad, g_samp.edit.rot[1] * kDegToRad, g_samp.edit.rot[2] * kDegToRad);
                }
            } else {
                auto ait = g_samp.attachedObjects.find(g_samp.localPlayerId);
                if (ait != g_samp.attachedObjects.end() && g_samp.edit.attachedIndex < 10u) {
                    auto &sl = ait->second[g_samp.edit.attachedIndex];
                    memcpy(sl.offset, g_samp.edit.pos, sizeof(sl.offset));
                    memcpy(sl.rotation, g_samp.edit.rot, sizeof(sl.rotation));
                    memcpy(sl.scale, g_samp.edit.scale, sizeof(sl.scale));
                }
            }
            uint32_t now = NowMs();
            if (now - g_samp.edit.lastUpdateSentMs >= 150u) {
                g_samp.edit.lastUpdateSentMs = now;
                sendEditResp(SAMP_RAKNET_EDIT_RESPONSE_UPDATE);
            }
            return true;
        }
    }

    // ESC cancels SelectTextDraw mode
    if (down && !repeat && sdlSym == SDLK_ESCAPE && g_samp.selectTextDrawActive && !g_samp.chatInputOpen && !g_samp.dialog.active) {
        g_samp.selectTextDrawActive = false;
        s_swallowEscUp = true;
        if (g_samp.rakClient && g_samp.connected)
            samp_raknet_client_send_textdraw_click(g_samp.rakClient, 0xFFFF);
        return true;
    }

    // F8 real PNG screenshot (saves to <userDir>/screens/sa-mp-XXX.png)
    if (down && !repeat && sdlSym == SDLK_F8) {
        std::string screensDir = std::string(PortUserDirectory()) + "/screens";
        mkdir(screensDir.c_str(), 0755);
        char fname[64];
        snprintf(fname, sizeof(fname), "sa-mp-%03d.png", g_samp.screenshotCounter++);
        std::string fullPath = screensDir + "/" + fname;
#ifdef __APPLE__
        SampMacOS_SaveWindowScreenshot(fullPath.c_str());
#elif defined(__EMSCRIPTEN__)
        {
            char *fnameDup = strdup(fname);
            MAIN_THREAD_ASYNC_EM_ASM({
                var p = $0;
                var name = p ? UTF8ToString(p) : "sa-mp.png";
                if (p) _free(p);
                try {
                    var c = document.getElementById("canvas");
                    if (c && c.toBlob) {
                        c.toBlob(function(blob) {
                            if (!blob) return;
                            var url = URL.createObjectURL(blob);
                            var a = document.createElement("a");
                            a.href = url;
                            a.download = name;
                            a.click();
                            setTimeout(function() { URL.revokeObjectURL(url); }, 2000);
                        }, "image/png");
                    }
                } catch (e) {}
            }, fnameDup);
        }
#endif
        char msg[128];
        snprintf(msg, sizeof(msg), "Screenshot Taken - %s", fname);
        PushChatLine(msg, 0xA9C4E4FFu);
        return true;
    }

    // G key: enter nearest vehicle as passenger (classic SA-MP, layout-independent)
    if (down && !repeat && (sdlSym == SDLK_g || sdlScancode == SDL_SCANCODE_G) &&
        !g_samp.chatInputOpen && !g_samp.dialog.active &&
        !g_samp.inClassSelection && g_samp.spawned) {
        TryEnterNearestVehicleAsPassenger();
        return true;
    }

    // TAB scoreboard
    if (sdlSym == SDLK_TAB && !g_samp.chatInputOpen && !g_samp.dialog.active) {
        g_samp.scoreboardOpen = down;
        return true;
    }

    // F5 netstats hold
    if (sdlSym == SDLK_F5 && !g_samp.chatInputOpen && !g_samp.dialog.active) {
        g_samp.showNetStats = down;
        return true;
    }

    if (!down)
        return g_samp.chatInputOpen || g_samp.dialog.active;

    // F7 cycles chat mode (normal -> dark bg -> hidden)
    if (sdlSym == SDLK_F7 && !repeat) {
        g_samp.chatMode = (g_samp.chatMode + 2) % 3;
        return true;
    }

    // F4 requests class selection after death
    if (sdlSym == SDLK_F4 && !repeat && g_samp.rakClient && g_samp.connected) {
        samp_raknet_client_mark_class_selection_after_death(g_samp.rakClient);
        PushChatLine("Returning to class selection after next death.", 0xA9C4E4FFu);
        return true;
    }

    // Chat scroll with PageUp / PageDown
    if (sdlSym == SDLK_PAGEUP && !g_samp.dialog.active) {
        g_samp.chatScrollOffset += 5;
        return true;
    }
    if (sdlSym == SDLK_PAGEDOWN && !g_samp.dialog.active) {
        g_samp.chatScrollOffset = std::max(0, g_samp.chatScrollOffset - 5);
        return true;
    }

    bool cmdOrCtrl = (sdlMod & (KMOD_GUI | KMOD_CTRL)) != 0;

    // Active classic SA-MP menu consumes navigation keys
    if (g_samp.classicMenu.visible && g_samp.classicMenu.interactionEnabled && !g_samp.dialog.active && !g_samp.chatInputOpen) {
        auto &m = g_samp.classicMenu;
        if (sdlSym == SDLK_UP && m.rowCount > 0) {
            m.selectedRow = (m.selectedRow - 1 + m.rowCount) % m.rowCount;
            return true;
        }
        if (sdlSym == SDLK_DOWN && m.rowCount > 0) {
            m.selectedRow = (m.selectedRow + 1) % m.rowCount;
            return true;
        }
        if (sdlSym == SDLK_RETURN || sdlSym == SDLK_KP_ENTER || sdlSym == SDLK_SPACE) {
            if (m.rowCount > 0 && m.rowEnabled[m.selectedRow]) {
                m.visible = false;
                if (g_samp.rakClient && g_samp.connected)
                    samp_raknet_client_send_menu_select(g_samp.rakClient, (uint8_t)m.selectedRow);
            }
            return true;
        }
        if (sdlSym == SDLK_ESCAPE || sdlSym == SDLK_BACKSPACE) {
            m.visible = false;
            if (sdlSym == SDLK_ESCAPE) s_swallowEscUp = true;
            if (g_samp.rakClient && g_samp.connected)
                samp_raknet_client_send_menu_quit(g_samp.rakClient);
            return true;
        }
    }

    // Active dialog consumes keys
    if (g_samp.dialog.active) {
        bool isList = (g_samp.dialog.style == 2 || g_samp.dialog.style == 4 || g_samp.dialog.style == 5);
        int headerOffset = (g_samp.dialog.style == 5) ? 1 : 0;
        int selectableCount = std::max(0, (int)g_samp.dialog.listItems.size() - headerOffset);

        if (sdlSym == SDLK_ESCAPE) {
            s_swallowEscUp = true;
            SendDialogResponse(0);
            return true;
        }
        if (sdlSym == SDLK_RETURN || sdlSym == SDLK_KP_ENTER) {
            SendDialogResponse(1);
            return true;
        }
        if (isList && selectableCount > 0) {
            if (sdlSym == SDLK_UP) {
                g_samp.dialog.selectedItem = (g_samp.dialog.selectedItem - 1 + selectableCount) % selectableCount;
                return true;
            }
            if (sdlSym == SDLK_DOWN) {
                g_samp.dialog.selectedItem = (g_samp.dialog.selectedItem + 1) % selectableCount;
                return true;
            }
        }
        if (g_samp.dialog.style == 1 || g_samp.dialog.style == 3) {
            if (sdlSym == SDLK_BACKSPACE) {
                PopUtf8Char(g_samp.dialog.inputText);
                return true;
            }
            if (cmdOrCtrl && (sdlSym == SDLK_v || sdlScancode == SDL_SCANCODE_V)) {
                if (char *clip = SDL_GetClipboardText()) {
                    Samp_HandleTextInput(clip);
                    SDL_free(clip);
                }
                return true;
            }
        }
        return true;
    }

    // Chat input mode
    if (g_samp.chatInputOpen) {
        if (sdlSym == SDLK_ESCAPE) {
            s_swallowEscUp = true;
            g_samp.chatInputOpen = false;
            g_samp.chatInput.clear();
            g_samp.chatHistoryIndex = -1;
            return true;
        }
        if (sdlSym == SDLK_RETURN || sdlSym == SDLK_KP_ENTER) {
            std::string toSend = g_samp.chatInput;
            g_samp.chatInputOpen = false;
            g_samp.chatInput.clear();
            g_samp.chatScrollOffset = 0;
            ExecuteChatSubmission(toSend);
            return true;
        }
        if (sdlSym == SDLK_BACKSPACE) {
            PopUtf8Char(g_samp.chatInput);
            return true;
        }
        if (sdlSym == SDLK_UP && !g_samp.chatHistory.empty()) {
            if (g_samp.chatHistoryIndex < 0)
                g_samp.chatHistoryIndex = (int)g_samp.chatHistory.size() - 1;
            else if (g_samp.chatHistoryIndex > 0)
                --g_samp.chatHistoryIndex;
            g_samp.chatInput = g_samp.chatHistory[(size_t)g_samp.chatHistoryIndex];
            return true;
        }
        if (sdlSym == SDLK_DOWN && g_samp.chatHistoryIndex >= 0) {
            ++g_samp.chatHistoryIndex;
            if (g_samp.chatHistoryIndex >= (int)g_samp.chatHistory.size()) {
                g_samp.chatHistoryIndex = -1;
                g_samp.chatInput.clear();
            } else {
                g_samp.chatInput = g_samp.chatHistory[(size_t)g_samp.chatHistoryIndex];
            }
            return true;
        }
        if (cmdOrCtrl && (sdlSym == SDLK_v || sdlScancode == SDL_SCANCODE_V)) {
            if (char *clip = SDL_GetClipboardText()) {
                Samp_HandleTextInput(clip);
                SDL_free(clip);
            }
            return true;
        }
        return true;
    }

    // Open chat with T (layout-independent) or F6
    if ((sdlSym == SDLK_t || sdlScancode == SDL_SCANCODE_T || sdlSym == SDLK_F6) && !repeat) {
        g_samp.chatInputOpen = true;
        g_samp.chatInput.clear();
        g_samp.chatHistoryIndex = -1;
        g_samp.chatOpenedAtMs = NowMs();
        return true;
    }

    // Class selection controls (layout-independent A/D + arrows)
    if (g_samp.inClassSelection && !repeat && g_samp.rakClient && g_samp.connected) {
        uint32_t now = NowMs();
        if ((sdlSym == SDLK_LEFT || sdlSym == SDLK_a || sdlScancode == SDL_SCANCODE_A) && (now - g_samp.lastClassRequestMs) > 150u) {
            g_samp.lastClassRequestMs = now;
            samp_raknet_client_request_class_delta(g_samp.rakClient, -1);
            return true;
        }
        if ((sdlSym == SDLK_RIGHT || sdlSym == SDLK_d || sdlScancode == SDL_SCANCODE_D) && (now - g_samp.lastClassRequestMs) > 150u) {
            g_samp.lastClassRequestMs = now;
            samp_raknet_client_request_class_delta(g_samp.rakClient, 1);
            return true;
        }
        if (sdlSym == SDLK_LSHIFT || sdlSym == SDLK_RSHIFT || sdlSym == SDLK_RETURN || sdlSym == SDLK_SPACE) {
            samp_raknet_client_request_spawn(g_samp.rakClient);
            return true;
        }
    }

    // Edge-latch SA-MP action/server keys so quick taps (<50ms) always reach OnPlayerKeyStateChange
    if (!repeat && g_samp.spawned && !g_samp.inClassSelection && !g_samp.scoreboardOpen) {
        CPlayerPed *ped = FindPlayerPed();
        CVehicle *sv = GetSeatedVehicle(ped);
        bool inVeh = (sv != nullptr && FindSampVehicleId(sv) != 0xFFFF);
        switch (sdlScancode) {
        case SDL_SCANCODE_LALT:
            g_samp.latchedSyncKeys |= inVeh ? 4 : 1024;
            break;
        case SDL_SCANCODE_2:
        case SDL_SCANCODE_KP_PLUS:
            g_samp.latchedSyncKeys |= 512;
            break;
        case SDL_SCANCODE_C:
            if (!inVeh) g_samp.latchedSyncKeys |= 2;
            break;
        case SDL_SCANCODE_H:
            g_samp.latchedAddKey = 3;
            if (inVeh) g_samp.latchedSyncKeys |= 2;
            break;
        case SDL_SCANCODE_Y:
            g_samp.latchedAddKey = 1;
            break;
        case SDL_SCANCODE_N:
            g_samp.latchedAddKey = 2;
            break;
        case SDL_SCANCODE_Q:
            g_samp.latchedSyncKeys |= 256;
            break;
        case SDL_SCANCODE_E:
            g_samp.latchedSyncKeys |= 64;
            break;
        case SDL_SCANCODE_LCTRL:
            g_samp.latchedSyncKeys |= inVeh ? 1 : (1 | 4);
            break;
        case SDL_SCANCODE_F:
        case SDL_SCANCODE_RETURN:
            g_samp.latchedSyncKeys |= 16;
            break;
        case SDL_SCANCODE_SPACE:
            g_samp.latchedSyncKeys |= inVeh ? 128 : 8;
            break;
        default:
            break;
        }
    }

    return false;
}

bool Samp_HandleTextInput(const char *utf8Text)
{
    if (SampBrowser_IsOpen())
        return SampBrowser_HandleTextInput(utf8Text);
    if (!g_samp.cfg.enabled || !g_samp.initialised || !utf8Text)
        return false;

    // Swallow the browser keypress character ("t"/"T"/"е"/"Е") fired right after pressing T to open chat
    if (g_samp.chatInputOpen && g_samp.chatInput.empty() && (NowMs() - g_samp.chatOpenedAtMs) < 80u) {
        if (strcmp(utf8Text, "t") == 0 || strcmp(utf8Text, "T") == 0 ||
            strcmp(utf8Text, "\xD0\xB5") == 0 || strcmp(utf8Text, "\xD0\x95") == 0) {
            return true;
        }
    }

    auto appendClean = [](std::string &dst, const char *src, size_t maxBytes) {
        for (const char *p = src; *p; ++p) {
            unsigned char c = (unsigned char)*p;
            if (c >= 32 && dst.size() < maxBytes)
                dst.push_back((char)c);
        }
    };

    if (g_samp.dialog.active && (g_samp.dialog.style == 1 || g_samp.dialog.style == 3)) {
        appendClean(g_samp.dialog.inputText, utf8Text, 128);
        return true;
    }

    if (g_samp.chatInputOpen) {
        appendClean(g_samp.chatInput, utf8Text, 144);
        return true;
    }

    return false;
}

bool Samp_HandleMouseButton(int button, bool down, int x, int y, int clicks)
{
    if (SampBrowser_IsOpen())
        return SampBrowser_HandleMouseButton(button, down, x, y, clicks);
    if (!g_samp.cfg.enabled || !g_samp.initialised)
        return false;

    float fx = (float)x, fy = (float)y;
    if (down && getenv("SAMP_TD_TRACE") != nullptr) {
        fprintf(stderr, "[SAMP-TD] mousebtn btn=%d (%.1f,%.1f) sel=%d dlg=%d chat=%d tds=%zu\n",
                button, fx, fy, (int)g_samp.selectTextDrawActive, (int)g_samp.dialog.active,
                (int)g_samp.chatInputOpen, g_samp.textDraws.size());
    }

    // Interactive SelectObject mode (RPC 27)
    if (g_samp.selectObjectActive && !g_samp.dialog.active && !g_samp.chatInputOpen &&
        down && button == SDL_BUTTON_LEFT && g_samp.rakClient && g_samp.connected) {
        uint16_t bestId = 0xFFFF;
        uint32_t bestModel = 0;
        float bestPos[3] = {0.0f, 0.0f, 0.0f};
        float bestDistSq = 96.0f * 96.0f;
        for (const auto &kv : g_samp.objects) {
            const auto &oe = kv.second;
            if (!oe.active || !oe.obj || !IsObjectLive(oe.obj)) continue;
            CVector wp = oe.obj->GetPosition();
            RwV3d rwIn{wp.x, wp.y, wp.z}, rwOut{};
            float w = 0.0f, h = 0.0f;
            if (!CSprite::CalcScreenCoors(rwIn, &rwOut, &w, &h, false, false)) continue;
            if (rwOut.z <= 0.0f) continue;
            float dx = rwOut.x - fx;
            float dy = rwOut.y - fy;
            float d2 = dx * dx + dy * dy;
            if (d2 < bestDistSq) {
                bestDistSq = d2;
                bestId = kv.first;
                bestModel = (uint32_t)oe.model;
                bestPos[0] = wp.x;
                bestPos[1] = wp.y;
                bestPos[2] = wp.z;
            }
        }
        if (bestId != 0xFFFF) {
            samp_raknet_client_send_select_object(
                g_samp.rakClient, 1u, bestId, bestModel, bestPos[0], bestPos[1], bestPos[2]);
            g_samp.selectObjectActive = false;
            return true;
        }
    }

    // Clickable Class Selection buttons (<< / SPAWN / >>)
    if (g_samp.inClassSelection && !g_samp.dialog.active && !g_samp.selectTextDrawActive && down && button == SDL_BUTTON_LEFT && g_samp.rakClient && g_samp.connected) {
        auto inR = [&](const float r[4]) { return fx >= r[0] && fx <= r[2] && fy >= r[1] && fy <= r[3]; };
        if (inR(g_samp.classBtnPrev)) {
            samp_raknet_client_request_class_delta(g_samp.rakClient, -1);
            return true;
        }
        if (inR(g_samp.classBtnNext)) {
            samp_raknet_client_request_class_delta(g_samp.rakClient, 1);
            return true;
        }
        if (inR(g_samp.classBtnSpawn)) {
            samp_raknet_client_request_spawn(g_samp.rakClient);
            return true;
        }
    }

    // Clickable TextDraws (SelectTextDraw mode, top-most ID wins)
    if (g_samp.selectTextDrawActive && !g_samp.dialog.active && !g_samp.chatInputOpen && down && button == SDL_BUTTON_LEFT) {
        float sw = (float)RsGlobal.screenWidth;
        float sh = (float)RsGlobal.screenHeight;
        bool traceTd = getenv("SAMP_TD_TRACE") != nullptr;
        if (traceTd) {
            fprintf(stderr, "[SAMP-TD] click (%.1f, %.1f) screen=(%.0f, %.0f) total=%zu\n",
                    fx, fy, sw, sh, g_samp.textDraws.size());
        }
        for (auto it = g_samp.textDraws.rbegin(); it != g_samp.textDraws.rend(); ++it) {
            const auto &td = it->second;
            if (!td.visible || !td.tx.selectable) continue;
            float rx1, ry1, rx2, ry2;
            ComputeTextDrawHitRect(td, sw, sh, rx1, ry1, rx2, ry2);
            if (traceTd) {
                fprintf(stderr, "[SAMP-TD]   id=%u st=%u fl=0x%02x pos=(%.1f,%.1f) sz=(%.1f,%.1f) rect=(%.1f,%.1f)-(%.1f,%.1f) txt='%s'\n",
                        (unsigned)it->first, (unsigned)td.tx.style, (unsigned)td.tx.flags,
                        td.tx.x, td.tx.y, td.tx.line_width, td.tx.line_height,
                        rx1, ry1, rx2, ry2, td.text.c_str());
            }
            if (fx >= rx1 && fx <= rx2 && fy >= ry1 && fy <= ry2) {
                if (traceTd) fprintf(stderr, "[SAMP-TD]   -> HIT id=%u!\n", (unsigned)it->first);
                if (g_samp.rakClient && g_samp.connected)
                    samp_raknet_client_send_textdraw_click(g_samp.rakClient, it->first);
                return true;
            }
        }
        return true;
    }

    // Scoreboard TAB double-click -> RPC_ClickPlayer (RPC 23)
    if (g_samp.scoreboardOpen && !g_samp.dialog.active && down && button == SDL_BUTTON_LEFT) {
        if (clicks >= 2 && fx >= g_samp.sbBoxLeft && fx <= g_samp.sbBoxLeft + g_samp.sbBoxW &&
            fy >= g_samp.sbBoxTop && g_samp.sbRowH > 1.0f) {
            int row = (int)((fy - g_samp.sbBoxTop) / g_samp.sbRowH);
            if (row >= 0 && row < (int)g_samp.sbVisibleIds.size() && g_samp.rakClient && g_samp.connected) {
                samp_raknet_client_send_player_click(g_samp.rakClient, g_samp.sbVisibleIds[(size_t)row], 0);
                g_samp.scoreboardOpen = false;
            }
        }
        return true;
    }

    if (!g_samp.dialog.active)
        return g_samp.scoreboardOpen || g_samp.chatInputOpen;
    if (!down || button != SDL_BUTTON_LEFT)
        return true;

    auto &d = g_samp.dialog;

    // Button 1 click
    if (fx >= d.btn1Left && fx <= d.btn1Right && fy >= d.btn1Top && fy <= d.btn1Bottom) {
        SendDialogResponse(1);
        return true;
    }
    // Button 2 click
    if (d.btn2Right > d.btn2Left && fx >= d.btn2Left && fx <= d.btn2Right && fy >= d.btn2Top && fy <= d.btn2Bottom) {
        SendDialogResponse(0);
        return true;
    }

    // List item click / double-click
    bool isList = (d.style == 2 || d.style == 4 || d.style == 5);
    if (isList && fx >= d.boxLeft + 8.0f && fx <= d.boxLeft + d.boxW - 8.0f && fy >= d.listTop) {
        int headerOffset = (d.style == 5) ? 1 : 0;
        float itemsTop = d.listTop + (d.style == 5 ? d.listLineH : 0.0f);
        if (fy >= itemsTop) {
            int row = (int)((fy - itemsTop) / d.listLineH);
            int idx = d.scrollOffset + row;
            int selectableCount = std::max(0, (int)d.listItems.size() - headerOffset);
            if (idx >= 0 && idx < selectableCount) {
                d.selectedItem = idx;
                if (clicks >= 2)
                    SendDialogResponse(1);
            }
        }
    }
    return true;
}

bool Samp_HandleMouseWheel(int deltaY)
{
    if (SampBrowser_IsOpen())
        return SampBrowser_HandleMouseWheel(deltaY);
    if (!g_samp.cfg.enabled || !g_samp.initialised)
        return false;
    if (g_samp.dialog.active) {
        g_samp.dialog.scrollOffset = std::max(0, g_samp.dialog.scrollOffset - deltaY);
        return true;
    }
    if (g_samp.scoreboardOpen) {
        g_samp.sbScroll = std::max(0, g_samp.sbScroll - deltaY * 2);
        return true;
    }
    if (g_samp.chatInputOpen) {
        g_samp.chatScrollOffset = std::max(0, g_samp.chatScrollOffset + deltaY * 2);
        return true;
    }
    return false;
}

bool Samp_WantsTextInput(void)
{
    if (SampBrowser_WantsTextInput())
        return true;
    if (!g_samp.cfg.enabled || !g_samp.initialised)
        return false;
    return g_samp.chatInputOpen ||
           (g_samp.dialog.active && (g_samp.dialog.style == 1 || g_samp.dialog.style == 3));
}

bool Samp_WantsCursor(void)
{
    if (g_samp.webInputPaused)
        return true;
    if (SampBrowser_WantsCursor())
        return true;
    if (!g_samp.cfg.enabled || !g_samp.initialised)
        return false;
    return g_samp.chatInputOpen || g_samp.dialog.active || g_samp.scoreboardOpen ||
           g_samp.inClassSelection || g_samp.selectTextDrawActive ||
           g_samp.selectObjectActive || g_samp.showHelpOverlay || g_samp.edit.active;
}

bool Samp_GetDebugInfo(SampDebugInfo *out)
{
    if (!out)
        return false;
    std::memset(out, 0, sizeof(*out));
    out->enabled = g_samp.cfg.enabled;
    out->connected = g_samp.connected;
    out->spawned = g_samp.spawned;
    out->showTimestamp = g_samp.showTimestamp;
    out->showVehicleDl = g_samp.showVehicleDl;
    out->localPlayerId = g_samp.localPlayerId;
    out->port = g_samp.cfg.port;
    std::snprintf(out->host, sizeof(out->host), "%s", g_samp.cfg.host.c_str());
    std::snprintf(out->nickname, sizeof(out->nickname), "%s", g_samp.cfg.name.c_str());
    std::snprintf(out->hostname, sizeof(out->hostname), "%s", g_samp.hostname.c_str());
    for (const auto &kv : g_samp.players)
        if (kv.second.connected)
            ++out->playerCount;
    for (const auto &kv : g_samp.remotePlayers)
        if (kv.second.streamedIn && kv.second.ped)
            ++out->remotePedCount;
    for (const auto &kv : g_samp.vehicles)
        if (kv.second.active && kv.second.veh)
            ++out->vehicleCount;
    for (const auto &kv : g_samp.objects)
        if (kv.second.active && kv.second.obj)
            ++out->objectCount;
    for (const auto &kv : g_samp.textDraws)
        if (kv.second.visible)
            ++out->textDrawCount;
    for (const auto &kv : g_samp.textLabels)
        if (kv.second.active)
            ++out->labelCount;
    if (g_samp.rakClient) {
        double dl = 0.0, ul = 0.0;
        samp_raknet_client_format_transport_statistics(
            g_samp.rakClient, out->netStats, (uint32_t)sizeof(out->netStats), &dl, &ul);
    }
    return true;
}

void Samp_ConnectTo(const char *host, uint16_t port, const char *nickname, const char *password)
{
    if (!host || !host[0])
        return;
    g_samp.cfg.host = host;
    g_samp.cfg.port = port ? port : 7777;
    if (nickname && nickname[0])
        g_samp.cfg.name = nickname;
    g_samp.cfg.password = password ? password : "";
    g_samp.cfg.enabled = true;
    g_samp.manualDisconnect = false;
    if (!g_samp.initialised) {
        Samp_OnGameInit();
    } else {
        StartConnection();
    }
}

void Samp_Disconnect(void)
{
    if (g_samp.rakClient) {
        samp_raknet_client_disconnect(g_samp.rakClient, 100, 0);
        samp_raknet_client_destroy(g_samp.rakClient);
        g_samp.rakClient = nullptr;
#ifdef __EMSCRIPTEN__
        SampWebUdp_CloseAll();
#endif
    }
    CleanupWorldEntities();
    ResetCursors();
    g_samp.connected = false;
    g_samp.joinSent = false;
    g_samp.spawned = false;
    g_samp.inClassSelection = false;
    g_samp.dialog.active = false;
    g_samp.chatInputOpen = false;
    g_samp.scoreboardOpen = false;
    g_samp.selectTextDrawActive = false;
    g_samp.manualDisconnect = true;
    g_samp.hostname.clear();
    PushChatLine("Disconnected from server.", 0xFFAA66FFu);
    PushWebStatus(true);
}

void Samp_SendChatOrCommand(const char *utf8Text)
{
    if (!utf8Text || !utf8Text[0])
        return;
    ExecuteChatSubmission(utf8Text);
}

void Samp_ProcessPendingCommands(bool inFrontend)
{
    bool doConnect = false;
    bool doDisconnect = false;
    std::string host, nick, pass;
    uint16_t port = 7777;
    std::deque<std::string> chats;
    std::deque<std::string> texts;

    bool doAudioVol = false;
    bool doToggleGtaMenu = false;
    bool doGameSettings = false;
    bool doWaypoint = false;
    bool doClearWaypoint = false;
    bool doNewGame = false;
    int doLoadSaveSlot = 0;
    int sfxVolPct = 100, musicVolPct = 100;
    int drawDistPct = 60, mouseSensPct = 50;
    bool frameLimiter = false, subtitles = true;
    float wpX = 0.0f, wpY = 0.0f;

    pthread_mutex_lock(&g_webCmdMu);
    if (g_webCmd.inputPausedPending) {
        g_samp.webInputPaused = g_webCmd.inputPausedValue;
        g_webCmd.inputPausedPending = false;
    }
    if (g_webCmd.audioVolPending) {
        doAudioVol = true;
        sfxVolPct = g_webCmd.sfxVolPct;
        musicVolPct = g_webCmd.musicVolPct;
        g_webCmd.audioVolPending = false;
    }
    if (g_webCmd.gameSettingsPending) {
        doGameSettings = true;
        drawDistPct = g_webCmd.drawDistPct;
        mouseSensPct = g_webCmd.mouseSensPct;
        frameLimiter = g_webCmd.frameLimiter;
        subtitles = g_webCmd.subtitles;
        g_webCmd.gameSettingsPending = false;
    }
    if (g_webCmd.waypointPending) {
        doWaypoint = true;
        wpX = g_webCmd.waypointX;
        wpY = g_webCmd.waypointY;
        g_webCmd.waypointPending = false;
    }
    if (g_webCmd.clearWaypointPending) {
        doClearWaypoint = true;
        g_webCmd.clearWaypointPending = false;
    }
    if (g_webCmd.newGamePending) {
        doNewGame = true;
        g_webCmd.newGamePending = false;
    }
    if (g_webCmd.loadSaveSlotPending > 0 && !inFrontend) {
        doLoadSaveSlot = g_webCmd.loadSaveSlotPending;
        g_webCmd.loadSaveSlotPending = 0;
    }
    if (g_webCmd.toggleGtaMenuPending) {
        doToggleGtaMenu = true;
        g_webCmd.toggleGtaMenuPending = false;
    }
    if (g_webCmd.disconnectPending) {
        doDisconnect = true;
        g_webCmd.disconnectPending = false;
    }
    if (g_webCmd.connectPending) {
        doConnect = true;
        host = g_webCmd.host;
        port = g_webCmd.port;
        nick = g_webCmd.nickname;
        pass = g_webCmd.password;
        g_webCmd.connectPending = false;
    }
    if (!g_webCmd.chatQueue.empty())
        chats.swap(g_webCmd.chatQueue);
    if (!g_webCmd.textInjectQueue.empty())
        texts.swap(g_webCmd.textInjectQueue);
    pthread_mutex_unlock(&g_webCmdMu);

    if (doAudioVol) {
        int sfx = std::max(0, std::min(100, sfxVolPct));
        int mus = std::max(0, std::min(100, musicVolPct));
        Int8 sfxVal = (Int8)((sfx * VOLUME_MAX + 50) / 100);
        Int8 musVal = (Int8)((mus * VOLUME_MAX + 50) / 100);
        FrontEndMenuManager.m_PrefsSfxVolume = sfxVal;
        FrontEndMenuManager.m_PrefsMusicVolume = musVal;
        AudioEngine.SetEffectsMasterVolume(sfxVal);
        AudioEngine.SetMusicMasterVolume(musVal);
    }
    if (doGameSettings) {
        float tLod = (float)std::max(0, std::min(100, drawDistPct)) / 100.0f;
        float lodScale = 0.45f + tLod * 1.15f;
        FrontEndMenuManager.m_PrefsLOD = LOD_MIN + tLod * (LOD_PC_MAX - LOD_MIN);
        CRenderer::SetLodDistanceScale(lodScale);
        FrontEndMenuManager.m_PrefsFrameLimiter = frameLimiter;
        FrontEndMenuManager.m_PrefsShowSubtitles = subtitles;
        float tMouse = (float)std::max(10, std::min(200, mouseSensPct)) / 100.0f;
        CCamera::m_fMouseAccelHorzntl = MOUSE_ACCEL_DEFAULT * tMouse;
        CCamera::m_fMouseAccelVertical = MOUSE_ACCEL_DEFAULT * 0.6f * tMouse;
    }
    if (doClearWaypoint && !inFrontend) {
        if (g_webMapWaypointBlip) {
            CRadar::ClearBlip(g_webMapWaypointBlip);
            g_webMapWaypointBlip = 0;
        }
    }
    if (doNewGame && !inFrontend && !g_samp.cfg.enabled) {
        FrontEndMenuManager.WantsToLoad = false;
        FrontEndMenuManager.m_WantsToRestartGame = true;
    }
    if (doLoadSaveSlot >= 1 && doLoadSaveSlot <= 8 && !inFrontend && !g_samp.cfg.enabled) {
        const int slotIdx = doLoadSaveSlot - 1;
        if (CGenericGameStorage::CheckSlotDataValid(slotIdx)) {
            FrontEndMenuManager.m_nSaveSlotChosen = slotIdx;
            if (!FrontEndMenuManager.m_MainMenu)
                FrontEndMenuManager.DoSettingsBeforeStartingAGame();
            FrontEndMenuManager.m_field32 = true;
            CGame::bMissionPackGame = 0;
            FrontEndMenuManager.WantsToLoad = true;
            FrontEndMenuManager.m_WantsToRestartGame = true;
        } else {
            fprintf(stderr, "[GTASA-Web] Save slot %d invalid or missing!\n", doLoadSaveSlot);
        }
    }
    if (doWaypoint && !inFrontend) {
        if (g_webMapWaypointBlip) {
            CRadar::ClearBlip(g_webMapWaypointBlip);
            g_webMapWaypointBlip = 0;
        }
        g_webMapWaypointBlip = CRadar::SetCoordBlip(
            BLIPTYPE_COORDS, CVector(wpX, wpY, 20.0f), 0xFF3344FFu, BLIPDISPLAY_BOTH, NULL);
    }
#ifdef __EMSCRIPTEN__
    if (!inFrontend) {
        ProcessModsAndTrainer();
        static uint32_t s_lastTelMs = 0;
        uint32_t nowMs = CTimer::GetTimeInMilliseconds();
        if (nowMs - s_lastTelMs >= 200u) {
            s_lastTelMs = nowMs;
            CPlayerPed *p = FindPlayerPed();
            if (p) {
                CVector pos = p->GetPosition();
                float heading = p->GetHeading();
                float speedKmh = 0.0f;
                int inVeh = 0;
                if (p->m_nPedFlags.bInVehicle && p->m_pMyVehicle && IsVehicleLive(p->m_pMyVehicle)) {
                    inVeh = 1;
                    speedKmh = p->m_pMyVehicle->m_vecMoveSpeed.Magnitude() * 180.0f;
                } else {
                    speedKmh = p->m_vecMoveSpeed.Magnitude() * 180.0f;
                }
                MAIN_THREAD_ASYNC_EM_ASM({
                    var t = {};
                    t.x = $0; t.y = $1; t.z = $2;
                    t.heading = $3;
                    t.speedKmh = Math.round($4);
                    t.health = Math.round($5);
                    t.armour = Math.round($6);
                    t.inVehicle = $7 !== 0;
                    t.interior = $8;
                    t.updatedAt = Date.now();
                    window.__playerTelemetry = t;
                }, pos.x, pos.y, pos.z, heading, speedKmh, p->m_nHealth, p->m_nArmour, inVeh, (int)CGame::currArea);
            }
        }
    }
#endif
    if (doToggleGtaMenu && !inFrontend) {
        if (!FrontEndMenuManager.m_field5c) {
            FrontEndMenuManager.m_field33 = true;
            FrontEndMenuManager.m_field32 = false;
        } else {
            FrontEndMenuManager.m_field32 = true;
            FrontEndMenuManager.m_field33 = false;
        }
        PushWebStatus(true);
    }

    if (doDisconnect && g_samp.initialised) {
        Samp_Disconnect();
    }
    if (doConnect && !host.empty()) {
        g_samp.cfg.host = host;
        g_samp.cfg.port = port ? port : 7777;
        if (!nick.empty())
            g_samp.cfg.name = nick;
        g_samp.cfg.password = pass;
        g_samp.cfg.enabled = true;
        g_samp.manualDisconnect = false;
        if (inFrontend) {
            // Main menu loop checks Samp_IsEnabled() and immediately boots GS_INIT_PLAYING_GAME -> Samp_OnGameInit().
            PushWebStatus(true);
        } else if (!g_samp.initialised) {
            // Switching live from Single Player into SA-MP: restart cleanly so SP missions/peds don't run.
            FrontEndMenuManager.m_WantsToRestartGame = true;
            PushWebStatus(true);
        } else {
            StartConnection();
        }
    }
    if (!inFrontend && g_samp.cfg.enabled && g_samp.initialised) {
        for (const auto &line : chats)
            ExecuteChatSubmission(line);
        for (const auto &txt : texts)
            Samp_HandleTextInput(txt.c_str());
    }
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebConnect(const char *host, int port, const char *nickname, const char *password)
{
    if (!host || !host[0])
        return;
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.host = host;
    g_webCmd.port = (port > 0 && port <= 65535) ? (uint16_t)port : 7777;
    g_webCmd.nickname = (nickname && nickname[0]) ? nickname : "Player";
    g_webCmd.password = password ? password : "";
    g_webCmd.connectPending = true;
    g_webCmd.disconnectPending = false;
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebDisconnect(void)
{
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.disconnectPending = true;
    g_webCmd.connectPending = false;
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSendChat(const char *utf8Text)
{
    if (!utf8Text || !utf8Text[0])
        return;
    pthread_mutex_lock(&g_webCmdMu);
    if (g_webCmd.chatQueue.size() < 32)
        g_webCmd.chatQueue.emplace_back(utf8Text);
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebInjectText(const char *utf8Text)
{
    if (!utf8Text || !utf8Text[0])
        return;
    pthread_mutex_lock(&g_webCmdMu);
    if (g_webCmd.textInjectQueue.size() < 32)
        g_webCmd.textInjectQueue.emplace_back(utf8Text);
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetInputPaused(int paused)
{
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.inputPausedValue = (paused != 0);
    g_webCmd.inputPausedPending = true;
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetAudioVolume(int sfxPct, int musicPct)
{
    int sfx = std::max(0, std::min(100, sfxPct));
    int mus = std::max(0, std::min(100, musicPct));
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.sfxVolPct = sfx;
    g_webCmd.musicVolPct = mus;
    g_webCmd.audioVolPending = true;
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebToggleGtaMenu(void)
{
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.toggleGtaMenuPending = true;
    pthread_mutex_unlock(&g_webCmdMu);
}

extern "C" volatile float g_rqWinterSnowAmount;

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetSnowMode(int pct)
{
    int clamped = std::max(0, std::min(100, pct));
    g_rqWinterSnowAmount = (float)clamped / 100.0f;
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebClearWaypoint(void)
{
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.clearWaypointPending = true;
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebNewGame(void)
{
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.newGamePending = true;
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetSkyGfxMode(int mode)
{
    g_rqSkyGfxMode = (float)std::max(0, std::min(6, mode));
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetTrainerFlags(int flagsMask)
{
    pthread_mutex_lock(&g_modsMu);
    g_mods.flags = (uint32_t)flagsMask;
    pthread_mutex_unlock(&g_modsMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebTrainerAction(int actionId, float p1, float p2, float p3)
{
    pthread_mutex_lock(&g_modsMu);
    if (actionId == 7) {
        g_mods.bttfTargetEpoch = (int)p1;
    } else {
        g_mods.pendingAction = actionId;
        g_mods.actP1 = p1;
        g_mods.actP2 = p2;
        g_mods.actP3 = p3;
    }
    pthread_mutex_unlock(&g_modsMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebLoadSaveSlot(int slot)
{
    if (slot < 1 || slot > 8) return;
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.loadSaveSlotPending = slot;
    pthread_mutex_unlock(&g_webCmdMu);
}

extern "C" volatile int g_mobileFastMode;

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetMobileFastMode(int level)
{
    int clamped = (level <= 0) ? 0 : ((level >= 2) ? 2 : 1);
    g_mobileFastMode = clamped;
    float dens = (clamped >= 2) ? 0.15f : (clamped == 1 ? 0.30f : 1.0f);
    CPopulation::PedDensityMultiplier = dens;
    CCarCtrl::CarDensityMultiplier = dens;
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetGameSettings(int drawDistPct, int mouseSensPct, int frameLimiter, int subtitles)
{
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.drawDistPct = drawDistPct;
    g_webCmd.mouseSensPct = mouseSensPct;
    g_webCmd.frameLimiter = (frameLimiter != 0);
    g_webCmd.subtitles = (subtitles != 0);
    g_webCmd.gameSettingsPending = true;
    pthread_mutex_unlock(&g_webCmdMu);
}

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void Samp_WebSetWaypoint(float x, float y)
{
    pthread_mutex_lock(&g_webCmdMu);
    g_webCmd.waypointX = x;
    g_webCmd.waypointY = y;
    g_webCmd.waypointPending = true;
    pthread_mutex_unlock(&g_webCmdMu);
}

void Samp_OnLocalWeaponShot(int weaponType, const float origin[3], const float hitPos[3],
                            void *hitEntity, int bodyPart)
{
    if (!g_samp.cfg.enabled || !g_samp.rakClient || !g_samp.connected || !g_samp.spawned)
        return;

    samp_raknet_bullet_sync bs{};
    bs.hit_type = 0;  // BULLET_HIT_TYPE_NONE
    bs.hit_id = 0xFFFF;
    memcpy(bs.origin, origin, sizeof(bs.origin));
    memcpy(bs.hit_position, hitPos, sizeof(bs.hit_position));
    memcpy(bs.offset, hitPos, sizeof(bs.offset));
    bs.weapon_id = (uint8_t)weaponType;

    // SA-MP 0.3.7 weapon damage table for GiveTakeDamage (RPC 115)
    float dmg = 10.0f;
    switch (weaponType) {
    case 0: case 1: dmg = 2.64f; break;      // Fist / Brass Knuckles
    case 2: case 3: case 5: case 6: case 7: dmg = 4.62f; break; // Club/Bat/Shovel
    case 4: case 8: dmg = 6.6f; break;       // Knife / Katana
    case 9: dmg = 13.2f; break;              // Chainsaw
    case 22: dmg = 8.25f; break;             // 9mm
    case 23: dmg = 13.2f; break;             // Silenced
    case 24: dmg = 46.2f; break;             // Deagle
    case 25: dmg = 10.0f; break;             // Shotgun pellet
    case 26: dmg = 10.0f; break;             // Sawnoff pellet
    case 27: dmg = 7.5f; break;              // Combat shotgun pellet
    case 28: case 32: dmg = 6.6f; break;     // Uzi / Tec-9
    case 29: dmg = 8.25f; break;             // MP5
    case 30: case 31: dmg = 9.9f; break;     // AK47 / M4
    case 33: dmg = 24.75f; break;            // Country Rifle
    case 34: dmg = 41.25f; break;            // Sniper
    case 38: dmg = 46.2f; break;             // Minigun
    default: break;
    }

    if (hitEntity) {
        bool matched = false;
        for (const auto &kv : g_samp.remotePlayers) {
            if (kv.second.streamedIn && kv.second.ped == hitEntity) {
                bs.hit_type = 1;  // BULLET_HIT_TYPE_PLAYER
                bs.hit_id = kv.first;
                CVector p = kv.second.ped->GetPosition();
                bs.offset[0] = hitPos[0] - p.x;
                bs.offset[1] = hitPos[1] - p.y;
                bs.offset[2] = hitPos[2] - p.z;
                // Respect SetPlayerTeam friendly-fire protection (team 255 = NO_TEAM)
                bool friendlyFire = (g_samp.localTeam != 255 && kv.second.team == g_samp.localTeam);
                if (!friendlyFire) {
                    samp_raknet_client_send_give_take_damage(
                        g_samp.rakClient, 0, kv.first, dmg, (uint32_t)weaponType, (uint32_t)bodyPart);
                }
                matched = true;
                break;
            }
        }
        if (!matched) {
            for (const auto &kv : g_samp.vehicles) {
                if (kv.second.active && kv.second.veh == hitEntity) {
                    bs.hit_type = 2;  // BULLET_HIT_TYPE_VEHICLE
                    bs.hit_id = kv.first;
                    CVector p = kv.second.veh->GetPosition();
                    bs.offset[0] = hitPos[0] - p.x;
                    bs.offset[1] = hitPos[1] - p.y;
                    bs.offset[2] = hitPos[2] - p.z;
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            for (const auto &kv : g_samp.objects) {
                if (kv.second.active && kv.second.obj == hitEntity) {
                    bs.hit_type = 3;  // BULLET_HIT_TYPE_OBJECT
                    bs.hit_id = kv.first;
                    CVector p = kv.second.obj->GetPosition();
                    bs.offset[0] = hitPos[0] - p.x;
                    bs.offset[1] = hitPos[1] - p.y;
                    bs.offset[2] = hitPos[2] - p.z;
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            for (const auto &kv : g_samp.actors) {
                if (kv.second.active && kv.second.ped == hitEntity) {
                    samp_raknet_client_send_actor_damage(
                        g_samp.rakClient, kv.first, dmg, (uint32_t)weaponType, (uint32_t)bodyPart);
                    break;
                }
            }
        }
    }

    samp_raknet_client_send_bullet_sync(g_samp.rakClient, &bs);
}

void Samp_RenderGangZonesOnRadar(bool bFullMap)
{
    if (!g_samp.cfg.enabled || !g_samp.initialised || !g_samp.snap)
        return;
    bool flashAlt = ((NowMs() / 500u) & 1u) != 0;
    for (uint32_t i = 0; i < SAMP_RAKNET_MAX_GANG_ZONES; ++i) {
        const auto &gz = g_samp.snap->gang_zone_states[i];
        if (!gz.active)
            continue;
        uint32_t col = (gz.alternate_color != 0 && flashAlt) ? gz.alternate_color : gz.base_color;
        CRect rect;
        rect.left = gz.bounds[0];
        rect.bottom = gz.bounds[1];
        rect.right = gz.bounds[2];
        rect.top = gz.bounds[3];
        CRadar::DrawAreaOnRadar(rect, RgbaFromAbgr(col), bFullMap);
    }
}

bool Samp_ShouldIgnoreVehicleCollision(void *vehA, void *vehB)
{
    if (!g_samp.cfg.enabled || !g_samp.initialised || !g_samp.disableRemoteVehCollisions)
        return false;
    if (!vehA || !vehB || vehA == vehB)
        return false;
    // Ignore collision between local player's vehicle and remote SA-MP vehicles (or between two SA-MP vehicles)
    return FindSampVehicleId((CVehicle *)vehA) != 0xFFFF && FindSampVehicleId((CVehicle *)vehB) != 0xFFFF;
}

}  // extern "C"

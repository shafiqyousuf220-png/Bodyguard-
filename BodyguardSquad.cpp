// file: BodyguardSquad.cpp
// target: GTA V iOS Port (ScriptHookV ASI x64) — v31
// FIX 1: fixed seat array for player's car (3 guards max) — no GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS
// FIX 2: GET_PED_NEARBY_PEDS restored to 4 args; added player-firing aggro (IS_PED_SHOOTING + forward cone)
// FIX 3: guards in player's car keep CanLeaveVehicle=false (stay inside + drive-by); exits toggled on foot
// 8 bodyguards, carbine+SMG, infinite ammo, accuracy 100, manual combat brain (no group override)

#include <windows.h>
#include <stdint.h>
#include <math.h>

struct Vector3 { float x, y, z; };

extern "C" {
    __declspec(dllimport) void nativeInit(UINT64 hash);
    __declspec(dllimport) void nativePush64(UINT64 val);
    __declspec(dllimport) UINT64* nativeCall();
    __declspec(dllimport) void scriptRegister(HMODULE hModule, void (*func)());
    __declspec(dllimport) void scriptUnregister(HMODULE hModule);
    __declspec(dllimport) void scriptWait(DWORD waitTime);
    __declspec(dllimport) void keyboardHandlerRegister(void (*func)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL));
    __declspec(dllimport) void keyboardHandlerUnregister(void (*func)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL));
}

static inline void pushArg(UINT64 v) { nativePush64(v); }
static inline void pushArg(int v) { nativePush64((UINT64)(int64_t)v); }
static inline void pushArg(unsigned int v) { nativePush64((UINT64)v); }
static inline void pushArg(bool v) { nativePush64(v ? 1ULL : 0ULL); }
static inline void pushArg(const char* v) { nativePush64((UINT64)(uintptr_t)v); }
static inline void pushArg(int* v) { nativePush64((UINT64)(uintptr_t)v); }
static inline void pushArg(float v) {
    union { float f; uint32_t u; } c;
    c.f = v;
    nativePush64((UINT64)c.u);
}

static void pushAll() {}
template<typename T, typename... Rest>
static void pushAll(T first, Rest... rest) {
    pushArg(first);
    pushAll(rest...);
}

template<typename T, typename... Args>
static T invoke(UINT64 hash, Args... args) {
    nativeInit(hash);
    pushAll(args...);
    return *(T*)nativeCall();
}

template<typename... Args>
static void invokeVoid(UINT64 hash, Args... args) {
    nativeInit(hash);
    pushAll(args...);
    nativeCall();
}

static const UINT64 N_GET_ENTITY_MODEL                   = 0x9F47B058362C84B5ULL;
static const UINT64 N_GET_VEHICLE_CLASS                  = 0x29439776AAA00A62ULL;
static const UINT64 N_PLAYER_PED_ID                      = 0xD80958FC74E988A6ULL;
static const UINT64 N_PLAYER_ID                          = 0x4F8644AF03D0E0D6ULL;
static const UINT64 N_DOES_ENTITY_EXIST                  = 0x7239B21A38F536BAULL;
static const UINT64 N_IS_PED_DEAD_OR_DYING               = 0x3317DEDB88C95BF3ULL;
static const UINT64 N_GET_GAME_TIMER                     = 0x9CD27B0045628463ULL;
static const UINT64 N_GET_ENTITY_COORDS                  = 0x3FEF770D40960D5AULL;
static const UINT64 N_SET_ENTITY_COORDS                  = 0x06843DA7060A026BULL;
static const UINT64 N_SET_ENTITY_HEADING                 = 0x8E2530AA8ADA980EULL;
static const UINT64 N_GET_ENTITY_HEADING                 = 0xE83D4F9BA2A38914ULL;
static const UINT64 N_CLONE_PED                          = 0xEF29A16337FACADBULL;
static const UINT64 N_DELETE_PED                         = 0x9614299DCB53E54BULL;
static const UINT64 N_SET_ENTITY_AS_MISSION_ENTITY       = 0xDC19C288082E586EULL;
static const UINT64 N_SET_ENTITY_INVINCIBLE              = 0x3882114BDE571AD4ULL;
static const UINT64 N_SET_ENTITY_HEALTH                  = 0x6B76DC1F3AE6E6A3ULL;
static const UINT64 N_SET_PED_MAX_HEALTH                 = 0x166E7CF68597D8B5ULL;
static const UINT64 N_GIVE_WEAPON_TO_PED                 = 0xBF0FD6E56C964FCBULL;
static const UINT64 N_SET_CURRENT_PED_WEAPON             = 0xADF692B254977C0CULL;
static const UINT64 N_SET_PED_COMBAT_ABILITY             = 0xC7622C0D36B2FDA8ULL;
static const UINT64 N_SET_PED_COMBAT_MOVEMENT            = 0x4D9CA1009AFBD057ULL;
static const UINT64 N_SET_PED_COMBAT_RANGE               = 0x3C606747B23E497BULL;
static const UINT64 N_SET_PED_COMBAT_ATTRIBUTES          = 0x9F7794730795E019ULL;
static const UINT64 N_SET_CAN_ATTACK_FRIENDLY            = 0x0EA95F0C3D28C933ULL;
static const UINT64 N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = 0x9F8AA94D6D97DBF4ULL;
static const UINT64 N_SET_PED_DROPS_WEAPONS_WHEN_DEAD    = 0x476AE72C1D19D1A8ULL;
static const UINT64 N_IS_PED_IN_ANY_VEHICLE              = 0x997ABD671D25CA0BULL;
static const UINT64 N_GET_VEHICLE_PED_IS_IN              = 0x9A9112A0FE9A4713ULL;
static const UINT64 N_IS_PED_IN_COMBAT                   = 0x4852FC386E2E1BB5ULL;
static const UINT64 N_IS_PED_SHOOTING                    = 0x34616828CD07F1A1ULL;
static const UINT64 N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY  = 0xC9D55B1A358A5BF7ULL;
static const UINT64 N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT = 0x2975C866E6713290ULL;
static const UINT64 N_TASK_COMBAT_PED                    = 0xF166E48407BAC484ULL;
static const UINT64 N_TASK_COMBAT_HATED_TARGETS_AROUND_PED = 0x7BF835BB9E2698C8ULL;
static const UINT64 N_TASK_FOLLOW_TO_OFFSET_OF_ENTITY    = 0x304AE42E357B8C7EULL;
static const UINT64 N_TASK_LEAVE_VEHICLE                 = 0xD3DBCE61A490BE02ULL;
static const UINT64 N_TASK_VEHICLE_ESCORT                = 0x0FA6E4B75F302400ULL;
static const UINT64 N_GET_PED_IN_VEHICLE_SEAT            = 0xBB40DD2270B65366ULL;
static const UINT64 N_SET_PED_INTO_VEHICLE               = 0xF75B0D629E1C063DULL;
static const UINT64 N_GET_PED_NEARBY_PEDS                = 0x23F8F5FC7E8C4A6BULL;
static const UINT64 N_IS_CONTROL_JUST_PRESSED            = 0x580417101DDB492FULL;
static const UINT64 N_DRAW_RECT                          = 0x3A618A217E5154F0ULL;
static const UINT64 N_SET_TEXT_FONT                      = 0x66E0276CC5F6B9DAULL;
static const UINT64 N_SET_TEXT_SCALE                     = 0x07C837F9A01C34C9ULL;
static const UINT64 N_SET_TEXT_COLOUR                    = 0xBE6B23FFA53FB442ULL;
static const UINT64 N_SET_TEXT_CENTRE                    = 0xC02F4DBFB51D988BULL;
static const UINT64 N_SET_TEXT_DROP_SHADOW               = 0x1CA3E9EAC9D93E5EULL;
static const UINT64 N_BEGIN_TEXT_COMMAND_DISPLAY_TEXT    = 0x25FBB336DF1804CBULL;
static const UINT64 N_ADD_TEXT_COMPONENT_STRING          = 0x6C188BE134E074AAULL;
static const UINT64 N_END_TEXT_COMMAND_DISPLAY_TEXT      = 0xCD015E5BB0D96A57ULL;
static const UINT64 N_GET_CLOSEST_VEHICLE                = 0xF73EB622C4F1689BULL;
static const UINT64 N_GET_RELATIONSHIP_BETWEEN_PEDS      = 0xBBC45974BC6369D3ULL;
static const UINT64 N_SET_PED_ACCURACY                   = 0x015A522136D7F951ULL;
static const UINT64 N_SET_PED_INFINITE_AMMO_CLIP         = 0x183DADC6AA953186ULL;
static const UINT64 N_SET_PED_INFINITE_AMMO              = 0x968F270E39141ECAULL;
static const UINT64 N_SET_PED_SEEING_RANGE               = 0xF29CF591C4BF6CEEULL;
static const UINT64 N_SET_PED_HEARING_RANGE              = 0x33A8F7F7D5F7F33CULL;
static const UINT64 N_SET_PED_FLEE_ATTRIBUTES            = 0x80054D7FCC70EEC6ULL;
static const UINT64 N_SET_PED_SHOOT_RATE                 = 0x614DA022990752DCULL;
static const UINT64 N_SET_VEHICLE_ON_GROUND_PROPERLY     = 0x49733E92263139D1ULL;

static const int GUARD_COUNT = 8;
static const float GUARD_OFFSETS[GUARD_COUNT][2] = {
    { 0.0f,  3.0f }, { 2.0f,  2.0f }, { 3.0f,  0.0f }, { 2.0f, -2.0f },
    { 0.0f, -3.0f }, { -2.0f, -2.0f }, { -3.0f, 0.0f }, { -2.0f,  2.0f }
};

static const uint32_t WPN_CARBINE = 0x83BF0278u;
static const uint32_t WPN_SMG     = 0x2BE6766Bu;

static int g_guards[GUARD_COUNT];
static int g_guardCount = 0;
static int g_guardCombatTarget[GUARD_COUNT];
static int g_guardCombatUntil[GUARD_COUNT];
static int g_guardLastCombatCall[GUARD_COUNT];
static int g_escortCar = 0;
static int g_escortDriver = 0;

static int g_lastTask = 0;
static int g_lastEngage = 0;
static int g_lastSeat = 0;
static int g_lastToggle = 0;
static int g_lastNav = 0;
static int g_lastEscortDrive = 0;
static int g_lastEscortCheck = 0;
static bool g_menuOpen = false;
static int g_menuIndex = 0;
static int g_pendingAction = 0;

static int g_nearby[2048];

static volatile bool g_reqToggle = false;
static volatile bool g_reqUp = false;
static volatile bool g_reqDown = false;
static volatile bool g_reqLeft = false;
static volatile bool g_reqRight = false;
static volatile bool g_reqSelect = false;
static volatile bool g_reqCancel = false;

static void OnKeyboard(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow) {
    (void)repeats; (void)isExtended; (void)isWithAlt; (void)wasDownBefore;
    if (isUpNow) return;

    if (key == VK_F5 || scanCode == 0x3F ||
        key == VK_F8 || scanCode == 0x42 ||
        key == VK_F9 || scanCode == 0x43 ||
        key == 'Y'   || scanCode == 0x15) {
        g_reqToggle = true; return;
    }
    if (key == VK_UP || key == 'W' || key == VK_NUMPAD8 || scanCode == 0x48 || scanCode == 0x11) {
        g_reqUp = true; return;
    }
    if (key == VK_DOWN || key == 'S' || key == VK_NUMPAD2 || scanCode == 0x50 || scanCode == 0x1F) {
        g_reqDown = true; return;
    }
    if (key == VK_LEFT || key == VK_NUMPAD4 || scanCode == 0x4B) {
        g_reqLeft = true; return;
    }
    if (key == VK_RIGHT || key == VK_NUMPAD6 || scanCode == 0x4D) {
        g_reqRight = true; return;
    }
    if (key == VK_RETURN || key == VK_SPACE || key == 'A' || key == 'E' || key == 'F' ||
        key == VK_NUMPAD0 || key == VK_NUMPAD5 ||
        scanCode == 0x1C || scanCode == 0x39 || scanCode == 0x1E || scanCode == 0x12 ||
        scanCode == 0x21 || scanCode == 0x22 || scanCode == 0x52 || scanCode == 0x4C) {
        g_reqSelect = true; return;
    }
    if (key == VK_BACK || key == VK_ESCAPE || key == 'B' || key == VK_DECIMAL ||
        scanCode == 0x0E || scanCode == 0x01 || scanCode == 0x30 || scanCode == 0x53) {
        g_reqCancel = true;
    }
}

static bool controlPressed(int group, int control) {
    return invoke<bool>(N_IS_CONTROL_JUST_PRESSED, group, control);
}
static bool anyControl(int c) {
    return controlPressed(0, c) || controlPressed(1, c) || controlPressed(2, c);
}
static bool padPrev() {
    return g_reqUp || g_reqLeft ||
           anyControl(27) || anyControl(172) || anyControl(188) || anyControl(30) || anyControl(32) || anyControl(34);
}
static bool padNext() {
    return g_reqDown || g_reqRight ||
           anyControl(28) || anyControl(173) || anyControl(187) || anyControl(31) || anyControl(33) || anyControl(35);
}
static bool padSelect() {
    return g_reqSelect || anyControl(176) || anyControl(191) || anyControl(201) || anyControl(18) || anyControl(22);
}
static bool padCancel() {
    return g_reqCancel || anyControl(177) || anyControl(194) || anyControl(202);
}

static void RemoveGuardAt(int idx) {
    for (int i = idx; i < g_guardCount - 1; ++i) {
        g_guards[i] = g_guards[i + 1];
        g_guardCombatTarget[i] = g_guardCombatTarget[i + 1];
        g_guardCombatUntil[i] = g_guardCombatUntil[i + 1];
        g_guardLastCombatCall[i] = g_guardLastCombatCall[i + 1];
    }
    g_guardCount--;
}

static void ClearGuards() {
    for (int i = 0; i < g_guardCount; ++i) {
        int g = g_guards[i];
        if (g != 0 && invoke<bool>(N_DOES_ENTITY_EXIST, g)) {
            invokeVoid(N_SET_ENTITY_AS_MISSION_ENTITY, g, true, true);
            int tmp = g;
            invokeVoid(N_DELETE_PED, &tmp);
        }
        g_guardCombatTarget[i] = 0;
        g_guardCombatUntil[i] = 0;
        g_guardLastCombatCall[i] = 0;
    }
    g_guardCount = 0;
    g_escortCar = 0;
    g_escortDriver = 0;
}

static bool isGuard(int ped) {
    for (int i = 0; i < g_guardCount; ++i) if (g_guards[i] == ped) return true;
    return false;
}

static float distSq(const Vector3& a, const Vector3& b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

static void SetupFriendlyGuard(int ped, int slot) {
    invokeVoid(N_SET_ENTITY_AS_MISSION_ENTITY, ped, true, true);
    invokeVoid(N_SET_ENTITY_INVINCIBLE, ped, true);
    invokeVoid(N_SET_PED_MAX_HEALTH, ped, 500);
    invokeVoid(N_SET_ENTITY_HEALTH, ped, 500, 0);

    invokeVoid(N_GIVE_WEAPON_TO_PED, ped, WPN_CARBINE, 9999, false, true);
    invokeVoid(N_GIVE_WEAPON_TO_PED, ped, WPN_SMG, 9999, false, false);
    invokeVoid(N_SET_PED_INFINITE_AMMO, ped, true, WPN_CARBINE);
    invokeVoid(N_SET_PED_INFINITE_AMMO, ped, true, WPN_SMG);
    invokeVoid(N_SET_PED_INFINITE_AMMO_CLIP, ped, true);
    invokeVoid(N_SET_CURRENT_PED_WEAPON, ped, WPN_CARBINE, true);
    invokeVoid(N_SET_PED_ACCURACY, ped, 100);
    invokeVoid(N_SET_PED_SHOOT_RATE, ped, 1000);

    invokeVoid(N_SET_CAN_ATTACK_FRIENDLY, ped, false, false);
    invokeVoid(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, ped, false);
    invokeVoid(N_SET_PED_COMBAT_ABILITY, ped, 2);
    invokeVoid(N_SET_PED_COMBAT_MOVEMENT, ped, 2);
    invokeVoid(N_SET_PED_COMBAT_RANGE, ped, 2);
    invokeVoid(N_SET_PED_SEEING_RANGE, ped, 100.0f);
    invokeVoid(N_SET_PED_HEARING_RANGE, ped, 100.0f);
    invokeVoid(N_SET_PED_FLEE_ATTRIBUTES, ped, 0, false);

    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 0, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 1, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 2, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 3, true);   // CanLeaveVehicle; toggled per-frame
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 4, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 5, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 20, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 26, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 27, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 46, true);
    invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, ped, 58, true);

    invokeVoid(N_SET_PED_DROPS_WEAPONS_WHEN_DEAD, ped, false);
    invokeVoid(N_TASK_COMBAT_HATED_TARGETS_AROUND_PED, ped, 90.0f, 0);

    int player = invoke<int>(N_PLAYER_PED_ID);
    invokeVoid(N_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, ped, player,
        GUARD_OFFSETS[slot][0], GUARD_OFFSETS[slot][1], 0.0f, 1.0f, -1, 1.0f, true);
}

static bool SpawnOneGuard(int player, int slot) {
    int ped = invoke<int>(N_CLONE_PED, player, 0.0f, false, true);
    if (ped == 0) return false;

    SetupFriendlyGuard(ped, slot);
    g_guards[g_guardCount] = ped;
    g_guardCombatTarget[g_guardCount] = 0;
    g_guardCombatUntil[g_guardCount] = 0;
    g_guardLastCombatCall[g_guardCount] = 0;
    g_guardCount++;
    return true;
}

static void SpawnAllGuards(int player) {
    ClearGuards();
    for (int i = 0; i < GUARD_COUNT; ++i) SpawnOneGuard(player, i);
}

static void TaskGuardCombat(int gi, int ped, int now) {
    int g = g_guards[gi];
    if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) return;
    if (invoke<bool>(N_IS_PED_DEAD_OR_DYING, g, true)) return;

    invokeVoid(N_TASK_COMBAT_PED, g, ped, 0, 0);
    g_guardCombatTarget[gi] = ped;
    g_guardCombatUntil[gi] = now + 3000;
    g_guardLastCombatCall[gi] = now;
}

static void EngageEnemies(int player, int playerIdx, int now) {
    if (now - g_lastEngage < 120) return;
    g_lastEngage = now;

    int aimedEntity = 0;
    bool aimingAt = invoke<bool>(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT, playerIdx, &aimedEntity);
    bool playerShooting = invoke<bool>(N_IS_PED_SHOOTING, player);
    float pHeading = invoke<float>(N_GET_ENTITY_HEADING, player);
    float pRad = pHeading * 0.0174532925f;
    float pfx = -sinf(pRad), pfy = cosf(pRad);

    for (int z = 0; z < 2048; ++z) g_nearby[z] = 0;
    int count = invoke<int>(N_GET_PED_NEARBY_PEDS, player, g_nearby, -1, 0);
    if (count <= 0) return;

    int maxIter = count * 2;
    if (maxIter > 2048) maxIter = 2048;

    int peds[512];
    int pedCount = 0;

    for (int i = 0; i < maxIter; ++i) {
        int ped = g_nearby[i];
        if (ped == 0 || ped == player) continue;
        if (!invoke<bool>(N_DOES_ENTITY_EXIST, ped)) continue;
        if (invoke<bool>(N_IS_PED_DEAD_OR_DYING, ped, true)) continue;
        if (isGuard(ped)) continue;

        bool dup = false;
        for (int j = 0; j < pedCount; ++j) if (peds[j] == ped) { dup = true; break; }
        if (dup) continue;
        if (pedCount < 512) peds[pedCount++] = ped;
    }

    Vector3 ppos = invoke<Vector3>(N_GET_ENTITY_COORDS, player, true);

    for (int pi = 0; pi < pedCount; ++pi) {
        int ped = peds[pi];
        bool hostile = false;

        int rel = invoke<int>(N_GET_RELATIONSHIP_BETWEEN_PEDS, ped, player);
        if (rel >= 4) hostile = true;

        if (!hostile && invoke<bool>(N_IS_PED_IN_COMBAT, ped, player)) hostile = true;

        if (!hostile) {
            for (int gi = 0; gi < g_guardCount; ++gi) {
                int g = g_guards[gi];
                if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
                if (invoke<bool>(N_IS_PED_IN_COMBAT, ped, g)) { hostile = true; break; }
            }
        }

        if (!hostile && invoke<bool>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, player, ped, true))
            hostile = true;

        if (!hostile && invoke<bool>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, ped, player, true))
            hostile = true;

        if (!hostile) {
            for (int gi = 0; gi < g_guardCount; ++gi) {
                int g = g_guards[gi];
                if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
                if (invoke<bool>(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, g, ped, true)) { hostile = true; break; }
            }
        }

        if (!hostile && aimingAt && aimedEntity == ped) hostile = true;

        if (!hostile && playerShooting) {
            Vector3 epos = invoke<Vector3>(N_GET_ENTITY_COORDS, ped, true);
            float dx = epos.x - ppos.x, dy = epos.y - ppos.y;
            float len = sqrtf(dx * dx + dy * dy);
            if (len > 0.1f && len < 60.0f) {
                float dot = (dx * pfx + dy * pfy) / len;
                if (dot > 0.2f) hostile = true;
            }
        }

        if (!hostile && invoke<bool>(N_IS_PED_SHOOTING, ped)) {
            Vector3 epos = invoke<Vector3>(N_GET_ENTITY_COORDS, ped, true);
            if (distSq(epos, ppos) < 70.0f * 70.0f) hostile = true;
        }

        if (!hostile) continue;

        for (int gi = 0; gi < g_guardCount; ++gi) {
            if (g_guardCombatUntil[gi] > now &&
                g_guardCombatTarget[gi] == ped &&
                (now - g_guardLastCombatCall[gi] < 900))
                continue;
            TaskGuardCombat(gi, ped, now);
        }
    }
}

static bool isAllowedEscortClass(int cls) {
    return (cls >= 0 && cls <= 12);
}

static int findExistingEscortCar(int player, int playerVeh) {
    Vector3 ppos = invoke<Vector3>(N_GET_ENTITY_COORDS, player, true);

    float offs[9][2] = {
        {0,0}, {12,0}, {-12,0}, {0,12}, {0,-12},
        {15,15}, {-15,15}, {15,-15}, {-15,-15}
    };

    for (int k = 0; k < 9; ++k) {
        float x = ppos.x + offs[k][0];
        float y = ppos.y + offs[k][1];
        int v = invoke<int>(N_GET_CLOSEST_VEHICLE, x, y, ppos.z, 120.0f, 0, 70);
        if (v == 0 || v == playerVeh) continue;
        if (!invoke<bool>(N_DOES_ENTITY_EXIST, v)) continue;

        int cls = invoke<int>(N_GET_VEHICLE_CLASS, v);
        if (!isAllowedEscortClass(cls)) continue;

        return v;
    }
    return 0;
}

static void ClearNpcFromVehicle(int v) {
    int seats[5] = { -1, 0, 1, 2, 3 };
    for (int s = 0; s < 5; ++s) {
        int occ = invoke<int>(N_GET_PED_IN_VEHICLE_SEAT, v, seats[s]);
        if (occ != 0 && invoke<bool>(N_DOES_ENTITY_EXIST, occ) && !isGuard(occ)) {
            invokeVoid(N_SET_ENTITY_AS_MISSION_ENTITY, occ, true, true);
            int tmp = occ;
            invokeVoid(N_DELETE_PED, &tmp);
        }
    }
}

static void SeatGuardsIntoVehicles(int player, int playerVeh, int now) {
    // 1) Player's car: fixed seats 0,1,2 (max 3 guards)
    int pSeats[3] = { 0, 1, 2 };
    for (int si = 0; si < 3; ++si) {
        int seat = pSeats[si];
        int occ = invoke<int>(N_GET_PED_IN_VEHICLE_SEAT, playerVeh, seat);
        if (occ != 0) continue;

        for (int gi = 0; gi < g_guardCount; ++gi) {
            int g = g_guards[gi];
            if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
            if (invoke<bool>(N_IS_PED_DEAD_OR_DYING, g, true)) continue;
            if (invoke<bool>(N_IS_PED_IN_ANY_VEHICLE, g, false)) continue;

            Vector3 pv = invoke<Vector3>(N_GET_ENTITY_COORDS, playerVeh, true);
            Vector3 gp = invoke<Vector3>(N_GET_ENTITY_COORDS, g, true);
            if (distSq(pv, gp) > 25.0f * 25.0f) {
                invokeVoid(N_SET_ENTITY_COORDS, g, pv.x + 1.0f, pv.y + 1.0f, pv.z, false, false, false, true);
            }
            invokeVoid(N_SET_PED_INTO_VEHICLE, g, playerVeh, seat);
            break;
        }
    }

    // 2) Remaining guards not in any vehicle
    int remaining = 0;
    for (int gi = 0; gi < g_guardCount; ++gi) {
        int g = g_guards[gi];
        if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
        if (invoke<bool>(N_IS_PED_DEAD_OR_DYING, g, true)) continue;
        if (!invoke<bool>(N_IS_PED_IN_ANY_VEHICLE, g, false)) remaining++;
    }
    if (remaining == 0) return;

    // 3) Find / validate existing escort car
    bool valid = (g_escortCar != 0 && g_escortCar != playerVeh &&
                  invoke<bool>(N_DOES_ENTITY_EXIST, g_escortCar));
    if (!valid) {
        g_escortCar = findExistingEscortCar(player, playerVeh);
        g_escortDriver = 0;
        if (g_escortCar != 0) {
            invokeVoid(N_SET_ENTITY_AS_MISSION_ENTITY, g_escortCar, true, true);
            invokeVoid(N_SET_ENTITY_INVINCIBLE, g_escortCar, true);
            ClearNpcFromVehicle(g_escortCar);
        }
    }
    if (g_escortCar == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g_escortCar)) return;

    // 4) Seat remaining guards in escort car: driver(-1) + up to 4 passengers
    int eSeats[5] = { -1, 0, 1, 2, 3 };
    for (int s = 0; s < 5; ++s) {
        int seat = eSeats[s];
        int occ = invoke<int>(N_GET_PED_IN_VEHICLE_SEAT, g_escortCar, seat);
        if (occ != 0) continue;

        for (int gi = 0; gi < g_guardCount; ++gi) {
            int g = g_guards[gi];
            if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
            if (invoke<bool>(N_IS_PED_DEAD_OR_DYING, g, true)) continue;
            if (invoke<bool>(N_IS_PED_IN_ANY_VEHICLE, g, false)) continue;

            Vector3 ev = invoke<Vector3>(N_GET_ENTITY_COORDS, g_escortCar, true);
            Vector3 gp = invoke<Vector3>(N_GET_ENTITY_COORDS, g, true);
            if (distSq(ev, gp) > 30.0f * 30.0f) {
                invokeVoid(N_SET_ENTITY_COORDS, g, ev.x + 1.0f, ev.y + 1.0f, ev.z, false, false, false, true);
            }
            invokeVoid(N_SET_PED_INTO_VEHICLE, g, g_escortCar, seat);
            if (seat == -1) g_escortDriver = g;
            break;
        }
    }

    // 5) Escort driver AI
    if (g_escortDriver == 0) {
        int drv = invoke<int>(N_GET_PED_IN_VEHICLE_SEAT, g_escortCar, -1);
        if (drv != 0 && isGuard(drv)) g_escortDriver = drv;
    }
    if (g_escortDriver != 0 && invoke<bool>(N_DOES_ENTITY_EXIST, g_escortDriver)) {
        if (now - g_lastEscortDrive > 2000) {
            g_lastEscortDrive = now;
            invokeVoid(N_TASK_VEHICLE_ESCORT, g_escortDriver, g_escortCar, playerVeh,
                -1, 22.0f, 786603, 15.0f, 0);
        }
    }

    // 6) Toggle CanLeaveVehicle based on who's in player's car (stay in + drive-by)
    for (int gi = 0; gi < g_guardCount; ++gi) {
        int g = g_guards[gi];
        if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
        bool inAny = invoke<bool>(N_IS_PED_IN_ANY_VEHICLE, g, false);
        if (inAny) {
            int gv = invoke<int>(N_GET_VEHICLE_PED_IS_IN, g, false);
            if (gv == playerVeh) invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, g, 3, false);
            else invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, g, 3, true);
        } else {
            invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, g, 3, true);
        }
    }
}

static void HandleFollowAndVehicles(int player, int now) {
    bool inVeh = invoke<bool>(N_IS_PED_IN_ANY_VEHICLE, player, false);
    int playerVeh = inVeh ? invoke<int>(N_GET_VEHICLE_PED_IS_IN, player, false) : 0;

    if (inVeh && playerVeh != 0 && invoke<bool>(N_DOES_ENTITY_EXIST, playerVeh)) {
        if (now - g_lastSeat > 700) {
            g_lastSeat = now;
            SeatGuardsIntoVehicles(player, playerVeh, now);
        }

        if (now - g_lastEscortCheck > 1000) {
            g_lastEscortCheck = now;
            if (g_escortCar != 0 && invoke<bool>(N_DOES_ENTITY_EXIST, g_escortCar) &&
                g_escortCar != playerVeh) {
                Vector3 pv = invoke<Vector3>(N_GET_ENTITY_COORDS, playerVeh, true);
                Vector3 ev = invoke<Vector3>(N_GET_ENTITY_COORDS, g_escortCar, true);
                if (distSq(pv, ev) > 150.0f * 150.0f) {
                    float heading = invoke<float>(N_GET_ENTITY_HEADING, playerVeh);
                    float rad = heading * 0.0174532925f;
                    float fx = -sinf(rad), fy = cosf(rad);
                    invokeVoid(N_SET_ENTITY_COORDS, g_escortCar,
                        pv.x - fx * 12.0f, pv.y - fy * 12.0f, pv.z + 0.3f,
                        false, false, false, true);
                    invokeVoid(N_SET_ENTITY_HEADING, g_escortCar, heading);
                    invokeVoid(N_SET_VEHICLE_ON_GROUND_PROPERLY, g_escortCar, 5.0f);
                }
            }
        }
    } else {
        g_escortCar = 0;
        g_escortDriver = 0;

        if (now - g_lastTask > 600) {
            g_lastTask = now;
            Vector3 ppos = invoke<Vector3>(N_GET_ENTITY_COORDS, player, true);

            for (int i = 0; i < g_guardCount; ++i) {
                int g = g_guards[i];
                if (g == 0 || !invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
                if (invoke<bool>(N_IS_PED_DEAD_OR_DYING, g, true)) continue;

                invokeVoid(N_SET_PED_COMBAT_ATTRIBUTES, g, 3, true);

                if (invoke<bool>(N_IS_PED_IN_ANY_VEHICLE, g, false)) {
                    int v = invoke<int>(N_GET_VEHICLE_PED_IS_IN, g, false);
                    if (v != 0) invokeVoid(N_TASK_LEAVE_VEHICLE, g, v, 0);
                    continue;
                }

                if (g_guardCombatUntil[i] > now) continue;
                if (invoke<bool>(N_IS_PED_IN_COMBAT, g, 0)) continue;

                Vector3 gpos = invoke<Vector3>(N_GET_ENTITY_COORDS, g, true);
                if (distSq(gpos, ppos) > 100.0f * 100.0f) {
                    invokeVoid(N_SET_ENTITY_COORDS, g,
                        ppos.x + GUARD_OFFSETS[i][0],
                        ppos.y + GUARD_OFFSETS[i][1],
                        ppos.z, false, false, false, true);
                }
                invokeVoid(N_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, g, player,
                    GUARD_OFFSETS[i][0], GUARD_OFFSETS[i][1], 0.0f, 1.0f, -1, 1.0f, false);
            }
        }
    }
}

static void MaintainGuards() {
    for (int i = 0; i < g_guardCount; ) {
        int g = g_guards[i];
        bool exists = (g != 0) && invoke<bool>(N_DOES_ENTITY_EXIST, g);
        bool dead = exists && invoke<bool>(N_IS_PED_DEAD_OR_DYING, g, true);
        if (!exists || dead) {
            RemoveGuardAt(i);
            continue;
        }
        invokeVoid(N_SET_ENTITY_INVINCIBLE, g, true);
        ++i;
    }
}

static void DrawText(const char* text, float x, float y, float scale, int r, int g, int b, int a, bool center, bool shadow) {
    invokeVoid(N_SET_TEXT_FONT, 4);
    invokeVoid(N_SET_TEXT_SCALE, scale, scale);
    invokeVoid(N_SET_TEXT_COLOUR, r, g, b, a);
    invokeVoid(N_SET_TEXT_CENTRE, center);
    if (shadow) invokeVoid(N_SET_TEXT_DROP_SHADOW);
    invokeVoid(N_BEGIN_TEXT_COMMAND_DISPLAY_TEXT, "STRING");
    invokeVoid(N_ADD_TEXT_COMPONENT_STRING, text);
    invokeVoid(N_END_TEXT_COMMAND_DISPLAY_TEXT, x, y);
}

static const int MENU_ITEMS = 4;
static const char* MENU_LABELS[MENU_ITEMS] = {
    "Spawn 8 Bodyguards",
    "Clear All",
    "Rally Guards",
    "Close Menu"
};

static void DrawUI() {
    float hy = 0.25f;
    invokeVoid(N_DRAW_RECT, 0.04f, hy + 0.015f, 0.02f, 0.03f, 0, 255, 120, 255, 0);

    char status[64];
    int idx = 0;
    status[idx++] = 'G'; status[idx++] = ':';
    status[idx++] = (char)('0' + (g_guardCount % 10));
    status[idx++] = '/'; status[idx++] = '8';
    status[idx++] = ' '; status[idx++] = 'v'; status[idx++] = '3'; status[idx++] = '1';
    status[idx++] = ' '; status[idx++] = '[';
    status[idx++] = 'F'; status[idx++] = '5'; status[idx++] = '/';
    status[idx++] = 'Y'; status[idx++] = ']';
    status[idx] = 0;

    DrawText(status, 0.065f, hy, 0.32f, 180, 255, 180, 255, false, true);

    if (!g_menuOpen) return;

    float cx = 0.50f;
    float top = 0.30f;
    float rowH = 0.048f;
    float boxH = 0.075f + MENU_ITEMS * rowH;

    invokeVoid(N_DRAW_RECT, cx, top + boxH / 2.0f, 0.38f, boxH, 0, 0, 0, 210, 0);
    invokeVoid(N_DRAW_RECT, cx, top, 0.38f, 0.048f, 25, 95, 180, 240, 0);
    DrawText("BODYGUARD SQUAD", cx, top - 0.014f, 0.34f, 255, 255, 255, 255, true, true);

    float itemStartY = top + 0.052f;
    for (int i = 0; i < MENU_ITEMS; ++i) {
        float ry = itemStartY + i * rowH + 0.022f;
        if (i == g_menuIndex)
            invokeVoid(N_DRAW_RECT, cx, ry, 0.36f, rowH - 0.006f, 45, 115, 215, 230, 0);
        DrawText(MENU_LABELS[i], cx - 0.175f, itemStartY + i * rowH, 0.29f, 255, 255, 255, 255, false, true);
    }
    DrawText("F5/Y: Menu | D-Pad/Num: Move | OK/Enter: Select", cx, top + boxH - 0.012f, 0.23f, 220, 220, 220, 240, true, true);
}

static void ScriptMain() {
    while (true) {
        DrawUI();

        int now = invoke<int>(N_GET_GAME_TIMER);
        int player = invoke<int>(N_PLAYER_PED_ID);
        int playerIdx = invoke<int>(N_PLAYER_ID);

        bool playerValid = (player != 0 &&
                            invoke<bool>(N_DOES_ENTITY_EXIST, player) &&
                            !invoke<bool>(N_IS_PED_DEAD_OR_DYING, player, true));

        if (playerValid) {
            MaintainGuards();
            EngageEnemies(player, playerIdx, now);

            if (controlPressed(0, 45) || controlPressed(2, 45) ||
                controlPressed(0, 192) || controlPressed(2, 192)) {
                g_reqToggle = true;
            }

            if (g_reqToggle && now - g_lastToggle > 300) {
                g_reqToggle = false;
                g_lastToggle = now;
                g_menuOpen = !g_menuOpen;
                if (g_menuOpen) g_menuIndex = 0;
            }

            if (g_menuOpen && now - g_lastNav > 120) {
                bool select = padSelect();
                bool prev = padPrev();
                bool next = padNext();
                bool cancel = padCancel();
                if (select) { g_pendingAction = g_menuIndex + 1; g_lastNav = now; }
                else if (cancel) { g_menuOpen = false; g_lastNav = now; }
                else if (prev) { g_menuIndex = (g_menuIndex + MENU_ITEMS - 1) % MENU_ITEMS; g_lastNav = now; }
                else if (next) { g_menuIndex = (g_menuIndex + 1) % MENU_ITEMS; g_lastNav = now; }
            }

            g_reqUp = false; g_reqDown = false; g_reqLeft = false; g_reqRight = false;
            g_reqSelect = false; g_reqCancel = false;

            if (g_pendingAction != 0) {
                int act = g_pendingAction;
                g_pendingAction = 0;
                if (act == 1) {
                    SpawnAllGuards(player);
                    g_menuOpen = false;
                } else if (act == 2) {
                    ClearGuards();
                    g_menuOpen = false;
                } else if (act == 3) {
                    Vector3 ppos = invoke<Vector3>(N_GET_ENTITY_COORDS, player, true);
                    for (int i = 0; i < g_guardCount; ++i) {
                        int g = g_guards[i];
                        if (!invoke<bool>(N_DOES_ENTITY_EXIST, g)) continue;
                        invokeVoid(N_SET_ENTITY_COORDS, g,
                            ppos.x + GUARD_OFFSETS[i][0],
                            ppos.y + GUARD_OFFSETS[i][1],
                            ppos.z, false, false, false, true);
                        invokeVoid(N_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, g, player,
                            GUARD_OFFSETS[i][0], GUARD_OFFSETS[i][1], 0.0f, 1.0f, -1, 1.0f, false);
                    }
                    g_menuOpen = false;
                } else if (act == 4) {
                    g_menuOpen = false;
                }
            }

            HandleFollowAndVehicles(player, now);
        }

        scriptWait(0);
    }
}

BOOL APIENTRY DllMain(HMODULE hInstance, DWORD reason, LPVOID lpReserved) {
    (void)lpReserved;
    switch (reason) {
        case DLL_PROCESS_ATTACH:
            keyboardHandlerRegister(OnKeyboard);
            scriptRegister(hInstance, ScriptMain);
            break;
        case DLL_PROCESS_DETACH:
            keyboardHandlerUnregister(OnKeyboard);
            scriptUnregister(hInstance);
            break;
    }
    return TRUE;
}

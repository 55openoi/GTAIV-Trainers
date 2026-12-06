#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace gta4::internal {

struct TrainerConfig {
    // Self
    bool godMode = false;
    bool autoHeal = false;
    bool neverTired = false;
    bool neverWanted = false;
    int  wantedTarget = 0;
    bool lockWanted = false;
    bool noRagdoll = false;
    bool superJump = false;
    bool superRun = false;
    bool invisible = false;
    bool policeIgnore = false;
    bool everyoneIgnore = false;
    bool noClip = false;
    float noClipSpeed = 1.8f;
    bool antiHeadshot = false;
    bool noWindscreenFly = false;
    bool showHudOverlay = true;

    // Vehicle
    bool vehGodMode = false;
    bool vehAutoRepair = false;
    bool vehKeepClean = false;
    bool vehRainbow = false;
    bool vehBoostHotkey = false;
    float vehBoostSpeed = 65.0f;
    bool vehJumpHotkey = false;
    bool vehFly = false;
    bool vehNoDeform = false;
    bool vehNoTyreBurst = false;

    // Weapons
    bool infAmmo = false;
    bool noReload = false;
    bool fastReload = false;
    bool explosiveAmmo = false;
    bool fireAmmo = false;
    bool teleportGun = false;
    bool rapidFire = false;
    bool superDamage = false;
    bool zeroSpread = false;

    // World
    bool freezeTime = false;
    int  timeHour = 12;
    int  timeMinute = 0;
    bool lockWeather = false;
    int  weatherIndex = 0;
    float gameSpeed = 1.0f;
    float carDensity = 1.0f;
    float pedDensity = 1.0f;

    // Spawner
    bool spawnInVehicle = true;
    bool spawnVehGod = true;
    int  bodyguardWeaponId = 15; // M4

    // Fun & Chaos (Single-Player)
    bool riotMode = false;
    bool riotIgnorePlayer = true;
    bool hostilePeds = false;
    bool superPunch = false;
    bool forcefieldPush = false;
    bool vortexPull = false;
    bool vehicleCannon = false;
    bool meteorRain = false;
    bool zeroGravity = false;
    bool drunkMode = false;
    bool mobileRadio = false;
    bool ragdollHotkey = false;
    bool customFov = false;
    float cameraFov = 55.0f;

    // Settings
    int  themeIdx = 0;
    int  languageIdx = 0; // 0 = 简体中文, 1 = English
    bool keyboardNav = true;
};

struct LiveTelemetry {
    bool inGame = false;
    bool inVehicle = false;
    float posX = 0.0f, posY = 0.0f, posZ = 0.0f, heading = 0.0f;
    float health = 0.0f, maxHealth = 200.0f, armor = 0.0f;
    int32_t money = 0;
    int32_t wantedLevel = 0;
    float vehHealth = 0.0f, vehEngineHealth = 0.0f, vehSpeedKmh = 0.0f;
    bool hasWaypoint = false;
    float wpX = 0.0f, wpY = 0.0f, wpZ = 0.0f;
    uint32_t currentEpisode = 0; // 0=IV, 1=TLAD, 2=TBoGT
    uint32_t playerModelHash = 0;
    char statusToastZh[128] = "就绪 - 按 Insert 或 F4 开关菜单";
    char statusToastEn[128] = "Ready - Press Insert or F4 to toggle menu";

    const char* StatusToast(bool en) const { return en ? statusToastEn : statusToastZh; }
};

extern TrainerConfig g_Config;
extern LiveTelemetry g_Telemetry;

using CanPlayerFireFn     = uint8_t(__cdecl*)(int checkBoth);
using FireGunProcessPedFn = uint8_t(__thiscall*)(void* task, void* ped);
using FireGunTickFn       = uint8_t(__thiscall*)(void* task, void* ped);
extern CanPlayerFireFn     g_OrigCanPlayerFire;
extern FireGunProcessPedFn g_OrigFireGunProcessPed;
extern FireGunTickFn       g_OrigFireGunTick;
uint8_t __cdecl    HookedCanPlayerFire(int checkBoth);
uint8_t __thiscall HookedFireGunProcessPed(void* task, void* ped);
uint8_t __thiscall HookedFireGunTick(void* task, void* ped);

void PushScriptAction(std::function<void()> fn);
void QueueSpawnVehicle(uint32_t modelHash, const char* nameZh, const char* nameEn);
void QueueSpawnBodyguard(uint32_t modelHash, uint32_t weaponId);
void QueueChangePlayerModel(uint32_t modelHash, const char* labelZh, const char* labelEn);
void QueueTeleport(float x, float y, float z, bool useGroundZ, const char* labelZh, const char* labelEn = nullptr);
void QueueTeleportWaypoint();
void QueueGiveAllWeapons();
void QueueRemoveAllWeapons();
void QueueAddMoney(int32_t amount);
void QueueSetMoney(int32_t amount);
void QueueClearCheatedFlag();
void QueueFixAndCleanVehicle();
void QueueRandomVehicleColor();
void QueueExplodeNearbyVehicles();
void QueueLaunchNearbyVehicles();
void QueueRagdollNearbyPeds();
void QueueDisarmNearbyPeds();
void QueueExplodeNearbyHeads();
void QueueAirstrikeAim();
void QueueTeleportNearestPed();
void QueueClearAreaPeds();
void QueueSuicide();
void QueueRefillHealthArmor();
void QueueSetWanted(int level);
void QueueSetTime(int hour, int minute);
void QueueSetWeather(uint32_t weatherId);

void OnScriptTick();
void CleanupMemoryPatchesOnUnload();
void SetToast(const char* zh, const char* en = nullptr);

} // namespace gta4::internal

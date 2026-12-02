#pragma once
#include "external_mem.h"
#include "../shared/weapon_tuning.h"
#include <cstdint>
#include <string>
#include <vector>

namespace gta4::ext {

struct ExtConfig {
    // Self
    bool godMode = false;
    bool autoHeal = false;
    bool infiniteStamina = false;
    bool neverWanted = false;
    bool lockWanted = false;
    int  wantedStars = 0;
    bool noRagdoll = false;
    bool noWindscreenFly = false;
    bool antiHeadshot = false;
    bool noClip = false;
    float noClipSpeed = 1.6f;
    bool superRun = false;
    float superRunSpeed = 24.0f;

    // Vehicle
    bool vehGodMode = false;
    bool vehAutoRepair = false;
    bool vehKeepClean = false;
    bool vehNoDeform = false;
    bool vehNoTyreBurst = false;
    float vehBoostSpeed = 65.0f;

    // Weapons
    bool infAmmo = false;
    bool noReload = false;
    bool rapidFire = false;
    bool superDamage = false;
    bool zeroSpread = false;

    // World
    bool freezeTime = false;
    int  hour = 12;
    int  minute = 0;
    bool lockWeather = false;
    int  weatherIdx = 0;
    float gameSpeed = 1.0f;

    // UI / Hotkeys
    bool hotkeysEnabled = true;
    bool alwaysOnTop = false;
    int  themeIdx = 0;
    int  languageIdx = 0; // 0 = 简体中文, 1 = English
    float waypointSafeZ = 48.0f;
};

struct ExtTelemetry {
    bool attached = false;
    bool inGame = false;
    bool inVehicle = false;
    bool patternOk = false;
    DWORD pid = 0;
    uintptr_t baseAddr = 0;

    float posX = 0, posY = 0, posZ = 0;
    float health = 0, maxHealth = 200.0f, armor = 0;
    int32_t money = 0;
    int32_t wanted = 0;
    int32_t curWeaponId = 0;
    int32_t curClip = 0, curTotalAmmo = 0;

    float vehHealth = 0, vehEngineHealth = 0, vehSpeedKmh = 0;
    bool hasWaypoint = false;
    float wpX = 0, wpY = 0, wpZ = 0;

    int gameHour = 0, gameMinute = 0;
    char statusMsgZh[160] = "等待 GTAIV.exe 启动...";
    char statusMsgEn[160] = "Waiting for GTAIV.exe...";

    const char* StatusMsg(bool en) const { return en ? statusMsgEn : statusMsgZh; }
};

struct SavedTeleport {
    std::string name;
    float x, y, z;
};

class ExternalTrainer {
public:
    ExternalTrainer();
    void SetHostWindow(HWND hwnd) { m_HostHwnd = hwnd; }
    void Tick();
    void CleanupOnExit();

    void RefillHealthArmor();
    void SetWantedStars(int stars);
    void AddMoney(int32_t delta);
    void SetMoney(int32_t amount);
    void ClearCheatedFlag();
    void TeleportTo(float x, float y, float z, const char* labelZh, const char* labelEn = nullptr);
    void TeleportToWaypoint();
    void RescueSurface(float deltaZ);
    void RepairAndCleanVehicle();
    void BoostVehicle(float speed);
    void StopVehicle();
    void UnlockVehicleDoors();
    void ApplyTime(int h, int m);
    void ApplyWeather(uint32_t weatherId);
    void RestoreAllWeaponDefaults();

    void SaveBookmark(const std::string& name);
    void LoadBookmarks();
    void DeleteBookmark(size_t idx);

    ExtConfig config{};
    ExtTelemetry telemetry{};
    std::vector<SavedTeleport> bookmarks;

private:
    struct TpStabilize {
        bool active = false;
        Vec3 pos{};
        int holdTicks = 0;
        int fallShieldTicks = 0;
    };

    void SetStatus(const char* zh, const char* en);
    void ResetSessionState();
    void HandleHotkeys();
    bool FindWaypoint(Vec3& outPos) const;
    uintptr_t ResolveActiveCWeapon(uintptr_t pedPtr, int32_t& outSlot, uintptr_t& outSlotPtr) const;
    void SyncEntityMatrixAndCollider(uintptr_t targetEntity, uintptr_t collider, const Vec3& pos, const Vec3& vel) const;
    WeaponTuningOptions BuildWeaponOptions() const;
    void ApplyWeaponInfoTuning(int32_t wType);
    void UpdateWeaponMod(uintptr_t pedPtr);
    bool IsTargetGameFocused() const;
    bool IsHotkeyInputAllowed() const;

    ExternalMemory          m_Mem;
    HWND                    m_HostHwnd = nullptr;
    DWORD                   m_LastPid = 0;
    gta4::SavedWeaponDefaults m_WepCache[60]{};
    TpStabilize             m_TpStabilize{};
    bool                    m_PrevGodMode = false;
    bool                    m_PrevVehGod = false;
    bool                    m_PrevTimeScaleDirty = false;
    bool                    m_PrevAnyWeaponMod = false;
    uint32_t                m_WeaponSweepTick = 0;
    uint64_t                m_LastTickMs = 0;
    bool                    m_KeyState[256]{};
};

} // namespace gta4::ext

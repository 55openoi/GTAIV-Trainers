#pragma once
#include <windows.h>
#include <cstdint>
#include <type_traits>
#include "../shared/gta4_12059.h"

namespace gta4::internal {

class scrNativeCallContext {
protected:
    void*     m_pReturn = nullptr;
    uint32_t  m_nArgCount = 0;
    void*     m_pArgs = nullptr;
    uint32_t  m_nDataCount = 0;
    Vec3*     m_pOriginalData[4] = {};
    float     m_TemporaryData[4][4] = {};
};

class NativeContext : public scrNativeCallContext {
private:
    static constexpr int MaxNativeParams = 16;
    uint8_t m_TempStack[MaxNativeParams * 4] = {};

public:
    NativeContext() {
        m_pArgs = m_TempStack;
        m_pReturn = m_TempStack;
        m_nArgCount = 0;
        m_nDataCount = 0;
    }

    template <typename T>
    void Push(T value) {
        static_assert(sizeof(T) <= 4, "GTA IV native args must be <= 4 bytes");
        if (m_nArgCount >= MaxNativeParams) return;
        if constexpr (sizeof(T) < 4) {
            *reinterpret_cast<uint32_t*>(m_TempStack + 4 * m_nArgCount) = 0;
        }
        *reinterpret_cast<T*>(m_TempStack + 4 * m_nArgCount) = value;
        m_nArgCount++;
    }

    template <typename T>
    T GetResult() {
        while (m_nDataCount > 0) {
            m_nDataCount--;
            Vec3* orig = m_pOriginalData[m_nDataCount];
            if (orig) {
                orig->x = m_TemporaryData[m_nDataCount][0];
                orig->y = m_TemporaryData[m_nDataCount][1];
                orig->z = m_TemporaryData[m_nDataCount][2];
            }
        }
        return *reinterpret_cast<T*>(m_TempStack);
    }
};

struct GameGlobals {
    uintptr_t base = 0;
    uintptr_t findNativeAddress = 0;
    uintptr_t processScripts = 0;
    uintptr_t processLineOfSight = 0;
    uintptr_t* currentThreadPtr = nullptr;
    uintptr_t* playersArray = nullptr;
    int32_t* playerInFocus = nullptr;
    void** d3dDevicePtr = nullptr;
    HWND* hwndPtr = nullptr;
    bool* userPause = nullptr;
    bool* scriptPause = nullptr;
    float* timeScale = nullptr;
    uint32_t* maxWantedLevel = nullptr;
    uint32_t* nMaxWantedLevel = nullptr;
    uint32_t* clockHours = nullptr;
    uint32_t* clockMinutes = nullptr;
    uint32_t* clockSeconds = nullptr;
    uint32_t* forcedWeather = nullptr;
    uint8_t* hasPlayerCheated = nullptr;
    uint8_t* weaponInfoArray = nullptr;
    void*** radarTrace = nullptr;
    uintptr_t poolGetHandle = 0;
    uintptr_t canPlayerFire = 0;
    uintptr_t canPlayerFireTrigger = 0;
    uintptr_t fireGunProcessPed = 0;
    uintptr_t fireGunTick = 0;
    uintptr_t fireGunDoFire = 0;
    uintptr_t pedGetPad = 0;
    uintptr_t weaponFire = 0;
    uintptr_t weaponGetMuzzlePos = 0;
    uintptr_t* pedPoolPtr = nullptr;
    uintptr_t* vehiclePoolPtr = nullptr;
};

struct RawPool {
    uint8_t* objects;
    uint8_t* flags;
    uint32_t maxCount;
    uint32_t entrySize;
};

extern GameGlobals g_Globals;

bool InitGlobals();
void* GetNativeHandler(uint32_t hash);
uintptr_t GetLocalPlayerInfo();
uintptr_t GetLocalPlayerPed();
uintptr_t GetLocalPlayerVehicle();
bool GetCameraBasis(Vec3& outPos, Vec3& outFwd);
bool RaycastFromCamera(float maxDist, Vec3& outHit, float minStartDist = 1.5f);

template <typename Callback>
inline void ForEachPoolEntry(uintptr_t* poolPtrAddr, Callback&& fn) {
    if (!poolPtrAddr || !g_Globals.poolGetHandle) return;
    uintptr_t poolRaw = *poolPtrAddr;
    if (!poolRaw) return;
    auto* pool = reinterpret_cast<const RawPool*>(poolRaw);
    if (!pool->objects || !pool->flags || pool->maxCount == 0 || pool->entrySize == 0) return;
    using GetHandleFn = int32_t(__thiscall*)(void*, void*);
    auto getHandle = reinterpret_cast<GetHandleFn>(g_Globals.poolGetHandle);
    for (uint32_t i = 0; i < pool->maxCount; ++i) {
        if ((pool->flags[i] & 0x80u) != 0u) continue;
        void* obj = pool->objects + static_cast<size_t>(i) * pool->entrySize;
        int32_t handle = getHandle(reinterpret_cast<void*>(poolRaw), obj);
        if (handle != 0) {
            fn(handle, reinterpret_cast<uintptr_t>(obj));
        }
    }
}

template <typename R, uint32_t Hash, typename... Args>
R InvokeNative(Args... args) {
    using NativeFn = void(__cdecl*)(NativeContext*);
    auto fn = reinterpret_cast<NativeFn>(GetNativeHandler(Hash));
    NativeContext ctx;
    (ctx.Push(args), ...);
    if (fn) {
        fn(&ctx);
    }
    if constexpr (!std::is_void_v<R>) {
        if (!fn) return R{};
        return ctx.GetResult<R>();
    }
}

namespace natives {
    inline uint32_t GetPlayerId() { return InvokeNative<uint32_t, 0x62E319C6>(); }
    inline void GetPlayerChar(uint32_t playerId, int32_t* pPed) { InvokeNative<void, 0x511454A9>(playerId, pPed); }
    inline void SetCharInvincible(int32_t ped, bool enable) { InvokeNative<void, 0x2A58578B>(ped, enable ? 1 : 0); }
    inline void SetCharHealth(int32_t ped, uint32_t health) { InvokeNative<void, 0x575E2880>(ped, health); }
    inline void AddArmourToChar(int32_t ped, uint32_t amount) { InvokeNative<void, 0x1C623537>(ped, amount); }
    inline void GetCharArmour(int32_t ped, uint32_t* outArmour) { InvokeNative<void, 0x3C756E54>(ped, outArmour); }
    inline void SetCharProofs(int32_t ped, bool bullet, bool fire, bool explosion, bool collision, bool melee) {
        InvokeNative<void, 0x76F25B4B>(ped, bullet ? 1 : 0, fire ? 1 : 0, explosion ? 1 : 0, collision ? 1 : 0, melee ? 1 : 0);
    }
    inline void SetCharSuffersCriticalHits(int32_t ped, bool enable) { InvokeNative<void, 0x154E450E>(ped, enable ? 1 : 0); }
    inline void SetPlayerNeverGetsTired(uint32_t playerId, bool enable) { InvokeNative<void, 0xDDC19F4>(playerId, enable ? 1 : 0); }
    inline void SetPlayerFastReload(uint32_t playerId, bool enable) { InvokeNative<void, 0x29B53DFF>(playerId, enable ? 1 : 0); }
    inline void SetCharCanBeKnockedOffBike(int32_t ped, bool enable) { InvokeNative<void, 0x30C54CD2>(ped, enable ? 1 : 0); }
    inline void UnlockRagdoll(int32_t ped, bool enable) { InvokeNative<void, 0x2F2F51E9>(ped, enable ? 1 : 0); }
    inline void SetCharVisible(int32_t ped, bool enable) { InvokeNative<void, 0x4CF0105>(ped, enable ? 1 : 0); }
    inline void SetPoliceIgnorePlayer(uint32_t playerId, bool enable) { InvokeNative<void, 0x619D51D3>(playerId, enable ? 1 : 0); }
    inline void SetEveryoneIgnorePlayer(uint32_t playerId, bool enable) { InvokeNative<void, 0x59901B9>(playerId, enable ? 1 : 0); }
    inline void AlterWantedLevel(uint32_t playerId, uint32_t level) { InvokeNative<void, 0x60C80EC9>(playerId, level); }
    inline void ClearWantedLevel(uint32_t playerId) { InvokeNative<void, 0x205622AC>(playerId); }
    inline void SetMaxWantedLevel(uint32_t level) { InvokeNative<void, 0x5D622498>(level); }
    inline void AddScore(uint32_t playerId, int32_t amount) { InvokeNative<void, 0x537379A8>(playerId, amount); }
    inline void StoreScore(uint32_t playerId, uint32_t* outScore) { InvokeNative<void, 0x1E203014>(playerId, outScore); }

    inline void GetCharCoordinates(int32_t ped, float* x, float* y, float* z) { InvokeNative<void, 0x2B5C06E6>(ped, x, y, z); }
    inline void SetCharCoordinates(int32_t ped, float x, float y, float z) { InvokeNative<void, 0x689D0F5F>(ped, x, y, z); }
    inline void SetCharCoordinatesNoOffset(int32_t ped, float x, float y, float z) { InvokeNative<void, 0x57C758F0>(ped, x, y, z); }
    inline void FreezeCharPosition(int32_t ped, bool frozen) { InvokeNative<void, 0x20266A86>(ped, frozen ? 1 : 0); }
    inline void GetCharHeading(int32_t ped, float* outH) { InvokeNative<void, 0x57A3AC7>(ped, outH); }
    inline void SetCharHeading(int32_t ped, float h) { InvokeNative<void, 0x46B5523B>(ped, h); }
    inline void GetOffsetFromCharInWorldCoords(int32_t ped, float ox, float oy, float oz, float* x, float* y, float* z) {
        InvokeNative<void, 0x737F24F9>(ped, ox, oy, oz, x, y, z);
    }

    inline bool IsCharInAnyCar(int32_t ped) { return InvokeNative<bool, 0x71184DA3>(ped) != 0; }
    inline void GetCarCharIsUsing(int32_t ped, int32_t* outVeh) { InvokeNative<void, 0x1B067237>(ped, outVeh); }
    inline void SetCarCoordinates(int32_t veh, float x, float y, float z) { InvokeNative<void, 0x567B6C56>(veh, x, y, z); }
    inline void FreezeCarPosition(int32_t veh, bool frozen) { InvokeNative<void, 0x295C4C52>(veh, frozen ? 1 : 0); }
    inline void FixCar(int32_t veh) { InvokeNative<void, 0x3D562F78>(veh); }
    inline void SetCarCanBeDamaged(int32_t veh, bool val) { InvokeNative<void, 0x394E733E>(veh, val ? 1 : 0); }
    inline void SetCarProofs(int32_t veh, bool bullet, bool fire, bool explosion, bool collision, bool melee) {
        InvokeNative<void, 0x137C35BA>(veh, bullet ? 1 : 0, fire ? 1 : 0, explosion ? 1 : 0, collision ? 1 : 0, melee ? 1 : 0);
    }
    inline void SetCarVisible(int32_t veh, bool val) { InvokeNative<void, 0x2D13D06>(veh, val ? 1 : 0); }
    inline void SetVehicleDirtLevel(int32_t veh, float lvl) { InvokeNative<void, 0x2A57428>(veh, lvl); }
    inline void ChangeCarColour(int32_t veh, int32_t c1, int32_t c2) { InvokeNative<void, 0x6441EAF>(veh, c1, c2); }
    inline void SetCarForwardSpeed(int32_t veh, float spd) { InvokeNative<void, 0x65BB0060>(veh, spd); }
    inline void ApplyForceToCar(int32_t veh, uint32_t flags, float x, float y, float z, float sx, float sy, float sz) {
        InvokeNative<void, 0x434611A3>(veh, flags, x, y, z, sx, sy, sz, 0u, 1u, 1u, 1u);
    }
    inline void ExplodeCar(int32_t veh) { InvokeNative<void, 0x505518A2>(veh, 1, 0); }
    inline void OpenCarDoor(int32_t veh, int32_t door) { InvokeNative<void, 0x1E352CEF>(veh, door); }
    inline void SetCarEngineOn(int32_t veh, bool on, bool instant) { InvokeNative<void, 0xCAA42D0>(veh, on ? 1 : 0, instant ? 1 : 0); }

    inline bool IsModelInCdimage(uint32_t model) { return InvokeNative<bool, 0x771C2838>(model) != 0; }
    inline bool IsThisModelAVehicle(uint32_t model) { return InvokeNative<bool, 0x62BC0AEE>(model) != 0; }
    inline bool IsThisModelAPed(uint32_t model) { return InvokeNative<bool, 0x0E2438E5>(model) != 0; }
    inline uint32_t GetCurrentEpisode() { return InvokeNative<uint32_t, 0x7D7619D2>(); }
    inline void RequestModel(uint32_t model) { InvokeNative<void, 0x502B5185>(model); }
    inline bool HasModelLoaded(uint32_t model) { return InvokeNative<bool, 0x4E61480A>(model) != 0; }
    inline void MarkModelAsNoLongerNeeded(uint32_t model) { InvokeNative<void, 0xFA0E33>(model); }
    inline void ChangePlayerModel(uint32_t playerId, uint32_t model) { InvokeNative<void, 0x232F1A85>(playerId, model); }
    inline void SetCharDefaultComponentVariation(int32_t ped) { InvokeNative<void, 0x4FB30DB6>(ped); }
    inline void GetCharModel(int32_t ped, uint32_t* outModel) { InvokeNative<void, 0x0A3D60CE>(ped, outModel); }
    inline void CreateCar(uint32_t model, float x, float y, float z, int32_t* outVeh) { InvokeNative<void, 0x2F1D6843>(model, x, y, z, outVeh, 1); }
    inline void TaskWarpCharIntoCarAsDriver(int32_t ped, int32_t veh) { InvokeNative<void, 0x6F363A21>(ped, veh); }
    inline void MarkCarAsNoLongerNeeded(int32_t* veh) { InvokeNative<void, 0x20C76FD1>(veh); }
    inline void DeleteCar(int32_t* veh) { InvokeNative<void, 0x7F71342D>(veh); }
    inline void DeleteChar(int32_t* ped) { InvokeNative<void, 0xE3B49BF>(ped); }
    inline int32_t GetClosestCar(float x, float y, float z, float radius, bool unknownFalse, uint32_t flags) {
        return InvokeNative<int32_t, 0x2CB303F8>(x, y, z, radius, unknownFalse ? 1 : 0, flags);
    }
    inline bool GetClosestChar(float x, float y, float z, float radius, bool p4, bool p5, int32_t* outPed) {
        return InvokeNative<bool, 0x0F4B0239>(x, y, z, radius, p4 ? 1 : 0, p5 ? 1 : 0, outPed) != 0;
    }

    inline void CreateChar(int32_t relGroup, uint32_t model, float x, float y, float z, int32_t* outPed) {
        InvokeNative<void, 0x4A673763>(relGroup, model, x, y, z, outPed, 1);
    }
    inline void CreateGroup(bool unused, int32_t* outGrp) { InvokeNative<void, 0x78300C0C>(unused ? 1 : 0, outGrp, 1); }
    inline void SetGroupLeader(int32_t grp, int32_t ped) { InvokeNative<void, 0x4C85E23>(grp, ped); }
    inline void SetGroupMember(int32_t grp, int32_t ped) { InvokeNative<void, 0x5E0F611E>(grp, ped); }
    inline void SetRelationship(uint32_t level, uint32_t group1, uint32_t group2) { InvokeNative<void, 0x03D916E4>(level, group1, group2); }
    inline void SetCharRelationship(int32_t ped, uint32_t level, uint32_t group) { InvokeNative<void, 0x6D9538E1>(ped, level, group); }
    inline void SetCharRelationshipGroup(int32_t ped, uint32_t group) { InvokeNative<void, 0x61822A3C>(ped, group); }
    inline void TaskCombat(int32_t ped, int32_t targetPed) { InvokeNative<void, 0x1F157FD3>(ped, targetPed); }
    inline void TaskCombatHatedTargetsInArea(int32_t ped, float x, float y, float z, float radius) {
        InvokeNative<void, 0x06B840F1>(ped, x, y, z, radius);
    }
    inline void ClearCharTasks(int32_t ped) { InvokeNative<void, 0x4AB470F3>(ped); }
    inline void ClearCharTasksImmediately(int32_t ped) { InvokeNative<void, 0x3C116620>(ped); }
    inline void LoadCharDecisionMaker(uint32_t dmType, int32_t* outDm) { InvokeNative<void, 0x7F7B4FC5>(dmType, outDm); }
    inline void SetCharDecisionMaker(int32_t ped, int32_t dmHandle) { InvokeNative<void, 0x01F8116C>(ped, dmHandle); }
    inline void SetCharKeepTask(int32_t ped, bool keep) { InvokeNative<void, 0x264009D3>(ped, keep ? 1 : 0); }
    inline void SetBlockingOfNonTemporaryEvents(int32_t ped, bool block) { InvokeNative<void, 0x76247429>(ped, block ? 1 : 0); }
    inline void SetSenseRange(int32_t ped, float range) { InvokeNative<void, 0x44D56F66>(ped, range); }
    inline void TaskCombatHatedTargetsAroundChar(int32_t ped, float radius) { InvokeNative<void, 0x127669D3>(ped, radius); }
    inline void TaskLeaveAnyVehicle(int32_t ped) { InvokeNative<void, 0x29103E08>(ped); }
    inline bool IsCharInCombat(int32_t ped) { return InvokeNative<bool, 0x064621F1>(ped) != 0; }

    inline void GiveWeaponToChar(int32_t ped, uint32_t weapon, uint32_t ammo, bool equip) { InvokeNative<void, 0x3E90416>(ped, weapon, ammo, equip ? 1 : 0); }
    inline void RemoveAllCharWeapons(int32_t ped) { InvokeNative<void, 0x6BA520F0>(ped); }
    inline void SetCharAmmo(int32_t ped, uint32_t weapon, uint32_t ammo) { InvokeNative<void, 0x437D247E>(ped, weapon, ammo); }
    inline bool GetCurrentCharWeapon(int32_t ped, uint32_t* outWep) { return InvokeNative<bool, 0x5AB8289F>(ped, outWep) != 0; }
    inline void SetCurrentCharWeapon(int32_t ped, uint32_t weapon, bool equipNow) { InvokeNative<void, 0x6CF44DD6>(ped, weapon, equipNow ? 1 : 0); }
    inline bool HasCharGotWeapon(int32_t ped, uint32_t weapon) { return InvokeNative<bool, 0x11F759DE>(ped, weapon) != 0; }
    inline void GetAmmoInCharWeapon(int32_t ped, uint32_t weapon, uint32_t* outAmmo) { InvokeNative<void, 0x23E140A9>(ped, weapon, outAmmo); }
    inline void GetCharWeaponInSlot(int32_t ped, uint32_t slot, uint32_t* outWep, uint32_t* outAmmo, uint32_t* outModel) {
        InvokeNative<void, 0x74EC7580>(ped, slot, outWep, outAmmo, outModel);
    }
    inline bool IsCharShooting(int32_t ped) { return InvokeNative<bool, 0x324D1594>(ped) != 0; }

    inline int32_t GetFirstBlipInfoId(uint32_t sprite) { return InvokeNative<int32_t, 0x3BD729E9>(sprite); }
    inline bool DoesBlipExist(int32_t blip) { return InvokeNative<bool, 0x590A6FF4>(blip) != 0; }
    inline void GetBlipCoords(int32_t blip, Vec3* outPos) { InvokeNative<void, 0x4C1E75DB>(blip, outPos); }
    inline void RequestCollisionAtPosn(float x, float y, float z) { InvokeNative<void, 0x12ED0BC9>(x, y, z); }
    inline void LoadScene(float x, float y, float z) { InvokeNative<void, 0x39F62BFB>(x, y, z); }
    inline bool GetGroundZFor3dCoord(float x, float y, float z, float* outZ) { return InvokeNative<bool, 0x6D902EE3>(x, y, z, outZ) != 0; }

    inline void SetTimeOfDay(uint32_t h, uint32_t m) { InvokeNative<void, 0x52100540>(h, m); }
    inline void ForceWeatherNow(uint32_t w) { InvokeNative<void, 0x63737D31>(w); }
    inline void SetCarDensityMultiplier(float m) { InvokeNative<void, 0xAA73A12>(m); }
    inline void SetPedDensityMultiplier(float m) { InvokeNative<void, 0x540F2DF7>(m); }
    inline void AddExplosion(float x, float y, float z, int32_t type, float radius, bool sound, bool noVis, float shake) {
        InvokeNative<void, 0x32DA5E3A>(x, y, z, type, radius, sound ? 1 : 0, noVis ? 1 : 0, shake);
    }
    inline void SetCharVelocity(int32_t ped, float vx, float vy, float vz) { InvokeNative<void, 0x7C76803>(ped, vx, vy, vz); }
    inline bool SwitchPedToRagdoll(int32_t ped, int32_t t1, int32_t t2, int32_t mode) {
        return InvokeNative<bool, 0x1A0F56C5>(ped, t1, t2, mode, 1, 1, 0) != 0;
    }
    inline void SetCharDruggedUp(int32_t ped, bool on) { InvokeNative<void, 0x458C333D>(ped, on ? 1 : 0); }
    inline void ExplodeCharHead(int32_t ped) { InvokeNative<void, 0x4A802E89>(ped); }
    inline void SetTimeScale(float scale) { InvokeNative<void, 0x24D467CC>(scale); }
    inline void SetMobileRadioEnabled(bool on) { InvokeNative<void, 0x688557E4>(on ? 1 : 0); }
    inline void SetGravityOff(bool off) { InvokeNative<void, 0x3CDA1A07>(off ? 1 : 0); }
    inline void GetGameCam(int32_t* outCam) { InvokeNative<void, 0xB2A2801>(outCam); }
    inline void GetCamPos(int32_t cam, float* x, float* y, float* z) { InvokeNative<void, 0x60C22E93>(cam, x, y, z); }
    inline void GetCamRot(int32_t cam, float* rx, float* ry, float* rz) { InvokeNative<void, 0x51A06698>(cam, rx, ry, rz); }
    inline void SetCamFov(int32_t cam, float fov) { InvokeNative<void, 0x55D470C2>(cam, fov); }
}

} // namespace gta4::internal

#include "native_invoker.h"
#include "../shared/win32_pattern.h"
#include <windows.h>
#include <cmath>
#include <mutex>
#include <unordered_map>

namespace gta4::internal {

GameGlobals g_Globals{};

namespace {
std::mutex g_NativeCacheMutex;
std::unordered_map<uint32_t, void*> g_NativeCache;
uintptr_t g_ScanLimit = 0;

uintptr_t ScanModule(const char* sig, size_t maxRange, size_t nth = 0) {
    if (!g_Globals.base) return 0;
    size_t off = FindPatternNthInBuffer(reinterpret_cast<const uint8_t*>(g_Globals.base), maxRange, sig, nth);
    if (off == static_cast<size_t>(-1)) return 0;
    return g_Globals.base + off;
}

template <typename T>
T ReadPtrFromInstr(uintptr_t addr, size_t dispOffset) {
    if (!addr) return nullptr;
    return *reinterpret_cast<T*>(addr + dispOffset);
}

struct alignas(4) tLineOfSightResults {
    void*    m_pInst = nullptr;     // 0x00
    uint8_t  pad0[0x0C] = {};       // 0x04-0x10
    Vec3     m_vEndPosition = {};   // 0x10-0x1C
    uint8_t  pad1[0x38] = {};       // 0x1C-0x54
};
static_assert(sizeof(tLineOfSightResults) == 0x54, "tLineOfSightResults size mismatch");
} // namespace

bool InitGlobals() {
    HMODULE mod = GetModuleHandleW(nullptr);
    if (!mod) return false;
    g_Globals.base = reinterpret_cast<uintptr_t>(mod);

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(g_Globals.base);
    auto* nt  = reinterpret_cast<IMAGE_NT_HEADERS*>(g_Globals.base + dos->e_lfanew);
    g_ScanLimit = std::min<size_t>(nt->OptionalHeader.SizeOfImage, 0x00B00000);

    // Resolve via verified plaintext AOBs, falling back to verified 1.2.0.59 RVAs
    // Note: GTAIV.exe has two identical lookup functions; the 2nd match (nth=1) is FindNativeAddress.
    uintptr_t pFindNative = ScanModule(sig_12059::FindNativeAddress, g_ScanLimit, 1);
    g_Globals.findNativeAddress = pFindNative ? pFindNative : (g_Globals.base + rva_12059::FindNativeAddress);

    uintptr_t pScriptsProc = ScanModule(sig_12059::CTheScripts_Process, g_ScanLimit);
    g_Globals.processScripts = pScriptsProc ? pScriptsProc : (g_Globals.base + rva_12059::CTheScripts_Process);

    uintptr_t pFindPed = ScanModule(sig_12059::FindPlayerPed, g_ScanLimit);
    if (pFindPed) {
        g_Globals.playerInFocus = ReadPtrFromInstr<int32_t*>(pFindPed, 1);
        g_Globals.playersArray  = ReadPtrFromInstr<uintptr_t*>(pFindPed, 13);
    } else {
        g_Globals.playerInFocus = reinterpret_cast<int32_t*>(g_Globals.base + rva_12059::CWorld_PlayerInFocus);
        g_Globals.playersArray  = reinterpret_cast<uintptr_t*>(g_Globals.base + rva_12059::CWorld_Players);
    }

    uintptr_t pD3D = ScanModule(sig_12059::Direct3DDevice, g_ScanLimit);
    g_Globals.d3dDevicePtr = pD3D
        ? ReadPtrFromInstr<void**>(pD3D, 2)
        : reinterpret_cast<void**>(g_Globals.base + rva_12059::rage_g_pDirect3DDevice);
    g_Globals.hwndPtr = reinterpret_cast<HWND*>(g_Globals.base + rva_12059::rage_g_pHWND);

    uintptr_t pPause = ScanModule(sig_12059::UserPauseRef, g_ScanLimit);
    if (pPause) {
        g_Globals.userPause   = ReadPtrFromInstr<bool*>(pPause, 7);
        g_Globals.scriptPause = ReadPtrFromInstr<bool*>(pPause, 13);
    } else {
        g_Globals.userPause   = reinterpret_cast<bool*>(g_Globals.base + rva_12059::CTimer_ms_bUserPause);
        g_Globals.scriptPause = reinterpret_cast<bool*>(g_Globals.base + rva_12059::CTimer_ms_bScriptPause);
    }

    uintptr_t pTimeScale = ScanModule(sig_12059::TimeScaleRef, g_ScanLimit);
    g_Globals.timeScale = pTimeScale
        ? ReadPtrFromInstr<float*>(pTimeScale, 3)
        : reinterpret_cast<float*>(g_Globals.base + rva_12059::CTimer_ms_fTimeScale);

    uintptr_t pWanted = ScanModule(sig_12059::MaxWantedRef, g_ScanLimit);
    g_Globals.maxWantedLevel = pWanted
        ? ReadPtrFromInstr<uint32_t*>(pWanted, 2)
        : reinterpret_cast<uint32_t*>(g_Globals.base + rva_12059::CWanted_MaxWantedLevel);
    g_Globals.nMaxWantedLevel = reinterpret_cast<uint32_t*>(g_Globals.base + rva_12059::CWanted_nMaxWantedLevel);

    g_Globals.clockHours   = reinterpret_cast<uint32_t*>(g_Globals.base + rva_12059::CClock_Hours);
    g_Globals.clockMinutes = reinterpret_cast<uint32_t*>(g_Globals.base + rva_12059::CClock_Minutes);
    g_Globals.clockSeconds = reinterpret_cast<uint32_t*>(g_Globals.base + rva_12059::CClock_Seconds);

    uintptr_t pWeather = ScanModule(sig_12059::ForceWeatherNow, g_ScanLimit);
    g_Globals.forcedWeather = pWeather
        ? ReadPtrFromInstr<uint32_t*>(pWeather, 11)
        : reinterpret_cast<uint32_t*>(g_Globals.base + rva_12059::CWeather_ForcedType);

    uintptr_t pRadar = ScanModule(sig_12059::RadarTraceRef, g_ScanLimit);
    g_Globals.radarTrace = pRadar
        ? ReadPtrFromInstr<void***>(pRadar, 3)
        : reinterpret_cast<void***>(g_Globals.base + rva_12059::CRadar_RadarTrace);

    uintptr_t pWepInfo = ScanModule(sig_12059::WeaponInfoRef, g_ScanLimit);
    g_Globals.weaponInfoArray = pWepInfo
        ? ReadPtrFromInstr<uint8_t*>(pWepInfo, 12)
        : reinterpret_cast<uint8_t*>(g_Globals.base + rva_12059::CWeaponInfo_Array);

    uintptr_t pPedPool = ScanModule(sig_12059::CPedPoolRef, g_ScanLimit);
    g_Globals.pedPoolPtr = pPedPool
        ? ReadPtrFromInstr<uintptr_t*>(pPedPool, 2)
        : reinterpret_cast<uintptr_t*>(g_Globals.base + rva_12059::CPedPool);

    uintptr_t pVehPool = ScanModule(sig_12059::CVehPoolRef, g_ScanLimit);
    g_Globals.vehiclePoolPtr = pVehPool
        ? ReadPtrFromInstr<uintptr_t*>(pVehPool, 2)
        : reinterpret_cast<uintptr_t*>(g_Globals.base + rva_12059::CVehiclePool);

    uintptr_t pCanFire = ScanModule(sig_12059::CanPlayerFire, g_ScanLimit);
    g_Globals.canPlayerFire = pCanFire ? pCanFire : (g_Globals.base + rva_12059::CanPlayerFire);
    if (pCanFire) {
        int32_t disp = *reinterpret_cast<int32_t*>(pCanFire + 5);
        g_Globals.canPlayerFireTrigger = pCanFire + 9 + disp;
    } else {
        g_Globals.canPlayerFireTrigger = g_Globals.base + rva_12059::CanPlayerFireTrigger;
    }

    uintptr_t pFireProc = ScanModule(sig_12059::FireGunProcessPed, g_ScanLimit);
    g_Globals.fireGunProcessPed = pFireProc ? pFireProc : (g_Globals.base + rva_12059::CTaskSimpleFireGun_ProcessPed);

    uintptr_t pFireTick = ScanModule(sig_12059::FireGunTick, g_ScanLimit);
    g_Globals.fireGunTick = pFireTick ? pFireTick : (g_Globals.base + rva_12059::CTaskSimpleFireGun_Tick);

    uintptr_t pDoFire = ScanModule(sig_12059::FireGunDoFire, g_ScanLimit);
    g_Globals.fireGunDoFire = pDoFire ? pDoFire : (g_Globals.base + rva_12059::CTaskSimpleFireGun_DoFire);

    uintptr_t pPedGetPad = ScanModule(sig_12059::CPedGetPad, g_ScanLimit);
    g_Globals.pedGetPad = pPedGetPad ? pPedGetPad : (g_Globals.base + rva_12059::CPed_GetPad);

    uintptr_t pWepFire = ScanModule(sig_12059::CWeaponFire, g_ScanLimit);
    g_Globals.weaponFire = pWepFire ? pWepFire : (g_Globals.base + rva_12059::CWeapon_Fire);

    uintptr_t pMuzzlePos = ScanModule(sig_12059::CWeaponGetMuzzlePos, g_ScanLimit);
    g_Globals.weaponGetMuzzlePos = pMuzzlePos ? pMuzzlePos : (g_Globals.base + rva_12059::CWeapon_GetMuzzlePos);

    g_Globals.poolGetHandle      = g_Globals.base + rva_12059::CPool_GetHandle;
    g_Globals.currentThreadPtr   = reinterpret_cast<uintptr_t*>(g_Globals.base + rva_12059::CTheScripts_CurThread);
    g_Globals.hasPlayerCheated   = reinterpret_cast<uint8_t*>(g_Globals.base + rva_12059::CCheat_HasPlayerCheated);
    g_Globals.processLineOfSight = g_Globals.base + 0x00653770;
    return true;
}

void* GetNativeHandler(uint32_t hash) {
    if (!hash || !g_Globals.findNativeAddress) return nullptr;
    {
        std::lock_guard<std::mutex> lock(g_NativeCacheMutex);
        auto it = g_NativeCache.find(hash);
        if (it != g_NativeCache.end()) return it->second;
    }
    using FindFn = void* (__stdcall*)(uint32_t);
    auto finder = reinterpret_cast<FindFn>(g_Globals.findNativeAddress);
    void* fn = finder(hash);
    if (fn) {
        std::lock_guard<std::mutex> lock(g_NativeCacheMutex);
        g_NativeCache[hash] = fn;
    }
    return fn;
}

uintptr_t GetLocalPlayerInfo() {
    if (!g_Globals.playersArray || !g_Globals.playerInFocus) return 0;
    int32_t idx = *g_Globals.playerInFocus;
    if (idx < 0 || idx >= 32) return 0;
    return g_Globals.playersArray[idx];
}

uintptr_t GetLocalPlayerPed() {
    uintptr_t pi = GetLocalPlayerInfo();
    if (!pi) return 0;
    return *reinterpret_cast<uintptr_t*>(pi + off_12059::PlayerInfo_PlayerPed);
}

uintptr_t GetLocalPlayerVehicle() {
    uintptr_t ped = GetLocalPlayerPed();
    if (!ped) return 0;
    uint32_t f3 = *reinterpret_cast<uint32_t*>(ped + off_12059::Ped_Flags3);
    if ((f3 & 0x4u) == 0) return 0;
    return *reinterpret_cast<uintptr_t*>(ped + off_12059::Ped_Vehicle);
}

bool GetCameraBasis(Vec3& outPos, Vec3& outFwd) {
    int32_t cam = 0;
    natives::GetGameCam(&cam);
    if (!cam) return false;
    Vec3 camRot{};
    natives::GetCamPos(cam, &outPos.x, &outPos.y, &outPos.z);
    natives::GetCamRot(cam, &camRot.x, &camRot.y, &camRot.z);

    constexpr float kDeg2Rad = 0.017453292519943295f;
    float pitch = camRot.x * kDeg2Rad;
    float yaw   = camRot.z * kDeg2Rad;
    float cp = std::cos(pitch);
    outFwd = {
        -std::sin(yaw) * cp,
         std::cos(yaw) * cp,
         std::sin(pitch)
    };
    return true;
}

bool RaycastFromCamera(float maxDist, Vec3& outHit, float minStartDist) {
    Vec3 camPos{}, fwd{};
    if (!GetCameraBasis(camPos, fwd)) return false;
    Vec3 src{ camPos.x + fwd.x * minStartDist, camPos.y + fwd.y * minStartDist, camPos.z + fwd.z * minStartDist };
    Vec3 dst{ camPos.x + fwd.x * maxDist, camPos.y + fwd.y * maxDist, camPos.z + fwd.z * maxDist };

    using LosFn = uint32_t(__cdecl*)(Vec3*, Vec3*, uint32_t*, tLineOfSightResults*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    auto los = reinterpret_cast<LosFn>(g_Globals.processLineOfSight);
    tLineOfSightResults res{};
    if (los(&src, &dst, nullptr, &res, 142, 1, 0, 2, 4) && res.m_pInst) {
        outHit = res.m_vEndPosition;
        return true;
    }
    return false;
}

} // namespace gta4::internal

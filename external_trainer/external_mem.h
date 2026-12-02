#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>
#include "../shared/gta4_12059.h"

namespace gta4::ext {

struct ResolvedAddrs {
    uintptr_t base = 0;
    uintptr_t playersArray = 0;
    uintptr_t playerInFocus = 0;
    uintptr_t maxWantedLevel = 0;
    uintptr_t nMaxWantedLevel = 0;
    uintptr_t clockHours = 0;
    uintptr_t clockMinutes = 0;
    uintptr_t clockForcedHours = 0;
    uintptr_t clockForcedMinutes = 0;
    uintptr_t weatherOld = 0;
    uintptr_t weatherNew = 0;
    uintptr_t weatherForced = 0;
    uintptr_t weatherRain = 0;
    uintptr_t timeScale = 0;
    uintptr_t radarTrace = 0;
    uintptr_t hasPlayerCheated = 0;
    uintptr_t weaponInfoArray = 0;
    uintptr_t phSimulatorPtr = 0;
    bool resolvedViaPattern = false;
};

class ExternalMemory {
public:
    ~ExternalMemory() { Detach(); }

    bool TryAttach();
    void Detach();
    bool IsAttached();

    DWORD GetPid() const { return m_Pid; }
    DWORD GetLastAttachError() const { return m_LastAttachError; }
    const ResolvedAddrs& Addrs() const { return m_Addrs; }

    bool ReadBytes(uintptr_t addr, void* outBuf, size_t size) const;
    bool WriteBytes(uintptr_t addr, const void* data, size_t size) const;

    template <typename T>
    bool Read(uintptr_t addr, T& outVal) const {
        return ReadBytes(addr, &outVal, sizeof(T));
    }

    template <typename T>
    T ReadOr(uintptr_t addr, T fallback = T{}) const {
        T v = fallback;
        ReadBytes(addr, &v, sizeof(T));
        return v;
    }

    template <typename T>
    bool Write(uintptr_t addr, const T& val) const {
        return WriteBytes(addr, &val, sizeof(T));
    }

    uintptr_t GetLocalPlayerInfo() const;
    uintptr_t GetLocalPlayerPed() const;
    uintptr_t GetLocalPlayerVehicle() const;
    uintptr_t GetVehicleCollider(uintptr_t vehPtr) const;
    uintptr_t GetPedCollider(uintptr_t pedPtr) const;

private:
    void ResolveAddresses(DWORD modSize);

    DWORD  m_Pid = 0;
    DWORD  m_LastAttachError = 0;
    HANDLE m_Proc = nullptr;
    ResolvedAddrs m_Addrs{};
};

} // namespace gta4::ext

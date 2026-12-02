#include "external_mem.h"
#include "../shared/win32_pattern.h"
#include <tlhelp32.h>
#include <algorithm>
#include <cstring>
#include <vector>

namespace gta4::ext {

namespace {
DWORD FindProcessId(const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, name) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

uintptr_t FindModuleBase(DWORD pid, const wchar_t* modName, DWORD& outSize) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    uintptr_t base = 0;
    outSize = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, modName) == 0) {
                base = reinterpret_cast<uintptr_t>(me.modBaseAddr);
                outSize = me.modBaseSize;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}

uint32_t ExtractU32(const std::vector<uint8_t>& buf, size_t off) {
    if (off + 4 > buf.size()) return 0;
    uint32_t v = 0;
    std::memcpy(&v, buf.data() + off, 4);
    return v;
}
} // namespace

bool ExternalMemory::TryAttach() {
    if (IsAttached()) return true;
    Detach();

    DWORD pid = FindProcessId(L"GTAIV.exe");
    if (!pid) {
        m_LastAttachError = 0;
        return false;
    }

    DWORD modSize = 0;
    uintptr_t base = FindModuleBase(pid, L"GTAIV.exe", modSize);
    if (!base) {
        m_LastAttachError = GetLastError();
        return false;
    }

    HANDLE h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, pid);
    if (!h) {
        m_LastAttachError = GetLastError();
        return false;
    }

    m_LastAttachError = 0;
    m_Pid = pid;
    m_Proc = h;
    m_Addrs = {};
    m_Addrs.base = base;
    ResolveAddresses(modSize);
    return true;
}

void ExternalMemory::Detach() {
    if (m_Proc) {
        CloseHandle(m_Proc);
        m_Proc = nullptr;
    }
    m_Pid = 0;
    m_LastAttachError = 0;
    m_Addrs = {};
}

bool ExternalMemory::IsAttached() {
    if (!m_Proc) return false;
    DWORD wait = WaitForSingleObject(m_Proc, 0);
    if (wait == WAIT_OBJECT_0) {
        Detach();
        return false;
    }
    return true;
}

bool ExternalMemory::ReadBytes(uintptr_t addr, void* outBuf, size_t size) const {
    if (!m_Proc || !addr || !outBuf || size == 0) return false;
    SIZE_T readBytes = 0;
    return ReadProcessMemory(m_Proc, reinterpret_cast<LPCVOID>(addr), outBuf, size, &readBytes) && readBytes == size;
}

bool ExternalMemory::WriteBytes(uintptr_t addr, const void* data, size_t size) const {
    if (!m_Proc || !addr || !data || size == 0) return false;
    SIZE_T written = 0;
    return WriteProcessMemory(m_Proc, reinterpret_cast<LPVOID>(addr), data, size, &written) && written == size;
}

void ExternalMemory::ResolveAddresses(DWORD modSize) {
    const uintptr_t base = m_Addrs.base;
    // Set verified 1.2.0.59 defaults first
    m_Addrs.playersArray       = base + rva_12059::CWorld_Players;
    m_Addrs.playerInFocus      = base + rva_12059::CWorld_PlayerInFocus;
    m_Addrs.maxWantedLevel     = base + rva_12059::CWanted_MaxWantedLevel;
    m_Addrs.nMaxWantedLevel    = base + rva_12059::CWanted_nMaxWantedLevel;
    m_Addrs.clockHours         = base + rva_12059::CClock_Hours;
    m_Addrs.clockMinutes       = base + rva_12059::CClock_Minutes;
    m_Addrs.clockForcedHours   = base + rva_12059::CClock_ForcedHours;
    m_Addrs.clockForcedMinutes = base + rva_12059::CClock_ForcedMinutes;
    m_Addrs.weatherOld         = base + rva_12059::CWeather_OldType;
    m_Addrs.weatherNew         = base + rva_12059::CWeather_NewType;
    m_Addrs.weatherForced      = base + rva_12059::CWeather_ForcedType;
    m_Addrs.weatherRain        = base + rva_12059::CWeather_Rain;
    m_Addrs.timeScale          = base + rva_12059::CTimer_ms_fTimeScale;
    m_Addrs.radarTrace         = base + rva_12059::CRadar_RadarTrace;
    m_Addrs.hasPlayerCheated   = base + rva_12059::CCheat_HasPlayerCheated;
    m_Addrs.weaponInfoArray    = base + rva_12059::CWeaponInfo_Array;
    m_Addrs.phSimulatorPtr     = base + rva_12059::phSimulator_Ptr;

    // Read .text / image region in chunks for pattern verification
    const size_t scanSize = (modSize > 0x10000) ? std::min<size_t>(modSize, 0x00A80000) : 0x00A80000;
    std::vector<uint8_t> textBuf(scanSize, 0);
    constexpr size_t kChunk = 0x10000;
    for (size_t off = 0; off < scanSize; off += kChunk) {
        size_t want = std::min(kChunk, scanSize - off);
        SIZE_T rd = 0;
        ReadProcessMemory(m_Proc, reinterpret_cast<LPCVOID>(base + off), textBuf.data() + off, want, &rd);
    }

    int hits = 0;
    if (size_t pos = FindPatternInBuffer(textBuf.data(), textBuf.size(), sig_12059::FindPlayerPed); pos != static_cast<size_t>(-1)) {
        m_Addrs.playerInFocus = ExtractU32(textBuf, pos + 1);
        m_Addrs.playersArray  = ExtractU32(textBuf, pos + 13);
        ++hits;
    }
    if (size_t pos = FindPatternInBuffer(textBuf.data(), textBuf.size(), sig_12059::ForceWeatherNow); pos != static_cast<size_t>(-1)) {
        m_Addrs.weatherForced = ExtractU32(textBuf, pos + 11);
        m_Addrs.weatherOld    = ExtractU32(textBuf, pos + 17);
        m_Addrs.weatherNew    = ExtractU32(textBuf, pos + 23);
        m_Addrs.weatherRain   = ExtractU32(textBuf, pos + 31);
        ++hits;
    }
    if (size_t pos = FindPatternInBuffer(textBuf.data(), textBuf.size(), sig_12059::RadarTraceRef); pos != static_cast<size_t>(-1)) {
        m_Addrs.radarTrace = ExtractU32(textBuf, pos + 3);
        ++hits;
    }
    if (size_t pos = FindPatternInBuffer(textBuf.data(), textBuf.size(), sig_12059::TimeScaleRef); pos != static_cast<size_t>(-1)) {
        m_Addrs.timeScale = ExtractU32(textBuf, pos + 3);
        ++hits;
    }
    if (size_t pos = FindPatternInBuffer(textBuf.data(), textBuf.size(), sig_12059::MaxWantedRef); pos != static_cast<size_t>(-1)) {
        m_Addrs.maxWantedLevel = ExtractU32(textBuf, pos + 2);
        ++hits;
    }
    if (size_t pos = FindPatternInBuffer(textBuf.data(), textBuf.size(), sig_12059::WeaponInfoRef); pos != static_cast<size_t>(-1)) {
        m_Addrs.weaponInfoArray = ExtractU32(textBuf, pos + 12);
        ++hits;
    }
    m_Addrs.resolvedViaPattern = (hits >= 4);
}

uintptr_t ExternalMemory::GetLocalPlayerInfo() const {
    int32_t focus = ReadOr<int32_t>(m_Addrs.playerInFocus, -1);
    if (focus < 0 || focus >= 32) return 0;
    return ReadOr<uint32_t>(m_Addrs.playersArray + static_cast<uintptr_t>(focus) * 4, 0);
}

uintptr_t ExternalMemory::GetLocalPlayerPed() const {
    uintptr_t pi = GetLocalPlayerInfo();
    if (!pi) return 0;
    return ReadOr<uint32_t>(pi + off_12059::PlayerInfo_PlayerPed, 0);
}

uintptr_t ExternalMemory::GetLocalPlayerVehicle() const {
    uintptr_t ped = GetLocalPlayerPed();
    if (!ped) return 0;
    uint32_t f3 = ReadOr<uint32_t>(ped + off_12059::Ped_Flags3, 0);
    if ((f3 & 0x4u) == 0) return 0;
    return ReadOr<uint32_t>(ped + off_12059::Ped_Vehicle, 0);
}

uintptr_t ExternalMemory::GetVehicleCollider(uintptr_t vehPtr) const {
    if (!vehPtr) return 0;
    uintptr_t inst = ReadOr<uint32_t>(vehPtr + off_12059::Entity_InstGta, 0);
    if (!inst) return 0;
    uint16_t lvlIdx = ReadOr<uint16_t>(inst + 8, 0xFFFF);
    if (lvlIdx == 0xFFFF) return 0;
    uintptr_t sim = ReadOr<uint32_t>(m_Addrs.phSimulatorPtr, 0);
    uintptr_t lvl = sim ? ReadOr<uint32_t>(sim + 4, 0) : 0;
    uintptr_t arr = lvl ? ReadOr<uint32_t>(lvl + 0x80, 0) : 0;
    if (!arr) return 0;
    return ReadOr<uint32_t>(arr + static_cast<uintptr_t>(lvlIdx) * 4, 0);
}

uintptr_t ExternalMemory::GetPedCollider(uintptr_t pedPtr) const {
    if (!pedPtr) return 0;
    if (uintptr_t c = GetVehicleCollider(pedPtr)) return c;
    return ReadOr<uint32_t>(pedPtr + off_12059::Ped_Collider, 0);
}

} // namespace gta4::ext

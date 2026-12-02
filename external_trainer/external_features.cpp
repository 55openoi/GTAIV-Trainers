#include "external_features.h"
#include "../shared/gta4_enums.h"
#include "../shared/imgui_theme.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace gta4::ext {

namespace {
constexpr uint32_t kChaosForStars[7] = { 0, 70, 200, 570, 1220, 2420, 4620 };
constexpr uint32_t kAllProofs = off_12059::PhysFlag_Invincible | off_12059::PhysFlag_BulletProof |
                                off_12059::PhysFlag_FireProof | off_12059::PhysFlag_ExplosionProof |
                                off_12059::PhysFlag_CollisionProof | off_12059::PhysFlag_MeleeProof;

std::filesystem::path GetBookmarksFilePath() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return std::filesystem::path(buf).parent_path() / L"teleports_custom.txt";
}

std::string SanitizeBookmarkName(std::string name, bool en) {
    for (char& ch : name) {
        if (ch == '|' || ch == '\r' || ch == '\n') ch = ' ';
    }
    return name.empty() ? std::string(en ? "Custom Spot" : "自定义地点") : name;
}
} // namespace

ExternalTrainer::ExternalTrainer() {
    config.languageIdx = gta4::DetectDefaultLanguageIdx();
}

void ExternalTrainer::SetStatus(const char* zh, const char* en) {
    if (zh) std::snprintf(telemetry.statusMsgZh, sizeof(telemetry.statusMsgZh), "%s", zh);
    if (en) std::snprintf(telemetry.statusMsgEn, sizeof(telemetry.statusMsgEn), "%s", en);
    else if (zh) std::snprintf(telemetry.statusMsgEn, sizeof(telemetry.statusMsgEn), "%s", zh);
}

bool ExternalTrainer::FindWaypoint(Vec3& outPos) const {
    uintptr_t traceBase = m_Mem.Addrs().radarTrace;
    if (!traceBase) return false;
    uint32_t ptrs[off_12059::Radar_MaxBlips] = {};
    if (!m_Mem.ReadBytes(traceBase, ptrs, sizeof(ptrs))) return false;

    for (uint32_t i = 0; i < off_12059::Radar_MaxBlips; ++i) {
        if (!ptrs[i]) continue;
        uint32_t props = m_Mem.ReadOr<uint32_t>(ptrs[i] + off_12059::Blip_PropsPtr, 0);
        if (!props) continue;
        uint32_t sprite = m_Mem.ReadOr<uint32_t>(props + off_12059::BlipProps_Sprite, 0);
        if (sprite == off_12059::Sprite_Waypoint) {
            if (m_Mem.Read(ptrs[i] + off_12059::Blip_Pos, outPos)) {
                return true;
            }
        }
    }
    return false;
}

void ExternalTrainer::RefillHealthArmor() {
    uintptr_t ped = m_Mem.GetLocalPlayerPed();
    if (!ped) { SetStatus("未进入游戏，无法补血", "Not in-game; cannot refill health"); return; }
    m_Mem.Write<float>(ped + off_12059::Physical_Health, 200.0f);
    m_Mem.Write<float>(ped + off_12059::Ped_Armour, 100.0f);
    SetStatus("已补满生命值与护甲", "Health & armor refilled");
}

void ExternalTrainer::SetWantedStars(int stars) {
    uintptr_t pi = m_Mem.GetLocalPlayerInfo();
    if (!pi) return;
    int s = std::clamp(stars, 0, 6);
    if (s > 0 && m_Mem.ReadOr<uint32_t>(m_Mem.Addrs().maxWantedLevel, 6) < static_cast<uint32_t>(s)) {
        m_Mem.Write<uint32_t>(m_Mem.Addrs().maxWantedLevel, 6);
        m_Mem.Write<uint32_t>(m_Mem.Addrs().nMaxWantedLevel, 6);
    }
    m_Mem.Write<uint32_t>(pi + off_12059::PlayerInfo_Wanted + off_12059::Wanted_ChaosLevel, kChaosForStars[s]);
    m_Mem.Write<int32_t>(pi + off_12059::PlayerInfo_Wanted + off_12059::Wanted_WantedLevel, s);
    char bufZh[64], bufEn[64];
    std::snprintf(bufZh, sizeof(bufZh), s == 0 ? "已消除通缉星级" : "通缉等级已设为 %d 星", s);
    std::snprintf(bufEn, sizeof(bufEn), s == 0 ? "Wanted level cleared" : "Wanted level set to %d star(s)", s);
    SetStatus(bufZh, bufEn);
}

void ExternalTrainer::AddMoney(int32_t delta) {
    uintptr_t pi = m_Mem.GetLocalPlayerInfo();
    if (!pi) return;
    int32_t cur = m_Mem.ReadOr<int32_t>(pi + off_12059::PlayerInfo_Money, 0);
    int64_t next = static_cast<int64_t>(cur) + delta;
    int32_t clamped = static_cast<int32_t>(std::clamp<int64_t>(next, 0, 999999999));
    m_Mem.Write<int32_t>(pi + off_12059::PlayerInfo_Money, clamped);
    SetStatus("现金修改成功", "Cash updated");
}

void ExternalTrainer::SetMoney(int32_t amount) {
    uintptr_t pi = m_Mem.GetLocalPlayerInfo();
    if (!pi) return;
    int32_t clamped = std::clamp(amount, 0, 999999999);
    m_Mem.Write<int32_t>(pi + off_12059::PlayerInfo_Money, clamped);
    SetStatus("已设置现金金额", "Cash amount applied");
}

void ExternalTrainer::ClearCheatedFlag() {
    if (!m_Mem.IsAttached()) return;
    uint8_t zero = 0;
    m_Mem.Write<uint8_t>(m_Mem.Addrs().hasPlayerCheated, zero);
    SetStatus("已清除作弊标记", "Cheated flag cleared");
}

void ExternalTrainer::SyncEntityMatrixAndCollider(uintptr_t targetEntity, uintptr_t collider,
                                                  const Vec3& pos, const Vec3& vel) const {
    if (targetEntity) {
        uintptr_t mat = m_Mem.ReadOr<uint32_t>(targetEntity + off_12059::Entity_Matrix, 0);
        if (mat) {
            m_Mem.Write(mat + 0x30, pos);
        }
    }
    if (collider) {
        m_Mem.Write(collider + off_12059::Collider_PedVelocity, vel);
        m_Mem.Write(collider + off_12059::Collider_Pos2, pos);
        m_Mem.Write(collider + off_12059::Collider_Pos, pos);
        uintptr_t p1 = m_Mem.ReadOr<uint32_t>(collider + off_12059::Collider_Params1, 0);
        uintptr_t p2 = p1 ? m_Mem.ReadOr<uint32_t>(p1 + off_12059::ColliderParams1_Params2, 0) : 0;
        if (p2) {
            m_Mem.Write(p2 + off_12059::ColliderParams2_Velocity, vel);
            m_Mem.Write(p2 + off_12059::ColliderParams2_Pos, pos);
        }
    }
}

void ExternalTrainer::TeleportTo(float x, float y, float z, const char* labelZh, const char* labelEn) {
    uintptr_t ped = m_Mem.GetLocalPlayerPed();
    if (!ped) { SetStatus("未进入游戏，无法传送", "Not in-game; cannot teleport"); return; }
    uintptr_t veh = m_Mem.GetLocalPlayerVehicle();
    uintptr_t targetEntity = veh ? veh : ped;

    uintptr_t mat = m_Mem.ReadOr<uint32_t>(targetEntity + off_12059::Entity_Matrix, 0);
    if (!mat) { SetStatus("无法读取实体矩阵", "Failed to read entity matrix"); return; }

    Vec3 dst{ x, y, z };
    Vec3 zero{};
    uintptr_t collider = veh ? m_Mem.GetVehicleCollider(veh) : m_Mem.GetPedCollider(ped);
    SyncEntityMatrixAndCollider(targetEntity, collider, dst, zero);

    // Hold entity briefly while far terrain collision streams in, plus brief fall-damage shield
    m_TpStabilize.active = true;
    m_TpStabilize.pos = dst;
    m_TpStabilize.holdTicks = 45;
    m_TpStabilize.fallShieldTicks = 240;

    char msgZh[128], msgEn[128];
    const char* lZh = labelZh ? labelZh : "目标";
    const char* lEn = labelEn ? labelEn : (labelZh ? labelZh : "Target");
    std::snprintf(msgZh, sizeof(msgZh), "外部传送 -> %s (%.1f, %.1f, %.1f)", lZh, x, y, z);
    std::snprintf(msgEn, sizeof(msgEn), "Teleported -> %s (%.1f, %.1f, %.1f)", lEn, x, y, z);
    SetStatus(msgZh, msgEn);
}

void ExternalTrainer::TeleportToWaypoint() {
    Vec3 wp{};
    if (!FindWaypoint(wp)) {
        SetStatus("未检测到地图标点，请先在大地图右键打标", "No waypoint found; place a marker on the map first");
        return;
    }
    float targetZ = (wp.z < 5.0f) ? config.waypointSafeZ : (wp.z + 2.5f);
    TeleportTo(wp.x, wp.y, targetZ, "地图标记点", "Map Waypoint");
}

void ExternalTrainer::RescueSurface(float deltaZ) {
    uintptr_t ped = m_Mem.GetLocalPlayerPed();
    if (!ped) return;
    uintptr_t veh = m_Mem.GetLocalPlayerVehicle();
    uintptr_t target = veh ? veh : ped;
    uintptr_t matPtr = m_Mem.ReadOr<uint32_t>(target + off_12059::Entity_Matrix, 0);
    Vec3 pos{};
    if (!matPtr || !m_Mem.Read(matPtr + 0x30, pos)) return;
    TeleportTo(pos.x, pos.y, pos.z + deltaZ,
               deltaZ >= 0 ? "高度抬升脱离" : "高度微降",
               deltaZ >= 0 ? "Altitude Rescue (+Z)" : "Altitude Nudge (-Z)");
}

void ExternalTrainer::RepairAndCleanVehicle() {
    uintptr_t veh = m_Mem.GetLocalPlayerVehicle();
    if (!veh) { SetStatus("当前未驾驶载具", "Not in a vehicle"); return; }
    m_Mem.Write<float>(veh + off_12059::Physical_Health, 1000.0f);
    m_Mem.Write<float>(veh + off_12059::Veh_EngineHealth, 1000.0f);
    m_Mem.Write<float>(veh + off_12059::Veh_PetrolTankHealth, 1000.0f);
    m_Mem.Write<float>(veh + off_12059::Veh_DirtLevel, 0.0f);
    SetStatus("载具血量/引擎已回满并清洗干净", "Vehicle repaired and cleaned");
}

void ExternalTrainer::BoostVehicle(float speed) {
    uintptr_t veh = m_Mem.GetLocalPlayerVehicle();
    if (!veh) return;
    uintptr_t matPtr = m_Mem.ReadOr<uint32_t>(veh + off_12059::Entity_Matrix, 0);
    uintptr_t collider = m_Mem.GetVehicleCollider(veh);
    if (!matPtr || !collider) return;

    Matrix34 mat{};
    if (!m_Mem.Read(matPtr, mat)) return;
    uintptr_t p1 = m_Mem.ReadOr<uint32_t>(collider + off_12059::Collider_Params1, 0);
    uintptr_t p2 = p1 ? m_Mem.ReadOr<uint32_t>(p1 + off_12059::ColliderParams1_Params2, 0) : 0;
    if (p2) {
        Vec3 newVel{ mat.at[0] * speed, mat.at[1] * speed, mat.at[2] * speed + 0.5f };
        m_Mem.Write(p2 + off_12059::ColliderParams2_Velocity, newVel);
        SetStatus("载具已喷射加速", "Vehicle boost triggered");
    }
}

void ExternalTrainer::StopVehicle() {
    uintptr_t veh = m_Mem.GetLocalPlayerVehicle();
    if (!veh) return;
    uintptr_t collider = m_Mem.GetVehicleCollider(veh);
    if (!collider) return;
    uintptr_t p1 = m_Mem.ReadOr<uint32_t>(collider + off_12059::Collider_Params1, 0);
    uintptr_t p2 = p1 ? m_Mem.ReadOr<uint32_t>(p1 + off_12059::ColliderParams1_Params2, 0) : 0;
    if (p2) {
        Vec3 zero{};
        m_Mem.Write(p2 + off_12059::ColliderParams2_Velocity, zero);
        SetStatus("载具已瞬间急刹", "Vehicle stopped");
    }
}

void ExternalTrainer::UnlockVehicleDoors() {
    uintptr_t veh = m_Mem.GetLocalPlayerVehicle();
    if (!veh) return;
    m_Mem.Write<uint32_t>(veh + off_12059::Veh_DoorLock, 0);
    SetStatus("已解锁当前载具车门", "Vehicle doors unlocked");
}

void ExternalTrainer::ApplyTime(int h, int m) {
    if (!m_Mem.IsAttached()) return;
    uint32_t hh = static_cast<uint32_t>(std::clamp(h, 0, 23));
    uint32_t mm = static_cast<uint32_t>(std::clamp(m, 0, 59));
    m_Mem.Write(m_Mem.Addrs().clockHours, hh);
    m_Mem.Write(m_Mem.Addrs().clockMinutes, mm);
    if (config.freezeTime) {
        m_Mem.Write(m_Mem.Addrs().clockForcedHours, hh);
        m_Mem.Write(m_Mem.Addrs().clockForcedMinutes, mm);
    }
    SetStatus("游戏时间已修改", "Game time updated");
}

void ExternalTrainer::ApplyWeather(uint32_t weatherId) {
    if (!m_Mem.IsAttached()) return;
    m_Mem.Write(m_Mem.Addrs().weatherForced, weatherId);
    m_Mem.Write(m_Mem.Addrs().weatherOld, weatherId);
    m_Mem.Write(m_Mem.Addrs().weatherNew, weatherId);
    if (weatherId == 4 || weatherId == 7) {
        m_Mem.Write<float>(m_Mem.Addrs().weatherRain, 1.0f);
    } else if (weatherId == 5) {
        m_Mem.Write<float>(m_Mem.Addrs().weatherRain, 0.35f);
    } else {
        m_Mem.Write<float>(m_Mem.Addrs().weatherRain, 0.0f);
    }
    SetStatus("天气已切换", "Weather updated");
}

WeaponTuningOptions ExternalTrainer::BuildWeaponOptions() const {
    WeaponTuningOptions opt{};
    opt.infAmmo     = config.infAmmo;
    opt.noReload    = config.noReload;
    opt.rapidFire   = config.rapidFire;
    opt.superDamage = config.superDamage;
    opt.zeroSpread  = config.zeroSpread;
    return opt;
}

void ExternalTrainer::RestoreAllWeaponDefaults() {
    if (!m_Mem.IsAttached()) return;
    WeaponTuningOptions emptyOpt{};
    for (int i = 0; i < 60; ++i) {
        if (!m_WepCache[i].captured) continue;
        uintptr_t infoAddr = m_Mem.Addrs().weaponInfoArray + static_cast<uintptr_t>(i) * off_12059::WeaponInfo_Stride;
        WriteWeaponInfoFromOptions(infoAddr, m_WepCache[i], emptyOpt,
            [&](uintptr_t addr, const auto& val) { m_Mem.Write(addr, val); });
    }
    config.infAmmo = false;
    config.noReload = false;
    config.rapidFire = false;
    config.superDamage = false;
    config.zeroSpread = false;
    m_PrevAnyWeaponMod = false;
    SetStatus("已还原所有武器默认数值", "All weapon info restored to defaults");
}

uintptr_t ExternalTrainer::ResolveActiveCWeapon(uintptr_t pedPtr, int32_t& outSlot, uintptr_t& outSlotPtr) const {
    outSlot = 0;
    outSlotPtr = 0;
    if (!pedPtr) return 0;
    uintptr_t wepData = pedPtr + off_12059::Ped_WeaponData;
    uint32_t slot = m_Mem.ReadOr<uint32_t>(wepData + off_12059::PedWeapons_ActiveSlot, 0);
    outSlot = static_cast<int32_t>(slot);
    if (slot < 12) {
        outSlotPtr = wepData + off_12059::PedWeapons_Slots + static_cast<uintptr_t>(slot) * off_12059::PedWeapons_SlotStride;
    }
    uintptr_t wepObj = m_Mem.ReadOr<uint32_t>(wepData + off_12059::PedWeapons_WeaponObject, 0);
    if (wepObj) {
        return m_Mem.ReadOr<uint32_t>(wepObj + off_12059::WeaponObj_CWeapon, 0);
    }
    if (slot == 0 || slot == 10) {
        return m_Mem.ReadOr<uint32_t>(wepData + off_12059::PedWeapons_FallbackWeapon, 0);
    }
    return 0;
}

void ExternalTrainer::ApplyWeaponInfoTuning(int32_t wType) {
    if (wType < 0 || wType >= 60) return;
    uintptr_t infoAddr = m_Mem.Addrs().weaponInfoArray + static_cast<uintptr_t>(wType) * off_12059::WeaponInfo_Stride;
    auto& def = m_WepCache[wType];
    CaptureWeaponDefaultsIfNeeded(infoAddr, def,
        [&](uintptr_t addr, auto& outVal) { m_Mem.Read(addr, outVal); });
    WriteWeaponInfoFromOptions(infoAddr, def, BuildWeaponOptions(),
        [&](uintptr_t addr, const auto& val) { m_Mem.Write(addr, val); });
}

void ExternalTrainer::UpdateWeaponMod(uintptr_t pedPtr) {
    const bool anyWeaponMod = BuildWeaponOptions().AnyActive();
    if (anyWeaponMod) {
        if (!m_PrevAnyWeaponMod || (m_WeaponSweepTick % 16) == 0) {
            for (int w = 0; w < 60; ++w) {
                ApplyWeaponInfoTuning(w);
            }
        }
        ++m_WeaponSweepTick;
        m_PrevAnyWeaponMod = true;
    } else if (m_PrevAnyWeaponMod) {
        for (int w = 0; w < 60; ++w) {
            if (m_WepCache[w].captured) ApplyWeaponInfoTuning(w);
        }
        m_PrevAnyWeaponMod = false;
    }

    uintptr_t wepData = pedPtr + off_12059::Ped_WeaponData;
    for (int s = 0; s < 12; ++s) {
        uintptr_t slotPtr = wepData + off_12059::PedWeapons_Slots + static_cast<uintptr_t>(s) * off_12059::PedWeapons_SlotStride;
        int32_t slotWep = m_Mem.ReadOr<int32_t>(slotPtr, 0);
        if (slotWep > 0 && slotWep < 60) {
            if (config.infAmmo) {
                uint32_t curSlotAmmo = m_Mem.ReadOr<uint32_t>(slotPtr + 4, 0);
                if (curSlotAmmo < 9999) m_Mem.Write<uint32_t>(slotPtr + 4, 9999);
            }
            if (anyWeaponMod) ApplyWeaponInfoTuning(slotWep);
        }
    }

    int32_t activeSlot = 0;
    uintptr_t activeSlotPtr = 0;
    uintptr_t curWep = ResolveActiveCWeapon(pedPtr, activeSlot, activeSlotPtr);
    if (!curWep) {
        int32_t slotWep = activeSlotPtr ? m_Mem.ReadOr<int32_t>(activeSlotPtr, 0) : 0;
        telemetry.curWeaponId = (slotWep >= 0 && slotWep < 60) ? slotWep : 0;
        telemetry.curClip = 0;
        telemetry.curTotalAmmo = activeSlotPtr ? static_cast<int32_t>(m_Mem.ReadOr<uint32_t>(activeSlotPtr + 4, 0)) : 0;
        return;
    }

    int32_t wType = m_Mem.ReadOr<int32_t>(curWep + off_12059::CWeapon_Type, 0);
    telemetry.curWeaponId = wType;
    telemetry.curClip = static_cast<int32_t>(m_Mem.ReadOr<uint32_t>(curWep + off_12059::CWeapon_AmmoInClip, 0));
    telemetry.curTotalAmmo = static_cast<int32_t>(m_Mem.ReadOr<uint32_t>(curWep + off_12059::CWeapon_AmmoTotal, 0));

    if (wType < 0 || wType >= 60) return;
    if (anyWeaponMod) ApplyWeaponInfoTuning(wType);

    if (wType > 0) {
        if (config.infAmmo) {
            if (telemetry.curClip < 999) {
                m_Mem.Write<uint32_t>(curWep + off_12059::CWeapon_AmmoInClip, 999);
                telemetry.curClip = 999;
            }
            if (telemetry.curTotalAmmo < 9999) {
                m_Mem.Write<uint32_t>(curWep + off_12059::CWeapon_AmmoTotal, 9999);
                telemetry.curTotalAmmo = 9999;
            }
            if (activeSlotPtr) {
                m_Mem.Write<uint32_t>(activeSlotPtr + 4, 9999);
            }
        } else if (config.noReload || config.rapidFire) {
            uint32_t total = static_cast<uint32_t>(std::max(0, telemetry.curTotalAmmo));
            uint32_t wantClip = std::min<uint32_t>(total, 999u);
            if (wantClip > 0 && static_cast<uint32_t>(telemetry.curClip) < wantClip) {
                m_Mem.Write<uint32_t>(curWep + off_12059::CWeapon_AmmoInClip, wantClip);
                telemetry.curClip = static_cast<int32_t>(wantClip);
            }
        }
    }

    uint32_t wepState = m_Mem.ReadOr<uint32_t>(curWep + off_12059::CWeapon_State, 0);
    if (config.rapidFire) {
        m_Mem.Write<uint32_t>(curWep + off_12059::CWeapon_NextShotTimeMs, 0u);
        if (wepState != 0 && (wType == 0 || config.infAmmo || telemetry.curTotalAmmo > 0)) {
            m_Mem.Write<uint32_t>(curWep + off_12059::CWeapon_State, 0u);
        }
    } else if ((config.noReload || config.infAmmo) && (wepState == 2u || wepState == 3u)) {
        m_Mem.Write<uint32_t>(curWep + off_12059::CWeapon_NextShotTimeMs, 0u);
        if (wType == 0 || config.infAmmo || telemetry.curTotalAmmo > 0) {
            m_Mem.Write<uint32_t>(curWep + off_12059::CWeapon_State, 0u);
        }
    }
}

void ExternalTrainer::SaveBookmark(const std::string& name) {
    if (!telemetry.inGame) return;
    bookmarks.push_back({ SanitizeBookmarkName(name, config.languageIdx == 1), telemetry.posX, telemetry.posY, telemetry.posZ });
    std::ofstream out(GetBookmarksFilePath(), std::ios::trunc);
    for (const auto& b : bookmarks) {
        out << b.name << "|" << b.x << "|" << b.y << "|" << b.z << "\n";
    }
    SetStatus("已保存位置书签", "Location bookmark saved");
}

void ExternalTrainer::LoadBookmarks() {
    bookmarks.clear();
    std::ifstream in(GetBookmarksFilePath());
    std::string line;
    while (std::getline(in, line)) {
        std::stringstream ss(line);
        std::string n, xs, ys, zs;
        if (std::getline(ss, n, '|') && std::getline(ss, xs, '|') && std::getline(ss, ys, '|') && std::getline(ss, zs, '|')) {
            bookmarks.push_back({ n, std::strtof(xs.c_str(), nullptr), std::strtof(ys.c_str(), nullptr), std::strtof(zs.c_str(), nullptr) });
        }
    }
}

void ExternalTrainer::DeleteBookmark(size_t idx) {
    if (idx >= bookmarks.size()) return;
    bookmarks.erase(bookmarks.begin() + static_cast<std::ptrdiff_t>(idx));
    std::ofstream out(GetBookmarksFilePath(), std::ios::trunc);
    for (const auto& b : bookmarks) {
        out << b.name << "|" << b.x << "|" << b.y << "|" << b.z << "\n";
    }
}

bool ExternalTrainer::IsTargetGameFocused() const {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid != 0 && pid == m_Mem.GetPid();
}

bool ExternalTrainer::IsHotkeyInputAllowed() const {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    if (m_HostHwnd && (fg == m_HostHwnd || GetAncestor(fg, GA_ROOT) == m_HostHwnd)) {
        return true;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid != 0 && pid == m_Mem.GetPid();
}

void ExternalTrainer::ResetSessionState() {
    for (auto& w : m_WepCache) w = {};
    m_TpStabilize = {};
    m_PrevGodMode = false;
    m_PrevVehGod = false;
    m_PrevTimeScaleDirty = false;
    m_PrevAnyWeaponMod = false;
    m_WeaponSweepTick = 0;
    m_LastTickMs = 0;
    std::memset(m_KeyState, 0, sizeof(m_KeyState));
}

void ExternalTrainer::CleanupOnExit() {
    if (!m_Mem.IsAttached()) return;
    RestoreAllWeaponDefaults();
    if (m_PrevTimeScaleDirty) {
        m_Mem.Write<float>(m_Mem.Addrs().timeScale, 1.0f);
        m_PrevTimeScaleDirty = false;
    }
    if (config.freezeTime) {
        m_Mem.Write<int32_t>(m_Mem.Addrs().clockForcedHours, -1);
        m_Mem.Write<int32_t>(m_Mem.Addrs().clockForcedMinutes, -1);
    }
    if (config.neverWanted) {
        m_Mem.Write<uint32_t>(m_Mem.Addrs().maxWantedLevel, 6);
    }
    if (m_PrevGodMode) {
        if (uintptr_t ped = m_Mem.GetLocalPlayerPed()) {
            uint32_t pFlags = m_Mem.ReadOr<uint32_t>(ped + off_12059::Physical_Flags, 0);
            m_Mem.Write<uint32_t>(ped + off_12059::Physical_Flags, pFlags & ~kAllProofs);
        }
        m_PrevGodMode = false;
    }
    if (m_PrevVehGod) {
        if (uintptr_t veh = m_Mem.GetLocalPlayerVehicle()) {
            uint32_t vPhys = m_Mem.ReadOr<uint32_t>(veh + off_12059::Physical_Flags, 0);
            m_Mem.Write<uint32_t>(veh + off_12059::Physical_Flags, vPhys & ~kAllProofs);
        }
        m_PrevVehGod = false;
    }
}

void ExternalTrainer::HandleHotkeys() {
    if (!config.hotkeysEnabled || !IsHotkeyInputAllowed()) {
        std::memset(m_KeyState, 0, sizeof(m_KeyState));
        return;
    }
    auto pressedOnce = [&](int vk) -> bool {
        bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        bool trig = down && !m_KeyState[vk];
        m_KeyState[vk] = down;
        return trig;
    };

    if (pressedOnce(VK_F1)) {
        config.godMode = !config.godMode;
        SetStatus(config.godMode ? "热键: 开启无敌" : "热键: 关闭无敌",
                  config.godMode ? "Hotkey: God Mode ON" : "Hotkey: God Mode OFF");
    }
    if (pressedOnce(VK_F2)) { SetWantedStars(0); }
    if (pressedOnce(VK_F3)) { RepairAndCleanVehicle(); }
    if (pressedOnce(VK_F5)) { TeleportToWaypoint(); }
    if (pressedOnce(VK_F6)) {
        config.noClip = !config.noClip;
        SetStatus(config.noClip ? "热键: 开启穿墙飞行" : "热键: 关闭穿墙飞行",
                  config.noClip ? "Hotkey: No-Clip ON" : "Hotkey: No-Clip OFF");
    }
    if (pressedOnce(VK_F7)) {
        config.infAmmo = !config.infAmmo;
        SetStatus(config.infAmmo ? "热键: 开启无限弹药" : "热键: 关闭无限弹药",
                  config.infAmmo ? "Hotkey: Infinite Ammo ON" : "Hotkey: Infinite Ammo OFF");
    }
    if (pressedOnce(VK_F8)) { RescueSurface(15.0f); }
    if (pressedOnce(VK_NUMPAD9)) { BoostVehicle(config.vehBoostSpeed); }
    if (pressedOnce(VK_NUMPAD0)) { StopVehicle(); }
}

void ExternalTrainer::Tick() {
    if (!m_Mem.TryAttach()) {
        if (m_LastPid != 0) {
            ResetSessionState();
            m_LastPid = 0;
        }
        telemetry.attached = false;
        telemetry.inGame = false;
        telemetry.pid = 0;
        telemetry.baseAddr = 0;
        if (m_Mem.GetLastAttachError() == ERROR_ACCESS_DENIED) {
            SetStatus("检测到 GTAIV.exe 但权限不足，请以管理员身份运行本修改器",
                      "Detected GTAIV.exe but access denied; run as Administrator");
        } else {
            SetStatus("等待 GTAIV.exe 启动...", "Waiting for GTAIV.exe...");
        }
        return;
    }

    if (m_LastPid != m_Mem.GetPid()) {
        ResetSessionState();
        m_LastPid = m_Mem.GetPid();
        SetStatus("已连接到 GTAIV.exe", "Attached to GTAIV.exe");
    }

    telemetry.attached = true;
    telemetry.pid = m_Mem.GetPid();
    telemetry.baseAddr = m_Mem.Addrs().base;
    telemetry.patternOk = m_Mem.Addrs().resolvedViaPattern;

    HandleHotkeys();

    uintptr_t pi = m_Mem.GetLocalPlayerInfo();
    uintptr_t ped = m_Mem.GetLocalPlayerPed();
    if (!pi || !ped) {
        telemetry.inGame = false;
        return;
    }
    telemetry.inGame = true;

    // Read telemetry
    telemetry.health    = m_Mem.ReadOr<float>(ped + off_12059::Physical_Health, 0.0f);
    telemetry.maxHealth = m_Mem.ReadOr<float>(ped + off_12059::Ped_MaxHealth, 200.0f);
    telemetry.armor     = m_Mem.ReadOr<float>(ped + off_12059::Ped_Armour, 0.0f);
    telemetry.money     = m_Mem.ReadOr<int32_t>(pi + off_12059::PlayerInfo_Money, 0);
    telemetry.wanted    = m_Mem.ReadOr<int32_t>(pi + off_12059::PlayerInfo_Wanted + off_12059::Wanted_WantedLevel, 0);
    telemetry.gameHour  = static_cast<int>(m_Mem.ReadOr<uint32_t>(m_Mem.Addrs().clockHours, 0));
    telemetry.gameMinute= static_cast<int>(m_Mem.ReadOr<uint32_t>(m_Mem.Addrs().clockMinutes, 0));

    uintptr_t pedMat = m_Mem.ReadOr<uint32_t>(ped + off_12059::Entity_Matrix, 0);
    if (pedMat) {
        Vec3 p{};
        if (m_Mem.Read(pedMat + 0x30, p)) {
            telemetry.posX = p.x; telemetry.posY = p.y; telemetry.posZ = p.z;
        }
    }

    Vec3 wp{};
    if (FindWaypoint(wp)) {
        telemetry.hasWaypoint = true;
        telemetry.wpX = wp.x; telemetry.wpY = wp.y; telemetry.wpZ = wp.z;
    } else {
        telemetry.hasWaypoint = false;
    }

    // Player flags & God mode (+ temporary teleport fall-damage shield)
    uint32_t pFlags = m_Mem.ReadOr<uint32_t>(ped + off_12059::Physical_Flags, 0);
    bool tempFallShield = (m_TpStabilize.active && m_TpStabilize.fallShieldTicks > 0);
    if (config.godMode) {
        if ((pFlags & kAllProofs) != kAllProofs) {
            m_Mem.Write<uint32_t>(ped + off_12059::Physical_Flags, pFlags | kAllProofs);
        }
        if (telemetry.health < 200.0f) m_Mem.Write<float>(ped + off_12059::Physical_Health, 200.0f);
        m_PrevGodMode = true;
    } else if (tempFallShield) {
        if ((pFlags & off_12059::PhysFlag_Invincible) == 0) {
            m_Mem.Write<uint32_t>(ped + off_12059::Physical_Flags, pFlags | off_12059::PhysFlag_Invincible);
        }
        if (telemetry.health < 200.0f) m_Mem.Write<float>(ped + off_12059::Physical_Health, 200.0f);
        m_PrevGodMode = true;
    } else if (m_PrevGodMode) {
        m_Mem.Write<uint32_t>(ped + off_12059::Physical_Flags, pFlags & ~kAllProofs);
        m_PrevGodMode = false;
    }

    if (config.autoHeal) {
        if (telemetry.health < 200.0f) m_Mem.Write<float>(ped + off_12059::Physical_Health, 200.0f);
        if (telemetry.armor < 100.0f) m_Mem.Write<float>(ped + off_12059::Ped_Armour, 100.0f);
    }

    if (config.infiniteStamina) {
        m_Mem.Write<uint8_t>(pi + off_12059::PlayerInfo_NeverTired, 1);
        m_Mem.Write<float>(pi + off_12059::PlayerInfo_Stamina, 1000.0f);
    }

    if (config.neverWanted) {
        m_Mem.Write<uint32_t>(m_Mem.Addrs().maxWantedLevel, 0);
        m_Mem.Write<uint32_t>(pi + off_12059::PlayerInfo_Wanted + off_12059::Wanted_ChaosLevel, 0);
        m_Mem.Write<int32_t>(pi + off_12059::PlayerInfo_Wanted + off_12059::Wanted_WantedLevel, 0);
    } else {
        if (m_Mem.ReadOr<uint32_t>(m_Mem.Addrs().maxWantedLevel, 6) == 0) {
            m_Mem.Write<uint32_t>(m_Mem.Addrs().maxWantedLevel, 6);
        }
        if (config.lockWanted) {
            int s = std::clamp(config.wantedStars, 0, 6);
            m_Mem.Write<uint32_t>(pi + off_12059::PlayerInfo_Wanted + off_12059::Wanted_ChaosLevel, kChaosForStars[s]);
            m_Mem.Write<int32_t>(pi + off_12059::PlayerInfo_Wanted + off_12059::Wanted_WantedLevel, s);
        }
    }

    if (config.antiHeadshot) {
        uint32_t f1 = m_Mem.ReadOr<uint32_t>(ped + off_12059::Ped_Flags, 0);
        m_Mem.Write<uint32_t>(ped + off_12059::Ped_Flags, f1 | 0x4u);
    }
    if (config.noWindscreenFly || config.noRagdoll) {
        uint32_t f2 = m_Mem.ReadOr<uint32_t>(ped + off_12059::Ped_Flags2, 0);
        m_Mem.Write<uint32_t>(ped + off_12059::Ped_Flags2, f2 & ~(1u << 8));
    }

    // Frame delta for smooth external movement / teleport hold
    uint64_t nowMs = GetTickCount64();
    float dt = m_LastTickMs ? std::clamp(static_cast<float>(nowMs - m_LastTickMs) * 0.001f, 0.004f, 0.030f) : 0.010f;
    m_LastTickMs = nowMs;

    // External Teleport collision-streaming hold & fall shield
    uintptr_t veh = m_Mem.GetLocalPlayerVehicle();
    if (m_TpStabilize.active) {
        if (m_TpStabilize.holdTicks > 0) {
            m_TpStabilize.holdTicks--;
            uintptr_t targetEnt = veh ? veh : ped;
            uintptr_t col = veh ? m_Mem.GetVehicleCollider(veh) : m_Mem.GetPedCollider(ped);
            SyncEntityMatrixAndCollider(targetEnt, col, m_TpStabilize.pos, Vec3{});
        }
        if (m_TpStabilize.fallShieldTicks > 0) {
            m_TpStabilize.fallShieldTicks--;
        }
        if (m_TpStabilize.holdTicks <= 0 && m_TpStabilize.fallShieldTicks <= 0) {
            m_TpStabilize.active = false;
        }
    }

    // External No-Clip / Super Run
    if (config.noClip) {
        uintptr_t ent = veh ? veh : ped;
        uintptr_t matPtr = m_Mem.ReadOr<uint32_t>(ent + off_12059::Entity_Matrix, 0);
        Matrix34 mat{};
        if (matPtr && m_Mem.Read(matPtr, mat)) {
            Vec3 delta{};
            if (IsTargetGameFocused()) {
                if (GetAsyncKeyState('W') & 0x8000) { delta.x += mat.at[0]; delta.y += mat.at[1]; delta.z += mat.at[2]; }
                if (GetAsyncKeyState('S') & 0x8000) { delta.x -= mat.at[0]; delta.y -= mat.at[1]; delta.z -= mat.at[2]; }
                if (GetAsyncKeyState('D') & 0x8000) { delta.x += mat.right[0]; delta.y += mat.right[1]; }
                if (GetAsyncKeyState('A') & 0x8000) { delta.x -= mat.right[0]; delta.y -= mat.right[1]; }
                if (GetAsyncKeyState(VK_SPACE) & 0x8000)   { delta.z += 1.0f; }
                if (GetAsyncKeyState(VK_CONTROL) & 0x8000) { delta.z -= 1.0f; }
            }
            float spd = config.noClipSpeed * ((IsTargetGameFocused() && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) ? 2.5f : 1.0f);
            Vec3 npos{ mat.pos[0] + delta.x * spd, mat.pos[1] + delta.y * spd, mat.pos[2] + delta.z * spd };
            uintptr_t col = veh ? m_Mem.GetVehicleCollider(veh) : m_Mem.GetPedCollider(ped);
            SyncEntityMatrixAndCollider(ent, col, npos, Vec3{});
        }
    } else if (config.superRun && !veh && !m_TpStabilize.holdTicks && IsTargetGameFocused() && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
        uint32_t ragdoll = m_Mem.ReadOr<uint32_t>(ped + off_12059::Ped_RagdollStatus, 0);
        uintptr_t matPtr = m_Mem.ReadOr<uint32_t>(ped + off_12059::Entity_Matrix, 0);
        uintptr_t col = m_Mem.GetPedCollider(ped);
        Matrix34 mat{};
        if (ragdoll == 0 && matPtr && col && m_Mem.Read(matPtr, mat)) {
            float dx = 0.0f, dy = 0.0f;
            bool w = (GetAsyncKeyState('W') & 0x8000) != 0;
            bool s = (GetAsyncKeyState('S') & 0x8000) != 0;
            bool d = (GetAsyncKeyState('D') & 0x8000) != 0;
            bool a = (GetAsyncKeyState('A') & 0x8000) != 0;
            if (w) { dx += mat.at[0];    dy += mat.at[1]; }
            if (s) { dx -= mat.at[0];    dy -= mat.at[1]; }
            if (d) { dx += mat.right[0]; dy += mat.right[1]; }
            if (a) { dx -= mat.right[0]; dy -= mat.right[1]; }
            if (!w && !s && !d && !a) {
                dx = mat.at[0]; dy = mat.at[1];
            }
            float len = std::sqrt(dx * dx + dy * dy);
            if (len > 0.01f) {
                dx /= len; dy /= len;
                float runSpd = std::clamp(config.superRunSpeed, 10.0f, 60.0f);

                uintptr_t p1 = m_Mem.ReadOr<uint32_t>(col + off_12059::Collider_Params1, 0);
                uintptr_t p2 = p1 ? m_Mem.ReadOr<uint32_t>(p1 + off_12059::ColliderParams1_Params2, 0) : 0;
                Vec3 curVel{};
                if (p2) m_Mem.Read(p2 + off_12059::ColliderParams2_Velocity, curVel);
                else m_Mem.Read(col + off_12059::Collider_PedVelocity, curVel);

                m_Mem.Write<float>(col + off_12059::Collider_MaxSpeed, std::max(120.0f, runSpd * 3.0f));
                Vec3 newVel{ dx * runSpd, dy * runSpd, curVel.z };
                m_Mem.Write(col + off_12059::Collider_PedVelocity, newVel);
                if (p2) {
                    m_Mem.Write(p2 + off_12059::ColliderParams2_Velocity, newVel);
                }

                // Smooth micro-step along horizontal direction so on-foot animation friction cannot cancel sprint speed
                float step = std::min(0.32f, runSpd * dt * 0.55f);
                Vec3 nextPos{ mat.pos[0] + dx * step, mat.pos[1] + dy * step, mat.pos[2] };
                m_Mem.Write(matPtr + 0x30, nextPos);
                m_Mem.Write(col + off_12059::Collider_Pos2, nextPos);
                m_Mem.Write(col + off_12059::Collider_Pos, nextPos);
                if (p2) m_Mem.Write(p2 + off_12059::ColliderParams2_Pos, nextPos);
            }
        }
    }

    // Vehicle
    telemetry.inVehicle = (veh != 0);
    if (veh) {
        telemetry.vehHealth = m_Mem.ReadOr<float>(veh + off_12059::Physical_Health, 0.0f);
        telemetry.vehEngineHealth = m_Mem.ReadOr<float>(veh + off_12059::Veh_EngineHealth, 0.0f);
        telemetry.vehSpeedKmh = 0.0f;
        if (uintptr_t col = m_Mem.GetVehicleCollider(veh)) {
            uintptr_t p1 = m_Mem.ReadOr<uint32_t>(col + off_12059::Collider_Params1, 0);
            uintptr_t p2 = p1 ? m_Mem.ReadOr<uint32_t>(p1 + off_12059::ColliderParams1_Params2, 0) : 0;
            if (p2) {
                Vec3 vel = m_Mem.ReadOr<Vec3>(p2 + off_12059::ColliderParams2_Velocity, {});
                telemetry.vehSpeedKmh = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z) * 3.6f;
            }
        }

        uint32_t vPhys = m_Mem.ReadOr<uint32_t>(veh + off_12059::Physical_Flags, 0);
        if (config.vehGodMode) {
            if ((vPhys & kAllProofs) != kAllProofs) {
                m_Mem.Write<uint32_t>(veh + off_12059::Physical_Flags, vPhys | kAllProofs);
            }
            if (telemetry.vehHealth < 1000.0f) m_Mem.Write<float>(veh + off_12059::Physical_Health, 1000.0f);
            if (telemetry.vehEngineHealth < 1000.0f) m_Mem.Write<float>(veh + off_12059::Veh_EngineHealth, 1000.0f);
            m_PrevVehGod = true;
        } else if (m_PrevVehGod) {
            m_Mem.Write<uint32_t>(veh + off_12059::Physical_Flags, vPhys & ~kAllProofs);
            m_PrevVehGod = false;
        }

        if (config.vehAutoRepair) {
            m_Mem.Write<float>(veh + off_12059::Physical_Health, 1000.0f);
            m_Mem.Write<float>(veh + off_12059::Veh_EngineHealth, 1000.0f);
            m_Mem.Write<float>(veh + off_12059::Veh_PetrolTankHealth, 1000.0f);
        }
        if (config.vehKeepClean) {
            m_Mem.Write<float>(veh + off_12059::Veh_DirtLevel, 0.0f);
        }
        if (config.vehNoDeform) {
            m_Mem.Write<float>(veh + off_12059::Veh_DeformationMult, 0.0f);
        }
        if (config.vehNoTyreBurst) {
            uint32_t vf = m_Mem.ReadOr<uint32_t>(veh + off_12059::Veh_Flags, 0);
            m_Mem.Write<uint32_t>(veh + off_12059::Veh_Flags, vf & ~(1u << 28));
        }
    }

    // Weapons
    UpdateWeaponMod(ped);

    // World
    if (config.freezeTime) {
        m_Mem.Write<uint32_t>(m_Mem.Addrs().clockHours, static_cast<uint32_t>(config.hour));
        m_Mem.Write<uint32_t>(m_Mem.Addrs().clockMinutes, static_cast<uint32_t>(config.minute));
        m_Mem.Write<uint32_t>(m_Mem.Addrs().clockForcedHours, static_cast<uint32_t>(config.hour));
        m_Mem.Write<uint32_t>(m_Mem.Addrs().clockForcedMinutes, static_cast<uint32_t>(config.minute));
    } else {
        m_Mem.Write<int32_t>(m_Mem.Addrs().clockForcedHours, -1);
        m_Mem.Write<int32_t>(m_Mem.Addrs().clockForcedMinutes, -1);
    }

    if (config.lockWeather) {
        uint32_t wid = kWeathers[std::clamp(config.weatherIdx, 0, static_cast<int>(std::size(kWeathers)) - 1)].id;
        m_Mem.Write<uint32_t>(m_Mem.Addrs().weatherForced, wid);
        m_Mem.Write<uint32_t>(m_Mem.Addrs().weatherOld, wid);
        m_Mem.Write<uint32_t>(m_Mem.Addrs().weatherNew, wid);
    }

    if (std::fabs(config.gameSpeed - 1.0f) > 0.01f) {
        m_Mem.Write<float>(m_Mem.Addrs().timeScale, std::clamp(config.gameSpeed, 0.1f, 4.0f));
        m_PrevTimeScaleDirty = true;
    } else if (m_PrevTimeScaleDirty) {
        m_Mem.Write<float>(m_Mem.Addrs().timeScale, 1.0f);
        m_PrevTimeScaleDirty = false;
    }
}

} // namespace gta4::ext

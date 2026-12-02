#include "features.h"
#include "native_invoker.h"
#include "../shared/gta4_enums.h"
#include "../shared/weapon_tuning.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <mutex>
#include <random>

namespace gta4::internal {

TrainerConfig g_Config{};
LiveTelemetry g_Telemetry{};

namespace {
struct PendingVehSpawn {
    uint32_t modelHash = 0;
    std::string labelZh;
    std::string labelEn;
    int framesLeft = 180;
};

struct PendingPedSpawn {
    uint32_t modelHash = 0;
    uint32_t weaponId = 15;
    int framesLeft = 180;
};

struct PendingTeleportJob {
    bool active = false;
    bool useGroundZ = true;
    bool inVehicle = false;
    float x = 0.0f;
    float y = 0.0f;
    float hintZ = 0.0f;
    int framesElapsed = 0;
    int maxFrames = 24;
    std::string label;
};

std::mutex g_ActionMutex;
std::deque<std::function<void()>> g_Actions;
std::deque<PendingVehSpawn> g_VehSpawns;
std::deque<PendingPedSpawn> g_PedSpawns;
PendingTeleportJob g_TpJob{};
std::vector<int32_t> g_SpawnedVehicles;
std::vector<int32_t> g_SpawnedBodyguards;
int32_t g_BodyguardGroup = 0;
SavedWeaponDefaults g_WeaponDefaults[60];
uint32_t g_LastRainbowTick = 0;
uint32_t g_LastBoostTick = 0;
uint32_t g_LastJumpTick = 0;
uint32_t g_LastSpecialAmmoTick = 0;
uint32_t g_LastTpGunTick = 0;
bool g_PrevAnyWeaponMod = false;
uint32_t g_WeaponSweepTick = 0;

int32_t RandomCarColorIndex() {
    thread_local std::mt19937 rng(GetTickCount());
    std::uniform_int_distribution<int32_t> dist(0, 133);
    return dist(rng);
}

bool GetPlayerHandles(uint32_t& outPlayerId, int32_t& outPedHandle) {
    outPlayerId = natives::GetPlayerId();
    outPedHandle = 0;
    natives::GetPlayerChar(outPlayerId, &outPedHandle);
    return outPedHandle != 0;
}

uintptr_t ResolveActiveCWeapon(uintptr_t playerPed, uint32_t& outSlot, uintptr_t& outSlotPtr) {
    outSlot = 0;
    outSlotPtr = 0;
    if (!playerPed) return 0;
    uintptr_t wepData = playerPed + off_12059::Ped_WeaponData;
    outSlot = *reinterpret_cast<uint32_t*>(wepData + off_12059::PedWeapons_ActiveSlot);
    if (outSlot < 12) {
        outSlotPtr = wepData + off_12059::PedWeapons_Slots + outSlot * off_12059::PedWeapons_SlotStride;
    }
    uintptr_t wepObj = *reinterpret_cast<uintptr_t*>(wepData + off_12059::PedWeapons_WeaponObject);
    if (wepObj) {
        return *reinterpret_cast<uintptr_t*>(wepObj + off_12059::WeaponObj_CWeapon);
    }
    if (outSlot == 0 || outSlot == 10) {
        return *reinterpret_cast<uintptr_t*>(wepData + off_12059::PedWeapons_FallbackWeapon);
    }
    return 0;
}

void MovePlayerOrVehDirect(int32_t pedHandle, float x, float y, float z, bool freeze) {
    if (natives::IsCharInAnyCar(pedHandle)) {
        int32_t veh = 0;
        natives::GetCarCharIsUsing(pedHandle, &veh);
        if (veh) {
            natives::SetCarCoordinates(veh, x, y, z);
            natives::FreezeCarPosition(veh, freeze);
            return;
        }
    }
    natives::SetCharCoordinatesNoOffset(pedHandle, x, y, z);
    natives::FreezeCharPosition(pedHandle, freeze);
    if (!freeze) {
        natives::SetCharVelocity(pedHandle, 0.0f, 0.0f, 0.0f);
    }
}

void DoTeleportInternal(int32_t pedHandle, float x, float y, float z, bool useGroundZ) {
    g_TpJob.active = true;
    g_TpJob.useGroundZ = useGroundZ;
    g_TpJob.inVehicle = natives::IsCharInAnyCar(pedHandle);
    g_TpJob.x = x;
    g_TpJob.y = y;
    g_TpJob.hintZ = z;
    g_TpJob.framesElapsed = 0;
    g_TpJob.maxFrames = useGroundZ ? 25 : 8;

    float initialZ = useGroundZ ? std::max(z, 65.0f) : z;
    natives::RequestCollisionAtPosn(x, y, z);
    natives::LoadScene(x, y, z);
    MovePlayerOrVehDirect(pedHandle, x, y, initialZ, true);
}

void ProcessPendingTeleport(int32_t pedHandle) {
    if (!g_TpJob.active) return;
    g_TpJob.framesElapsed++;

    natives::RequestCollisionAtPosn(g_TpJob.x, g_TpJob.y, g_TpJob.hintZ);

    if (g_TpJob.useGroundZ && g_TpJob.framesElapsed >= 5) {
        static constexpr float kProbeHeights[] = { 800.0f, 450.0f, 220.0f, 110.0f, 55.0f };
        for (float h : kProbeHeights) {
            float gz = 0.0f;
            if (natives::GetGroundZFor3dCoord(g_TpJob.x, g_TpJob.y, h, &gz) && gz > -15.0f && gz < 500.0f) {
                MovePlayerOrVehDirect(pedHandle, g_TpJob.x, g_TpJob.y, gz + 1.25f, false);
                g_TpJob.active = false;
                return;
            }
        }
    }

    if (g_TpJob.framesElapsed >= g_TpJob.maxFrames) {
        MovePlayerOrVehDirect(pedHandle, g_TpJob.x, g_TpJob.y, g_TpJob.hintZ + 1.0f, false);
        g_TpJob.active = false;
    }
}

void ProcessPendingSpawns(int32_t pedHandle) {
    if (!g_VehSpawns.empty()) {
        auto& job = g_VehSpawns.front();
        if (!natives::IsModelInCdimage(job.modelHash) || !natives::IsThisModelAVehicle(job.modelHash)) {
            char msgZh[128], msgEn[128];
            std::snprintf(msgZh, sizeof(msgZh), "无法刷出 [%s]: 当前章节未加载该 DLC 模型", job.labelZh.c_str());
            std::snprintf(msgEn, sizeof(msgEn), "Cannot spawn [%s]: DLC model not loaded in episode", job.labelEn.c_str());
            SetToast(msgZh, msgEn);
            g_VehSpawns.pop_front();
        } else {
            natives::RequestModel(job.modelHash);
            if (natives::HasModelLoaded(job.modelHash)) {
                float sx = 0.0f, sy = 0.0f, sz = 0.0f, hd = 0.0f;
                natives::GetOffsetFromCharInWorldCoords(pedHandle, 0.0f, 5.5f, 0.5f, &sx, &sy, &sz);
                natives::GetCharHeading(pedHandle, &hd);

                int32_t veh = 0;
                natives::CreateCar(job.modelHash, sx, sy, sz, &veh);
                if (veh) {
                    if (g_Config.spawnVehGod) {
                        natives::SetCarCanBeDamaged(veh, false);
                        natives::SetCarProofs(veh, true, true, true, true, true);
                    }
                    natives::SetVehicleDirtLevel(veh, 0.0f);
                    if (g_Config.spawnInVehicle) {
                        natives::TaskWarpCharIntoCarAsDriver(pedHandle, veh);
                    }
                    g_SpawnedVehicles.push_back(veh);
                    natives::MarkCarAsNoLongerNeeded(&veh);
                    char msgZh[128], msgEn[128];
                    std::snprintf(msgZh, sizeof(msgZh), "已刷出载具: %s", job.labelZh.c_str());
                    std::snprintf(msgEn, sizeof(msgEn), "Spawned vehicle: %s", job.labelEn.c_str());
                    SetToast(msgZh, msgEn);
                } else {
                    SetToast("刷出载具失败：CreateCar 返回空句柄", "Spawn failed: CreateCar returned null");
                }
                natives::MarkModelAsNoLongerNeeded(job.modelHash);
                g_VehSpawns.pop_front();
            } else if (--job.framesLeft <= 0) {
                natives::MarkModelAsNoLongerNeeded(job.modelHash);
                SetToast("刷车超时：当前章节可能未包含此模型", "Vehicle spawn timed out (model unavailable)");
                g_VehSpawns.pop_front();
            }
        }
    }

    if (!g_PedSpawns.empty()) {
        auto& job = g_PedSpawns.front();
        if (!natives::IsModelInCdimage(job.modelHash)) {
            SetToast("无法刷出保镖：当前章节未包含该角色模型", "Cannot spawn bodyguard: model unavailable");
            g_PedSpawns.pop_front();
        } else {
            natives::RequestModel(job.modelHash);
            if (natives::HasModelLoaded(job.modelHash)) {
                float sx = 0.0f, sy = 0.0f, sz = 0.0f;
                natives::GetOffsetFromCharInWorldCoords(pedHandle, 1.5f, 2.5f, 0.5f, &sx, &sy, &sz);
                int32_t guard = 0;
                natives::CreateChar(0, job.modelHash, sx, sy, sz, &guard);
                if (guard) {
                    if (!g_BodyguardGroup) {
                        natives::CreateGroup(false, &g_BodyguardGroup);
                        if (g_BodyguardGroup) {
                            natives::SetGroupLeader(g_BodyguardGroup, pedHandle);
                        }
                    }
                    if (g_BodyguardGroup) {
                        natives::SetGroupLeader(g_BodyguardGroup, pedHandle);
                        natives::SetGroupMember(g_BodyguardGroup, guard);
                    }
                    natives::GiveWeaponToChar(guard, job.weaponId, 999, true);
                    natives::SetCharHealth(guard, 500);
                    g_SpawnedBodyguards.push_back(guard);
                    SetToast("已刷出保镖并编入护卫小队", "Bodyguard spawned and added to squad");
                }
                natives::MarkModelAsNoLongerNeeded(job.modelHash);
                g_PedSpawns.pop_front();
            } else if (--job.framesLeft <= 0) {
                natives::MarkModelAsNoLongerNeeded(job.modelHash);
                SetToast("刷出保镖超时", "Bodyguard spawn timed out");
                g_PedSpawns.pop_front();
            }
        }
    }
}

void UpdateTelemetry(uintptr_t playerInfo, uintptr_t playerPed, int32_t pedHandle) {
    g_Telemetry.inGame = (playerInfo != 0 && playerPed != 0);
    if (!g_Telemetry.inGame) return;
    g_Telemetry.currentEpisode = natives::GetCurrentEpisode();

    float x = 0.0f, y = 0.0f, z = 0.0f, h = 0.0f;
    natives::GetCharCoordinates(pedHandle, &x, &y, &z);
    natives::GetCharHeading(pedHandle, &h);
    g_Telemetry.posX = x;
    g_Telemetry.posY = y;
    g_Telemetry.posZ = z;
    g_Telemetry.heading = h;

    g_Telemetry.health    = *reinterpret_cast<float*>(playerPed + off_12059::Physical_Health);
    g_Telemetry.maxHealth = *reinterpret_cast<float*>(playerPed + off_12059::Ped_MaxHealth);
    g_Telemetry.armor     = *reinterpret_cast<float*>(playerPed + off_12059::Ped_Armour);
    g_Telemetry.money     = *reinterpret_cast<int32_t*>(playerInfo + off_12059::PlayerInfo_Money);
    g_Telemetry.wantedLevel = *reinterpret_cast<int32_t*>(playerInfo + off_12059::PlayerInfo_Wanted + off_12059::Wanted_WantedLevel);

    uintptr_t vehPtr = GetLocalPlayerVehicle();
    g_Telemetry.inVehicle = (vehPtr != 0);
    if (vehPtr) {
        g_Telemetry.vehHealth = *reinterpret_cast<float*>(vehPtr + off_12059::Physical_Health);
        g_Telemetry.vehEngineHealth = *reinterpret_cast<float*>(vehPtr + off_12059::Veh_EngineHealth);
        uintptr_t collider = 0;
        if (uintptr_t inst = *reinterpret_cast<uintptr_t*>(vehPtr + off_12059::Entity_InstGta)) {
            uint16_t lvlIdx = *reinterpret_cast<uint16_t*>(inst + 8);
            uintptr_t sim = *reinterpret_cast<uintptr_t*>(g_Globals.base + rva_12059::phSimulator_Ptr);
            if (sim && lvlIdx != 0xFFFF) {
                uintptr_t lvl = *reinterpret_cast<uintptr_t*>(sim + 4);
                uintptr_t arr = lvl ? *reinterpret_cast<uintptr_t*>(lvl + 0x80) : 0;
                if (arr) collider = *reinterpret_cast<uintptr_t*>(arr + lvlIdx * 4);
            }
        }
        if (collider) {
            uintptr_t p1 = *reinterpret_cast<uintptr_t*>(collider + off_12059::Collider_Params1);
            uintptr_t p2 = p1 ? *reinterpret_cast<uintptr_t*>(p1 + off_12059::ColliderParams1_Params2) : 0;
            if (p2) {
                Vec3 vel = *reinterpret_cast<Vec3*>(p2 + off_12059::ColliderParams2_Velocity);
                g_Telemetry.vehSpeedKmh = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z) * 3.6f;
            }
        }
    } else {
        g_Telemetry.vehSpeedKmh = 0.0f;
    }

    int32_t wpBlip = natives::GetFirstBlipInfoId(off_12059::Sprite_Waypoint);
    if (wpBlip && natives::DoesBlipExist(wpBlip)) {
        Vec3 wp{};
        natives::GetBlipCoords(wpBlip, &wp);
        g_Telemetry.hasWaypoint = true;
        g_Telemetry.wpX = wp.x;
        g_Telemetry.wpY = wp.y;
        g_Telemetry.wpZ = wp.z;
    } else {
        g_Telemetry.hasWaypoint = false;
    }
}

WeaponTuningOptions BuildWeaponOptions() {
    WeaponTuningOptions opt{};
    opt.infAmmo     = g_Config.infAmmo;
    opt.noReload    = g_Config.noReload;
    opt.fastReload  = g_Config.fastReload;
    opt.rapidFire   = g_Config.rapidFire;
    opt.superDamage = g_Config.superDamage;
    opt.zeroSpread  = g_Config.zeroSpread;
    return opt;
}

void ApplyWeaponInfoTuning(int32_t wType) {
    if (!g_Globals.weaponInfoArray || wType < 0 || wType >= 60) return;
    uintptr_t infoAddr = reinterpret_cast<uintptr_t>(g_Globals.weaponInfoArray) +
                         static_cast<uintptr_t>(wType) * off_12059::WeaponInfo_Stride;
    auto& def = g_WeaponDefaults[wType];
    CaptureWeaponDefaultsIfNeeded(infoAddr, def, [](uintptr_t addr, auto& outVal) {
        using ValT = std::remove_reference_t<decltype(outVal)>;
        outVal = *reinterpret_cast<const ValT*>(addr);
    });
    WriteWeaponInfoFromOptions(infoAddr, def, BuildWeaponOptions(), [](uintptr_t addr, const auto& val) {
        using ValT = std::decay_t<decltype(val)>;
        *reinterpret_cast<ValT*>(addr) = val;
    });
}

void ApplyWeaponTuning(uintptr_t playerPed) {
    const bool anyWeaponMod = BuildWeaponOptions().AnyActive();
    if (anyWeaponMod) {
        if (!g_PrevAnyWeaponMod || (g_WeaponSweepTick % 16) == 0) {
            for (int w = 0; w < 60; ++w) {
                ApplyWeaponInfoTuning(w);
            }
        }
        ++g_WeaponSweepTick;
        g_PrevAnyWeaponMod = true;
    } else if (g_PrevAnyWeaponMod) {
        for (int w = 0; w < 60; ++w) {
            if (g_WeaponDefaults[w].captured) ApplyWeaponInfoTuning(w);
        }
        g_PrevAnyWeaponMod = false;
    }

    uintptr_t wepData = playerPed + off_12059::Ped_WeaponData;
    for (int s = 0; s < 12; ++s) {
        uintptr_t slotPtr = wepData + off_12059::PedWeapons_Slots + static_cast<uintptr_t>(s) * off_12059::PedWeapons_SlotStride;
        int32_t slotWep = *reinterpret_cast<int32_t*>(slotPtr);
        if (slotWep > 0 && slotWep < 60) {
            if (g_Config.infAmmo) {
                uint32_t* slotAmmo = reinterpret_cast<uint32_t*>(slotPtr + 4);
                if (*slotAmmo < 9999) *slotAmmo = 9999;
            }
            if (anyWeaponMod) ApplyWeaponInfoTuning(slotWep);
        }
    }

    uint32_t activeSlot = 0;
    uintptr_t activeSlotPtr = 0;
    uintptr_t curWeapon = ResolveActiveCWeapon(playerPed, activeSlot, activeSlotPtr);
    if (!curWeapon) return;
    int32_t wType = *reinterpret_cast<int32_t*>(curWeapon + off_12059::CWeapon_Type);
    if (wType < 0 || wType >= 60) return;

    if (anyWeaponMod) ApplyWeaponInfoTuning(wType);

    uint32_t totalAmmo = *reinterpret_cast<uint32_t*>(curWeapon + off_12059::CWeapon_AmmoTotal);
    if (wType > 0) {
        if (g_Config.infAmmo) {
            *reinterpret_cast<uint32_t*>(curWeapon + off_12059::CWeapon_AmmoInClip) = 999;
            *reinterpret_cast<uint32_t*>(curWeapon + off_12059::CWeapon_AmmoTotal)  = 9999;
            totalAmmo = 9999;
            if (activeSlotPtr) {
                *reinterpret_cast<uint32_t*>(activeSlotPtr + 4) = 9999;
            }
        } else if (g_Config.noReload || g_Config.rapidFire) {
            uint32_t wantClip = std::min<uint32_t>(totalAmmo, 999u);
            uint32_t* pClip = reinterpret_cast<uint32_t*>(curWeapon + off_12059::CWeapon_AmmoInClip);
            if (wantClip > 0 && *pClip < wantClip) {
                *pClip = wantClip;
            }
        }
    }

    uint32_t* pState = reinterpret_cast<uint32_t*>(curWeapon + off_12059::CWeapon_State);
    uint32_t* pNextShot = reinterpret_cast<uint32_t*>(curWeapon + off_12059::CWeapon_NextShotTimeMs);
    if (g_Config.rapidFire) {
        *pNextShot = 0u;
        if (*pState != 0 && (wType == 0 || g_Config.infAmmo || totalAmmo > 0)) {
            *pState = 0u;
        }
    } else if ((g_Config.noReload || g_Config.infAmmo) && (*pState == 2u || *pState == 3u)) {
        *pNextShot = 0u;
        if (wType == 0 || g_Config.infAmmo || totalAmmo > 0) {
            *pState = 0u;
        }
    }
}
} // namespace

void SetToast(const char* zh, const char* en) {
    if (zh) std::snprintf(g_Telemetry.statusToastZh, sizeof(g_Telemetry.statusToastZh), "%s", zh);
    if (en) std::snprintf(g_Telemetry.statusToastEn, sizeof(g_Telemetry.statusToastEn), "%s", en);
    else if (zh) std::snprintf(g_Telemetry.statusToastEn, sizeof(g_Telemetry.statusToastEn), "%s", zh);
}

void PushScriptAction(std::function<void()> fn) {
    std::lock_guard<std::mutex> lock(g_ActionMutex);
    g_Actions.push_back(std::move(fn));
}

void QueueSpawnVehicle(uint32_t modelHash, const char* nameZh, const char* nameEn) {
    std::lock_guard<std::mutex> lock(g_ActionMutex);
    g_VehSpawns.push_back({ modelHash, nameZh ? nameZh : "载具", nameEn ? nameEn : (nameZh ? nameZh : "Vehicle"), 180 });
}

void QueueSpawnBodyguard(uint32_t modelHash, uint32_t weaponId) {
    std::lock_guard<std::mutex> lock(g_ActionMutex);
    g_PedSpawns.push_back({ modelHash, weaponId, 180 });
}

void QueueTeleport(float x, float y, float z, bool useGroundZ, const char* labelZh, const char* labelEn) {
    std::string lZh = labelZh ? labelZh : "目标位置";
    std::string lEn = labelEn ? labelEn : (labelZh ? labelZh : "Target");
    PushScriptAction([x, y, z, useGroundZ, lZh, lEn]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        DoTeleportInternal(ped, x, y, z, useGroundZ);
        char msgZh[128], msgEn[128];
        std::snprintf(msgZh, sizeof(msgZh), "已传送至: %s", lZh.c_str());
        std::snprintf(msgEn, sizeof(msgEn), "Teleported to: %s", lEn.c_str());
        SetToast(msgZh, msgEn);
    });
}

void QueueTeleportWaypoint() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        int32_t blip = natives::GetFirstBlipInfoId(off_12059::Sprite_Waypoint);
        if (!blip || !natives::DoesBlipExist(blip)) {
            SetToast("未检测到地图标记点，请先在地图上打标", "No waypoint found; set a map marker first");
            return;
        }
        Vec3 wp{};
        natives::GetBlipCoords(blip, &wp);
        DoTeleportInternal(ped, wp.x, wp.y, wp.z, true);
        SetToast("已传送至地图标记点", "Teleported to waypoint");
    });
}

void QueueGiveAllWeapons() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        for (const auto& w : kWeapons) {
            natives::GiveWeaponToChar(ped, w.id, w.ammo, false);
        }
        SetToast("已发放全套武器（含 DLC 武器）", "All weapons granted (incl. DLC)");
    });
}

void QueueRemoveAllWeapons() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        natives::RemoveAllCharWeapons(ped);
        SetToast("已清空当前武器", "All weapons removed");
    });
}

void QueueAddMoney(int32_t amount) {
    PushScriptAction([amount]() {
        uint32_t pid = natives::GetPlayerId();
        natives::AddScore(pid, amount);
        SetToast("金钱已增加", "Cash added");
    });
}

void QueueSetMoney(int32_t amount) {
    PushScriptAction([amount]() {
        uintptr_t pi = GetLocalPlayerInfo();
        if (pi) {
            *reinterpret_cast<int32_t*>(pi + off_12059::PlayerInfo_Money) = std::clamp(amount, 0, 999999999);
            SetToast("已设置现金金额", "Cash amount updated");
        }
    });
}

void QueueClearCheatedFlag() {
    PushScriptAction([]() {
        if (g_Globals.hasPlayerCheated) {
            *g_Globals.hasPlayerCheated = 0;
            SetToast("已清除作弊标记 (保护成就)", "Cheated flag cleared");
        }
    });
}

void QueueFixAndCleanVehicle() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        if (natives::IsCharInAnyCar(ped)) {
            int32_t veh = 0;
            natives::GetCarCharIsUsing(ped, &veh);
            if (veh) {
                natives::FixCar(veh);
                natives::SetVehicleDirtLevel(veh, 0.0f);
                SetToast("当前载具已全面修复并清洗", "Vehicle repaired and cleaned");
                return;
            }
        }
        SetToast("请先坐进一辆载具", "Enter a vehicle first");
    });
}

void QueueRandomVehicleColor() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        if (natives::IsCharInAnyCar(ped)) {
            int32_t veh = 0;
            natives::GetCarCharIsUsing(ped, &veh);
            if (veh) {
                int32_t c1 = RandomCarColorIndex();
                int32_t c2 = RandomCarColorIndex();
                natives::ChangeCarColour(veh, c1, c2);
                SetToast("已随机切换车漆颜色", "Applied random vehicle paint");
            }
        }
    });
}

void QueueExplodeNearbyVehicles() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        float px = 0, py = 0, pz = 0;
        natives::GetCharCoordinates(ped, &px, &py, &pz);
        int32_t curVeh = 0;
        if (natives::IsCharInAnyCar(ped)) natives::GetCarCharIsUsing(ped, &curVeh);
        int32_t closest = natives::GetClosestCar(px, py, pz, 80.0f, false, 70);
        if (closest && closest != curVeh) {
            natives::ExplodeCar(closest);
            SetToast("已引爆附近载具", "Exploded nearby vehicle");
        } else {
            SetToast("附近未发现其他载具", "No other vehicles nearby");
        }
    });
}

void QueueClearAreaPeds() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        for (int32_t v : g_SpawnedVehicles) {
            int32_t tmp = v;
            natives::DeleteCar(&tmp);
        }
        g_SpawnedVehicles.clear();
        for (int32_t g : g_SpawnedBodyguards) {
            int32_t tmp = g;
            natives::DeleteChar(&tmp);
        }
        g_SpawnedBodyguards.clear();
        SetToast("已清理本修改器刷出的载具与保镖", "Cleared spawned vehicles & bodyguards");
    });
}

void QueueSuicide() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        g_Config.godMode = false;
        natives::SetCharInvincible(ped, false);
        natives::SetCharHealth(ped, 0);
        SetToast("已自杀重置状态", "Player reset (suicide)");
    });
}

void QueueRefillHealthArmor() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        natives::SetCharHealth(ped, 200);
        uint32_t armor = 0;
        natives::GetCharArmour(ped, &armor);
        if (armor < 100) natives::AddArmourToChar(ped, 100 - armor);
        SetToast("生命值与护甲已补满", "Health & armor refilled");
    });
}

void QueueSetWanted(int level) {
    PushScriptAction([level]() {
        uint32_t pid = natives::GetPlayerId();
        if (level <= 0) {
            natives::ClearWantedLevel(pid);
            SetToast("已消除通缉星级", "Wanted level cleared");
        } else {
            int s = std::clamp(level, 1, 6);
            natives::AlterWantedLevel(pid, static_cast<uint32_t>(s));
            char msgZh[64], msgEn[64];
            std::snprintf(msgZh, sizeof(msgZh), "通缉等级已设为 %d 星", s);
            std::snprintf(msgEn, sizeof(msgEn), "Wanted level set to %d star(s)", s);
            SetToast(msgZh, msgEn);
        }
    });
}

void QueueSetTime(int hour, int minute) {
    PushScriptAction([hour, minute]() {
        natives::SetTimeOfDay(static_cast<uint32_t>(std::clamp(hour, 0, 23)),
                              static_cast<uint32_t>(std::clamp(minute, 0, 59)));
        SetToast("时间已修改", "Time updated");
    });
}

void QueueSetWeather(uint32_t weatherId) {
    PushScriptAction([weatherId]() {
        natives::ForceWeatherNow(weatherId);
        SetToast("天气已切换", "Weather updated");
    });
}

void OnScriptTick() {
    if (g_Globals.userPause && *g_Globals.userPause) return;

    // Ensure valid currentThreadPtr when calling natives outside native script execution
    static uint8_t s_DummyThread[512] = {};
    uintptr_t savedThread = g_Globals.currentThreadPtr ? *g_Globals.currentThreadPtr : 0;
    bool swappedThread = false;
    if (g_Globals.currentThreadPtr && savedThread == 0) {
        *g_Globals.currentThreadPtr = reinterpret_cast<uintptr_t>(s_DummyThread);
        swappedThread = true;
    }

    uintptr_t playerInfo = GetLocalPlayerInfo();
    uintptr_t playerPed  = GetLocalPlayerPed();
    uint32_t pid = 0;
    int32_t pedHandle = 0;

    if (playerInfo && playerPed && GetPlayerHandles(pid, pedHandle)) {
        // 1. Drain queued one-shot actions
        std::deque<std::function<void()>> localActions;
        {
            std::lock_guard<std::mutex> lock(g_ActionMutex);
            localActions.swap(g_Actions);
        }
        for (auto& act : localActions) {
            act();
        }
        ProcessPendingSpawns(pedHandle);
        ProcessPendingTeleport(pedHandle);

        // 2. Self continuous options
        natives::SetCharInvincible(pedHandle, g_Config.godMode);
        natives::SetCharProofs(pedHandle, g_Config.godMode, g_Config.godMode, g_Config.godMode, g_Config.godMode, g_Config.godMode);
        natives::SetCharSuffersCriticalHits(pedHandle, !g_Config.antiHeadshot && !g_Config.godMode);
        if (g_Config.godMode || g_Config.autoHeal) {
            float hp = *reinterpret_cast<float*>(playerPed + off_12059::Physical_Health);
            if (hp < 200.0f) natives::SetCharHealth(pedHandle, 200);
        }
        if (g_Config.autoHeal) {
            float arm = *reinterpret_cast<float*>(playerPed + off_12059::Ped_Armour);
            if (arm < 100.0f) natives::AddArmourToChar(pedHandle, static_cast<uint32_t>(100.0f - arm));
        }

        natives::SetPlayerNeverGetsTired(pid, g_Config.neverTired);
        if (g_Config.neverTired) {
            *reinterpret_cast<uint8_t*>(playerInfo + off_12059::PlayerInfo_NeverTired) = 1;
            *reinterpret_cast<float*>(playerInfo + off_12059::PlayerInfo_Stamina) = 1000.0f;
        }

        if (g_Config.neverWanted) {
            natives::ClearWantedLevel(pid);
            natives::SetMaxWantedLevel(0);
        } else {
            if (g_Globals.maxWantedLevel && *g_Globals.maxWantedLevel == 0) {
                natives::SetMaxWantedLevel(6);
            }
            if (g_Config.lockWanted) {
                natives::AlterWantedLevel(pid, static_cast<uint32_t>(std::clamp(g_Config.wantedTarget, 0, 6)));
            }
        }

        natives::SetPoliceIgnorePlayer(pid, g_Config.policeIgnore);
        natives::SetEveryoneIgnorePlayer(pid, g_Config.everyoneIgnore);
        natives::SetCharVisible(pedHandle, !g_Config.invisible);
        natives::SetCharCanBeKnockedOffBike(pedHandle, !g_Config.noRagdoll);
        if (g_Config.noRagdoll) {
            natives::UnlockRagdoll(pedHandle, false);
        }
        if (g_Config.noWindscreenFly) {
            uint32_t f2 = *reinterpret_cast<uint32_t*>(playerPed + off_12059::Ped_Flags2);
            *reinterpret_cast<uint32_t*>(playerPed + off_12059::Ped_Flags2) = (f2 & ~(1u << 8));
        }

        if (g_Config.superJump && (GetAsyncKeyState(VK_SPACE) & 0x8000)) {
            uint32_t now = GetTickCount();
            if (now - g_LastJumpTick > 450 && !natives::IsCharInAnyCar(pedHandle)) {
                g_LastJumpTick = now;
                natives::SetCharVelocity(pedHandle, 0.0f, 0.0f, 12.0f);
            }
        }
        if (g_Config.superRun && !natives::IsCharInAnyCar(pedHandle) && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
            float fx = 0, fy = 0, fz = 0, px = 0, py = 0, pz = 0;
            natives::GetCharCoordinates(pedHandle, &px, &py, &pz);
            natives::GetOffsetFromCharInWorldCoords(pedHandle, 0.0f, 1.0f, 0.0f, &fx, &fy, &fz);
            float vz = 0.0f;
            if (uintptr_t col = *reinterpret_cast<uintptr_t*>(playerPed + off_12059::Ped_Collider)) {
                vz = *reinterpret_cast<float*>(col + off_12059::Collider_PedVelocity + 8);
            }
            natives::SetCharVelocity(pedHandle, (fx - px) * 20.0f, (fy - py) * 20.0f, vz);
        }

        // 3. No-Clip free fly
        if (g_Config.noClip) {
            int32_t cam = 0;
            natives::GetGameCam(&cam);
            Vec3 rot{};
            if (cam) natives::GetCamRot(cam, &rot.x, &rot.y, &rot.z);
            float pitch = rot.x * 0.0174532925f;
            float yaw   = rot.z * 0.0174532925f;
            Vec3 fwd{ -std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), std::sin(pitch) };
            Vec3 right{ std::cos(yaw), std::sin(yaw), 0.0f };

            Vec3 move{};
            if (GetAsyncKeyState('W') & 0x8000) { move.x += fwd.x; move.y += fwd.y; move.z += fwd.z; }
            if (GetAsyncKeyState('S') & 0x8000) { move.x -= fwd.x; move.y -= fwd.y; move.z -= fwd.z; }
            if (GetAsyncKeyState('D') & 0x8000) { move.x += right.x; move.y += right.y; }
            if (GetAsyncKeyState('A') & 0x8000) { move.x -= right.x; move.y -= right.y; }
            if (GetAsyncKeyState(VK_SPACE) & 0x8000)   { move.z += 1.0f; }
            if (GetAsyncKeyState(VK_CONTROL) & 0x8000) { move.z -= 1.0f; }

            float spd = g_Config.noClipSpeed * ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 2.8f : 1.0f);
            float cx = 0, cy = 0, cz = 0;
            natives::GetCharCoordinates(pedHandle, &cx, &cy, &cz);
            if (natives::IsCharInAnyCar(pedHandle)) {
                int32_t veh = 0;
                natives::GetCarCharIsUsing(pedHandle, &veh);
                if (veh) {
                    natives::SetCarCoordinates(veh, cx + move.x * spd, cy + move.y * spd, cz + move.z * spd);
                }
            } else {
                natives::SetCharCoordinatesNoOffset(pedHandle, cx + move.x * spd, cy + move.y * spd, cz + move.z * spd);
                natives::SetCharVelocity(pedHandle, 0.0f, 0.0f, 0.0f);
            }
        }

        // 4. Vehicle continuous options
        if (natives::IsCharInAnyCar(pedHandle)) {
            int32_t vehHandle = 0;
            natives::GetCarCharIsUsing(pedHandle, &vehHandle);
            uintptr_t vehPtr = GetLocalPlayerVehicle();
            if (vehHandle) {
                natives::SetCarCanBeDamaged(vehHandle, !g_Config.vehGodMode);
                natives::SetCarProofs(vehHandle, g_Config.vehGodMode, g_Config.vehGodMode, g_Config.vehGodMode, g_Config.vehGodMode, g_Config.vehGodMode);
                if (g_Config.vehAutoRepair) {
                    natives::FixCar(vehHandle);
                }
                if (g_Config.vehKeepClean) {
                    natives::SetVehicleDirtLevel(vehHandle, 0.0f);
                }
                if (g_Config.vehRainbow) {
                    uint32_t now = GetTickCount();
                    if (now - g_LastRainbowTick > 180) {
                        g_LastRainbowTick = now;
                        natives::ChangeCarColour(vehHandle, RandomCarColorIndex(), RandomCarColorIndex());
                    }
                }
                if (g_Config.vehBoostHotkey && (GetAsyncKeyState(VK_NUMPAD9) & 0x8000)) {
                    uint32_t now = GetTickCount();
                    if (now - g_LastBoostTick > 120) {
                        g_LastBoostTick = now;
                        natives::SetCarForwardSpeed(vehHandle, g_Config.vehBoostSpeed);
                    }
                }
                if (g_Config.vehJumpHotkey && (GetAsyncKeyState(VK_NUMPAD3) & 0x8000)) {
                    uint32_t now = GetTickCount();
                    if (now - g_LastJumpTick > 400) {
                        g_LastJumpTick = now;
                        natives::ApplyForceToCar(vehHandle, 1, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f);
                    }
                }
                if (g_Config.vehFly) {
                    float spd = (GetAsyncKeyState('W') & 0x8000) ? 35.0f : 0.0f;
                    if (GetAsyncKeyState(VK_SPACE) & 0x8000) {
                        natives::ApplyForceToCar(vehHandle, 1, 0.0f, 0.0f, 0.25f, 0.0f, 0.0f, 0.0f);
                    }
                    if (spd > 0.0f) natives::SetCarForwardSpeed(vehHandle, spd);
                }
                if (vehPtr) {
                    if (g_Config.vehNoDeform) {
                        *reinterpret_cast<float*>(vehPtr + off_12059::Veh_DeformationMult) = 0.0f;
                    }
                    if (g_Config.vehNoTyreBurst) {
                        uint32_t vf = *reinterpret_cast<uint32_t*>(vehPtr + off_12059::Veh_Flags);
                        *reinterpret_cast<uint32_t*>(vehPtr + off_12059::Veh_Flags) = (vf & ~(1u << 28));
                    }
                }
            }
        }

        // 5. Weapons
        natives::SetPlayerFastReload(pid, g_Config.fastReload);
        ApplyWeaponTuning(playerPed);
        if ((g_Config.explosiveAmmo || g_Config.fireAmmo || g_Config.teleportGun) && natives::IsCharShooting(pedHandle)) {
            uint32_t now = GetTickCount();
            bool doExpl = (g_Config.explosiveAmmo || g_Config.fireAmmo) && (now - g_LastSpecialAmmoTick >= 60);
            bool doTp   = g_Config.teleportGun && (now - g_LastTpGunTick >= 180);
            Vec3 hit{};
            if ((doExpl || doTp) && RaycastFromCamera(350.0f, hit)) {
                if (doExpl) {
                    g_LastSpecialAmmoTick = now;
                    if (g_Config.explosiveAmmo) {
                        natives::AddExplosion(hit.x, hit.y, hit.z, 2 /*ROCKET*/, 4.5f, true, false, 0.5f);
                    }
                    if (g_Config.fireAmmo) {
                        natives::AddExplosion(hit.x, hit.y, hit.z, 1 /*MOLOTOV*/, 3.0f, true, false, 0.1f);
                    }
                }
                if (doTp) {
                    g_LastTpGunTick = now;
                    DoTeleportInternal(pedHandle, hit.x, hit.y, hit.z + 1.0f, false);
                }
            }
        }

        // 6. World continuous options
        if (g_Config.freezeTime) {
            uint32_t hh = static_cast<uint32_t>(std::clamp(g_Config.timeHour, 0, 23));
            uint32_t mm = static_cast<uint32_t>(std::clamp(g_Config.timeMinute, 0, 59));
            natives::SetTimeOfDay(hh, mm);
        }
        if (g_Config.lockWeather) {
            int wIdx = std::clamp(g_Config.weatherIndex, 0, static_cast<int>(std::size(kWeathers)) - 1);
            natives::ForceWeatherNow(kWeathers[wIdx].id);
        }
        static float s_LastGameSpeed = 1.0f;
        if (g_Globals.timeScale && (std::fabs(g_Config.gameSpeed - 1.0f) > 0.01f || std::fabs(s_LastGameSpeed - 1.0f) > 0.01f)) {
            float clampedSpeed = std::clamp(g_Config.gameSpeed, 0.1f, 4.0f);
            *g_Globals.timeScale = clampedSpeed;
            s_LastGameSpeed = clampedSpeed;
        }
        if (std::fabs(g_Config.carDensity - 1.0f) > 0.01f) {
            natives::SetCarDensityMultiplier(g_Config.carDensity);
        }
        if (std::fabs(g_Config.pedDensity - 1.0f) > 0.01f) {
            natives::SetPedDensityMultiplier(g_Config.pedDensity);
        }

        UpdateTelemetry(playerInfo, playerPed, pedHandle);
    } else {
        g_Telemetry.inGame = false;
    }

    if (swappedThread && g_Globals.currentThreadPtr) {
        *g_Globals.currentThreadPtr = savedThread;
    }
}

void CleanupMemoryPatchesOnUnload() {
    {
        std::lock_guard<std::mutex> lock(g_ActionMutex);
        g_Actions.clear();
        g_VehSpawns.clear();
        g_PedSpawns.clear();
    }
    if (g_Globals.weaponInfoArray) {
        WeaponTuningOptions emptyOpt{};
        for (int w = 0; w < 60; ++w) {
            if (!g_WeaponDefaults[w].captured) continue;
            uintptr_t infoAddr = reinterpret_cast<uintptr_t>(g_Globals.weaponInfoArray) +
                                 static_cast<uintptr_t>(w) * off_12059::WeaponInfo_Stride;
            WriteWeaponInfoFromOptions(infoAddr, g_WeaponDefaults[w], emptyOpt, [](uintptr_t addr, const auto& val) {
                using ValT = std::decay_t<decltype(val)>;
                *reinterpret_cast<ValT*>(addr) = val;
            });
        }
    }
    if (g_Globals.timeScale) {
        *g_Globals.timeScale = 1.0f;
    }
}

} // namespace gta4::internal

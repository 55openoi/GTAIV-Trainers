#include "features.h"
#include "d3d9_overlay.h"
#include "native_invoker.h"
#include "../shared/gta4_enums.h"
#include "../shared/gta4_peds.h"
#include "../shared/weapon_tuning.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <mutex>
#include <random>
#include <unordered_map>
#include <unordered_set>

namespace gta4::internal {

TrainerConfig g_Config{};
LiveTelemetry g_Telemetry{};
CanPlayerFireFn     g_OrigCanPlayerFire     = nullptr;
FireGunProcessPedFn g_OrigFireGunProcessPed = nullptr;
FireGunTickFn       g_OrigFireGunTick       = nullptr;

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

struct SavedWeaponSlot {
    uint32_t id = 0;
    uint32_t ammo = 0;
};

struct PendingModelSwap {
    bool active = false;
    int phase = 0;       // 0 = prepare & request model, 1 = settle & swap
    int settleTicks = 0;
    int framesLeft = 240;
    uint32_t modelHash = 0;
    int32_t savedVeh = 0;
    std::string labelZh;
    std::string labelEn;
};

struct PendingVehicleRewarp {
    int32_t veh = 0;
    int delayTicks = 0;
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
PendingModelSwap g_ModelSwap{};
PendingVehicleRewarp g_PendingRewarp{};
PendingTeleportJob g_TpJob{};
std::vector<int32_t> g_SpawnedVehicles;
std::vector<int32_t> g_CannonVehicles;
std::vector<int32_t> g_SpawnedBodyguards;
std::unordered_set<int32_t> g_RiotTaggedPeds;
std::unordered_map<int32_t, uint32_t> g_RiotExitWait;
int32_t g_RiotDecisionMaker = 0;
int32_t g_BodyguardGroup = 0;
SavedWeaponDefaults g_WeaponDefaults[60];
uint32_t g_LastRainbowTick = 0;
uint32_t g_LastBoostTick = 0;
uint32_t g_LastJumpTick = 0;
uint32_t g_LastSpecialAmmoTick = 0;
uint32_t g_LastTpGunTick = 0;
uint32_t g_LastRapidFireShotTick = 0;
uint32_t g_LastRiotSweepTick = 0;
uint32_t g_LastHostileSweepTick = 0;
uint32_t g_LastPhysicsAuraTick = 0;
uint32_t g_LastSuperPunchTick = 0;
uint32_t g_LastCannonTick = 0;
uint32_t g_LastMeteorTick = 0;
uint32_t g_LastRagdollKeyTick = 0;
bool g_PrevAnyWeaponMod = false;
bool g_PrevRiotMode = false;
bool g_PrevRiotIgnorePlayer = true;
bool g_PrevZeroGravity = false;
bool g_PrevDrunkMode = false;
bool g_PrevMobileRadio = false;
uint32_t g_WeaponSweepTick = 0;
uint64_t g_LastRapidBurstQpc = 0;
uint64_t g_QpcFreq = 0;
bool g_LoggedProcessPedFire = false;
bool g_LoggedTickFire = false;

void WriteFeatureLog(const char* fmt, ...) {
    char msg[512] = {};
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);
    WriteOverlayLog("[Feat] %s", msg);
}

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
    if (outSlot < 11) {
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

bool ProcessPendingSpawns(int32_t pedHandle) {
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

    if (g_PendingRewarp.veh != 0) {
        if (--g_PendingRewarp.delayTicks <= 0) {
            bool vehValid = false;
            ForEachPoolEntry(g_Globals.vehiclePoolPtr, [&](int32_t v, uintptr_t) {
                if (v == g_PendingRewarp.veh) vehValid = true;
            });
            uint32_t curPid = 0;
            int32_t curPed = 0;
            if (vehValid && GetPlayerHandles(curPid, curPed) && !natives::IsCharInAnyCar(curPed)) {
                natives::TaskWarpCharIntoCarAsDriver(curPed, g_PendingRewarp.veh);
            }
            g_PendingRewarp.veh = 0;
        }
    }

    if (g_ModelSwap.active) {
        if (!natives::IsModelInCdimage(g_ModelSwap.modelHash) || !natives::IsThisModelAPed(g_ModelSwap.modelHash)) {
            char msgZh[128], msgEn[128];
            std::snprintf(msgZh, sizeof(msgZh), "无法切换 [%s]: 当前章节未包含该人物模型", g_ModelSwap.labelZh.c_str());
            std::snprintf(msgEn, sizeof(msgEn), "Cannot swap to [%s]: ped model not in episode", g_ModelSwap.labelEn.c_str());
            SetToast(msgZh, msgEn);
            g_ModelSwap.active = false;
            return false;
        }

        uint32_t curModel = 0;
        natives::GetCharModel(pedHandle, &curModel);
        if (g_ModelSwap.phase == 0 && curModel == g_ModelSwap.modelHash) {
            SetToast("当前已使用该人物模型", "Already using this player model");
            g_ModelSwap.active = false;
            return false;
        }

        natives::RequestModel(g_ModelSwap.modelHash);

        if (g_ModelSwap.phase == 0) {
            g_ModelSwap.savedVeh = 0;
            if (natives::IsCharInAnyCar(pedHandle)) {
                natives::GetCarCharIsUsing(pedHandle, &g_ModelSwap.savedVeh);
                float px = 0.0f, py = 0.0f, pz = 0.0f;
                natives::GetCharCoordinates(pedHandle, &px, &py, &pz);
                natives::ClearCharTasksImmediately(pedHandle);
                natives::SetCharCoordinatesNoOffset(pedHandle, px, py, pz + 0.6f);
            } else {
                natives::ClearCharTasksImmediately(pedHandle);
            }
            g_ModelSwap.settleTicks = 3;
            g_ModelSwap.phase = 1;
            return false;
        }

        if (g_ModelSwap.settleTicks > 0) {
            --g_ModelSwap.settleTicks;
            --g_ModelSwap.framesLeft;
            return false;
        }

        if (natives::HasModelLoaded(g_ModelSwap.modelHash)) {
            uint32_t pid = 0;
            int32_t oldPed = 0;
            if (GetPlayerHandles(pid, oldPed)) {
                if (natives::IsCharInAnyCar(oldPed)) {
                    if (g_ModelSwap.savedVeh == 0) {
                        natives::GetCarCharIsUsing(oldPed, &g_ModelSwap.savedVeh);
                    }
                    float px = 0.0f, py = 0.0f, pz = 0.0f;
                    natives::GetCharCoordinates(oldPed, &px, &py, &pz);
                    natives::ClearCharTasksImmediately(oldPed);
                    natives::SetCharCoordinatesNoOffset(oldPed, px, py, pz + 0.6f);
                    g_ModelSwap.settleTicks = 2;
                    return false;
                }

                uintptr_t oldPedPtr = GetLocalPlayerPed();
                float savedHp = oldPedPtr ? *reinterpret_cast<float*>(oldPedPtr + off_12059::Physical_Health) : 200.0f;
                float savedArm = oldPedPtr ? *reinterpret_cast<float*>(oldPedPtr + off_12059::Ped_Armour) : 0.0f;

                std::vector<SavedWeaponSlot> savedWeapons;
                for (uint32_t s = 0; s < 11; ++s) {
                    uint32_t wId = 0, wAmmo = 0, wModel = 0;
                    natives::GetCharWeaponInSlot(oldPed, s, &wId, &wAmmo, &wModel);
                    if (wId != 0) {
                        savedWeapons.push_back({ wId, std::max(wAmmo, 1u) });
                    }
                }
                uint32_t curWep = 0;
                natives::GetCurrentCharWeapon(oldPed, &curWep);

                WriteFeatureLog("Swapping player model: hash=0x%08X label=%s savedVeh=%d",
                                g_ModelSwap.modelHash, g_ModelSwap.labelEn.c_str(), g_ModelSwap.savedVeh);

                natives::ClearCharTasksImmediately(oldPed);
                natives::ChangePlayerModel(pid, g_ModelSwap.modelHash);
                natives::MarkModelAsNoLongerNeeded(g_ModelSwap.modelHash);

                int32_t newPed = 0;
                natives::GetPlayerChar(pid, &newPed);
                if (newPed) {
                    natives::SetCharDefaultComponentVariation(newPed);
                    if (savedHp > 105.0f) {
                        natives::SetCharHealth(newPed, static_cast<uint32_t>(std::clamp(savedHp, 105.0f, 500.0f)));
                    }
                    if (savedArm > 0.5f) {
                        natives::AddArmourToChar(newPed, static_cast<uint32_t>(std::clamp(savedArm, 0.0f, 100.0f)));
                    }
                    for (const auto& sw : savedWeapons) {
                        natives::GiveWeaponToChar(newPed, sw.id, sw.ammo, false);
                    }
                    if (curWep != 0) {
                        natives::SetCurrentCharWeapon(newPed, curWep, true);
                    }
                }
                if (g_ModelSwap.savedVeh != 0) {
                    g_PendingRewarp.veh = g_ModelSwap.savedVeh;
                    g_PendingRewarp.delayTicks = 4;
                }
                char msgZh[128], msgEn[128];
                std::snprintf(msgZh, sizeof(msgZh), "已切换人物模型: %s", g_ModelSwap.labelZh.c_str());
                std::snprintf(msgEn, sizeof(msgEn), "Player model changed: %s", g_ModelSwap.labelEn.c_str());
                SetToast(msgZh, msgEn);
                g_ModelSwap.active = false;
                return true;
            }
            g_ModelSwap.active = false;
        } else if (--g_ModelSwap.framesLeft <= 0) {
            natives::MarkModelAsNoLongerNeeded(g_ModelSwap.modelHash);
            SetToast("切换人物模型超时：资源未能加载", "Player model swap timed out");
            g_ModelSwap.active = false;
        }
    }
    return false;
}

void UpdateTelemetry(uintptr_t playerInfo, uintptr_t playerPed, int32_t pedHandle) {
    g_Telemetry.inGame = (playerInfo != 0 && playerPed != 0);
    if (!g_Telemetry.inGame) return;
    g_Telemetry.currentEpisode = natives::GetCurrentEpisode();
    natives::GetCharModel(pedHandle, &g_Telemetry.playerModelHash);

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
    for (int s = 0; s < 11; ++s) {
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

bool IsGameFocusedNow() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

bool IsPlayerHoldingFireTrigger() {
    if (IsOverlayMenuOpen() || IsUnloadRequested() || !IsGameFocusedNow()) return false;
    if (g_Globals.userPause && *g_Globals.userPause) return false;
    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
        return true;
    }
    uintptr_t playerPed = GetLocalPlayerPed();
    if (playerPed && g_Globals.pedGetPad) {
        using GetPadFn = uintptr_t(__thiscall*)(uintptr_t);
        uintptr_t pad = reinterpret_cast<GetPadFn>(g_Globals.pedGetPad)(playerPed);
        if (pad) {
            uint8_t atk = *reinterpret_cast<const uint8_t*>(pad + 0x26DEu) ^
                          *reinterpret_cast<const uint8_t*>(pad + 0x26DCu);
            if (atk > 0x7Fu) {
                return true;
            }
        }
    }
    return false;
}

uint64_t GetQpcNow(uint64_t& outFreq) {
    if (g_QpcFreq == 0) {
        LARGE_INTEGER freq{};
        QueryPerformanceFrequency(&freq);
        g_QpcFreq = static_cast<uint64_t>(freq.QuadPart > 0 ? freq.QuadPart : 1000);
    }
    outFreq = g_QpcFreq;
    LARGE_INTEGER nowQpc{};
    QueryPerformanceCounter(&nowQpc);
    return static_cast<uint64_t>(nowQpc.QuadPart);
}

bool FireWeaponDirectShot(uintptr_t playerPed, uintptr_t curWep, uintptr_t infoAddr) {
    if (!g_Globals.weaponFire || !playerPed || !curWep || !infoAddr) return false;

    uintptr_t wepObj = *reinterpret_cast<uintptr_t*>(playerPed + off_12059::Ped_WeaponData + off_12059::PedWeapons_WeaponObject);
    const Matrix34* wepMat = wepObj
        ? *reinterpret_cast<const Matrix34* const*>(wepObj + off_12059::Entity_Matrix)
        : nullptr;
    const Matrix34* pedMat = *reinterpret_cast<const Matrix34* const*>(playerPed + off_12059::Entity_Matrix);
    const Matrix34* useMat = wepMat ? wepMat : pedMat;
    if (!useMat) return false;

    alignas(16) float muzzle[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    if (wepMat && g_Globals.weaponGetMuzzlePos) {
        using GetMuzzleFn = void*(__thiscall*)(uintptr_t weapon, float* outVec4, const Matrix34* mat, int boneIdx);
        reinterpret_cast<GetMuzzleFn>(g_Globals.weaponGetMuzzlePos)(curWep, muzzle, wepMat, 3);
        muzzle[3] = 1.0f;
    } else {
        muzzle[0] = useMat->pos[0] + useMat->at[0] * 0.45f;
        muzzle[1] = useMat->pos[1] + useMat->at[1] * 0.45f;
        muzzle[2] = useMat->pos[2] + useMat->at[2] * 0.45f + (wepMat ? 0.0f : 0.50f);
    }

    float range = *reinterpret_cast<const float*>(infoAddr + off_12059::WeaponInfo_Range);
    if (!(range > 10.0f && range <= 500.0f)) range = 120.0f;

    alignas(16) float target[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    Vec3 camPos{}, camFwd{};
    if (GetCameraBasis(camPos, camFwd)) {
        float pedCamDist = 1.5f;
        if (pedMat) {
            float pdx = pedMat->pos[0] - camPos.x;
            float pdy = pedMat->pos[1] - camPos.y;
            float pdz = pedMat->pos[2] - camPos.z;
            pedCamDist = std::sqrt(pdx * pdx + pdy * pdy + pdz * pdz);
        }
        float startDist = std::clamp(pedCamDist + 0.55f, 1.2f, 12.0f);
        Vec3 aimPt{ camPos.x + camFwd.x * range, camPos.y + camFwd.y * range, camPos.z + camFwd.z * range };
        Vec3 hit{};
        if (RaycastFromCamera(range, hit, startDist)) {
            float hdx = hit.x - muzzle[0];
            float hdy = hit.y - muzzle[1];
            float hdz = hit.z - muzzle[2];
            if ((hdx * camFwd.x + hdy * camFwd.y + hdz * camFwd.z) > 0.75f) {
                aimPt = hit;
            }
        }
        float dx = aimPt.x - muzzle[0];
        float dy = aimPt.y - muzzle[1];
        float dz = aimPt.z - muzzle[2];
        float len = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (len > 0.05f) {
            float scale = range / len;
            target[0] = muzzle[0] + dx * scale;
            target[1] = muzzle[1] + dy * scale;
            target[2] = muzzle[2] + dz * scale;
        } else {
            target[0] = muzzle[0] + camFwd.x * range;
            target[1] = muzzle[1] + camFwd.y * range;
            target[2] = muzzle[2] + camFwd.z * range;
        }
    } else {
        target[0] = muzzle[0] + useMat->at[0] * range;
        target[1] = muzzle[1] + useMat->at[1] * range;
        target[2] = muzzle[2] + useMat->at[2] * range;
    }

    using WeaponFireFn = uint8_t(__thiscall*)(
        uintptr_t weapon,
        uintptr_t shooterPed,
        const Matrix34* weaponMatrix,
        const float* muzzlePos4,
        const float* targetPos4,
        uint32_t allowCooldownFire,
        void* targetEntity,
        uint32_t arg7,
        uint32_t arg8,
        float rangeOverride);
    auto fireFn = reinterpret_cast<WeaponFireFn>(g_Globals.weaponFire);
    uint8_t fired = fireFn(curWep, playerPed, useMat, muzzle, target, 1u, nullptr, 0u, 0u, -1.0f);
    *reinterpret_cast<uint32_t*>(curWep + off_12059::CWeapon_NextShotTimeMs) = 0u;
    *reinterpret_cast<uint32_t*>(curWep + off_12059::CWeapon_State) = 0u;
    if (fired) {
        g_LastRapidFireShotTick = GetTickCount();
    }
    return fired != 0;
}

bool PrepareWeaponForRapidShot(uintptr_t playerPed, uintptr_t& outCurWep, uint32_t& outFireType, uintptr_t& outInfoAddr) {
    outCurWep = 0;
    outFireType = 0;
    outInfoAddr = 0;
    if (!playerPed) return false;

    uint32_t slot = 0;
    uintptr_t slotPtr = 0;
    outCurWep = ResolveActiveCWeapon(playerPed, slot, slotPtr);
    if (!outCurWep) return false;

    uint32_t wType = *reinterpret_cast<uint32_t*>(outCurWep + off_12059::CWeapon_Type);
    if (wType == 0 || wType >= 60) return false;

    uintptr_t infoBase = reinterpret_cast<uintptr_t>(g_Globals.weaponInfoArray);
    if (!infoBase && g_Globals.base) {
        infoBase = g_Globals.base + rva_12059::CWeaponInfo_Array;
    }
    if (!infoBase) return false;

    outInfoAddr = infoBase + static_cast<uintptr_t>(wType) * off_12059::WeaponInfo_Stride;
    uint32_t flags = *reinterpret_cast<const uint32_t*>(outInfoAddr + off_12059::WeaponInfo_Flags);
    const bool isGunSlot = (slot >= 2u && slot <= 7u);
    if ((flags & 0x20u) == 0u && !isGunSlot) return false; // Non-gun (melee/thrown)

    outFireType = *reinterpret_cast<const uint32_t*>(outInfoAddr + off_12059::WeaponInfo_FireType);
    if (outFireType == 0u) {
        outFireType = (slot == 7u) ? 3u : 1u;
    }
    uint32_t* pClip      = reinterpret_cast<uint32_t*>(outCurWep + off_12059::CWeapon_AmmoInClip);
    uint32_t* pTotalAmmo = reinterpret_cast<uint32_t*>(outCurWep + off_12059::CWeapon_AmmoTotal);
    uint32_t* pState     = reinterpret_cast<uint32_t*>(outCurWep + off_12059::CWeapon_State);
    uint32_t* pNextShot  = reinterpret_cast<uint32_t*>(outCurWep + off_12059::CWeapon_NextShotTimeMs);
    uint16_t  clipSize   = *reinterpret_cast<const uint16_t*>(outInfoAddr + off_12059::WeaponInfo_ClipSize);

    if (g_Config.infAmmo && *pClip == 0) {
        *pClip = std::max<uint16_t>(clipSize, 1);
    } else if ((g_Config.noReload || g_Config.rapidFire) && *pClip == 0 && *pTotalAmmo > 0) {
        *pClip = std::min<uint32_t>(*pTotalAmmo, std::max<uint16_t>(clipSize, 1));
    }

    if (!g_Config.infAmmo && *pClip == 0) return false;

    *pNextShot = 0u;
    *pState    = 0u;
    return true;
}

bool IsSpawnedBodyguard(int32_t handle) {
    return std::find(g_SpawnedBodyguards.begin(), g_SpawnedBodyguards.end(), handle) != g_SpawnedBodyguards.end();
}

bool TryGetEntityCoords(uintptr_t entityPtr, Vec3& outPos) {
    if (!entityPtr) return false;
    Matrix34* mat = *reinterpret_cast<Matrix34**>(entityPtr + off_12059::Entity_Matrix);
    if (!mat) return false;
    outPos = { mat->pos[0], mat->pos[1], mat->pos[2] };
    return true;
}

bool IsPedAliveNpc(uintptr_t pedPtr, int32_t handle, int32_t selfHandle) {
    if (!pedPtr || handle == 0 || handle == selfHandle) return false;
    if (IsSpawnedBodyguard(handle)) return false;
    float hp = *reinterpret_cast<float*>(pedPtr + off_12059::Physical_Health);
    return hp > 10.0f;
}

float DistSq2D(const Vec3& a, const Vec3& b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

void SetAllRiotRelationships(bool enable, bool ignorePlayer) {
    uint32_t npcVsNpc = enable ? 5u : 3u; // 5=Hate, 3=Neutral
    for (uint32_t g1 = 1; g1 <= 30; ++g1) {
        for (uint32_t g2 = 1; g2 <= 30; ++g2) {
            if (g1 == g2) continue;
            natives::SetRelationship(npcVsNpc, g1, g2);
        }
        uint32_t vsPlayer = enable ? (ignorePlayer ? 1u : 5u) : 3u; // 1=Respect, 5=Hate, 3=Neutral
        natives::SetRelationship(vsPlayer, g1, 0u);
        natives::SetRelationship(vsPlayer, 0u, g1);
    }
}

void ApplyFunFeaturesTick(int32_t pedHandle) {
    Vec3 playerPos{};
    natives::GetCharCoordinates(pedHandle, &playerPos.x, &playerPos.y, &playerPos.z);
    uint32_t now = GetTickCount();

    // 1. Riot Mode (Aggressive All-City Chaos)
    if (g_Config.riotMode != g_PrevRiotMode || (g_Config.riotMode && g_Config.riotIgnorePlayer != g_PrevRiotIgnorePlayer)) {
        if (g_Config.riotMode && g_RiotDecisionMaker == 0) {
            natives::LoadCharDecisionMaker(2u, &g_RiotDecisionMaker); // 2 = m_tough.ped (doesn't flee gunfire)
        }
        SetAllRiotRelationships(g_Config.riotMode, g_Config.riotIgnorePlayer);
        if (g_Config.riotMode != g_PrevRiotMode) {
            WriteFeatureLog("Riot Mode %s (dm=%d ignorePlayer=%d)",
                            g_Config.riotMode ? "enabled" : "disabled",
                            g_RiotDecisionMaker,
                            g_Config.riotIgnorePlayer ? 1 : 0);
        }
        if (!g_Config.riotMode) {
            ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
                if (!IsPedAliveNpc(ptr, h, pedHandle)) return;
                if (g_RiotTaggedPeds.count(h)) {
                    natives::SetBlockingOfNonTemporaryEvents(h, false);
                    natives::SetCharKeepTask(h, false);
                    natives::ClearCharTasks(h);
                }
            });
            g_RiotTaggedPeds.clear();
            g_RiotExitWait.clear();
        }
        g_PrevRiotMode = g_Config.riotMode;
        g_PrevRiotIgnorePlayer = g_Config.riotIgnorePlayer;
    }

    if (g_Config.riotMode && (now - g_LastRiotSweepTick >= 400)) {
        g_LastRiotSweepTick = now;
        if (g_RiotTaggedPeds.size() > 512) g_RiotTaggedPeds.clear();
        if (g_RiotExitWait.size() > 512) g_RiotExitWait.clear();

        struct RiotCandidate {
            int32_t handle;
            float distSq;
            Vec3 pos;
            uint32_t faction;
            bool inCar;
        };
        std::vector<RiotCandidate> candidates;
        candidates.reserve(64);
        ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
            if (!IsPedAliveNpc(ptr, h, pedHandle)) return;
            Vec3 pos{};
            if (!TryGetEntityCoords(ptr, pos)) return;
            float d2 = DistSq2D(pos, playerPos);
            if (d2 > 110.0f * 110.0f) return;
            candidates.push_back({ h, d2, pos, static_cast<uint32_t>(h) % 6u, natives::IsCharInAnyCar(h) });
        });

        std::sort(candidates.begin(), candidates.end(), [](const RiotCandidate& a, const RiotCandidate& b) {
            return a.distSq < b.distSq;
        });
        if (candidates.size() > 48) {
            candidates.resize(48);
        }

        // Lethal firearms only (verified against shared/gta4_enums.h kWeapons / GTA IV IDs)
        static constexpr uint32_t kRiotWeapons[] = { 7, 9, 10, 12, 13, 14, 15 };
        for (const auto& c : candidates) {
            uint32_t curWep = 0;
            natives::GetCurrentCharWeapon(c.handle, &curWep);
            if (curWep <= 3) {
                uint32_t w = kRiotWeapons[static_cast<uint32_t>(c.handle) % (sizeof(kRiotWeapons) / sizeof(kRiotWeapons[0]))];
                natives::GiveWeaponToChar(c.handle, w, 250, true);
            }

            bool isFirstTag = (g_RiotTaggedPeds.count(c.handle) == 0);
            if (isFirstTag) {
                g_RiotTaggedPeds.insert(c.handle);
                natives::SetCharRelationshipGroup(c.handle, 23u + c.faction); // MISSION1..MISSION6
                if (g_RiotDecisionMaker != 0) {
                    natives::SetCharDecisionMaker(c.handle, g_RiotDecisionMaker);
                }
                natives::SetBlockingOfNonTemporaryEvents(c.handle, true);
                natives::SetCharKeepTask(c.handle, true);
                natives::SetSenseRange(c.handle, 120.0f);
            }

            natives::SetCharRelationship(c.handle, g_Config.riotIgnorePlayer ? 1u : 5u, 0u);

            if (c.inCar) {
                auto it = g_RiotExitWait.find(c.handle);
                if (it == g_RiotExitWait.end() || now >= it->second) {
                    natives::TaskLeaveAnyVehicle(c.handle);
                    g_RiotExitWait[c.handle] = now + 2600u;
                }
                continue;
            }

            if (isFirstTag || !natives::IsCharInCombat(c.handle)) {
                int32_t bestOnFoot = 0;
                float bestOnFootD2 = 1e30f;
                int32_t bestAny = 0;
                float bestAnyD2 = 1e30f;
                for (const auto& o : candidates) {
                    if (o.handle == c.handle || o.faction == c.faction) continue;
                    float dx = o.pos.x - c.pos.x;
                    float dy = o.pos.y - c.pos.y;
                    float d2 = dx * dx + dy * dy;
                    if (!o.inCar && d2 < bestOnFootD2) {
                        bestOnFootD2 = d2;
                        bestOnFoot = o.handle;
                    }
                    if (d2 < bestAnyD2) {
                        bestAnyD2 = d2;
                        bestAny = o.handle;
                    }
                }
                if (!g_Config.riotIgnorePlayer && c.distSq < bestOnFootD2) {
                    bestOnFoot = pedHandle;
                }
                int32_t bestTarget = bestOnFoot ? bestOnFoot : bestAny;
                if (bestTarget != 0) {
                    natives::ClearCharTasks(c.handle);
                    natives::TaskCombat(c.handle, bestTarget);
                } else {
                    natives::TaskCombatHatedTargetsAroundChar(c.handle, 120.0f);
                }
            }
        }
    }

    // 2. Hostile Pedestrians (Attack Player)
    if (g_Config.hostilePeds && (now - g_LastHostileSweepTick >= 850)) {
        g_LastHostileSweepTick = now;
        int engaged = 0;
        ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
            if (engaged >= 20 || !IsPedAliveNpc(ptr, h, pedHandle)) return;
            Vec3 pos{};
            if (!TryGetEntityCoords(ptr, pos) || DistSq2D(pos, playerPos) > 85.0f * 85.0f) return;
            uint32_t curWep = 0;
            natives::GetCurrentCharWeapon(h, &curWep);
            if (curWep == 0) {
                natives::GiveWeaponToChar(h, (h & 1) ? 7u : 12u, 200, true);
            }
            natives::SetCharRelationship(h, 5u, 0u);
            natives::TaskCombat(h, pedHandle);
            ++engaged;
        });
    }

    // 3. Forcefield Push / Black Hole Vortex
    if ((g_Config.forcefieldPush || g_Config.vortexPull) && (now - g_LastPhysicsAuraTick >= 110)) {
        g_LastPhysicsAuraTick = now;
        const bool pull = g_Config.vortexPull && !g_Config.forcefieldPush;
        const float maxR = pull ? 75.0f : 35.0f;
        const float maxRSq = maxR * maxR;

        ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
            if (!IsPedAliveNpc(ptr, h, pedHandle)) return;
            Vec3 pos{};
            if (!TryGetEntityCoords(ptr, pos)) return;
            float d2 = DistSq2D(pos, playerPos);
            if (d2 > maxRSq || d2 < 2.25f) return;
            float invDist = 1.0f / std::sqrt(d2 + 0.01f);
            float dx = (pos.x - playerPos.x) * invDist;
            float dy = (pos.y - playerPos.y) * invDist;
            natives::SwitchPedToRagdoll(h, 1500, 1500, 0);
            if (pull) {
                natives::SetCharVelocity(h, -dx * 16.0f - dy * 7.0f, -dy * 16.0f + dx * 7.0f, 5.5f);
            } else {
                natives::SetCharVelocity(h, dx * 24.0f, dy * 24.0f, 11.0f);
            }
        });

        int32_t selfVeh = 0;
        if (natives::IsCharInAnyCar(pedHandle)) natives::GetCarCharIsUsing(pedHandle, &selfVeh);
        ForEachPoolEntry(g_Globals.vehiclePoolPtr, [&](int32_t v, uintptr_t vPtr) {
            if (v == selfVeh) return;
            Vec3 pos{};
            if (!TryGetEntityCoords(vPtr, pos)) return;
            float d2 = DistSq2D(pos, playerPos);
            if (d2 > maxRSq || d2 < 9.0f) return;
            float invDist = 1.0f / std::sqrt(d2 + 0.01f);
            float dx = (pos.x - playerPos.x) * invDist;
            float dy = (pos.y - playerPos.y) * invDist;
            if (pull) {
                natives::ApplyForceToCar(v, 1, -dx * 0.45f - dy * 0.2f, -dy * 0.45f + dx * 0.2f, 0.22f, 0.0f, 0.0f, 0.0f);
            } else {
                natives::ApplyForceToCar(v, 1, dx * 0.85f, dy * 0.85f, 0.40f, 0.0f, 0.0f, 0.0f);
            }
        });
    }

    // 4. Super Punch / Explosive Melee
    if (g_Config.superPunch && !natives::IsCharInAnyCar(pedHandle) && IsPlayerHoldingFireTrigger() &&
        (now - g_LastSuperPunchTick >= 280)) {
        uint32_t curWep = 0;
        natives::GetCurrentCharWeapon(pedHandle, &curWep);
        if (curWep <= 3u) { // Unarmed, Baseball Bat, Pool Cue, Knife
            g_LastSuperPunchTick = now;
            Vec3 hitPos{};
            natives::GetOffsetFromCharInWorldCoords(pedHandle, 0.0f, 2.2f, 0.3f, &hitPos.x, &hitPos.y, &hitPos.z);
            float fx = hitPos.x - playerPos.x;
            float fy = hitPos.y - playerPos.y;
            float len = std::sqrt(fx * fx + fy * fy + 0.001f);
            fx /= len; fy /= len;

            int32_t closestPed = 0;
            if (natives::GetClosestChar(hitPos.x, hitPos.y, hitPos.z, 3.8f, false, false, &closestPed) &&
                closestPed && closestPed != pedHandle) {
                natives::SwitchPedToRagdoll(closestPed, 3000, 3000, 0);
                natives::SetCharVelocity(closestPed, fx * 34.0f, fy * 34.0f, 18.0f);
                Vec3 pPos{};
                natives::GetCharCoordinates(closestPed, &pPos.x, &pPos.y, &pPos.z);
                natives::AddExplosion(pPos.x, pPos.y, pPos.z, 2, 2.5f, true, false, 0.4f);
            }
            int32_t closestCar = natives::GetClosestCar(hitPos.x, hitPos.y, hitPos.z, 5.5f, false, 70);
            if (closestCar) {
                natives::ApplyForceToCar(closestCar, 1, fx * 1.4f, fy * 1.4f, 0.75f, 0.0f, 0.0f, 0.0f);
            }
        }
    }

    // 5. Vehicle Cannon
    if (g_Config.vehicleCannon && IsPlayerHoldingFireTrigger() && (now - g_LastCannonTick >= 350)) {
        static constexpr uint32_t kCannonModels[] = {
            0x18F25AC7u, // infernus
            0x3F637729u, // comet
            0xC1E908D2u, // banshee
            0x79FBB0C5u, // police
        };
        static uint32_t s_CannonIdx = 0;
        uint32_t modelHash = kCannonModels[s_CannonIdx % 4u];
        if (natives::IsModelInCdimage(modelHash)) {
            natives::RequestModel(modelHash);
            if (natives::HasModelLoaded(modelHash)) {
                Vec3 camPos{}, fwd{};
                if (GetCameraBasis(camPos, fwd)) {
                    g_LastCannonTick = now;
                    s_CannonIdx++;
                    float sx = playerPos.x + fwd.x * 5.0f;
                    float sy = playerPos.y + fwd.y * 5.0f;
                    float sz = playerPos.z + fwd.z * 3.5f + 1.0f;
                    int32_t veh = 0;
                    natives::CreateCar(modelHash, sx, sy, sz, &veh);
                    if (veh) {
                        while (g_CannonVehicles.size() >= 6) {
                            int32_t oldV = g_CannonVehicles.front();
                            g_CannonVehicles.erase(g_CannonVehicles.begin());
                            natives::DeleteCar(&oldV);
                        }
                        g_CannonVehicles.push_back(veh);
                        natives::SetCarForwardSpeed(veh, 85.0f);
                        natives::ApplyForceToCar(veh, 1, fwd.x * 1.8f, fwd.y * 1.8f, fwd.z * 1.8f + 0.15f, 0.0f, 0.0f, 0.0f);
                        natives::MarkCarAsNoLongerNeeded(&veh);
                    }
                    natives::MarkModelAsNoLongerNeeded(modelHash);
                }
            }
        }
    }

    // 6. Meteor / Airstrike Rain
    if (g_Config.meteorRain && (now - g_LastMeteorTick >= 240)) {
        g_LastMeteorTick = now;
        thread_local std::mt19937 rng(GetTickCount() ^ 0xA51F331u);
        std::uniform_real_distribution<float> angDist(0.0f, 6.2831853f);
        std::uniform_real_distribution<float> radDist(11.0f, 45.0f);
        float a = angDist(rng), r = radDist(rng);
        float tx = playerPos.x + std::cos(a) * r;
        float ty = playerPos.y + std::sin(a) * r;
        float tz = playerPos.z;
        natives::GetGroundZFor3dCoord(tx, ty, playerPos.z + 80.0f, &tz);
        natives::AddExplosion(tx, ty, tz, 2, 5.5f, true, false, 0.6f);
    }

    // 7. World & Player Fun Toggles
    if (g_Config.zeroGravity != g_PrevZeroGravity) {
        natives::SetGravityOff(g_Config.zeroGravity);
        g_PrevZeroGravity = g_Config.zeroGravity;
    } else if (g_Config.zeroGravity) {
        natives::SetGravityOff(true);
    }

    if (g_Config.drunkMode != g_PrevDrunkMode) {
        natives::SetCharDruggedUp(pedHandle, g_Config.drunkMode);
        g_PrevDrunkMode = g_Config.drunkMode;
    } else if (g_Config.drunkMode) {
        natives::SetCharDruggedUp(pedHandle, true);
    }

    if (g_Config.mobileRadio != g_PrevMobileRadio) {
        natives::SetMobileRadioEnabled(g_Config.mobileRadio);
        g_PrevMobileRadio = g_Config.mobileRadio;
    } else if (g_Config.mobileRadio) {
        natives::SetMobileRadioEnabled(true);
    }

    if (g_Config.ragdollHotkey && !IsOverlayMenuOpen() && IsGameFocusedNow() &&
        (GetAsyncKeyState('B') & 0x8000) && (now - g_LastRagdollKeyTick >= 600)) {
        g_LastRagdollKeyTick = now;
        natives::UnlockRagdoll(pedHandle, true);
        natives::SwitchPedToRagdoll(pedHandle, 2200, 2200, 0);
    }

    if (g_Config.customFov) {
        int32_t cam = 0;
        natives::GetGameCam(&cam);
        if (cam) {
            natives::SetCamFov(cam, std::clamp(g_Config.cameraFov, 25.0f, 115.0f));
        }
    }
}
void ExecuteRapidBurstIfReady(void* task, void* ped, uintptr_t playerPed, bool fromTickHook) {
    if (!g_Config.rapidFire || !task || !ped || !playerPed ||
        reinterpret_cast<uintptr_t>(ped) != playerPed || !g_Globals.fireGunDoFire ||
        !IsPlayerHoldingFireTrigger()) {
        return;
    }

    int32_t state = *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(task) + off_12059::FireGun_State);
    if (state < 1 || state > 6) {
        return;
    }

    uintptr_t curWep = 0, infoAddr = 0;
    uint32_t fireType = 0;
    if (!PrepareWeaponForRapidShot(playerPed, curWep, fireType, infoAddr)) {
        return;
    }

    uint32_t animFlags = *reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(task) + off_12059::FireGun_AnimFlags);
    if (fromTickHook && (animFlags & 0x200u)) {
        g_LastRapidFireShotTick = GetTickCount();
    }

    if (fromTickHook && !g_LoggedTickFire) {
        g_LoggedTickFire = true;
        WriteFeatureLog("RapidFire Tick hook active: state=%d fireType=%u animFlags=0x%X", state, fireType, animFlags);
    } else if (!fromTickHook && !g_LoggedProcessPedFire) {
        g_LoggedProcessPedFire = true;
        WriteFeatureLog("RapidFire ProcessPed hook active: state=%d fireType=%u animFlags=0x%X", state, fireType, animFlags);
    }

    // Deduplicate across ProcessPed, Tick, and OnScriptTick direct fallback.
    uint64_t freq = 1000;
    uint64_t nowTicks = GetQpcNow(freq);
    uint64_t minGap = std::max<uint64_t>(1, freq / ((fireType == 1u) ? 90u : 11u));
    if (g_LastRapidBurstQpc != 0 && (nowTicks - g_LastRapidBurstQpc) < minGap) {
        return;
    }
    g_LastRapidBurstQpc = nowTicks;

    int targetPerTick = (fireType == 1u) ? 2 : 1; // 2 rounds/tick for bullet weapons, 1/tick for projectiles
    int extraShots = (fromTickHook && (animFlags & 0x200u)) ? (targetPerTick - 1) : targetPerTick;

    using DoFireFn = void(__thiscall*)(void*, void*, int);
    auto doFire = reinterpret_cast<DoFireFn>(g_Globals.fireGunDoFire);
    for (int i = 0; i < extraShots; ++i) {
        if (!PrepareWeaponForRapidShot(playerPed, curWep, fireType, infoAddr)) break;
        doFire(task, ped, 0);
        uint32_t postState = *reinterpret_cast<uint32_t*>(curWep + off_12059::CWeapon_State);
        if (postState == 0u) {
            FireWeaponDirectShot(playerPed, curWep, infoAddr);
        } else {
            g_LastRapidFireShotTick = GetTickCount();
            *reinterpret_cast<uint32_t*>(curWep + off_12059::CWeapon_NextShotTimeMs) = 0u;
            *reinterpret_cast<uint32_t*>(curWep + off_12059::CWeapon_State) = 0u;
        }
    }
}

void RunOnFootRapidFireFallback(uintptr_t playerPed, int32_t pedHandle) {
    if (!g_Config.rapidFire || !playerPed || !pedHandle) return;

    static uint32_t s_LastDiagTick = 0;
    static int s_DiagCount = 0;
    auto logDiagOnce = [&](const char* reason) {
        uint32_t now = GetTickCount();
        if (s_DiagCount < 12 && (now - s_LastDiagTick) > 1500 &&
            (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 && !IsOverlayMenuOpen()) {
            s_LastDiagTick = now;
            ++s_DiagCount;
            uint32_t slot = 0;
            uintptr_t slotPtr = 0;
            uintptr_t cw = ResolveActiveCWeapon(playerPed, slot, slotPtr);
            uint32_t wt = cw ? *reinterpret_cast<const uint32_t*>(cw + off_12059::CWeapon_Type) : 0;
            uint32_t clip = cw ? *reinterpret_cast<const uint32_t*>(cw + off_12059::CWeapon_AmmoInClip) : 0;
            uintptr_t wi = reinterpret_cast<uintptr_t>(g_Globals.weaponInfoArray);
            uint32_t wflags = (wi && wt < 60) ? *reinterpret_cast<const uint32_t*>(wi + wt * off_12059::WeaponInfo_Stride + off_12059::WeaponInfo_Flags) : 0;
            WriteFeatureLog("RapidFire diag[%s]: focus=%d pause=%d flags3=0x%X inCar=%d curWep=%p slot=%u wType=%u clip=%u wi=%p wflags=0x%X",
                            reason, IsGameFocusedNow() ? 1 : 0,
                            (g_Globals.userPause && *g_Globals.userPause) ? 1 : 0,
                            *reinterpret_cast<const uint32_t*>(playerPed + off_12059::Ped_Flags3),
                            natives::IsCharInAnyCar(pedHandle) ? 1 : 0,
                            reinterpret_cast<void*>(cw), slot, wt, clip, reinterpret_cast<void*>(wi), wflags);
        }
    };

    uint32_t flags3 = *reinterpret_cast<const uint32_t*>(playerPed + off_12059::Ped_Flags3);
    if ((flags3 & 0x4u) != 0 || natives::IsCharInAnyCar(pedHandle)) {
        logDiagOnce("inCar");
        return;
    }

    uintptr_t instGta = *reinterpret_cast<const uintptr_t*>(playerPed + off_12059::Entity_InstGta);
    uintptr_t ragInst = *reinterpret_cast<const uintptr_t*>(playerPed + off_12059::Ped_RagdollInst);
    if (instGta != 0 && instGta == ragInst) {
        logDiagOnce("ragdoll");
        return; // Ragdoll uses engine path
    }

    float hp = *reinterpret_cast<const float*>(playerPed + off_12059::Physical_Health);
    if (hp <= 10.0f) {
        logDiagOnce("lowHp");
        return;
    }
    if (!IsPlayerHoldingFireTrigger()) {
        logDiagOnce("noTrigger");
        return;
    }

    uintptr_t curWep = 0, infoAddr = 0;
    uint32_t fireType = 0;
    if (!PrepareWeaponForRapidShot(playerPed, curWep, fireType, infoAddr)) {
        logDiagOnce("prepFail");
        return;
    }

    uint64_t freq = 1000;
    uint64_t nowTicks = GetQpcNow(freq);
    uint64_t minGap = std::max<uint64_t>(1, freq / ((fireType == 1u) ? 75u : 11u));
    if (g_LastRapidBurstQpc != 0 && (nowTicks - g_LastRapidBurstQpc) < minGap) {
        return;
    }
    g_LastRapidBurstQpc = nowTicks;

    static uint32_t s_LastLoggedWep = 0xFFFFFFFFu;
    uint32_t wType = *reinterpret_cast<const uint32_t*>(curWep + off_12059::CWeapon_Type);
    int count = (fireType == 1u) ? 2 : 1;
    for (int i = 0; i < count; ++i) {
        if (!PrepareWeaponForRapidShot(playerPed, curWep, fireType, infoAddr)) break;
        bool ok = FireWeaponDirectShot(playerPed, curWep, infoAddr);
        if (wType != s_LastLoggedWep) {
            s_LastLoggedWep = wType;
            WriteFeatureLog("RapidFire DirectShot wType=%u fireType=%u ok=%d", wType, fireType, ok ? 1 : 0);
        }
    }
}
} // namespace

uint8_t __cdecl HookedCanPlayerFire(int checkBoth) {
    uint8_t orig = g_OrigCanPlayerFire ? g_OrigCanPlayerFire(checkBoth) : 0;
    if (orig != 0 || !g_Config.rapidFire) {
        return orig;
    }
    uintptr_t playerPed = GetLocalPlayerPed();
    if (!playerPed) return 0;
    uint32_t flags3 = *reinterpret_cast<const uint32_t*>(playerPed + off_12059::Ped_Flags3);
    if ((flags3 & 0x4u) != 0) return 0;
    float hp = *reinterpret_cast<const float*>(playerPed + off_12059::Physical_Health);
    if (hp <= 10.0f) return 0;
    uintptr_t curWep = 0, infoAddr = 0;
    uint32_t fireType = 0;
    if (IsPlayerHoldingFireTrigger() && PrepareWeaponForRapidShot(playerPed, curWep, fireType, infoAddr)) {
        return 1;
    }
    return 0;
}

uint8_t __thiscall HookedFireGunProcessPed(void* task, void* ped) {
    uintptr_t playerPed = GetLocalPlayerPed();
    bool isPlayer = (g_Config.rapidFire && task && ped && playerPed &&
                     reinterpret_cast<uintptr_t>(ped) == playerPed);
    bool firingHeld = false;
    if (isPlayer) {
        auto* pShots = reinterpret_cast<int16_t*>(reinterpret_cast<uintptr_t>(task) + off_12059::FireGun_ShotsRemaining);
        uintptr_t curWep = 0, infoAddr = 0;
        uint32_t fireType = 0;
        firingHeld = IsPlayerHoldingFireTrigger() && PrepareWeaponForRapidShot(playerPed, curWep, fireType, infoAddr);
        if (firingHeld) {
            if (*pShots <= 1) {
                *pShots = 10;
            }
            *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(task) + off_12059::FireGun_FirePhase) = 0.0f;
        } else {
            if (*pShots > 1) {
                *pShots = 0;
            }
        }
    }
    uint8_t ret = g_OrigFireGunProcessPed ? g_OrigFireGunProcessPed(task, ped) : 1;
    if (isPlayer && firingHeld) {
        // Re-apply after State 0 FireGun_InitAnim overwrites FirePhase/ShotsRemaining/anim speed
        auto* pShots = reinterpret_cast<int16_t*>(reinterpret_cast<uintptr_t>(task) + off_12059::FireGun_ShotsRemaining);
        if (*pShots <= 1) *pShots = 10;
        *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(task) + off_12059::FireGun_FirePhase) = 0.0f;
        uintptr_t anim = *reinterpret_cast<const uintptr_t*>(reinterpret_cast<uintptr_t>(task) + off_12059::FireGun_AnimPtr);
        if (anim) {
            *reinterpret_cast<float*>(anim + off_12059::Anim_Speed) = 100.0f;
        }
        if (ret == 0) {
            ExecuteRapidBurstIfReady(task, ped, playerPed, false);
        }
    }
    return ret;
}

uint8_t __thiscall HookedFireGunTick(void* task, void* ped) {
    uint8_t ret = g_OrigFireGunTick ? g_OrigFireGunTick(task, ped) : 0;
    uintptr_t playerPed = GetLocalPlayerPed();
    ExecuteRapidBurstIfReady(task, ped, playerPed, true);
    return ret;
}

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
        Vec3 pPos{};
        natives::GetCharCoordinates(ped, &pPos.x, &pPos.y, &pPos.z);
        int32_t curVeh = 0;
        if (natives::IsCharInAnyCar(ped)) natives::GetCarCharIsUsing(ped, &curVeh);
        int count = 0;
        ForEachPoolEntry(g_Globals.vehiclePoolPtr, [&](int32_t v, uintptr_t vPtr) {
            if (v == curVeh) return;
            Vec3 pos{};
            if (TryGetEntityCoords(vPtr, pos) && DistSq2D(pos, pPos) <= 105.0f * 105.0f) {
                natives::ExplodeCar(v);
                ++count;
            }
        });
        if (count > 0) {
            char msgZh[96], msgEn[96];
            std::snprintf(msgZh, sizeof(msgZh), "已引爆周围 %d 辆载具", count);
            std::snprintf(msgEn, sizeof(msgEn), "Exploded %d nearby vehicle(s)", count);
            SetToast(msgZh, msgEn);
        } else {
            SetToast("附近未发现其他载具", "No other vehicles nearby");
        }
    });
}

void QueueChangePlayerModel(uint32_t modelHash, const char* labelZh, const char* labelEn) {
    if (modelHash == 0) return;
    PushScriptAction([modelHash, zh = std::string(labelZh ? labelZh : ""), en = std::string(labelEn ? labelEn : "")]() {
        if (g_ModelSwap.active && g_ModelSwap.modelHash != 0 && g_ModelSwap.modelHash != modelHash) {
            natives::MarkModelAsNoLongerNeeded(g_ModelSwap.modelHash);
        }
        g_ModelSwap.active = true;
        g_ModelSwap.phase = 0;
        g_ModelSwap.settleTicks = 0;
        g_ModelSwap.framesLeft = 240;
        g_ModelSwap.modelHash = modelHash;
        g_ModelSwap.savedVeh = 0;
        g_ModelSwap.labelZh = zh;
        g_ModelSwap.labelEn = en.empty() ? zh : en;
    });
}

void QueueLaunchNearbyVehicles() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        Vec3 pPos{};
        natives::GetCharCoordinates(ped, &pPos.x, &pPos.y, &pPos.z);
        int32_t curVeh = 0;
        if (natives::IsCharInAnyCar(ped)) natives::GetCarCharIsUsing(ped, &curVeh);
        int count = 0;
        ForEachPoolEntry(g_Globals.vehiclePoolPtr, [&](int32_t v, uintptr_t vPtr) {
            if (v == curVeh) return;
            Vec3 pos{};
            if (TryGetEntityCoords(vPtr, pos) && DistSq2D(pos, pPos) <= 95.0f * 95.0f) {
                natives::ApplyForceToCar(v, 1, 0.0f, 0.0f, 1.35f, 0.1f, 0.2f, 0.0f);
                ++count;
            }
        });
        if (count > 0) {
            SetToast("周围载具已一飞冲天", "Launched nearby vehicles skyward");
        } else {
            SetToast("附近未发现其他载具", "No nearby vehicles found");
        }
    });
}

void QueueRagdollNearbyPeds() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        Vec3 pPos{};
        natives::GetCharCoordinates(ped, &pPos.x, &pPos.y, &pPos.z);
        int count = 0;
        ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
            if (!IsPedAliveNpc(ptr, h, ped)) return;
            Vec3 pos{};
            if (TryGetEntityCoords(ptr, pos) && DistSq2D(pos, pPos) <= 80.0f * 80.0f) {
                natives::SwitchPedToRagdoll(h, 3000, 3000, 0);
                natives::SetCharVelocity(h, 0.0f, 0.0f, 12.0f);
                ++count;
            }
        });
        SetToast(count > 0 ? "附近 NPC 已全部击飞" : "附近没有 NPC",
                 count > 0 ? "Ragdolled & launched nearby peds" : "No peds nearby");
    });
}

void QueueDisarmNearbyPeds() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        Vec3 pPos{};
        natives::GetCharCoordinates(ped, &pPos.x, &pPos.y, &pPos.z);
        int count = 0;
        ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
            if (!IsPedAliveNpc(ptr, h, ped)) return;
            Vec3 pos{};
            if (TryGetEntityCoords(ptr, pos) && DistSq2D(pos, pPos) <= 95.0f * 95.0f) {
                natives::RemoveAllCharWeapons(h);
                ++count;
            }
        });
        SetToast(count > 0 ? "已缴械附近所有 NPC" : "附近没有 NPC",
                 count > 0 ? "Disarmed nearby peds" : "No peds nearby");
    });
}

void QueueExplodeNearbyHeads() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        Vec3 pPos{};
        natives::GetCharCoordinates(ped, &pPos.x, &pPos.y, &pPos.z);
        int count = 0;
        ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
            if (!IsPedAliveNpc(ptr, h, ped)) return;
            Vec3 pos{};
            if (TryGetEntityCoords(ptr, pos) && DistSq2D(pos, pPos) <= 75.0f * 75.0f) {
                natives::ExplodeCharHead(h);
                ++count;
            }
        });
        SetToast(count > 0 ? "已对附近 NPC 执行爆头效果" : "附近没有 NPC",
                 count > 0 ? "Exploded heads of nearby peds" : "No peds nearby");
    });
}

void QueueAirstrikeAim() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        Vec3 hit{};
        if (!RaycastFromCamera(280.0f, hit)) {
            natives::GetOffsetFromCharInWorldCoords(ped, 0.0f, 20.0f, 0.0f, &hit.x, &hit.y, &hit.z);
        }
        static constexpr float kOffX[5] = { 0.0f, 4.5f, -4.5f, 2.5f, -2.5f };
        static constexpr float kOffY[5] = { 0.0f, 3.0f, -3.0f, -4.0f, 4.0f };
        for (int i = 0; i < 5; ++i) {
            natives::AddExplosion(hit.x + kOffX[i], hit.y + kOffY[i], hit.z, 2, 6.0f, true, false, 0.6f);
        }
        SetToast("已对准星目标区域呼叫空袭轰炸", "Airstrike barrage dropped at aim");
    });
}

void QueueTeleportNearestPed() {
    PushScriptAction([]() {
        uint32_t pid = 0; int32_t ped = 0;
        if (!GetPlayerHandles(pid, ped)) return;
        Vec3 front{};
        natives::GetOffsetFromCharInWorldCoords(ped, 0.0f, 2.5f, 0.2f, &front.x, &front.y, &front.z);
        int32_t target = 0;
        float bestD2 = 120.0f * 120.0f;
        Vec3 pPos{};
        natives::GetCharCoordinates(ped, &pPos.x, &pPos.y, &pPos.z);
        ForEachPoolEntry(g_Globals.pedPoolPtr, [&](int32_t h, uintptr_t ptr) {
            if (!IsPedAliveNpc(ptr, h, ped)) return;
            Vec3 pos{};
            if (TryGetEntityCoords(ptr, pos)) {
                float d2 = DistSq2D(pos, pPos);
                if (d2 < bestD2) {
                    bestD2 = d2;
                    target = h;
                }
            }
        });
        if (target) {
            natives::SetCharCoordinatesNoOffset(target, front.x, front.y, front.z);
            SetToast("已将最近路人拉至身前", "Brought nearest ped in front of player");
        } else {
            SetToast("附近未找到可用 NPC", "No nearby ped found");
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
        for (int32_t v : g_CannonVehicles) {
            int32_t tmp = v;
            natives::DeleteCar(&tmp);
        }
        g_CannonVehicles.clear();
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
        if (ProcessPendingSpawns(pedHandle)) {
            playerInfo = GetLocalPlayerInfo();
            playerPed  = GetLocalPlayerPed();
            if (playerInfo && playerPed && GetPlayerHandles(pid, pedHandle)) {
                UpdateTelemetry(playerInfo, playerPed, pedHandle);
            } else {
                g_Telemetry.inGame = false;
            }
            if (swappedThread && g_Globals.currentThreadPtr) {
                *g_Globals.currentThreadPtr = savedThread;
            }
            return;
        }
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
        RunOnFootRapidFireFallback(playerPed, pedHandle);
        bool shotActive = natives::IsCharShooting(pedHandle) ||
                          (g_Config.rapidFire && (GetTickCount() - g_LastRapidFireShotTick) < 40);
        if ((g_Config.explosiveAmmo || g_Config.fireAmmo || g_Config.teleportGun) && shotActive) {
            uint32_t now = GetTickCount();
            bool doExpl = (g_Config.explosiveAmmo || g_Config.fireAmmo) && (now - g_LastSpecialAmmoTick >= 55);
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

        // 6. Fun & Chaos (Single-Player)
        ApplyFunFeaturesTick(pedHandle);

        // 7. World continuous options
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
    if (g_PrevRiotMode) {
        SetAllRiotRelationships(false, true);
        g_PrevRiotMode = false;
    }
    if (g_PrevZeroGravity) {
        natives::SetGravityOff(false);
        g_PrevZeroGravity = false;
    }
    if (g_PrevMobileRadio) {
        natives::SetMobileRadioEnabled(false);
        g_PrevMobileRadio = false;
    }
    g_RiotTaggedPeds.clear();
    g_RiotExitWait.clear();
    g_RiotDecisionMaker = 0;
    g_ModelSwap = {};
    g_PendingRewarp = {};
    g_CannonVehicles.clear();
}

} // namespace gta4::internal

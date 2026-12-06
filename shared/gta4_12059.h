#pragma once
#include <cstdint>

namespace gta4 {

struct Vec3 {
    float x, y, z;
};

struct Matrix34 {
    float right[4]; // +0x00 (x,y,z,pad)
    float at[4];    // +0x10 (forward vector)
    float up[4];    // +0x20
    float pos[4];   // +0x30
};

// Verified RVAs and struct offsets for GTA IV: The Complete Edition v1.2.0.59
// (Cross-checked against GTAIV.exe Build 14009960 & IVSDK_GTAIV_12059)
namespace rva_12059 {
    constexpr uint32_t FindNativeAddress       = 0x0046FCE0;
    constexpr uint32_t CTheScripts_Process     = 0x005431F0;
    constexpr uint32_t CTheScripts_CurThread   = 0x017B54DC;
    constexpr uint32_t FindPlayerPed           = 0x0053F050;
    constexpr uint32_t FindPlayerVehicle       = 0x004D2110;
    constexpr uint32_t GetPlayerInfo           = 0x0053FBE0;
    constexpr uint32_t ForceWeatherNow         = 0x0062E640;
    constexpr uint32_t GetWeaponInfo           = 0x006F65D0;
    constexpr uint32_t GetConstrainedCollider  = 0x00631AC0;

    constexpr uint32_t CWorld_Players          = 0x00DA8808;
    constexpr uint32_t CWorld_PlayerInFocus    = 0x00C36F14;
    constexpr uint32_t rage_g_pDirect3DDevice  = 0x013ED8D8;
    constexpr uint32_t rage_g_pHWND            = 0x013ACCD8;
    constexpr uint32_t CTimer_ms_bUserPause    = 0x00D73590;
    constexpr uint32_t CTimer_ms_bScriptPause  = 0x00D73591;
    constexpr uint32_t CTimer_ms_fTimeScale    = 0x00C3234C;
    constexpr uint32_t CWanted_MaxWantedLevel  = 0x00C3B6EC;
    constexpr uint32_t CWanted_nMaxWantedLevel = 0x00C3B6F0;
    constexpr uint32_t CClock_MsPerGameMin     = 0x00E95830;
    constexpr uint32_t CClock_Hours            = 0x00E95848;
    constexpr uint32_t CClock_Minutes          = 0x00E9584C;
    constexpr uint32_t CClock_Seconds          = 0x00E95850;
    constexpr uint32_t CClock_ForcedHours      = 0x00E95854;
    constexpr uint32_t CClock_ForcedMinutes    = 0x00E95858;
    constexpr uint32_t CWeather_OldType        = 0x00EDDE80;
    constexpr uint32_t CWeather_NewType        = 0x00EDDE84;
    constexpr uint32_t CWeather_ForcedType     = 0x00EDDE88;
    constexpr uint32_t CWeather_Rain           = 0x00EDDEAC;
    constexpr uint32_t CRadar_RadarTrace       = 0x00D8F6F8;
    constexpr uint32_t CCheat_HasPlayerCheated = 0x00EB6170;
    constexpr uint32_t CWeaponInfo_Array       = 0x011F8BC0; // 60 entries, stride 0x110
    constexpr uint32_t phSimulator_Ptr         = 0x00EB9C7C;

    constexpr uint32_t CPedPool                = 0x014B6F1C;
    constexpr uint32_t CVehiclePool            = 0x00EE22A4;
    constexpr uint32_t CPool_GetHandle         = 0x000B7020;
    constexpr uint32_t CanPlayerFire           = 0x00672820;
    constexpr uint32_t CanPlayerFireTrigger    = 0x00672CA0;
    constexpr uint32_t CTaskSimpleFireGun_ProcessPed = 0x009C7270;
    constexpr uint32_t CTaskSimpleFireGun_Tick       = 0x009C75D0;
    constexpr uint32_t CTaskSimpleFireGun_DoFire     = 0x009C5A10;
    constexpr uint32_t CPed_GetPad                   = 0x0062B350;
    constexpr uint32_t CWeapon_Fire                  = 0x0075FE20;
    constexpr uint32_t CWeapon_GetMuzzlePos          = 0x00762B10;
    constexpr uint32_t DriveBy_Update                = 0x0076B270;
} // namespace rva_12059

namespace sig_12059 {
    constexpr const char* FindNativeAddress     = "56 8B 35 ? ? ? ? 85 F6 75 06 33 C0 5E C2 04 00 53 57 8B 7C 24 10";
    constexpr const char* CTheScripts_Process   = "55 8B EC 83 E4 F0 81 EC 84 00 00 00 83 3D ? ? ? ? 00 53 56 57 75 50";
    constexpr const char* FindPlayerPed         = "A1 ? ? ? ? 83 F8 FF 74 12 8B 04 85 ? ? ? ? 85 C0 74 07 8B 80 98 05 00 00";
    constexpr const char* Direct3DDevice        = "83 3D ? ? ? ? 00 53 55 57 8B E9";
    constexpr const char* ForceWeatherNow       = "F3 0F 10 04 8D ? ? ? ? 89 0D ? ? ? ? 89 0D ? ? ? ? 89 0D ? ? ? ? F3 0F 11 05 ? ? ? ?";
    constexpr const char* RadarTraceRef         = "8B 14 85 ? ? ? ? 85 D2 74 08 C1 E9 10";
    constexpr const char* TimeScaleRef          = "0F 2F 05 ? ? ? ? 89 0D ? ? ? ? B9 80";
    constexpr const char* ClockHoursRef         = "56 51 8B 0D ? ? ? ? 0F 45 0D ? ? ? ? 51";
    constexpr const char* MaxWantedRef          = "3B 2D ? ? ? ? 0F 4F 2D ? ? ? ? 83 FD 06";
    constexpr const char* WeaponInfoRef         = "83 F8 3C 7D 0C 69 C0 10 01 00 00 05 ? ? ? ?";
    constexpr const char* ColliderRef           = "8B 41 38 85 C0 74 38 0F B7 40 08";
    constexpr const char* UserPauseRef          = "B8 01 00 00 00 0A 05 ? ? ? ? 0A 05 ? ? ? ? 75";
    constexpr const char* CPedPoolRef           = "8B 0D ? ? ? ? 57 E8 ? ? ? ? 8B 4D 20 89 01 B0 01";
    constexpr const char* CVehPoolRef           = "8B 0D ? ? ? ? 53 8B 5C 24 08 56 57 FF 33";
    constexpr const char* CanPlayerFire         = "FF 74 24 04 E8 ? ? ? ? 83 C4 04 84 C0 75 13";
    constexpr const char* FireGunProcessPed     = "83 EC 08 55 56 57 8B 7C 24 18 8B F1 8D 8F B0 02 00 00";
    constexpr const char* FireGunTick           = "56 57 8B 7C 24 0C 8B F1 8D 8F B0 02 00 00 E8 ? ? ? ? 85 C0 74 41";
    constexpr const char* FireGunDoFire         = "55 8B EC 83 E4 F0 81 EC F8 00 00 00 56 8B 75 08 57 8B F9 8D 8E B0 02 00 00";
    constexpr const char* CPedGetPad            = "80 B9 18 02 00 00 00 75 0D 80 B9 19 02 00 00 00 0F 85 ? ? ? ? 33 C0 C3";
    constexpr const char* CWeaponFire           = "55 8B EC 83 E4 F0 83 EC 68 56 8B F1 57 FF 76 18 89 74 24 50";
    constexpr const char* CWeaponGetMuzzlePos   = "55 8B EC 83 E4 F0 83 EC 18 56 8B 75 08 57 8B 7D 0C 89 4C 24 0C 8B 47 30";
} // namespace sig_12059

namespace off_12059 {
    // CPlayerInfo (1.2.0.59)
    constexpr uint32_t PlayerInfo_Wanted          = 0x070;
    constexpr uint32_t Wanted_ChaosLevel          = 0x070; // CPlayerInfo + 0x0E0
    constexpr uint32_t Wanted_WantedLevel         = 0x384; // CPlayerInfo + 0x3F4
    constexpr uint32_t PlayerInfo_Stamina         = 0x424;
    constexpr uint32_t PlayerInfo_ControlFlags    = 0x4C8;
    constexpr uint32_t PlayerInfo_NeverTired      = 0x552;
    constexpr uint32_t PlayerInfo_MaxHealth       = 0x556;
    constexpr uint32_t PlayerInfo_MaxArmor        = 0x558;
    constexpr uint32_t PlayerInfo_PlayerPed       = 0x598;
    constexpr uint32_t PlayerInfo_Money           = 0x5C4;

    // CEntity / CPhysical (common)
    constexpr uint32_t Entity_Matrix              = 0x020; // Matrix34*
    constexpr uint32_t Entity_Flags               = 0x024;
    constexpr uint32_t Entity_InstGta             = 0x038; // phInstGta* (+0x08 uint16_t levelIndex)
    constexpr uint32_t Physical_Flags             = 0x118; // bit6=Bullet,7=Fire,8=Coll,9=Melee,10=Invincible,12=Explosion
    constexpr uint32_t Physical_Health            = 0x1F0; // float (200.0 = 100% ped, 1000.0 = full vehicle)

    constexpr uint32_t PhysFlag_BulletProof       = (1u << 6);
    constexpr uint32_t PhysFlag_FireProof         = (1u << 7);
    constexpr uint32_t PhysFlag_CollisionProof    = (1u << 8);
    constexpr uint32_t PhysFlag_MeleeProof        = (1u << 9);
    constexpr uint32_t PhysFlag_Invincible        = (1u << 10);
    constexpr uint32_t PhysFlag_ExplosionProof    = (1u << 12);

    // CPed (1.2.0.59)
    constexpr uint32_t Ped_Flags                  = 0x260; // bit2 (0x4) = bNoHeadshots
    constexpr uint32_t Ped_Flags2                 = 0x264; // bit8 (0x100) = bWillFlyThroughWindscreen
    constexpr uint32_t Ped_Flags3                 = 0x26C; // bit2 (0x4) = bInCar
    constexpr uint32_t Ped_WeaponData             = 0x2B0; // PedWeapons struct
    constexpr uint32_t PedWeapons_ActiveSlot      = 0x000; // uint32_t (0..11)
    constexpr uint32_t PedWeapons_WeaponObject    = 0x014; // CObject* (+0x25C -> CWeapon*)
    constexpr uint32_t PedWeapons_FallbackWeapon  = 0x020; // CWeapon* when WeaponObject==0 & slot 0/10
    constexpr uint32_t PedWeapons_Slots           = 0x024; // PedWeaponSlot[12], stride 0x0C
    constexpr uint32_t PedWeapons_SlotStride      = 0x00C; // +0x00 weaponType, +0x04 ammoTotal
    constexpr uint32_t WeaponObj_CWeapon          = 0x25C; // inside CObject* -> CWeapon*
    constexpr uint32_t CWeapon_Type               = 0x018; // int32_t
    constexpr uint32_t CWeapon_State              = 0x01C; // uint32_t (0=READY, 1=COOLDOWN, 2=START_RELOAD, 3=RELOADING, 4=EMPTY)
    constexpr uint32_t CWeapon_NextShotTimeMs     = 0x020; // uint32_t (game ms)
    constexpr uint32_t CWeapon_AmmoInClip         = 0x05C; // uint32_t
    constexpr uint32_t CWeapon_AmmoTotal          = 0x060; // uint32_t
    constexpr uint32_t Ped_Collider               = 0x7AC; // phConstrainedCollider*
    constexpr uint32_t Ped_RagdollInst            = 0x7B4; // matches Entity_InstGta while ragdolling
    constexpr uint32_t Ped_RagdollStatus          = 0x7B8;
    constexpr uint32_t Ped_PedMoveBlendOnFoot     = 0xA80; // CPedMoveBlendOnFoot*
    constexpr uint32_t Ped_MaxHealth              = 0xA84;
    constexpr uint32_t Ped_CurrentHeading         = 0xAA0;
    constexpr uint32_t Ped_Vehicle                = 0xB30;
    constexpr uint32_t Ped_Armour                 = 0xB84;

    // CVehicle (1.2.0.59)
    constexpr uint32_t Veh_Handling               = 0xDC8;
    constexpr uint32_t Veh_Flags                  = 0xF14; // bit16=TakesLessDmg, bit27=IsDead, bit28=CanBurstTyres
    constexpr uint32_t Veh_Flags2                 = 0xF18;
    constexpr uint32_t Veh_Flags3                 = 0xF1C;
    constexpr uint32_t Veh_Flags4                 = 0xF20;
    constexpr uint32_t Veh_Driver                 = 0xF50;
    constexpr uint32_t Veh_PrimaryColor           = 0xF94;
    constexpr uint32_t Veh_EngineHealth           = 0x10AC;
    constexpr uint32_t Veh_DirtLevel              = 0x10C8;
    constexpr uint32_t Veh_PetrolTankHealth       = 0x10D8;
    constexpr uint32_t Veh_DoorLock               = 0x12D0;
    constexpr uint32_t Veh_DeformationMult        = 0x12DC;

    // CWeaponInfo (stride 0x110)
    constexpr uint32_t WeaponInfo_Stride          = 0x110;
    constexpr uint32_t WeaponInfo_FireType        = 0x008; // uint32_t
    constexpr uint32_t WeaponInfo_DamageType      = 0x00C; // uint32_t
    constexpr uint32_t WeaponInfo_Range           = 0x018; // float
    constexpr uint32_t WeaponInfo_Flags           = 0x020; // uint32_t
    constexpr uint32_t WeaponInfo_FireRate        = 0x02C; // float
    constexpr uint32_t WeaponInfo_BlindFireRate   = 0x030; // float
    constexpr uint32_t WeaponInfo_Accuracy        = 0x034; // float (higher = more accurate, sniper=10.0)
    constexpr uint32_t WeaponInfo_AccuracyFPS     = 0x038; // float
    constexpr uint32_t WeaponInfo_ReticuleStanding= 0x064; // float
    constexpr uint32_t WeaponInfo_ReticuleDucked  = 0x068; // float
    constexpr uint32_t WeaponInfo_ReticuleScale   = 0x06C; // float
    constexpr uint32_t WeaponInfo_Damage          = 0x082; // uint16_t
    constexpr uint32_t WeaponInfo_DamageFPS       = 0x084; // uint16_t
    constexpr uint32_t WeaponInfo_ClipSize        = 0x086; // uint16_t
    constexpr uint32_t WeaponInfo_MaxAmmo         = 0x088; // uint32_t
    constexpr uint32_t WeaponInfo_TimeBetweenShots= 0x08C; // uint32_t ms
    constexpr uint32_t WeaponInfo_PhysicsForce    = 0x090; // float
    constexpr uint32_t WeaponInfo_ReloadTimeNormal= 0x094; // uint32_t ms
    constexpr uint32_t WeaponInfo_ReloadTimeFast  = 0x098; // uint32_t ms
    constexpr uint32_t WeaponInfo_ReloadTimeCrouch= 0x09C; // uint32_t ms
    constexpr uint32_t WeaponInfo_NetworkPlayerMod= 0x0F0; // float
    constexpr uint32_t WeaponInfo_NetworkPedMod   = 0x0F4; // float
    constexpr uint32_t WeaponInfo_AimingAccTime   = 0x0F8; // float
    constexpr uint32_t WeaponInfo_Pellets         = 0x0FC; // uint32_t

    constexpr uint32_t WepFlag_ArmourPenetrating  = (1u << 11); // 0x00000800
    constexpr uint32_t WepFlag_2Handed            = (1u << 12); // 0x00001000
    constexpr uint32_t WepFlag_AnimReload         = (1u << 14); // 0x00004000

    // CRadar::RadarTrace (1500 entries of sRadarTrace*)
    constexpr uint32_t Radar_MaxBlips             = 1500;
    constexpr uint32_t Blip_Pos                   = 0x030; // Vec3
    constexpr uint32_t Blip_PropsPtr              = 0x05C; // sRadarTraceProperties*
    constexpr uint32_t BlipProps_Sprite           = 0x004; // uint32_t (8 = SPRITE_WAYPOINT)
    constexpr uint32_t Sprite_Waypoint            = 8;

    // phConstrainedCollider
    constexpr uint32_t Collider_Pos2              = 0x090; // Vec3
    constexpr uint32_t Collider_MaxSpeed          = 0x0C8; // float
    constexpr uint32_t Collider_Pos               = 0x100; // Vec3
    constexpr uint32_t Collider_PedVelocity       = 0x110; // Vec3
    constexpr uint32_t Collider_Params1           = 0x2A0; // +0x04 -> Params2
    constexpr uint32_t ColliderParams1_Params2    = 0x004;
    constexpr uint32_t ColliderParams2_Pos        = 0x1D0; // Vec3
    constexpr uint32_t ColliderParams2_Velocity   = 0x260; // Vec3

    // CPool & CTaskSimpleFireGun
    constexpr uint32_t CPool_Objects              = 0x000;
    constexpr uint32_t CPool_Flags                = 0x004;
    constexpr uint32_t CPool_MaxCount             = 0x008;
    constexpr uint32_t CPool_EntrySize            = 0x00C;

    constexpr uint32_t FireGun_ShotsRemaining     = 0x040; // int16_t
    constexpr uint32_t FireGun_AnimPtr            = 0x068; // crAnimation / CAnimBlender slot
    constexpr uint32_t FireGun_FirePhase          = 0x070; // float
    constexpr uint32_t FireGun_State              = 0x084; // int32_t (7 = end)
    constexpr uint32_t FireGun_AnimFlags          = 0x08C; // uint32_t (bit 0x200 = right-hand fire, 0x400 = left-hand)
    constexpr uint32_t FireGun_TaskFlags          = 0x090; // uint32_t
    constexpr uint32_t Anim_CurrentPhase          = 0x04C; // float
    constexpr uint32_t Anim_Speed                 = 0x054; // float
} // namespace off_12059

} // namespace gta4

#pragma once
#include <cstdint>
#include <algorithm>
#include "gta4_12059.h"

namespace gta4 {

struct WeaponTuningOptions {
    bool infAmmo     = false;
    bool noReload    = false;
    bool fastReload  = false; // Used by internal trainer native hook; safe no-op externally when noReload handles timers
    bool rapidFire   = false;
    bool superDamage = false;
    bool zeroSpread  = false;

    bool AnyActive() const {
        return infAmmo || noReload || fastReload || rapidFire || superDamage || zeroSpread;
    }
};

struct SavedWeaponDefaults {
    bool     captured         = false;
    float    fireRate         = 0.0f;
    float    blindFireRate    = 0.0f;
    float    accuracy         = 0.0f;
    float    retStanding      = 0.0f;
    float    retDucked        = 0.0f;
    float    retScale         = 0.0f;
    float    aimingAccTime    = 0.0f;
    float    physicsForce     = 0.0f;
    float    netPlayerMod     = 1.0f;
    float    netPedMod        = 1.0f;
    uint32_t flags            = 0;
    uint16_t damage           = 0;
    uint16_t damageFps        = 0;
    uint16_t clipSize         = 0;
    uint32_t timeBetweenShots = 0;
    uint32_t reloadNormal     = 0;
    uint32_t reloadFast       = 0;
    uint32_t reloadCrouch     = 0;
};

template <typename ReadFn>
inline void CaptureWeaponDefaultsIfNeeded(uintptr_t infoAddr, SavedWeaponDefaults& def, ReadFn&& readField) {
    if (def.captured || !infoAddr) return;
    readField(infoAddr + off_12059::WeaponInfo_Flags,            def.flags);
    readField(infoAddr + off_12059::WeaponInfo_FireRate,         def.fireRate);
    readField(infoAddr + off_12059::WeaponInfo_BlindFireRate,    def.blindFireRate);
    readField(infoAddr + off_12059::WeaponInfo_Accuracy,         def.accuracy);
    readField(infoAddr + off_12059::WeaponInfo_ReticuleStanding, def.retStanding);
    readField(infoAddr + off_12059::WeaponInfo_ReticuleDucked,   def.retDucked);
    readField(infoAddr + off_12059::WeaponInfo_ReticuleScale,    def.retScale);
    readField(infoAddr + off_12059::WeaponInfo_AimingAccTime,    def.aimingAccTime);
    readField(infoAddr + off_12059::WeaponInfo_PhysicsForce,     def.physicsForce);
    readField(infoAddr + off_12059::WeaponInfo_NetworkPlayerMod, def.netPlayerMod);
    readField(infoAddr + off_12059::WeaponInfo_NetworkPedMod,    def.netPedMod);
    readField(infoAddr + off_12059::WeaponInfo_Damage,           def.damage);
    readField(infoAddr + off_12059::WeaponInfo_DamageFPS,        def.damageFps);
    readField(infoAddr + off_12059::WeaponInfo_ClipSize,         def.clipSize);
    readField(infoAddr + off_12059::WeaponInfo_TimeBetweenShots, def.timeBetweenShots);
    readField(infoAddr + off_12059::WeaponInfo_ReloadTimeNormal, def.reloadNormal);
    readField(infoAddr + off_12059::WeaponInfo_ReloadTimeFast,   def.reloadFast);
    readField(infoAddr + off_12059::WeaponInfo_ReloadTimeCrouch, def.reloadCrouch);
    def.captured = true;
}

template <typename WriteFn>
inline void WriteWeaponInfoFromOptions(uintptr_t infoAddr, const SavedWeaponDefaults& def,
                                       const WeaponTuningOptions& opt, WriteFn&& writeField) {
    if (!infoAddr || !def.captured) return;

    // Compress firing/pump animation playback and remove per-shot cooldown delay
    writeField(infoAddr + off_12059::WeaponInfo_FireRate,         opt.rapidFire ? 100.0f : def.fireRate);
    writeField(infoAddr + off_12059::WeaponInfo_BlindFireRate,    opt.rapidFire ? 100.0f : def.blindFireRate);
    writeField(infoAddr + off_12059::WeaponInfo_TimeBetweenShots, opt.rapidFire ? 0u     : def.timeBetweenShots);

    const bool skipReload = (opt.noReload || opt.infAmmo || opt.rapidFire);
    const bool zeroTimers = (skipReload || opt.fastReload);
    writeField(infoAddr + off_12059::WeaponInfo_ReloadTimeNormal, zeroTimers ? 0u : def.reloadNormal);
    writeField(infoAddr + off_12059::WeaponInfo_ReloadTimeFast,   zeroTimers ? 0u : def.reloadFast);
    writeField(infoAddr + off_12059::WeaponInfo_ReloadTimeCrouch, zeroTimers ? 0u : def.reloadCrouch);
    if (def.clipSize >= 1) {
        writeField(infoAddr + off_12059::WeaponInfo_ClipSize, skipReload ? static_cast<uint16_t>(999) : def.clipSize);
    }

    // In GTA IV WeaponInfo.xml, higher accuracy yields tighter spread
    writeField(infoAddr + off_12059::WeaponInfo_Accuracy,         opt.zeroSpread ? 50.0f : def.accuracy);
    writeField(infoAddr + off_12059::WeaponInfo_ReticuleStanding, opt.zeroSpread ? 0.1f  : def.retStanding);
    writeField(infoAddr + off_12059::WeaponInfo_ReticuleDucked,   opt.zeroSpread ? 0.1f  : def.retDucked);
    writeField(infoAddr + off_12059::WeaponInfo_ReticuleScale,    opt.zeroSpread ? 0.02f : def.retScale);
    writeField(infoAddr + off_12059::WeaponInfo_AimingAccTime,    opt.zeroSpread ? 0.0f  : def.aimingAccTime);

    // GetDamage(0x00AF6510) returns uint16_t sign-extended via cwde/movsx (max positive = 32767)
    uint32_t tunedFlags = def.flags;
    if (opt.superDamage) tunedFlags |= off_12059::WepFlag_ArmourPenetrating;
    writeField(infoAddr + off_12059::WeaponInfo_Flags,            tunedFlags);
    writeField(infoAddr + off_12059::WeaponInfo_Damage,           opt.superDamage ? static_cast<uint16_t>(32767) : def.damage);
    writeField(infoAddr + off_12059::WeaponInfo_DamageFPS,        opt.superDamage ? static_cast<uint16_t>(32767) : def.damageFps);
    writeField(infoAddr + off_12059::WeaponInfo_PhysicsForce,     opt.superDamage ? 1500.0f : def.physicsForce);
    writeField(infoAddr + off_12059::WeaponInfo_NetworkPlayerMod, opt.superDamage ? 50.0f   : def.netPlayerMod);
    writeField(infoAddr + off_12059::WeaponInfo_NetworkPedMod,    opt.superDamage ? 50.0f   : def.netPedMod);
}

} // namespace gta4

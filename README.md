# GTA IV: The Complete Edition (`1.2.0.59`) Dual Trainer — `v0.1.3Beta`

[![Build](https://github.com/55openoi/GTAIV-Trainers/actions/workflows/build.yml/badge.svg)](https://github.com/55openoi/GTAIV-Trainers/actions/workflows/build.yml)
![Version](https://img.shields.io/badge/version-v0.1.3Beta-blue)
![Target](https://img.shields.io/badge/GTA%20IV-1.2.0.59%20Complete%20Edition-green)
![Language](https://img.shields.io/badge/UI-English%20%2F%20%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-orange)
![License](https://img.shields.io/badge/license-MIT-lightgrey)

[English](README.md) | [简体中文](README.zh-CN.md) | [Legal Disclaimer](DISCLAIMER.md)

A dual-mode GTA V Online-styled trainer suite built in C++20 & Dear ImGui for **GTA IV: The Complete Edition (`1.2.0.59`)** (Steam / Rockstar Games Launcher). Supports both **Native DirectX 9** and **FusionFix + DXVK (Vulkan)**, featuring live **English / 简体中文** runtime switching.

> **Important**: Strictly for **offline single-player & educational use only**. This project is **AI-assisted** and its English/Chinese UI & documentation are **AI-translated**. See the full [Legal & AI Disclaimers](#legal-disclaimer--terms-of-use) below before downloading or running.

---

## Architecture Comparison

| Feature | Pure External (`GTAIV_ExternalTrainer.exe`) | Internal DLL (`GTAIV_OnlineMenu.dll` + `GTAIV_Injector.exe`) |
| :--- | :--- | :--- |
| **Target Arch** | Standalone `x64` desktop window (D3D11 + ImGui) | Injected `x86` overlay inside `GTAIV.exe` (D3D9/DXVK + MinHook + ImGui) |
| **Intrusiveness** | Zero DLL injection (`ReadProcessMemory` / `WriteProcessMemory`) | Hooks `CTheScripts::Process`, `IDirect3DDevice9`, and `DirectInput8` |
| **Resolution** | `.text` AOB pattern scanner + `1.2.0.59` RVA fallback | In-process AOB scanner + `FindNativeAddress` native invoker |
| **Bilingual UI** | Auto-detects Windows locale + instant `EN / 中文` switcher | Auto-detects Windows locale + instant `English / 中文` switcher |
| **Safety** | Restores weapon table, timescale & proofs on clean exit | Episode-safe DLC spawn guard (`IS_MODEL_IN_CDIMAGE`), unload cleanup |
| **Exclusive Features** | Custom teleport bookmarks (`teleports_custom.txt`), focus-guarded global hotkeys (*Note: External Trainer is now discontinued / legacy*) | 47-car spawner, **684-model player ped changer (preserves weapons/HP/armor)**, SWAT/RPG bodyguards, all DLC weapons, **true on-foot Rapid Fire (`CTaskSimpleFireGun` MinHook)**, **All-City Riot & SP Fun/Chaos tab**, raycast Explosive/Fire/Teleport gun, ground-Z probing |

---

## Features & Controls

### 1. Pure External Trainer (`GTAIV_ExternalTrainer.exe` — Legacy / Discontinued)
> **Notice**: Further feature updates for the External Trainer have been discontinued (retained only as a frozen legacy build). All new features and fixes are delivered in the **Internal Mod Menu** below.
- Launch at any time; automatically attaches to `GTAIV.exe` (prompts if Administrator elevation is needed).
- **Focus-Guarded Hotkeys** (only active when `GTAIV.exe` or the trainer window is focused):
  - `F1`: Toggle God Mode
  - `F2`: Clear Wanted Level
  - `F3`: Repair & Clean Current Vehicle
  - `F5`: Teleport to Map Waypoint (with configurable air-drop Z stabilization)
  - `F6`: Toggle No-Clip Free Fly (`WASD` + `Space`/`Ctrl` + `Shift`)
  - `F7`: Toggle Infinite Ammo
  - `F8`: Altitude Rescue `+15m` (unstick from under map)
  - `Num9` / `Num0`: Vehicle Boost / Hard Stop
- **Weapon Enhancements**:
  - **Infinite Ammo** & standalone **No Reload** (expands clip & auto-refills clip from reserve without reload stall)
  - **Rapid Fire** (`FireRate` / `BlindFireRate` tuned to `100.0f` + active clearing of `CWeapon_State` & `CWeapon_NextShotTimeMs` so pump shotguns, pistols, and RPGs fire continuously while holding trigger)
  - **One-Hit Kill (+ Armor Pierce)** (tunes weapon slots `0..59` including Unarmed, sets `Damage = 32767`, adds `WepFlag_ArmourPenetrating` `0x800`, and boosts vehicle/ped multipliers)
  - **Zero Spread** & **Restore Default Weapon Stats**

### 2. Internal Mod Menu (`GTAIV_OnlineMenu.dll` + `GTAIV_Injector.exe`)
- **Two Loading Methods**:
  1. **Dynamic Injection**: Start GTA IV and run `GTAIV_Injector.exe`. Click **Safely Unload Mod Menu DLL** anytime in Settings to restore weapon patches and unload cleanly.
     - Injector CLI options: `--dll <path>`, `--timeout <ms>`, `--lang <en|zh>`, `--no-pause` (`-n`), `--version` (`-v`), `--help` (`-h`).
  2. **ASI Auto-Load**: Rename `GTAIV_OnlineMenu.dll` to `GTAIV_OnlineMenu.asi` and place it in `GTAIV\plugins\` alongside an ASI loader (`dinput8.dll`).
- **In-Game Hotkeys**: Press `Insert` or `F4` to open/close the menu (`Esc` or window close button also closes). DirectInput mouse/keyboard input is blocked while open so camera movement won't fight the cursor.
- **Internal Highlights (Offline Single-Player Only)**:
  - **True On-Foot Rapid Fire**: Hooks `CanPlayerFire`, `CTaskSimpleFireGun::ProcessPed`, and `CTaskSimpleFireGun::Tick` (`vtable[19]`) via MinHook alongside a camera-raycast `CWeapon::Fire` direct firing path and `CWeaponInfo` tuning. Supports pistols/Desert Eagle, shotguns, SMGs, rifles, snipers, RPGs, and DLC weapons on foot while holding the fire button (aim-only no longer triggers accidental shots).
  - **Full Player Model Changer (`Models`)**: Browse/search **684 unique ped models** extracted from `IV`, `TLAD`, and `TBoGT` `peds.ide`, automatically preserving weapons, ammo, health, and armor across swaps plus one-click restore to default episode protagonist (`player`).
  - **Single-Player Fun & Chaos (`Fun`)**: Includes **All-City Riot Mode** (NPC free-for-all street warfare with optional *Rioters Ignore Player*), Hostile Pedestrians, Super Punch / Explosive Melee, Push Forcefield, Black Hole Vortex, **Vehicle Cannon**, Meteor Rain, Zero Gravity, Drunk Camera, Mobile Radio on Foot, Ragdoll Hotkey `[B]`, Custom FOV slider, and one-click area chaos tools.
- **Episode-Safe Spawner & Model Guards**: Includes **47 vehicles** and **684 peds** cross-checked against `IV`, `TLAD`, and `TBoGT` `.ide` files; guards unloaded DLC assets via `IS_MODEL_IN_CDIMAGE` + `IS_THIS_MODEL_A_VEHICLE` / `IS_THIS_MODEL_A_PED` before requesting models.
- **Session Log**: Diagnostic output is written per session to `%TEMP%\GTAIV_OnlineMenu.log`.

---

## Building from Source

### Prerequisites
- Windows 10 / 11 + PowerShell
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) (`ucrt-x86_64`) providing `i686-w64-mingw32-clang++` and `x86_64-w64-mingw32-clang++`

### Commands
`build.ps1` auto-detects `.tools\llvm-mingw*\bin` or `PATH` (or accepts `-ToolchainBin`):

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Clean -Strict -Package
```

Outputs in `dist\`:
- `dist\GTAIV_ExternalTrainer.exe`
- `dist\GTAIV_OnlineMenu.dll`
- `dist\GTAIV_Injector.exe`
- `dist\GTAIV_Trainers_v0.1.3Beta.zip`

---

## Legal Disclaimer & Terms of Use

> Full bilingual version available in [DISCLAIMER.md](DISCLAIMER.md).

1. **Educational & Offline Single-Player Only**: This software is an unofficial open-source research and single-player modding tool. **Do NOT use it in online multiplayer**, competitive lobbies, or any context that disrupts other players or violates Terms of Service / EULA.
2. **Trademarks & Ownership**: *Grand Theft Auto IV*, *Rockstar Games*, and *Take-Two Interactive* are trademarks and copyrights of Take-Two Interactive Software, Inc. This project is **not** affiliated with, endorsed by, or authorized by Rockstar Games or Take-Two Interactive.
3. **No Game Files Distributed**: Zero copyrighted assets, game binaries, DRM circumventions, or decryption keys are included in this repository.
4. **Limitation of Liability ("AS IS")**: Provided **"AS IS"** without warranty of any kind. Memory editing and DLL injection can cause crashes, save corruption, or unexpected behavior. **Always back up your save files.** The authors accept no liability for any damages, bans, or data loss.
5. **Antivirus False Positives**: `ReadProcessMemory`/`WriteProcessMemory` and `CreateRemoteThread`/`LoadLibraryW`/`MinHook` frequently trigger heuristic antivirus warnings. Inspect the full source code and build locally or verify GitHub Actions CI artifacts.
6. **Legal Compliance**: You are solely responsible for complying with applicable local laws and software EULAs.
7. **AI-Assisted Development Statement**: Source code, reverse-engineering pattern analysis, bug fixes, and release notes in this project were generated and iterated with **Artificial Intelligence (AI)** assistance. AI-generated code may contain unforeseen defects, edge-case bugs, or compatibility issues; inspect and use at your own risk.
8. **AI Translation Disclaimer**: All bilingual UI labels, documentation (`README`, `DISCLAIMER`), and feature descriptions in this project were translated and polished with **AI assistance**. Automated translations may contain phrasing inaccuracies, terminology deviations, or semantic ambiguities; please refer to the source code for exact behavior.

---

## License & Third-Party Notices

- Project source code: [MIT License](LICENSE)
- Third-party components bundled in `third_party/` ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)):
  - [Dear ImGui v1.93.1](https://github.com/ocornut/imgui) — MIT License
  - [MinHook v1.3.4](https://github.com/TsudaKageyu/minhook) — BSD 2-Clause License

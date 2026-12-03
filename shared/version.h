#pragma once

#define GTA4_TRAINER_VERSION   "v0.1.1Beta"
#define GTA4_TRAINER_VERSION_W L"v0.1.1Beta"
#define GTA4_GAME_VERSION      "1.2.0.59"
#define GTA4_GAME_VERSION_W    L"1.2.0.59"

namespace gta4 {

inline constexpr const char* kTrainerVersion    = GTA4_TRAINER_VERSION;
inline constexpr const wchar_t* kTrainerVersionW = GTA4_TRAINER_VERSION_W;
inline constexpr const char* kGameVersion       = GTA4_GAME_VERSION;

inline constexpr const char* kDisclaimerCompactZh =
    "免责声明与使用须知 (" GTA4_TRAINER_VERSION "):\n"
    "1. 仅限单机学习与离线娱乐：严禁用于任何在线多人模式、联机对战或破坏他人游戏体验及违反 EULA/ToS 的行为。\n"
    "2. 知识产权声明：Grand Theft Auto IV、Rockstar Games、Take-Two Interactive 等商标与资产归原权利人所有，本项目与官方无任何关联或授权。\n"
    "3. 无担保与风险自担：本工具按“现状 (AS IS)”提供，不作任何担保。内存读写/DLL 注入可能导致游戏崩溃、存档损坏或触发杀软启发式误报，请提前备份存档并自行承担一切后果。\n"
    "4. AI 辅助开发声明：本项目源码、内存特征分析与部分逻辑由人工智能（AI）辅助生成与迭代，可能存在未知缺陷或兼容性风险，请自行评估使用。\n"
    "5. AI 翻译声明：本软件界面中的双语文本及说明文档均由人工智能（AI）辅助翻译，可能存在用词偏差或语义不够准确之处，请以实际功能为准。";

inline constexpr const char* kDisclaimerCompactEn =
    "Legal Disclaimer & Notice (" GTA4_TRAINER_VERSION "):\n"
    "1. Educational & Offline Single-Player Only: Strictly prohibited for online, multiplayer, or competitive play, or any activity violating game EULA/ToS or applicable laws.\n"
    "2. Trademarks & Copyright: Grand Theft Auto IV, Rockstar Games, and Take-Two Interactive belong to their respective owners. This project is unaffiliated, unendorsed, and distributes zero game assets or keys.\n"
    "3. No Warranty (\"AS IS\"): Provided without warranty of any kind. Memory editing/DLL injection may cause crashes, corrupted saves, or antivirus false positives. Back up saves before use; you assume all risks.\n"
    "4. AI-Assisted Development: Source code, pattern analysis, and iterations in this project are AI-assisted and may contain unforeseen bugs or compatibility issues. Use at your own discretion.\n"
    "5. AI Translation Notice: Bilingual UI strings and documentation are translated with AI assistance and may contain phrasing inaccuracies or terminology errors.";

} // namespace gta4

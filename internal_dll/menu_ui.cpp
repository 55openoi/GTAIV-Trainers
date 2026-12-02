#include "menu_ui.h"
#include "features.h"
#include "d3d9_overlay.h"
#include "../shared/gta4_enums.h"
#include "../shared/imgui_theme.h"
#include "../shared/version.h"
#include "imgui.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

namespace gta4::internal {

namespace {
bool IsEn() {
    return g_Config.languageIdx == 1;
}

const char* L(const char* zh, const char* en) {
    return IsEn() ? en : zh;
}

bool ContainsIgnoreCase(const char* haystack, const char* needle) {
    if (!needle || !*needle) return true;
    if (!haystack) return false;
    std::string h(haystack), n(needle);
    for (char& c : h) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return h.find(n) != std::string::npos;
}

void DrawHudOverlay() {
    ImGui::SetNextWindowPos(ImVec2(14.0f, 14.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.68f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("##GTA4HudOverlay", nullptr, flags)) {
        if (g_Telemetry.inGame) {
            float hpDisp = std::max(0.0f, g_Telemetry.health - 100.0f);
            ImGui::Text(L("GTA IV %s %s  |  HP: %.0f  护甲: %.0f  通缉: %d★  现金: $%d",
                          "GTA IV %s %s  |  HP: %.0f  Armor: %.0f  Wanted: %d*  Cash: $%d"),
                        GTA4_GAME_VERSION, GTA4_TRAINER_VERSION,
                        hpDisp, g_Telemetry.armor, g_Telemetry.wantedLevel, g_Telemetry.money);
            if (g_Telemetry.inVehicle) {
                ImGui::Text(L("坐标: (%.1f, %.1f, %.1f)  |  车速: %.0f km/h  引擎: %.0f",
                              "Pos: (%.1f, %.1f, %.1f)  |  Speed: %.0f km/h  Engine: %.0f"),
                            g_Telemetry.posX, g_Telemetry.posY, g_Telemetry.posZ,
                            g_Telemetry.vehSpeedKmh, g_Telemetry.vehEngineHealth);
            } else {
                ImGui::Text(L("坐标: (%.1f, %.1f, %.1f)  |  Insert / F4 开关菜单",
                              "Pos: (%.1f, %.1f, %.1f)  |  Insert / F4 Toggle Menu"),
                            g_Telemetry.posX, g_Telemetry.posY, g_Telemetry.posZ);
            }
        } else {
            ImGui::Text(L("GTA IV 注入式修改器 %s 已加载  |  按 Insert 或 F4 打开菜单",
                          "GTA IV Mod Menu %s Loaded  |  Press Insert or F4 to open"),
                        GTA4_TRAINER_VERSION);
        }
    }
    ImGui::End();
}

void DrawTabSelf() {
    ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s", L("自我选项 (Self Options)", "Self Options"));
    ImGui::Separator();
    ImGui::Checkbox(L("无敌模式 (God Mode)###igod", "God Mode###igod"), &g_Config.godMode);
    ImGui::SameLine(270.0f);
    ImGui::Checkbox(L("自动回血与护甲 (Auto Heal)###iheal", "Auto Refill HP & Armor###iheal"), &g_Config.autoHeal);

    ImGui::Checkbox(L("无限体力 (Never Tired)###istam", "Infinite Stamina###istam"), &g_Config.neverTired);
    ImGui::SameLine(270.0f);
    ImGui::Checkbox(L("防倒地/不摔车 (No Ragdoll)###irag", "No Ragdoll / Bike Knockoff###irag"), &g_Config.noRagdoll);

    ImGui::Checkbox(L("超级跳跃 (Super Jump)###ijump", "Super Jump###ijump"), &g_Config.superJump);
    ImGui::SameLine(270.0f);
    ImGui::Checkbox(L("超级奔跑 [Shift] (Super Run)###irun", "Super Run [Shift]###irun"), &g_Config.superRun);

    ImGui::Checkbox(L("角色隐身 (Invisible)###iinv", "Invisible###iinv"), &g_Config.invisible);
    ImGui::SameLine(270.0f);
    ImGui::Checkbox(L("警察无视 (Police Ignore)###ipol", "Police Ignore Player###ipol"), &g_Config.policeIgnore);

    ImGui::Checkbox(L("所有人无视 (Everyone Ignore)###iign", "Everyone Ignore Player###iign"), &g_Config.everyoneIgnore);
    ImGui::SameLine(270.0f);
    ImGui::Checkbox(L("防爆头 (Anti-Headshot)###ihead", "Anti-Headshot###ihead"), &g_Config.antiHeadshot);

    ImGui::Checkbox(L("防撞击飞出挡风玻璃###iwind", "No Windscreen Ejection###iwind"), &g_Config.noWindscreenFly);
    ImGui::Separator();

    ImGui::Checkbox(L("自由穿墙飞行 [WASD + Space/Ctrl] (No-Clip)###inc", "No-Clip [WASD + Space/Ctrl]###inc"), &g_Config.noClip);
    ImGui::SliderFloat(L("飞行速度###incspd", "No-Clip Speed###incspd"), &g_Config.noClipSpeed, 0.3f, 8.0f, "%.1f");

    ImGui::Separator();
    ImGui::Checkbox(L("永不通缉 (Never Wanted)###inw", "Never Wanted###inw"), &g_Config.neverWanted);
    ImGui::SameLine(270.0f);
    ImGui::Checkbox(L("锁定通缉星级###ilw", "Lock Wanted Stars###ilw"), &g_Config.lockWanted);
    ImGui::SliderInt(L("目标星级###iwstar", "Wanted Stars###iwstar"), &g_Config.wantedTarget, 0, 6);
    if (ImGui::Button(L("立即消星###icw", "Clear Wanted###icw"))) QueueSetWanted(0);
    ImGui::SameLine();
    if (ImGui::Button(L("应用星级###iaw", "Apply Stars###iaw"))) QueueSetWanted(g_Config.wantedTarget);
    ImGui::SameLine();
    if (ImGui::Button(L("补满血量与护甲###irh", "Refill HP & Armor###irh"))) QueueRefillHealthArmor();
    ImGui::SameLine();
    if (ImGui::Button(L("自杀重置###isui", "Suicide###isui"))) QueueSuicide();
}

void DrawTabVehicle() {
    ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s", L("载具选项 (Vehicle Options)", "Vehicle Options"));
    ImGui::Separator();
    ImGui::Checkbox(L("载具无敌 (Vehicle God Mode)###ivgod", "Vehicle God Mode###ivgod"), &g_Config.vehGodMode);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("自动修车 (Auto Repair)###ivrep", "Auto Repair###ivrep"), &g_Config.vehAutoRepair);

    ImGui::Checkbox(L("保持车身干净 (Keep Clean)###ivcln", "Keep Clean###ivcln"), &g_Config.vehKeepClean);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("彩虹变色车漆 (Rainbow)###ivrb", "Rainbow Paint###ivrb"), &g_Config.vehRainbow);

    ImGui::Checkbox(L("无碰撞变形 (No Deformation)###ivdef", "No Deformation###ivdef"), &g_Config.vehNoDeform);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("防爆胎 (Bulletproof Tyres)###ivtyre", "Bulletproof Tyres###ivtyre"), &g_Config.vehNoTyreBurst);

    ImGui::Checkbox(L("氮气加速热键 [小键盘9]###ivbhk", "Boost Hotkey [Num9]###ivbhk"), &g_Config.vehBoostHotkey);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("载具跳跃热键 [小键盘3]###ivjhk", "Vehicle Hop [Num3]###ivjhk"), &g_Config.vehJumpHotkey);
    ImGui::SliderFloat(L("加速冲刺速度###ivbspd", "Boost Speed###ivbspd"), &g_Config.vehBoostSpeed, 25.0f, 160.0f, "%.0f m/s");
    ImGui::Checkbox(L("载具飞行模式 [W + Space]###ivfly", "Vehicle Fly [W + Space]###ivfly"), &g_Config.vehFly);

    ImGui::Separator();
    if (ImGui::Button(L("立即修车并洗车###ivfix", "Repair & Clean###ivfix"))) QueueFixAndCleanVehicle();
    ImGui::SameLine();
    if (ImGui::Button(L("随机换车漆###ivrc", "Random Paint###ivrc"))) QueueRandomVehicleColor();
    ImGui::SameLine();
    if (ImGui::Button(L("引爆最近其他载具###ivexp", "Explode Nearby Vehicle###ivexp"))) QueueExplodeNearbyVehicles();
}

void DrawTabWeapons() {
    ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s", L("武器选项 (Weapon Options)", "Weapon Options"));
    ImGui::Separator();
    if (ImGui::Button(L("获取全套武器 (含 TLAD/TBoGT DLC 武器)###wgall", "Give All Weapons (incl. DLC)###wgall"))) QueueGiveAllWeapons();
    ImGui::SameLine();
    if (ImGui::Button(L("清空武器###wclr", "Remove All Weapons###wclr"))) QueueRemoveAllWeapons();
    ImGui::Separator();
    ImGui::Checkbox(L("无限弹药 (Infinite Ammo)###wia", "Infinite Ammo###wia"), &g_Config.infAmmo);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("无需换弹 (No Reload)###wnr", "No Reload###wnr"), &g_Config.noReload);

    ImGui::Checkbox(L("快速换弹 (Fast Reload)###wfr", "Fast Reload###wfr"), &g_Config.fastReload);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("超级射速 (999999 Rapid Fire)###wrf", "Rapid Fire (Ultra Speed)###wrf"), &g_Config.rapidFire);

    ImGui::Checkbox(L("一击必杀 (Super Damage + 破甲)###wsd", "One-Hit Kill (+ Armor Pierce)###wsd"), &g_Config.superDamage);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("超高精准度 (Zero Spread)###wzs", "Zero Spread###wzs"), &g_Config.zeroSpread);

    ImGui::Checkbox(L("瞬移枪 (Teleport Gun)###wtg", "Teleport Gun###wtg"), &g_Config.teleportGun);
    ImGui::SameLine(275.0f);
    ImGui::Checkbox(L("爆炸子弹 (Explosive Ammo)###wea", "Explosive Ammo###wea"), &g_Config.explosiveAmmo);

    ImGui::Checkbox(L("火焰子弹 (Fire Ammo)###wfa", "Fire Ammo###wfa"), &g_Config.fireAmmo);
}

void DrawTabTeleport() {
    ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s", L("传送选项 (Teleport)", "Teleport"));
    ImGui::Separator();
    if (ImGui::Button(L("传送到地图标点 (Waypoint)###itpwp", "Teleport to Waypoint###itpwp"), ImVec2(240.0f, 32.0f))) {
        QueueTeleportWaypoint();
    }
    ImGui::SameLine();
    if (g_Telemetry.hasWaypoint) {
        ImGui::Text(L("标点: (%.1f, %.1f)", "Waypoint: (%.1f, %.1f)"), g_Telemetry.wpX, g_Telemetry.wpY);
    } else {
        ImGui::TextDisabled("%s", L("未设置地图标点", "No waypoint set"));
    }

    static float customXYZ[3] = { 0.0f, 0.0f, 20.0f };
    static float savedXYZ[3] = { 0.0f, 0.0f, 20.0f };
    static bool hasSaved = false;
    ImGui::InputFloat3(L("自定义坐标###icxyz", "Custom XYZ###icxyz"), customXYZ);
    if (ImGui::Button(L("传送到自定义坐标###itpc", "Teleport Custom###itpc"))) {
        QueueTeleport(customXYZ[0], customXYZ[1], customXYZ[2], false, "自定义坐标", "Custom Coords");
    }
    ImGui::SameLine();
    if (ImGui::Button(L("+15m 脱离地底###iup15", "+15m Unstick###iup15"))) {
        QueueTeleport(g_Telemetry.posX, g_Telemetry.posY, g_Telemetry.posZ + 15.0f, true, "向上脱离地底", "Altitude Rescue");
    }
    ImGui::SameLine();
    if (ImGui::Button(L("保存当前位置###isavp", "Save Pos###isavp"))) {
        savedXYZ[0] = g_Telemetry.posX; savedXYZ[1] = g_Telemetry.posY; savedXYZ[2] = g_Telemetry.posZ;
        hasSaved = true;
        SetToast("已记录当前位置书签", "Current position saved");
    }
    ImGui::SameLine();
    if (ImGui::Button(L("回到保存位置###iloadp", "Load Saved###iloadp")) && hasSaved) {
        QueueTeleport(savedXYZ[0], savedXYZ[1], savedXYZ[2], false, "保存的书签", "Saved Position");
    }

    ImGui::Separator();
    const bool en = IsEn();
    ImGui::BeginChild("##TpPresets", ImVec2(0, 210.0f), ImGuiChildFlags_Borders);
    for (const auto& tp : kTeleports) {
        if (ImGui::Selectable(tp.DisplayName(en))) {
            QueueTeleport(tp.x, tp.y, tp.z, tp.useGroundZ, tp.name, tp.nameEn);
        }
    }
    ImGui::EndChild();
}

void DrawTabSpawner() {
    const bool en = IsEn();
    ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s", L("刷出载具与保镖 (Spawner)", "Vehicle & Bodyguard Spawner"));
    ImGui::Separator();
    ImGui::Checkbox(L("刷出后自动上车###siv", "Warp Into Spawned Vehicle###siv"), &g_Config.spawnInVehicle);
    ImGui::SameLine(250.0f);
    ImGui::Checkbox(L("刷出载具自带无敌###svgod", "Spawned Vehicle God Mode###svgod"), &g_Config.spawnVehGod);

    static char filter[64] = "";
    static int catIdx = 0;
    static bool onlyCurrentEpisode = false;
    ImGui::Combo(L("分类筛选###scat", "Category###scat"), &catIdx,
                 en ? kVehCatFilterEn : kVehCatFilterZh, IM_ARRAYSIZE(kVehCatFilterZh));
    ImGui::Checkbox(L("仅显示当前章节载具 (隐藏未加载 DLC 载具)###sep",
                      "Show Current Episode Only (Hide Unloaded DLC)###sep"), &onlyCurrentEpisode);
    ImGui::InputTextWithHint(L("搜索载具###sfilt", "Search###sfilt"),
                             L("输入中文名或英文代号 (如 infernus / apc)", "Filter by name or model ID (e.g. infernus / apc)"),
                             filter, sizeof(filter));

    uint8_t curEpBit = static_cast<uint8_t>(1u << (g_Telemetry.currentEpisode <= 2u ? g_Telemetry.currentEpisode : 0u));
    ImGui::BeginChild("##VehList", ImVec2(0, 175.0f), ImGuiChildFlags_Borders);
    for (const auto& v : kVehicles) {
        if (catIdx > 0 && std::strcmp(v.category, kVehCatFilterZh[catIdx]) != 0) continue;
        bool inEp = (v.epMask & curEpBit) != 0;
        if (onlyCurrentEpisode && !inEp) continue;
        if (filter[0] && !ContainsIgnoreCase(v.name, filter) &&
            !ContainsIgnoreCase(v.nameEn, filter) && !ContainsIgnoreCase(v.model, filter)) {
            continue;
        }
        std::string label = v.DisplayName(en);
        if (!inEp) {
            if (en) label += (v.epMask == EP_TBOGT) ? " [Req. TBoGT/FusionFix]" : " [Req. TLAD|TBoGT]";
            else    label += (v.epMask == EP_TBOGT) ? " [需TBoGT/FusionFix]" : " [需TLAD|TBoGT]";
        }
        char rowLabel[160];
        std::snprintf(rowLabel, sizeof(rowLabel), "%s###veh_%s", label.c_str(), v.model);
        if (ImGui::Selectable(rowLabel)) {
            QueueSpawnVehicle(v.hash, v.name, v.nameEn);
        }
    }
    ImGui::EndChild();

    ImGui::Separator();
    if (ImGui::Button(L("刷出保镖 (M4 防弹特警)###bgm4", "Spawn Bodyguard (M4 SWAT)###bgm4"))) {
        QueueSpawnBodyguard(0x4161D042 /* M_Y_SWAT */, 15);
    }
    ImGui::SameLine();
    if (ImGui::Button(L("刷出保镖 (RPG 重装)###bgrpg", "Spawn Bodyguard (RPG)###bgrpg"))) {
        QueueSpawnBodyguard(0x52171235 /* M_M_SECURITYMAN */, 18);
    }
    ImGui::SameLine();
    if (ImGui::Button(L("清理刷出物###bgclr", "Clear Spawned###bgclr"))) {
        QueueClearAreaPeds();
    }
}

void DrawTabWorldRecovery() {
    const bool en = IsEn();
    ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s", L("世界环境与恢复 (World & Recovery)", "World Environment & Cash"));
    ImGui::Separator();
    ImGui::SliderInt(L("小时###ihr", "Hour###ihr"), &g_Config.timeHour, 0, 23);
    ImGui::SliderInt(L("分钟###imn", "Minute###imn"), &g_Config.timeMinute, 0, 59);
    if (ImGui::Button(L("设置时间###istime", "Set Time###istime"))) QueueSetTime(g_Config.timeHour, g_Config.timeMinute);
    ImGui::SameLine();
    ImGui::Checkbox(L("冻结时间###iftime", "Freeze Time###iftime"), &g_Config.freezeTime);

    ImGui::Separator();
    struct WeatherCtx { bool isEn; };
    WeatherCtx wCtx{ en };
    if (ImGui::Combo(L("天气类型###iwth", "Weather###iwth"), &g_Config.weatherIndex,
        [](void* data, int idx) -> const char* {
            auto* ctx = static_cast<const WeatherCtx*>(data);
            return kWeathers[idx].DisplayName(ctx->isEn);
        }, &wCtx, IM_ARRAYSIZE(kWeathers))) {
        QueueSetWeather(kWeathers[g_Config.weatherIndex].id);
    }
    ImGui::Checkbox(L("锁定当前天气###ilwth", "Lock Weather###ilwth"), &g_Config.lockWeather);

    ImGui::SliderFloat(L("游戏全局速度###igspd", "Game Speed###igspd"), &g_Config.gameSpeed, 0.2f, 3.0f, "%.2fx");
    ImGui::SliderFloat(L("车辆交通密度###icden", "Vehicle Density###icden"), &g_Config.carDensity, 0.0f, 2.0f, "%.2fx");
    ImGui::SliderFloat(L("行人密度###ipden", "Ped Density###ipden"), &g_Config.pedDensity, 0.0f, 2.0f, "%.2fx");

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.55f, 1.0f), "%s", L("金钱恢复 (Cash Recovery)", "Cash Recovery"));
    if (ImGui::Button("+$10,000")) QueueAddMoney(10000);
    ImGui::SameLine();
    if (ImGui::Button("+$100,000")) QueueAddMoney(100000);
    ImGui::SameLine();
    if (ImGui::Button("+$1,000,000")) QueueAddMoney(1000000);
    ImGui::SameLine();
    if (ImGui::Button(L("设为 $999,999,999###imaxc", "Set $999,999,999###imaxc"))) QueueSetMoney(999999999);

    if (ImGui::Button(L("清除作弊标记 (保护成就)###icch", "Clear Cheated Flag (Achievements)###icch"))) QueueClearCheatedFlag();
}

void DrawTabSettings() {
    const bool en = IsEn();
    ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f),
                       L("设置、版本与免责声明 (%s)", "Settings, Version & Disclaimer (%s)"),
                       GTA4_TRAINER_VERSION);
    ImGui::Separator();
    ImGui::Combo("Language / 语言", &g_Config.languageIdx, kLanguageNames, kLanguageCount);
    ImGui::Checkbox(L("显示左上角实时 HUD 信息条###ihud", "Show Top-Left HUD Banner###ihud"), &g_Config.showHudOverlay);
    if (ImGui::Combo(L("菜单主题###ithm", "Menu Theme###ithm"), &g_Config.themeIdx,
                     en ? kThemeNamesEn : kThemeNames, kThemeCount)) {
        ApplyOnlineMenuStyle(g_Config.themeIdx);
    }

    ImGui::Separator();
    ImGui::TextWrapped(en
        ? "Controls:\n"
          "- Press Insert or F4 to toggle the overlay (auto-blocks game mouse/keyboard when open)\n"
          "- Supports mouse click and keyboard arrow/Enter/Tab navigation\n"
          "- Built for GTA IV Complete Edition " GTA4_GAME_VERSION " (Native DX9 & FusionFix DXVK Vulkan)"
        : "操作说明:\n"
          "- 按 Insert 或 F4 开关游戏内菜单 (打开时自动拦截游戏鼠标/键盘防误触)\n"
          "- 支持鼠标点击与键盘方向键/Enter/Tab 导航\n"
          "- 适配 GTA IV 完整版 " GTA4_GAME_VERSION " (同时兼容原生 DX9 与 FusionFix DXVK Vulkan)");

    ImGui::Separator();
    ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.35f, 1.0f), "%s",
                       en ? kDisclaimerCompactEn : kDisclaimerCompactZh);

    ImGui::Separator();
    if (ImGui::Button(L("安全卸载注入式修改器 (Unload DLL)###iunload", "Safely Unload Mod Menu DLL###iunload"), ImVec2(280.0f, 32.0f))) {
        RequestOverlayUnload();
    }
}
} // namespace

void DrawOnlineMenuUI(bool menuOpen) {
    if (g_Config.showHudOverlay) {
        DrawHudOverlay();
    }
    if (!menuOpen) return;

    const bool en = IsEn();
    ImGui::SetNextWindowSize(ImVec2(780.0f, 515.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(60.0f, 90.0f), ImGuiCond_FirstUseEver);
    bool winOpen = true;
    const char* title = en
        ? "GTA IV Online Mod Menu [Internal " GTA4_TRAINER_VERSION " | " GTA4_GAME_VERSION "]###MainMenuRoot"
        : "GTA IV Online 风格全能修改器 [DLL 注入版 " GTA4_TRAINER_VERSION " | " GTA4_GAME_VERSION "]###MainMenuRoot";
    if (ImGui::Begin(title, &winOpen, ImGuiWindowFlags_NoCollapse)) {
        static int activeTab = 0;
        const char* tabsZh[] = { "自我选项", "载具选项", "武器选项", "地图传送", "刷车保镖", "世界恢复", "设置免责" };
        const char* tabsEn[] = { "Self",     "Vehicle",  "Weapons",  "Teleport", "Spawner",  "World",    "Settings" };

        ImGui::BeginChild("##Sidebar", ImVec2(148.0f, -34.0f), ImGuiChildFlags_Borders);
        for (int i = 0; i < IM_ARRAYSIZE(tabsZh); ++i) {
            char label[64];
            std::snprintf(label, sizeof(label), "%s###IntTab%d", en ? tabsEn[i] : tabsZh[i], i);
            if (ImGui::Selectable(label, activeTab == i, 0, ImVec2(0, 34.0f))) {
                activeTab = i;
            }
        }
        ImGui::Spacing();
        ImGui::Separator();
        if (ImGui::Button(en ? "中文##SideLang" : "English##SideLang", ImVec2(-1.0f, 28.0f))) {
            g_Config.languageIdx = en ? 0 : 1;
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("##Content", ImVec2(0, -34.0f), ImGuiChildFlags_Borders);
        switch (activeTab) {
            case 0: DrawTabSelf(); break;
            case 1: DrawTabVehicle(); break;
            case 2: DrawTabWeapons(); break;
            case 3: DrawTabTeleport(); break;
            case 4: DrawTabSpawner(); break;
            case 5: DrawTabWorldRecovery(); break;
            case 6: DrawTabSettings(); break;
        }
        ImGui::EndChild();

        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.65f, 0.90f, 1.0f, 1.0f), "%s: %s",
                           L("提示", "Toast"), g_Telemetry.StatusToast(en));
    }
    ImGui::End();
    if (!winOpen) {
        SetOverlayMenuOpen(false);
    }
}

} // namespace gta4::internal

#include <windows.h>
#include <d3d11.h>
#include <tchar.h>
#include <algorithm>
#include <cstdio>
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include "external_features.h"
#include "../shared/gta4_enums.h"
#include "../shared/imgui_theme.h"
#include "../shared/version.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
ID3D11Device*            g_pd3dDevice = nullptr;
ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
IDXGISwapChain*          g_pSwapChain = nullptr;
ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer = nullptr;
    if (SUCCEEDED(g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer))) && pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                                levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
                                                &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED) {
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                                            levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
                                            &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    }
    if (FAILED(res)) return false;
    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
        case WM_SIZE:
            if (g_pd3dDevice && wParam != SIZE_MINIMIZED) {
                CleanupRenderTarget();
                g_pSwapChain->ResizeBuffers(0, LOWORD(lParam), HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
                CreateRenderTarget();
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void UpdateHostWindowTitle(HWND hwnd, bool en) {
    if (!hwnd) return;
    SetWindowTextW(hwnd, en
        ? L"GTA IV Online Mod Menu " GTA4_TRAINER_VERSION_W L" (Pure External | " GTA4_GAME_VERSION_W L")"
        : L"GTA IV Online 风格外部修改器 " GTA4_TRAINER_VERSION_W L" (" GTA4_GAME_VERSION_W L" 零注入版)");
}

void DrawExternalUI(gta4::ext::ExternalTrainer& tr, HWND hwnd) {
    const auto& tel = tr.telemetry;
    auto& cfg = tr.config;
    const bool en = (cfg.languageIdx == 1);
    auto L = [en](const char* zh, const char* enStr) -> const char* { return en ? enStr : zh; };

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGuiWindowFlags rootFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("##ExternalTrainerRoot", nullptr, rootFlags);

    // Top status header
    if (tel.attached) {
        ImGui::TextColored(ImVec4(0.30f, 0.95f, 0.55f, 1.0f),
                           L("[已连接] GTAIV.exe (PID: %lu | 基址: 0x%08lX | %s | 特征码:%s)",
                             "[Attached] GTAIV.exe (PID: %lu | Base: 0x%08lX | %s | Sig:%s)"),
                           tel.pid, static_cast<unsigned long>(tel.baseAddr),
                           GTA4_TRAINER_VERSION,
                           tel.patternOk ? L("动态匹配", "Dynamic") : GTA4_GAME_VERSION);
    } else {
        ImGui::TextColored(ImVec4(1.00f, 0.45f, 0.35f, 1.0f),
                           L("[未连接] 等待 GTAIV.exe 启动... (%s)",
                             "[Disconnected] Waiting for GTAIV.exe... (%s)"),
                           GTA4_TRAINER_VERSION);
    }
    ImGui::SameLine(vp->Size.x - 245.0f);
    if (ImGui::SmallButton(en ? "中文##LangSwitch" : "EN##LangSwitch")) {
        cfg.languageIdx = en ? 0 : 1;
        UpdateHostWindowTitle(hwnd, cfg.languageIdx == 1);
    }
    ImGui::SameLine();
    if (ImGui::Checkbox(L("窗口置顶##TopMost", "Always on Top##TopMost"), &cfg.alwaysOnTop)) {
        SetWindowPos(hwnd, cfg.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    }

    if (tel.inGame) {
        float hp = std::max(0.0f, tel.health - 100.0f);
        ImGui::Text(L("生命: %.0f  护甲: %.0f  通缉: %d★  现金: $%d  坐标: (%.1f, %.1f, %.1f)",
                      "HP: %.0f  Armor: %.0f  Wanted: %d*  Cash: $%d  Pos: (%.1f, %.1f, %.1f)"),
                    hp, tel.armor, tel.wanted, tel.money, tel.posX, tel.posY, tel.posZ);
        if (tel.inVehicle) {
            ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f),
                               L("载具中 -> 车速: %.0f km/h  |  车身: %.0f  |  引擎: %.0f",
                                 "In Vehicle -> Speed: %.0f km/h  |  Body: %.0f  |  Engine: %.0f"),
                               tel.vehSpeedKmh, tel.vehHealth, tel.vehEngineHealth);
        } else {
            ImGui::TextDisabled(L("状态: 步行 | 游戏中时间 %02d:%02d | 手持武器: %s (ID:%d 弹匣:%d / 总:%d)",
                                  "On Foot | Time %02d:%02d | Weapon: %s (ID:%d Clip:%d / Total:%d)"),
                                tel.gameHour, tel.gameMinute,
                                gta4::GetWeaponDisplayName(tel.curWeaponId, en), tel.curWeaponId,
                                tel.curClip, tel.curTotalAmmo);
        }
    } else {
        ImGui::TextDisabled("%s", L("提示: 外部修改器零注入运行，进入游戏世界后所有实时数值自动生效（仅限单机使用）。",
                                    "Note: Pure external mode (no DLL injection). Options activate once in-game (Offline SP only)."));
    }
    ImGui::Separator();

    static int tab = 0;
    const char* tabsZh[] = { "自我选项", "载具选项", "武器修改", "地图传送", "世界恢复", "热键与免责" };
    const char* tabsEn[] = { "Self",     "Vehicle",  "Weapons",  "Teleport", "World & Cash", "Settings & Info" };
    ImGui::BeginChild("##ExtSidebar", ImVec2(142.0f, -34.0f), ImGuiChildFlags_Borders);
    for (int i = 0; i < IM_ARRAYSIZE(tabsZh); ++i) {
        char btnLabel[64];
        std::snprintf(btnLabel, sizeof(btnLabel), "%s###ExtTab%d", en ? tabsEn[i] : tabsZh[i], i);
        if (ImGui::Selectable(btnLabel, tab == i, 0, ImVec2(0, 34.0f))) tab = i;
    }
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("##ExtBody", ImVec2(0, -34.0f), ImGuiChildFlags_Borders);
    if (tab == 0) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s",
                           L("自我选项 (Self - 纯外部读写)", "Self Options (Pure External Memory)"));
        ImGui::Separator();
        ImGui::Checkbox(L("无敌模式 [F1] (God Mode)###god", "God Mode [F1]###god"), &cfg.godMode);
        ImGui::SameLine(285.0f);
        ImGui::Checkbox(L("自动补满血量护甲###heal", "Auto Refill HP & Armor###heal"), &cfg.autoHeal);

        ImGui::Checkbox(L("无限体力 (Never Tired)###stam", "Infinite Stamina###stam"), &cfg.infiniteStamina);
        ImGui::SameLine(285.0f);
        ImGui::Checkbox(L("防爆头 (Anti-Headshot)###head", "Anti-Headshot###head"), &cfg.antiHeadshot);

        ImGui::Checkbox(L("防撞击飞出挡风玻璃###wind", "No Windscreen Ejection###wind"), &cfg.noWindscreenFly);
        ImGui::SameLine(285.0f);
        ImGui::Checkbox(L("超级奔跑 [Shift]###srun", "Super Run [Shift]###srun"), &cfg.superRun);
        ImGui::SliderFloat(L("超级奔跑速度###runspd", "Super Run Speed###runspd"), &cfg.superRunSpeed, 12.0f, 55.0f, "%.0f m/s");

        ImGui::Separator();
        ImGui::Checkbox(L("自由穿墙飞行 [F6] (WASD + Space/Ctrl)###noclip", "No-Clip Free Fly [F6] (WASD + Space/Ctrl)###noclip"), &cfg.noClip);
        ImGui::SliderFloat(L("飞行速度###flyspd", "No-Clip Speed###flyspd"), &cfg.noClipSpeed, 0.3f, 8.0f, "%.1f");

        ImGui::Separator();
        ImGui::Checkbox(L("永不通缉 (Never Wanted)###nw", "Never Wanted###nw"), &cfg.neverWanted);
        ImGui::SameLine(285.0f);
        ImGui::Checkbox(L("锁定通缉星级###lw", "Lock Wanted Level###lw"), &cfg.lockWanted);
        ImGui::SliderInt(L("通缉星级###stars", "Wanted Stars###stars"), &cfg.wantedStars, 0, 6);
        if (ImGui::Button(L("立即消星 [F2]###cw", "Clear Wanted [F2]###cw"))) tr.SetWantedStars(0);
        ImGui::SameLine();
        if (ImGui::Button(L("应用星级###aw", "Apply Stars###aw"))) tr.SetWantedStars(cfg.wantedStars);
        ImGui::SameLine();
        if (ImGui::Button(L("立即补满血与护甲###rh", "Refill HP & Armor###rh"))) tr.RefillHealthArmor();
    } else if (tab == 1) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s",
                           L("载具选项 (Vehicle - 纯外部读写)", "Vehicle Options (Pure External Memory)"));
        ImGui::Separator();
        ImGui::Checkbox(L("载具无敌 (Vehicle God Mode)###vgod", "Vehicle God Mode###vgod"), &cfg.vehGodMode);
        ImGui::SameLine(285.0f);
        ImGui::Checkbox(L("自动修车 (Auto Repair)###vrep", "Auto Repair###vrep"), &cfg.vehAutoRepair);

        ImGui::Checkbox(L("保持车身干净 (Keep Clean)###vcln", "Keep Vehicle Clean###vcln"), &cfg.vehKeepClean);
        ImGui::SameLine(285.0f);
        ImGui::Checkbox(L("无碰撞变形 (No Deformation)###vdef", "No Deformation###vdef"), &cfg.vehNoDeform);

        ImGui::Checkbox(L("防爆胎 (Bulletproof Tyres)###vtyre", "Bulletproof Tyres###vtyre"), &cfg.vehNoTyreBurst);
        ImGui::SliderFloat(L("加速冲刺目标速度###vbst", "Boost Target Speed###vbst"), &cfg.vehBoostSpeed, 25.0f, 160.0f, "%.0f m/s");
        ImGui::Separator();
        if (ImGui::Button(L("立即修车洗车 [F3]###bfix", "Fix & Clean [F3]###bfix"))) tr.RepairAndCleanVehicle();
        ImGui::SameLine();
        if (ImGui::Button(L("载具加速 [Num9]###bboost", "Boost [Num9]###bboost"))) tr.BoostVehicle(cfg.vehBoostSpeed);
        ImGui::SameLine();
        if (ImGui::Button(L("瞬间急刹 [Num0]###bstop", "Hard Stop [Num0]###bstop"))) tr.StopVehicle();
        ImGui::SameLine();
        if (ImGui::Button(L("解锁车门###bunlock", "Unlock Doors###bunlock"))) tr.UnlockVehicleDoors();
    } else if (tab == 2) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s",
                           L("武器修改 (Weapons - 锁定弹药与属性)", "Weapon Options (Ammo & Stats)"));
        ImGui::Separator();
        ImGui::Checkbox(L("无限弹药 (Infinite Ammo) [F7]###wammo", "Infinite Ammo [F7]###wammo"), &cfg.infAmmo);
        ImGui::Checkbox(L("无需换弹 (No Reload)###wnorel", "No Reload###wnorel"), &cfg.noReload);
        ImGui::Checkbox(L("超级射速 (999999 Rapid Fire)###wrapid", "Rapid Fire (Ultra Speed)###wrapid"), &cfg.rapidFire);
        ImGui::Checkbox(L("一击必杀 (Super Damage + 破甲)###wdmg", "One-Hit Kill (Super Damage + Armor Pierce)###wdmg"), &cfg.superDamage);
        ImGui::Checkbox(L("超高精准度 (Zero Spread)###wacc", "Zero Spread (Pinpoint Accuracy)###wacc"), &cfg.zeroSpread);
        ImGui::Separator();
        if (ImGui::Button(L("一键还原所有武器默认数值###wrest", "Restore Default Weapon Stats###wrest"))) tr.RestoreAllWeaponDefaults();
        ImGui::Text(L("当前手持武器: %s (ID: %d) | 弹匣: %d / 备弹: %d",
                      "Equipped Weapon: %s (ID: %d) | Clip: %d / Total: %d"),
                    gta4::GetWeaponDisplayName(tel.curWeaponId, en), tel.curWeaponId,
                    tel.curClip, tel.curTotalAmmo);
        ImGui::TextDisabled("%s", L("提示: 切枪后会自动锁定全部已持武器的弹匣/备弹与属性，退出时会自动恢复默认值。",
                                    "Note: Weapon attributes are auto-applied on switch and auto-restored on exit."));
    } else if (tab == 3) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s",
                           L("地图传送与坐标书签 (Teleport)", "Teleport & Location Bookmarks"));
        ImGui::Separator();
        if (ImGui::Button(L("传送到地图标点 [F5]###tpwp", "Teleport to Waypoint [F5]###tpwp"), ImVec2(220.0f, 30.0f))) tr.TeleportToWaypoint();
        ImGui::SameLine();
        if (tel.hasWaypoint) ImGui::Text(L("标点: (%.1f, %.1f)", "Waypoint: (%.1f, %.1f)"), tel.wpX, tel.wpY);
        else ImGui::TextDisabled("%s", L("地图未打标", "No waypoint set"));
        ImGui::SliderFloat(L("标点默认空降高度 Z (防止掉入地底)###tpz", "Fallback Waypoint Air-Drop Z###tpz"), &cfg.waypointSafeZ, 15.0f, 120.0f, "%.1f m");
        if (ImGui::Button(L("+15m 脱离地底 [F8]###up15", "+15m Unstick [F8]###up15"))) tr.RescueSurface(15.0f);
        ImGui::SameLine();
        if (ImGui::Button(L("+5m 抬升###up5", "+5m Up###up5"))) tr.RescueSurface(5.0f);
        ImGui::SameLine();
        if (ImGui::Button(L("-5m 降低###dn5", "-5m Down###dn5"))) tr.RescueSurface(-5.0f);

        static float customXYZ[3] = { 0.0f, 0.0f, 20.0f };
        ImGui::InputFloat3(L("自定义坐标###cxyz", "Custom XYZ###cxyz"), customXYZ);
        if (ImGui::Button(L("传送到自定义坐标###tpc", "Teleport to Custom XYZ###tpc"))) {
            tr.TeleportTo(customXYZ[0], customXYZ[1], customXYZ[2], "自定义坐标", "Custom Coords");
        }

        static char bmName[64] = "";
        static bool bmInit = false;
        if (!bmInit) {
            std::snprintf(bmName, sizeof(bmName), "%s", en ? "My Spot" : "常用地点");
            bmInit = true;
        }
        ImGui::InputText(L("书签名称###bmn", "Bookmark Name###bmn"), bmName, sizeof(bmName));
        ImGui::SameLine();
        if (ImGui::Button(L("保存当前位置###bmsave", "Save Current Spot###bmsave"))) tr.SaveBookmark(bmName);

        ImGui::BeginChild("##ExtTpLists", ImVec2(0, 175.0f), ImGuiChildFlags_Borders);
        if (!tr.bookmarks.empty()) {
            ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.6f, 1.0f), "%s", L("--- 我的保存位置 ---", "--- Saved Bookmarks ---"));
            for (size_t i = 0; i < tr.bookmarks.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Button(L("删除##delbm", "Delete##delbm"))) { tr.DeleteBookmark(i); ImGui::PopID(); break; }
                ImGui::SameLine();
                if (ImGui::Selectable(tr.bookmarks[i].name.c_str())) {
                    tr.TeleportTo(tr.bookmarks[i].x, tr.bookmarks[i].y, tr.bookmarks[i].z, tr.bookmarks[i].name.c_str());
                }
                ImGui::PopID();
            }
        }
        ImGui::TextColored(ImVec4(0.4f, 0.85f, 1.0f, 1.0f), "%s", L("--- 自由城预设地标 ---", "--- Liberty City Presets ---"));
        for (const auto& tp : gta4::kTeleports) {
            if (ImGui::Selectable(tp.DisplayName(en))) tr.TeleportTo(tp.x, tp.y, tp.z, tp.name, tp.nameEn);
        }
        ImGui::EndChild();
    } else if (tab == 4) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "%s",
                           L("世界环境与金钱恢复 (World & Recovery)", "World Environment & Cash"));
        ImGui::Separator();
        ImGui::SliderInt(L("小时###hr", "Hour###hr"), &cfg.hour, 0, 23);
        ImGui::SliderInt(L("分钟###mn", "Minute###mn"), &cfg.minute, 0, 59);
        if (ImGui::Button(L("立即设置时间###st", "Set Time###st"))) tr.ApplyTime(cfg.hour, cfg.minute);
        ImGui::SameLine();
        ImGui::Checkbox(L("冻结时间###ft", "Freeze Time###ft"), &cfg.freezeTime);

        ImGui::Separator();
        struct WeatherComboCtx { bool isEn; };
        WeatherComboCtx wCtx{ en };
        if (ImGui::Combo(L("天气###wt", "Weather###wt"), &cfg.weatherIdx,
            [](void* data, int idx) -> const char* {
                auto* ctx = static_cast<const WeatherComboCtx*>(data);
                return gta4::kWeathers[idx].DisplayName(ctx->isEn);
            }, &wCtx, IM_ARRAYSIZE(gta4::kWeathers))) {
            tr.ApplyWeather(gta4::kWeathers[cfg.weatherIdx].id);
        }
        ImGui::Checkbox(L("锁定天气###lwth", "Lock Weather###lwth"), &cfg.lockWeather);
        ImGui::SliderFloat(L("游戏变速###gspd", "Game Speed###gspd"), &cfg.gameSpeed, 0.2f, 3.0f, "%.2fx");

        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.55f, 1.0f), "%s", L("金钱恢复 (Cash Recovery)", "Cash Recovery"));
        if (ImGui::Button("+$10,000")) tr.AddMoney(10000);
        ImGui::SameLine();
        if (ImGui::Button("+$100,000")) tr.AddMoney(100000);
        ImGui::SameLine();
        if (ImGui::Button("+$1,000,000")) tr.AddMoney(1000000);
        ImGui::SameLine();
        if (ImGui::Button(L("设为 $999,999,999###maxc", "Set $999,999,999###maxc"))) tr.SetMoney(999999999);

        static int customCash = 500000;
        ImGui::InputInt(L("自定义金额###ccash", "Custom Cash###ccash"), &customCash);
        ImGui::SameLine();
        if (ImGui::Button(L("应用金额###acash", "Apply Cash###acash"))) tr.SetMoney(customCash);
        if (ImGui::Button(L("清除作弊标记 (保护成就)###cch", "Clear Cheated Flag (Achievements)###cch"))) tr.ClearCheatedFlag();
    } else if (tab == 5) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f),
                           L("热键、设置与免责声明 (%s)", "Hotkeys, Settings & Disclaimer (%s)"),
                           GTA4_TRAINER_VERSION);
        ImGui::Separator();
        if (ImGui::Combo("Language / 语言", &cfg.languageIdx, gta4::kLanguageNames, gta4::kLanguageCount)) {
            UpdateHostWindowTitle(hwnd, cfg.languageIdx == 1);
        }
        ImGui::Checkbox(L("启用全局快捷键 (仅游戏或修改器窗口聚焦时生效)###hk",
                          "Enable Global Hotkeys (Game or Trainer focused only)###hk"), &cfg.hotkeysEnabled);
        if (ImGui::Combo(L("界面主题###thm", "UI Theme###thm"), &cfg.themeIdx,
                         en ? gta4::kThemeNamesEn : gta4::kThemeNames, gta4::kThemeCount)) {
            gta4::ApplyOnlineMenuStyle(cfg.themeIdx);
        }
        ImGui::Separator();
        ImGui::TextWrapped(en
            ? "Global Hotkeys:\n"
              "  F1   : Toggle God Mode\n"
              "  F2   : Clear Wanted Level\n"
              "  F3   : Repair & Clean Current Vehicle\n"
              "  F5   : Teleport to Map Waypoint\n"
              "  F6   : Toggle No-Clip Free Fly (WASD + Space/Ctrl)\n"
              "  F7   : Toggle Infinite Ammo\n"
              "  F8   : Rescue Altitude +15m (Unstick)\n"
              "  Num9 : Vehicle Forward Boost\n"
              "  Num0 : Vehicle Instant Stop"
            : "全局快捷键列表:\n"
              "  F1    : 开关无敌模式\n"
              "  F2    : 立即消除通缉星级\n"
              "  F3    : 当前载具修车 + 洗车\n"
              "  F5    : 传送到地图标点\n"
              "  F6    : 开关穿墙自由飞行 (WASD + Space/Ctrl)\n"
              "  F7    : 开关无限弹药\n"
              "  F8    : 高度抬升 +15m (脱离地底)\n"
              "  Num9  : 载具瞬间加速冲刺\n"
              "  Num0  : 载具瞬间急刹");
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.35f, 1.0f), "%s",
                           en ? gta4::kDisclaimerCompactEn : gta4::kDisclaimerCompactZh);
    }
    ImGui::EndChild();

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.65f, 0.90f, 1.0f, 1.0f), "%s: %s", L("状态", "Status"), tel.StatusMsg(en));
    ImGui::End();
}
} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    const bool initEn = (gta4::DetectDefaultLanguageIdx() == 1);
    WNDCLASSEXW wc{ sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, hInstance, nullptr, nullptr, nullptr, nullptr, L"GTA4ExternalTrainerCls", nullptr };
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowW(wc.lpszClassName,
                              initEn ? L"GTA IV Online Mod Menu " GTA4_TRAINER_VERSION_W L" (Pure External | " GTA4_GAME_VERSION_W L")"
                                     : L"GTA IV Online 风格外部修改器 " GTA4_TRAINER_VERSION_W L" (" GTA4_GAME_VERSION_W L" 零注入版)",
                              WS_OVERLAPPEDWINDOW, 100, 100, 840, 585, nullptr, nullptr, wc.hInstance, nullptr);

    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    gta4::LoadChineseFriendlyFont(17.0f);
    gta4::ApplyOnlineMenuStyle(0);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    gta4::ext::ExternalTrainer trainer;
    trainer.SetHostWindow(hwnd);
    trainer.LoadBookmarks();

    bool done = false;
    uint64_t lastUiRenderMs = 0;
    while (!done) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        trainer.Tick();

        uint64_t nowMs = GetTickCount64();
        if (nowMs - lastUiRenderMs >= 16) {
            lastUiRenderMs = nowMs;
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();
            DrawExternalUI(trainer, hwnd);
            ImGui::Render();

            const float clearColor[4] = { 0.05f, 0.06f, 0.08f, 1.0f };
            g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
            g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clearColor);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            g_pSwapChain->Present(0, 0);
        }
        Sleep(8);
    }

    trainer.CleanupOnExit();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

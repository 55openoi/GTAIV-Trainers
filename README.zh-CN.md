# GTA IV: The Complete Edition (`1.2.0.59`) 双模式修改器 — `v0.1.2Beta`

[![Build](https://github.com/55openoi/GTAIV-Trainers/actions/workflows/build.yml/badge.svg)](https://github.com/55openoi/GTAIV-Trainers/actions/workflows/build.yml)
![Version](https://img.shields.io/badge/version-v0.1.2Beta-blue)
![Target](https://img.shields.io/badge/GTA%20IV-1.2.0.59%20Complete%20Edition-green)
![Language](https://img.shields.io/badge/UI-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87%20%2F%20English-orange)
![License](https://img.shields.io/badge/license-MIT-lightgrey)

[English](README.md) | [简体中文](README.zh-CN.md) | [免责声明全文](DISCLAIMER.md)

专为 **Steam / Rockstar 正版 GTA IV: The Complete Edition (`1.2.0.59`)** 打造的 C++20 + Dear ImGui 双模式修改器（当前版本 `v0.1.2Beta`），界面参照 GTA V Online 风格，支持原生 **DirectX 9** 与 **FusionFix + DXVK (Vulkan)**，并内置**简体中文 / English 实时一键切换**。

> **重要提示**：本项目**仅限单机线下模式与逆向研究学习使用**，严禁用于任何联机多人环境。本项目代码与文档包含 **AI 辅助生成**及 **AI 自动翻译**内容，下载或使用前请完整阅读下方[免责声明](#四免责声明与使用条款)。

---

## 一、双模式架构对比

| 对比维度 | 纯外部修改器 `GTAIV_ExternalTrainer.exe` | 注入式修改器 `GTAIV_OnlineMenu.dll` + `GTAIV_Injector.exe` |
| :--- | :--- | :--- |
| **进程架构** | 独立 `x64` 桌面窗口（D3D11 + ImGui） | 注入目标进程内 `x86` 覆盖层（D3D9/DXVK + MinHook + ImGui） |
| **入侵方式** | 零注入，仅 `ReadProcessMemory` / `WriteProcessMemory` | 挂钩 `CTheScripts::Process`、`IDirect3DDevice9` 与 `DirectInput8` |
| **地址解析** | `.text` 特征码扫描 + `1.2.0.59` RVA 兜底 | 进程内特征码扫描 + `FindNativeAddress` 原生脚本调用 |
| **双语切换** | 按系统语言自动初始化 + 顶部 `[EN / 中文]` 实时切换 | 按系统语言自动初始化 + 侧边栏与设置页实时切换 |
| **退出清理** | 关闭软件自动还原武器属性、全局变速、锁时与保护标志 | 章节刷车防崩拦截（`IS_MODEL_IN_CDIMAGE`），卸载前自动还原内存补丁 |
| **特色功能** | 本地坐标书签 (`teleports_custom.txt`)、前台聚焦防误触热键（*注：外置版已停止后续功能更新，保留兼容旧版*） | 47 款三章节载具刷出、**684 款全人物模型替换（保留武器血甲）**、M4/RPG 保镖小队、全 DLC 武器发放、**步行真·超级射速（MinHook 挂钩射击任务）**、**全城暴乱与单机趣味混乱菜单**、射线爆炸/火焰/瞬移枪、自动地面高度探测传送 |

---

## 二、功能与快捷键

### 1. 纯外部修改器（`GTAIV_ExternalTrainer.exe` — 已停止后续更新）
> 注：外置版已冻结在旧版功能状态（仅随源码保留编译兼容），所有新功能与修复均集中在下方的 **DLL 注入式修改器**。
- 打开即可等待并自动连接 `GTAIV.exe`；若权限不足会在状态栏提示以管理员身份运行。
- **聚焦防误触热键**（仅当 `GTAIV.exe` 或修改器窗口处于前台时生效，切屏上网不会误触）：
  - `F1`：开关无敌模式
  - `F2`：立即消除通缉星级
  - `F3`：当前载具修车 + 洗车
  - `F5`：传送到地图标点（带空降缓冲高度 Z 与防坠地锁定）
  - `F6`：开关穿墙自由飞行（`WASD` + `Space`/`Ctrl` + `Shift` 加速）
  - `F7`：开关无限弹药
  - `F8`：高度瞬间抬升 `+15m`（脱离地底）
  - `Num9` / `Num0`：载具喷射加速 / 瞬间急刹
- **武器模块**：
  - **无限弹药** 与独立 **无需换弹 (No Reload)**（扩容弹匣并按剩余备弹实时回填，跳过换弹阶段）
  - **超级射速 (999999 Rapid Fire)**：将 `FireRate` / `BlindFireRate` 设为 `100.0f` 并实时清零 `CWeapon_State` 与 `CWeapon_NextShotTimeMs`，霰弹/手枪/RPG 按住左键连续高速射击
  - **一击必杀 (Super Damage + 破甲)**：覆盖 `0..59` 全武器槽位（含空手拳击），写入 `Damage = 32767`、附加 `WepFlag_ArmourPenetrating`（`0x800`）破甲位并补正载具/NPC 伤害倍率
  - **超高精准度 (Zero Spread)** 与 **一键还原默认武器属性**

### 2. DLL 注入式修改器（`GTAIV_OnlineMenu.dll` + `GTAIV_Injector.exe`）
- **加载方式（二选一）**：
  1. **动态注入（推荐）**：进游戏后运行 `GTAIV_Injector.exe`。菜单「设置免责」页随时可点击 **安全卸载注入式修改器**。
     - 注入器命令行支持：`--dll <路径>`、`--timeout <毫秒>`、`--lang <en|zh>`、`--no-pause` (`-n`)、`--version` (`-v`)、`--help` (`-h`)。
  2. **ASI 自动加载**：把 `GTAIV_OnlineMenu.dll` 改名为 `GTAIV_OnlineMenu.asi` 放入游戏目录 `GTAIV\plugins\`（配合 ASI Loader / `dinput8.dll`）。
- **菜单热键**：默认隐藏不影响操作，游戏内按 `Insert` 或 `F4` 开关菜单（按 `Esc` 或关闭按钮也可关闭），菜单开启时自动拦截游戏 `DirectInput8` 鼠标与键盘防止视角乱转。
- **核心亮点（单机专属）**：
  - **徒步超级射速 (`Rapid Fire`, 持续完善中)**：同时调整 `CWeaponInfo`、通过 MinHook 挂钩 `CanPlayerFire` / `CTaskSimpleFireGun::ProcessPed` / `Tick`，并在脚本帧增加相机准星射线 `CWeapon::Fire` 直发兜底。（*`v0.1.2Beta` 现状：步枪/冲锋枪等全自动武器徒步有效，手枪/沙鹰、霰弹枪与 RPG 仍在继续排查修复中*）
  - **人物模型替换 (`Models`)**：收录 **IV + TLAD + TBoGT 共 684 款角色/NPC 模型**（分类筛选 + 搜索 + 章节安全过滤），一键变身并自动保留所有武器、弹药、血量与护甲，支持一键还原章节默认主角 (`player`)。
  - **趣味混乱 (`Fun`)**：提供纯单机娱乐功能——**全城暴乱（NPC 互殴火拼 + 可选不打玩家）**、全城追杀玩家、超级拳击 / 爆炸近战、斥力排斥场、黑洞引力漩涡、**发射载具炮弹**、天降爆破雨、月球零重力、醉酒视野、步行随身电台、`[B]` 一键布娃娃倒地、自定义 FOV 及一键全城爆破/飞车/缴械/爆头/空袭。
- **防崩溃与日志**：
  - 内置 GTA IV（28 款）+ TLAD/TBoGT（5 款）+ TBoGT（14 款）共 **47 款载具**，已对照三章节 `vehicles.ide` 校验模型哈希与章节掩码，调用 `IS_MODEL_IN_CDIMAGE` 与 `IS_THIS_MODEL_A_VEHICLE` 拦截未加载 DLC 模型防止崩溃；人物换模同样调用 `IS_MODEL_IN_CDIMAGE` 与 `IS_THIS_MODEL_A_PED` 安全校验。
  - 会话日志写入 `%TEMP%\GTAIV_OnlineMenu.log`。

---

## 三、从源码编译

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Clean -Strict -Package
```

输出产物位于 `dist\`：
- `dist\GTAIV_ExternalTrainer.exe`
- `dist\GTAIV_OnlineMenu.dll`
- `dist\GTAIV_Injector.exe`
- `dist\GTAIV_Trainers_v0.1.2Beta.zip`

---

## 四、免责声明与使用条款

> 完整中英文对照免责声明请查阅 [DISCLAIMER.md](DISCLAIMER.md)。

1. **仅限学习研究与单机线下使用**：本软件为开源非官方工具，**严禁**用于任何线上多人联机、竞技对抗、恶意骚扰或违反服务条款（ToS/EULA）的行为。
2. **商标与版权声明**：*Grand Theft Auto IV*、*Rockstar Games*、*Take-Two Interactive* 等商标与版权归 Take-Two Interactive Software, Inc. 所有。本项目与官方**无任何关联、授权或背书**。
3. **不含任何游戏资产**：本仓库不包含任何游戏本体文件、模型资源或解密/破解密钥，请通过正版渠道购买游戏。
4. **无担保与风险自担（“AS IS”）**：软件按“现状”提供，不作任何担保。内存读写与 DLL 注入可能导致闪退、任务卡死或存档损坏，**使用前请务必备份游戏存档**；使用者自行承担全部风险。
5. **杀毒误报说明**：外部内存读写与远程线程 DLL 注入、`MinHook` 挂钩行为易触发杀毒软件启发式误报。本项目完全开源，建议自行检查源码并使用 `build.ps1` 或 GitHub Actions 从源码构建。
6. **法律与协议合规**：使用前请确认符合当地法律法规与软件 EULA。
7. **AI 辅助开发声明**：本项目的 C++ 源码编写、内存特征码与原生函数分析、缺陷排查及更新日志均由**人工智能（AI）辅助生成与迭代**。AI 生成代码可能存在未预见的逻辑漏洞、边界异常或兼容性风险，请知悉并自行评估使用。
8. **AI 翻译声明**：本项目的双语界面文案（简体中文 / English）、`README`、`DISCLAIMER` 及功能说明均由**人工智能（AI）辅助翻译与校对**，可能存在译文不够地道、专业术语偏差或语义歧义；如遇歧义，请以源码实际实现为准。

---

## 五、开源协议与第三方组件

- 本项目源码采用 [MIT License](LICENSE) 开源。
- `third_party/` 第三方组件说明详见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)（Dear ImGui v1.93.1 MIT / MinHook v1.3.4 BSD-2-Clause）。

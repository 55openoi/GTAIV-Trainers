# Legal Disclaimer & Terms of Use (`v0.1.1Beta`)

[English](#english) | [简体中文](#简体中文)

---

<a name="english"></a>
## English

### 1. Educational, Research & Offline Single-Player Use Only
This project (**GTA IV Dual Trainer**, version `v0.1.1Beta`) is an open-source, unofficial memory inspection and modding utility developed strictly for **educational reverse-engineering research, accessibility, and personal offline single-player entertainment** in *Grand Theft Auto IV: The Complete Edition (`1.2.0.59`)*.

- You **MUST NOT** use this software in any online, multiplayer, co-op, or competitive environment, nor for griefing, harassment, gaining unfair advantages over other players, or bypassing third-party anti-cheat systems.
- The authors and contributors strongly condemn malicious cheating in multiplayer environments and assume no responsibility for user misuse.

### 2. Intellectual Property, Trademarks & Nominative Fair Use
- **Grand Theft Auto**, **Grand Theft Auto IV**, **The Lost and Damned**, **The Ballad of Gay Tony**, **Rockstar Games**, **Rockstar North**, and **Take-Two Interactive** are registered trademarks and copyrights of **Take-Two Interactive Software, Inc.** and/or its subsidiaries.
- This project is **NOT** affiliated with, endorsed by, sponsored by, or officially connected with Rockstar Games or Take-Two Interactive in any way.
- All game-related names, vehicle identifiers, and version strings are referenced strictly under nominative fair use solely to identify target compatibility.

### 3. No Game Assets, Binaries, or Circumvention Keys Included
This repository contains **zero** copyrighted game files, 3D assets, scripts, DRM-bypass binaries, activation keys, or redistributed commercial components. Users must legally own and install *Grand Theft Auto IV: The Complete Edition* through official platforms (such as Steam or Rockstar Games Launcher).

### 4. Limitation of Liability & Disclaimer of Warranty ("AS IS")
THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS **"AS IS"**, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, STABILITY, AND NON-INFRINGEMENT.

IN NO EVENT SHALL THE AUTHORS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, WITHOUT LIMITATION, GAME CRASHES, CORRUPTED OR LOST SAVE FILES, SYSTEM INSTABILITY, ACCOUNT SUSPENSIONS/BANS, OR DATA LOSS) ARISING IN ANY WAY OUT OF THE USE OF OR INABILITY TO USE THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

- Modifying runtime memory and injecting DLLs inherently carries crash and save-corruption risks (for example, rapid vehicle spawning or extreme physics alterations during missions). **Always back up your GTA IV save directory before use.**

### 5. Antivirus & Windows SmartScreen Heuristic Notice
Memory-editing utilities (`ReadProcessMemory`, `WriteProcessMemory`) and DLL injectors (`VirtualAllocEx`, `CreateRemoteThread`, `LoadLibraryW`, `MinHook`) exhibit API call patterns commonly flagged by heuristic/behavioral antivirus scanners (false positives).
- Because this project is 100% open source, we encourage you to **inspect the source code directly** and compile binaries yourself using `build.ps1` or verify builds produced transparently via GitHub Actions CI.

### 6. Compliance with Local Laws & EULA
By downloading, compiling, or running this software, you agree that you are solely responsible for ensuring your usage complies with applicable local laws, copyright statutes, and the target software's End User License Agreement (EULA). If such use is restricted in your jurisdiction or prohibited by your terms of service, do not use this software.

### 7. AI-Assisted Development Statement
All source code, memory-offset/AOB analysis, bug diagnostics, and release documentation in this repository were created and iterated with **Artificial Intelligence (AI)** assistance. AI-generated code and reverse-engineering heuristics may contain unforeseen logic errors, edge-case bugs, or crashes across different game states or updates. You are encouraged to review the source code before compiling or executing.

### 8. AI Translation Disclaimer
Bilingual user-interface strings (`English` / `简体中文`), documentation (`README`, `DISCLAIMER`), and changelogs in this project were translated and formatted with **AI assistance**. Automated translations may contain unnatural phrasing, terminology inaccuracies, or minor semantic differences between languages. Where any discrepancy exists, the actual source-code behavior governs.

---

<a name="简体中文"></a>
## 简体中文

### 1. 仅限学习研究与单机线下娱乐
本项目（**GTA IV 双模式修改器**，版本 `v0.1.1Beta`）为开源、非官方的独立辅助与内存机制学习工具，仅面向 **《侠盗猎车手 IV：完整版》(Grand Theft Auto IV: The Complete Edition `1.2.0.59`)** 的 **个人单机线下模式** 与逆向技术研究。

- **严禁**将本修改器及配套注入器用于任何在线联机、多人对战、合作会话、恶意骚扰他人、破坏联机公平性或绕过反作弊保护。
- 作者与贡献者不支持亦不鼓励任何联机作弊行为，因违规使用产生的一切后果由使用者自行承担。

### 2. 知识产权、商标与合理指代声明
- **Grand Theft Auto**、**Grand Theft Auto IV**、**TLAD**、**TBoGT**、**Rockstar Games**、**Rockstar North** 与 **Take-Two Interactive** 等商标、名称及相关游戏资产均归 **Take-Two Interactive Software, Inc.** 及其关联公司所有。
- 本项目与 Rockstar Games 或 Take-Two Interactive **无任何官方关联、授权、赞助或背书关系**。仓库中出现的游戏名称与载具/武器代号仅用于客观说明适配目标。

### 3. 不包含任何游戏本体与版权文件
本仓库**绝对不包含**任何受版权保护的游戏原文件、资源包、DRM 破解补丁或激活密钥。请通过 Steam / Rockstar Games Launcher 等官方正版渠道获取并安装游戏。

### 4. 无担保声明与责任限制（“AS IS”）
本软件按**“现状”（AS IS）**提供，不附带任何明示或暗示的担保（包括但不限于适销性、特定用途适用性、稳定性与不侵权保证）。

在任何情况下，作者或贡献者均不对因使用或无法使用本软件而导致的任何直接、间接、附带、特殊、惩罚性或后果性损害承担责任（包括但不限于游戏闪退崩溃、任务卡死、**本地存档损坏或丢失**、成就异常、账号封禁、系统异常或数据损失）。
- 在进程外改写内存或向游戏内注入 DLL 本身存在崩溃或干扰任务脚本触发的可能，**使用前请务必提前备份你的游戏存档**。

### 5. 安全软件与杀毒误报说明
由于纯外部版使用了 `ReadProcessMemory` / `WriteProcessMemory` 读写游戏内存，注入版使用了 `VirtualAllocEx` / `CreateRemoteThread` / `LoadLibraryW` 及 `MinHook` API 挂钩技术，这类底层 API 行为特征容易被部分杀毒软件或 Windows Defender 标记为启发式风险/误报（False Positive）。
- 本项目代码完全公开，强烈建议有顾虑的用户自行审阅全部 C++ 源码，并使用 `build.ps1` 本地从零编译或直接核验 GitHub Actions 自动构建记录。

### 6. 法律与最终用户许可协议（EULA）合规
下载、编译或运行本软件即表示你知悉并同意上述条款，并自行负责确保使用方式符合所在国家/地区的法律法规以及游戏厂商的《最终用户许可协议》（EULA）。若你的适用条款禁止使用此类修改工具，请立即停止使用并删除相关文件。

### 7. AI 辅助开发声明
本仓库中的全部 C++ 源码、内存特征码分析、问题排查逻辑及发布文档均在**人工智能（AI）**辅助下生成与持续迭代。AI 辅助编写的底层内存读写或 Hook 代码可能存在未预见的逻辑缺陷、边界条件问题或特定场景崩溃风险，建议在编译或运行前自行审阅源码并自行承担使用风险。

### 8. AI 翻译声明
本项目程序界面中的中英双语文本（简体中文 / English）、`README`、`DISCLAIMER` 及更新日志均通过**人工智能（AI）**进行翻译与润色。机翻/AI 翻译内容可能存在译文不够地道、游戏专有名词偏差或语义不够准确的情况；若中英文表述存在任何歧义，均以实际代码实现为准，欢迎提交 Issue 或 PR 指正。

#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include "../shared/version.h"

namespace {

bool DetectChineseUi() {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE;
}

std::string WideToUtf8(std::wstring_view ws) {
    if (ws.empty()) return {};
    int need = WideCharToMultiByte(CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    if (need <= 0) return {};
    std::string out(static_cast<size_t>(need), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()), out.data(), need, nullptr, nullptr);
    return out;
}

DWORD FindProcessIdByName(const wchar_t* procName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, procName) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

bool IsModuleLoaded(DWORD pid, const wchar_t* moduleName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    bool found = false;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, moduleName) == 0) {
                found = true;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

void WaitForKeyIfInteractive(bool pauseOnExit, bool en) {
    if (!pauseOnExit) return;
    std::printf(en ? "\nPress any key to exit...\n" : "\n按任意键退出...\n");
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn && hIn != INVALID_HANDLE_VALUE) {
        DWORD mode = 0;
        if (GetConsoleMode(hIn, &mode)) {
            FlushConsoleInputBuffer(hIn);
            INPUT_RECORD rec{};
            DWORD read = 0;
            while (ReadConsoleInputW(hIn, &rec, 1, &read) && read > 0) {
                if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
                    WORD vk = rec.Event.KeyEvent.wVirtualKeyCode;
                    if (vk != VK_SHIFT && vk != VK_CONTROL && vk != VK_MENU &&
                        vk != VK_CAPITAL && vk != VK_NUMLOCK) {
                        return;
                    }
                }
            }
        }
    }
    std::getchar();
}

void PrintUsage(bool en) {
    if (en) {
        std::printf("Usage: GTAIV_Injector.exe [options] [dll_path]\n\n");
        std::printf("Options:\n");
        std::printf("  --dll <path>       Custom DLL path (default: GTAIV_OnlineMenu.dll beside injector)\n");
        std::printf("  --timeout <ms>     Max wait time for GTAIV.exe in ms (0 = wait forever, default 0)\n");
        std::printf("  --lang <en|zh>     Force console output language (default: auto-detect OS locale)\n");
        std::printf("  --no-pause, -n     Exit immediately without waiting for keypress\n");
        std::printf("  -v, --version      Print injector version\n");
        std::printf("  -h, --help         Show this help message\n");
    } else {
        std::printf("用法: GTAIV_Injector.exe [选项] [DLL路径]\n\n");
        std::printf("选项:\n");
        std::printf("  --dll <path>       指定要注入的 DLL 路径（默认同目录 GTAIV_OnlineMenu.dll）\n");
        std::printf("  --timeout <ms>     等待 GTAIV.exe 的最长毫秒数（0 表示持续等待，默认 0）\n");
        std::printf("  --lang <en|zh>     指定界面语言 en / zh（默认按系统语言自动识别）\n");
        std::printf("  --no-pause, -n     执行结束后不等待按键直接退出\n");
        std::printf("  -v, --version      输出版本号\n");
        std::printf("  -h, --help         显示本帮助信息\n");
    }
}

bool InjectDll(DWORD pid, const std::wstring& dllPath, bool en) {
    HANDLE hProc = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
                               PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
                               FALSE, pid);
    if (!hProc) {
        DWORD err = GetLastError();
        if (en) {
            std::printf("[Error] Unable to open GTAIV.exe (code: %lu)%s\n",
                        err, (err == ERROR_ACCESS_DENIED) ? " - try running as Administrator" : "");
        } else {
            std::printf("[错误] 无法打开 GTAIV.exe 进程 (错误码: %lu)%s\n",
                        err, (err == ERROR_ACCESS_DENIED) ? " - 权限不足，请右键以管理员身份运行" : "");
        }
        return false;
    }

    // Verify target is 32-bit WOW64 on 64-bit Windows
    BOOL wow64 = FALSE;
    if (IsWow64Process(hProc, &wow64) && !wow64) {
        SYSTEM_INFO si{};
        GetNativeSystemInfo(&si);
        if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) {
            std::printf(en ? "[Error] Target process is not 32-bit; injection aborted.\n"
                           : "[错误] 目标进程不是 32 位进程，拒绝注入。\n");
            CloseHandle(hProc);
            return false;
        }
    }

    size_t bytes = (dllPath.size() + 1) * sizeof(wchar_t);
    void* remoteBuf = VirtualAllocEx(hProc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remoteBuf) {
        std::printf(en ? "[Error] VirtualAllocEx failed (%lu)\n" : "[错误] VirtualAllocEx 失败 (%lu)\n", GetLastError());
        CloseHandle(hProc);
        return false;
    }

    if (!WriteProcessMemory(hProc, remoteBuf, dllPath.c_str(), bytes, nullptr)) {
        std::printf(en ? "[Error] WriteProcessMemory failed (%lu)\n" : "[错误] WriteProcessMemory 失败 (%lu)\n", GetLastError());
        VirtualFreeEx(hProc, remoteBuf, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return false;
    }

    HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
    FARPROC pLoadLibraryW = hKernel32 ? GetProcAddress(hKernel32, "LoadLibraryW") : nullptr;
    if (!pLoadLibraryW) {
        std::printf(en ? "[Error] Failed to resolve LoadLibraryW\n" : "[错误] 无法定位 LoadLibraryW\n");
        VirtualFreeEx(hProc, remoteBuf, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return false;
    }

    HANDLE hThread = CreateRemoteThread(hProc, nullptr, 0,
                                        reinterpret_cast<LPTHREAD_START_ROUTINE>(pLoadLibraryW),
                                        remoteBuf, 0, nullptr);
    if (!hThread) {
        std::printf(en ? "[Error] CreateRemoteThread failed (%lu)\n" : "[错误] CreateRemoteThread 失败 (%lu)\n", GetLastError());
        VirtualFreeEx(hProc, remoteBuf, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return false;
    }

    DWORD waitRes = WaitForSingleObject(hThread, 10000);
    DWORD exitCode = 0;
    if (waitRes == WAIT_OBJECT_0) {
        GetExitCodeThread(hThread, &exitCode);
    }
    CloseHandle(hThread);
    VirtualFreeEx(hProc, remoteBuf, 0, MEM_RELEASE);
    CloseHandle(hProc);

    if (waitRes == WAIT_TIMEOUT) {
        std::printf(en ? "[Error] Remote LoadLibraryW timed out.\n" : "[错误] 远程 LoadLibraryW 等待超时。\n");
        return false;
    }
    if (exitCode == 0) {
        std::printf(en ? "[Error] Remote LoadLibraryW returned NULL (missing dependency or blocked).\n"
                       : "[错误] 远程 LoadLibraryW 返回 NULL，可能缺少运行库依赖或被安全软件拦截。\n");
        return false;
    }
    return true;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    std::filesystem::path customDll;
    bool pauseOnExit = true;
    DWORD timeoutMs = 0;
    bool en = !DetectChineseUi();
    bool showHelp = false;
    bool showVersion = false;

    for (int i = 1; i < argc; ++i) {
        const wchar_t* arg = argv[i];
        if (wcscmp(arg, L"--lang") == 0 && (i + 1) < argc) {
            const wchar_t* lang = argv[++i];
            if (_wcsicmp(lang, L"en") == 0) en = true;
            else if (_wcsicmp(lang, L"zh") == 0) en = false;
        }
    }

    for (int i = 1; i < argc; ++i) {
        const wchar_t* arg = argv[i];
        if (wcscmp(arg, L"-h") == 0 || wcscmp(arg, L"--help") == 0) {
            showHelp = true;
        } else if (wcscmp(arg, L"-v") == 0 || wcscmp(arg, L"--version") == 0) {
            showVersion = true;
        } else if (wcscmp(arg, L"--lang") == 0 && (i + 1) < argc) {
            ++i;
        } else if (wcscmp(arg, L"--no-pause") == 0 || wcscmp(arg, L"-n") == 0) {
            pauseOnExit = false;
        } else if ((wcscmp(arg, L"--timeout") == 0 || wcscmp(arg, L"-t") == 0) && (i + 1) < argc) {
            timeoutMs = static_cast<DWORD>(std::wcstoul(argv[++i], nullptr, 10));
        } else if (wcscmp(arg, L"--dll") == 0 && (i + 1) < argc) {
            customDll = argv[++i];
        } else if (arg[0] != L'-' && customDll.empty()) {
            customDll = arg;
        } else {
            std::printf(en ? "[Error] Unknown or incomplete argument: %s\n\n"
                           : "[错误] 未知或缺少值的参数: %s\n\n",
                        WideToUtf8(arg).c_str());
            PrintUsage(en);
            return 2;
        }
    }

    if (showVersion) {
        std::printf("GTAIV_Injector %s (GTA IV %s)\n", GTA4_TRAINER_VERSION, GTA4_GAME_VERSION);
        return 0;
    }
    if (showHelp) {
        PrintUsage(en);
        return 0;
    }

    std::printf("==================================================\n");
    std::printf(en ? "  GTA IV (%s) Mod Menu DLL Injector %s\n"
                   : "  GTA IV (%s) 修改器 DLL 注入工具 %s\n",
                GTA4_GAME_VERSION, GTA4_TRAINER_VERSION);
    std::printf(en ? "  [Notice] Offline single-player & research use only.\n"
                   : "  [声明] 仅限单机线下研究与娱乐，严禁用于联机模式。\n");
    std::printf("==================================================\n\n");

    wchar_t exeDirBuf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exeDirBuf, MAX_PATH);
    std::filesystem::path exeDir = std::filesystem::path(exeDirBuf).parent_path();
    std::filesystem::path dllPath = customDll.empty() ? (exeDir / L"GTAIV_OnlineMenu.dll") : customDll;

    if (!std::filesystem::exists(dllPath)) {
        std::printf(en ? "[Error] DLL not found: %s\n" : "[错误] 找不到 DLL 文件: %s\n",
                    WideToUtf8(dllPath.wstring()).c_str());
        std::printf(en ? "Place GTAIV_OnlineMenu.dll beside the injector or pass --dll <path>.\n"
                       : "请确保 GTAIV_OnlineMenu.dll 与注入器在同一目录，或通过 --dll 指定路径。\n");
        WaitForKeyIfInteractive(pauseOnExit, en);
        return 1;
    }
    dllPath = std::filesystem::weakly_canonical(dllPath);

    std::printf(en ? "Target DLL: %s\n" : "目标 DLL: %s\n", WideToUtf8(dllPath.wstring()).c_str());
    std::printf(en ? "Waiting for GTAIV.exe...\n" : "正在等待 GTAIV.exe 启动...\n");

    const ULONGLONG startTick = GetTickCount64();
    DWORD pid = 0;
    for (;;) {
        pid = FindProcessIdByName(L"GTAIV.exe");
        if (pid != 0) break;
        if (timeoutMs > 0 && (GetTickCount64() - startTick) >= timeoutMs) {
            std::printf(en ? "[Timeout] GTAIV.exe was not detected within %lu ms.\n"
                           : "[超时] 在 %lu ms 内未检测到 GTAIV.exe。\n",
                        timeoutMs);
            WaitForKeyIfInteractive(pauseOnExit, en);
            return 3;
        }
        Sleep(250);
    }
    std::printf(en ? "Detected GTAIV.exe (PID: %lu)\n" : "已检测到 GTAIV.exe (PID: %lu)\n", pid);

    if (IsModuleLoaded(pid, dllPath.filename().c_str())) {
        std::printf(en ? "[Info] Mod Menu DLL is already loaded. Press [Insert] or [F4] in-game.\n"
                       : "[提示] 修改器 DLL 已经注入到游戏进程中，游戏内按 Insert 或 F4 即可开关菜单！\n");
        WaitForKeyIfInteractive(pauseOnExit, en);
        return 0;
    }

    std::printf(en ? "Injecting DLL...\n" : "正在注入 DLL...\n");
    const bool ok = InjectDll(pid, dllPath.wstring(), en);
    if (ok) {
        std::printf(en ? "\n[Success] Injected successfully!\nPress [Insert] or [F4] in-game to toggle the menu.\n"
                       : "\n[成功] 注入完成！\n请在游戏内按 [Insert] 或 [F4] 开关修改器菜单。\n");
    } else {
        std::printf(en ? "\n[Failed] Injection failed.\n" : "\n[失败] 注入未成功。\n");
    }
    WaitForKeyIfInteractive(pauseOnExit, en);
    return ok ? 0 : 1;
}

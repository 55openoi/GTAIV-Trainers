#define DIRECTINPUT_VERSION 0x0800
#include "d3d9_overlay.h"
#include "native_invoker.h"
#include "features.h"
#include "menu_ui.h"
#include "../shared/imgui_theme.h"
#include "MinHook.h"
#include "imgui.h"
#include "backends/imgui_impl_dx9.h"
#include "backends/imgui_impl_win32.h"
#include <windows.h>
#include <d3d9.h>
#include <dinput.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_set>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace gta4::internal {

namespace {
HMODULE g_SelfModule = nullptr;
HWND    g_GameHwnd = nullptr;
std::atomic<WNDPROC> g_OrigWndProc{ nullptr };
std::atomic<bool>    g_HwndIsUnicode{ false };
bool    g_ImGuiInit = false;
IDirect3DDevice9* g_LastDevice = nullptr;
IUnknown*         g_PrimaryDevUnk = nullptr;
IDirect3DDevice9* g_HookedDevice = nullptr;

// Start CLOSED so injection never hijacks game input before overlay is visible.
std::atomic<bool>     g_MenuOpen{ false };
std::atomic<bool>     g_UnloadRequested{ false };
std::atomic<uint64_t> g_LastRenderTick{ 0 };
std::atomic<uint64_t> g_LastPresentTick{ 0 };
std::atomic<uint64_t> g_LastPrimaryFrameTick{ 0 };
std::atomic<uint64_t> g_AttachTick{ 0 };
std::atomic<uint64_t> g_ConsumeEscUntil{ 0 };

std::recursive_mutex g_HookMutex;
std::mutex           g_HotkeyMutex;
bool                 g_PrevInsDown = false;
bool                 g_PrevF4Down  = false;
bool                 g_PrevEscDown = false;
bool                 g_WasMenuOpen = false;
RECT                 g_SavedClip{};
bool                 g_HasSavedClip = false;

using PresentFn     = HRESULT(WINAPI*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using PresentExFn   = HRESULT(WINAPI*)(IDirect3DDevice9Ex*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
using SwapPresentFn = HRESULT(WINAPI*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
using ResetFn       = HRESULT(WINAPI*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using ResetExFn     = HRESULT(WINAPI*)(IDirect3DDevice9Ex*, D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*);
using EndSceneFn    = HRESULT(WINAPI*)(IDirect3DDevice9*);
using ScriptsFn     = void(__cdecl*)();
using DiAcquireFn   = HRESULT(WINAPI*)(IDirectInputDevice8W*);
using DiStateFn     = HRESULT(WINAPI*)(IDirectInputDevice8W*, DWORD, LPVOID);
using DiDataFn      = HRESULT(WINAPI*)(IDirectInputDevice8W*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);

PresentFn     g_OrigPresent = nullptr;
PresentExFn   g_OrigPresentEx = nullptr;
SwapPresentFn g_OrigSwapPresent = nullptr;
ResetFn       g_OrigReset = nullptr;
ResetExFn     g_OrigResetEx = nullptr;
EndSceneFn    g_OrigEndScene = nullptr;
ScriptsFn     g_OrigScriptsProcess = nullptr;
DiAcquireFn   g_OrigDiAcquire = nullptr;
DiStateFn     g_OrigDiGetState = nullptr;
DiDataFn      g_OrigDiGetData = nullptr;

std::mutex           g_DiDeviceMutex;
std::unordered_set<void*> g_HookedTargets;
std::unordered_set<void*> g_MouseDevices;
std::unordered_set<void*> g_NonMouseDevices;
thread_local bool tls_InRenderOverlay = false;
thread_local bool tls_InPresentCall   = false;

HRESULT WINAPI HookedReset(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
HRESULT WINAPI HookedResetEx(IDirect3DDevice9Ex*, D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*);
HRESULT WINAPI HookedPresent(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
HRESULT WINAPI HookedPresentEx(IDirect3DDevice9Ex*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
HRESULT WINAPI HookedSwapPresent(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
HRESULT WINAPI HookedEndScene(IDirect3DDevice9*);

bool IsMouseDirectInputDevice(IDirectInputDevice8W* dev) {
    if (!dev) return false;
    {
        std::lock_guard<std::mutex> lock(g_DiDeviceMutex);
        if (g_MouseDevices.count(dev)) return true;
        if (g_NonMouseDevices.count(dev)) return false;
    }
    DIDEVICEINSTANCEW inst{};
    inst.dwSize = sizeof(inst);
    bool isMouse = SUCCEEDED(dev->GetDeviceInfo(&inst)) && ((inst.dwDevType & 0xFF) == DI8DEVTYPE_MOUSE);
    {
        std::lock_guard<std::mutex> lock(g_DiDeviceMutex);
        if (isMouse) g_MouseDevices.insert(dev);
        else g_NonMouseDevices.insert(dev);
    }
    return isMouse;
}

} // namespace

void WriteOverlayLog(const char* fmt, ...) {
    static std::mutex logMtx;
    static bool s_ResetOnFirstWrite = true;
    std::lock_guard<std::mutex> lock(logMtx);
    wchar_t tmpDir[MAX_PATH]{};
    DWORD len = GetTempPathW(MAX_PATH, tmpDir);
    if (!len || len >= MAX_PATH) return;
    wchar_t path[MAX_PATH]{};
    _snwprintf(path, MAX_PATH - 1, L"%sGTAIV_OnlineMenu.log", tmpDir);
    FILE* f = _wfopen(path, s_ResetOnFirstWrite ? L"w" : L"a");
    if (!f) return;
    s_ResetOnFirstWrite = false;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::fprintf(f, "[%02u:%02u:%02u.%03u] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(f, fmt, args);
    va_end(args);
    std::fprintf(f, "\n");
    std::fclose(f);
}

namespace {

bool HookUnique(void* target, void* detour, void** orig) {
    if (!target || g_HookedTargets.count(target)) return false;
    MH_STATUS st = MH_CreateHook(target, detour, orig);
    if (st == MH_OK) {
        g_HookedTargets.insert(target);
        return true;
    }
    WriteOverlayLog("MH_CreateHook failed target=%p status=%d", target, static_cast<int>(st));
    return false;
}

bool IsGameWindowFocused() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    return fgPid == GetCurrentProcessId();
}

// Fail-safe input gate: NEVER block DirectInput unless menu is open AND frames are actively rendering.
bool ShouldBlockGameInput() {
    if (g_UnloadRequested.load() || !g_ImGuiInit || !g_MenuOpen.load()) {
        return false;
    }
    uint64_t lastRender = g_LastRenderTick.load();
    if (lastRender == 0 || (GetTickCount64() - lastRender) > 500) {
        return false;
    }
    return IsGameWindowFocused();
}

HWND ResolveGameWindow(IDirect3DDevice9* device) {
    D3DDEVICE_CREATION_PARAMETERS params{};
    if (device && SUCCEEDED(device->GetCreationParameters(&params))) {
        if (params.hFocusWindow && IsWindow(params.hFocusWindow)) {
            return params.hFocusWindow;
        }
    }
    if (g_Globals.hwndPtr && *g_Globals.hwndPtr && IsWindow(*g_Globals.hwndPtr)) {
        return *g_Globals.hwndPtr;
    }
    HWND hw = FindWindowW(L"grcWindow", nullptr);
    return (hw && IsWindow(hw)) ? hw : nullptr;
}

void SyncCursorLockState(bool menuOpen) {
    if (menuOpen && !g_WasMenuOpen) {
        if (GetClipCursor(&g_SavedClip)) g_HasSavedClip = true;
        ClipCursor(nullptr);
    } else if (!menuOpen && g_WasMenuOpen) {
        if (g_HasSavedClip && IsGameWindowFocused()) {
            ClipCursor(&g_SavedClip);
        }
        g_HasSavedClip = false;
    }
    g_WasMenuOpen = menuOpen;
}

LRESULT CALLBACK GameWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

IUnknown* GetCanonicalUnknown(IDirect3DDevice9* dev) {
    if (!dev) return nullptr;
    IUnknown* unk = nullptr;
    if (SUCCEEDED(dev->QueryInterface(__uuidof(IUnknown), reinterpret_cast<void**>(&unk))) && unk) {
        unk->Release();
        return unk;
    }
    return dev;
}

void DetachWindowHookLocked() {
    WNDPROC orig = g_OrigWndProc.exchange(nullptr);
    bool isUnicode = g_HwndIsUnicode.load();
    if (orig && g_GameHwnd && IsWindow(g_GameHwnd)) {
        LONG_PTR cur = isUnicode
            ? GetWindowLongPtrW(g_GameHwnd, GWLP_WNDPROC)
            : GetWindowLongPtrA(g_GameHwnd, GWLP_WNDPROC);
        if (cur == reinterpret_cast<LONG_PTR>(GameWindowProc)) {
            if (isUnicode) {
                SetWindowLongPtrW(g_GameHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(orig));
            } else {
                SetWindowLongPtrA(g_GameHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(orig));
            }
        }
    }
    g_GameHwnd = nullptr;
    g_HwndIsUnicode.store(false);
}

LRESULT CallOriginalWndProc(WNDPROC orig, bool isUnicode, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (orig) {
        return isUnicode ? CallWindowProcW(orig, hwnd, msg, wp, lp)
                         : CallWindowProcA(orig, hwnd, msg, wp, lp);
    }
    return isUnicode ? DefWindowProcW(hwnd, msg, wp, lp)
                     : DefWindowProcA(hwnd, msg, wp, lp);
}

LRESULT CALLBACK GameWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WNDPROC orig = g_OrigWndProc.load();
    bool isUnicode = g_HwndIsUnicode.load();
    if (msg == WM_NCDESTROY) {
        g_MenuOpen.store(false);
        DetachWindowHookLocked();
        return CallOriginalWndProc(orig, isUnicode, hwnd, msg, wp, lp);
    }

    if ((msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !wp)) && g_MenuOpen.load()) {
        g_MenuOpen.store(false);
    }

    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && ((lp & 0x40000000) == 0)) {
        if (wp == VK_INSERT || wp == VK_F4) {
            PollOverlayHotkey();
            if (g_MenuOpen.load()) return 0;
        } else if (wp == VK_ESCAPE && g_MenuOpen.load()) {
            SetOverlayMenuOpen(false);
            g_ConsumeEscUntil.store(GetTickCount64() + 180);
            return 0;
        }
    }

    if ((msg == WM_KEYUP || msg == WM_SYSKEYUP) && wp == VK_ESCAPE && GetTickCount64() < g_ConsumeEscUntil.load()) {
        return 0;
    }

    if (ShouldBlockGameInput()) {
        ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp);
        if (msg == WM_SETCURSOR && LOWORD(lp) == HTCLIENT) {
            SetCursor(nullptr);
            return TRUE;
        }
        if ((msg >= WM_KEYFIRST && msg <= WM_KEYLAST) ||
            (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)) {
            return 0;
        }
        if (msg == WM_INPUT) {
            return CallOriginalWndProc(orig, isUnicode, hwnd, msg, wp, lp);
        }
    }

    return CallOriginalWndProc(orig, isUnicode, hwnd, msg, wp, lp);
}

HRESULT WINAPI HookedDiAcquire(IDirectInputDevice8W* dev) {
    if (ShouldBlockGameInput()) {
        return DI_OK;
    }
    return g_OrigDiAcquire ? g_OrigDiAcquire(dev) : DI_OK;
}

HRESULT WINAPI HookedDiGetState(IDirectInputDevice8W* dev, DWORD cbData, LPVOID lpvData) {
    HRESULT hr = g_OrigDiGetState ? g_OrigDiGetState(dev, cbData, lpvData) : E_FAIL;
    if (SUCCEEDED(hr) && lpvData && ShouldBlockGameInput()) {
        if (cbData == sizeof(DIMOUSESTATE) || cbData == sizeof(DIMOUSESTATE2)) {
            const auto* ms = reinterpret_cast<const DIMOUSESTATE*>(lpvData);
            if (ImGui::GetCurrentContext()) {
                ImGuiIO& io = ImGui::GetIO();
                for (int i = 0; i < 3; ++i) {
                    io.AddMouseButtonEvent(i, (ms->rgbButtons[i] & 0x80) != 0);
                }
                if (ms->lZ != 0) {
                    io.AddMouseWheelEvent(0.0f, static_cast<float>(ms->lZ) / WHEEL_DELTA);
                }
            }
            std::memset(lpvData, 0, cbData);
        } else if (cbData == 256) {
            std::memset(lpvData, 0, cbData);
        }
    }
    return hr;
}

HRESULT WINAPI HookedDiGetData(IDirectInputDevice8W* dev, DWORD cbObjectData, LPDIDEVICEOBJECTDATA rgdod, LPDWORD pdwInOut, DWORD dwFlags) {
    bool block = ShouldBlockGameInput();
    if (block) dwFlags &= ~DIGDD_PEEK;
    HRESULT hr = g_OrigDiGetData ? g_OrigDiGetData(dev, cbObjectData, rgdod, pdwInOut, dwFlags) : E_FAIL;
    if (SUCCEEDED(hr) && block && pdwInOut) {
        if (rgdod && cbObjectData == sizeof(DIDEVICEOBJECTDATA) && ImGui::GetCurrentContext() && IsMouseDirectInputDevice(dev)) {
            ImGuiIO& io = ImGui::GetIO();
            for (DWORD i = 0; i < *pdwInOut; ++i) {
                if (rgdod[i].dwOfs >= DIMOFS_BUTTON0 && rgdod[i].dwOfs <= DIMOFS_BUTTON2) {
                    io.AddMouseButtonEvent(static_cast<int>(rgdod[i].dwOfs - DIMOFS_BUTTON0), (rgdod[i].dwData & 0x80) != 0);
                } else if (rgdod[i].dwOfs == DIMOFS_Z) {
                    io.AddMouseWheelEvent(0.0f, static_cast<float>(static_cast<LONG>(rgdod[i].dwData)) / WHEEL_DELTA);
                }
            }
        }
        *pdwInOut = 0;
    }
    return hr;
}

void AttachDeviceHooks(IDirect3DDevice9* device) {
    if (!device || g_HookedDevice == device) return;
    void** vtbl = *reinterpret_cast<void***>(device);
    bool added = false;
    added |= HookUnique(vtbl[16], reinterpret_cast<void*>(&HookedReset),    reinterpret_cast<void**>(&g_OrigReset));
    added |= HookUnique(vtbl[17], reinterpret_cast<void*>(&HookedPresent),  reinterpret_cast<void**>(&g_OrigPresent));
    added |= HookUnique(vtbl[42], reinterpret_cast<void*>(&HookedEndScene), reinterpret_cast<void**>(&g_OrigEndScene));

    IDirect3DDevice9Ex* devEx = nullptr;
    if (SUCCEEDED(device->QueryInterface(__uuidof(IDirect3DDevice9Ex), reinterpret_cast<void**>(&devEx))) && devEx) {
        void** exVtbl = *reinterpret_cast<void***>(devEx);
        added |= HookUnique(exVtbl[121], reinterpret_cast<void*>(&HookedPresentEx), reinterpret_cast<void**>(&g_OrigPresentEx));
        added |= HookUnique(exVtbl[132], reinterpret_cast<void*>(&HookedResetEx),   reinterpret_cast<void**>(&g_OrigResetEx));
        devEx->Release();
    }

    IDirect3DSwapChain9* sc = nullptr;
    if (SUCCEEDED(device->GetSwapChain(0, &sc)) && sc) {
        void** scVtbl = *reinterpret_cast<void***>(sc);
        added |= HookUnique(scVtbl[3], reinterpret_cast<void*>(&HookedSwapPresent), reinterpret_cast<void**>(&g_OrigSwapPresent));
        sc->Release();
    }

    if (added) {
        MH_EnableHook(MH_ALL_HOOKS);
        WriteOverlayLog("Device hooks updated for %p (EndScene/Present/PresentEx/SwapChain)", device);
    }
    g_HookedDevice = device;
}

bool IsPrimaryImGuiDevice(IDirect3DDevice9* device, IUnknown* curUnk) {
    if (!g_ImGuiInit || !device) return false;
    return (g_LastDevice == device) || (curUnk && g_PrimaryDevUnk && curUnk == g_PrimaryDevUnk);
}

void EnsureImGuiInitialized(IDirect3DDevice9* device) {
    IUnknown* curUnk = GetCanonicalUnknown(device);
    if (IsPrimaryImGuiDevice(device, curUnk)) {
        return;
    }

    if (g_ImGuiInit) {
        ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_ImGuiInit = false;
        g_LastDevice = nullptr;
        g_PrimaryDevUnk = nullptr;
    }

    HWND targetHwnd = ResolveGameWindow(device);
    if (!targetHwnd) return;

    if (g_GameHwnd != targetHwnd || !g_OrigWndProc.load()) {
        DetachWindowHookLocked();
        g_GameHwnd = targetHwnd;
        bool isUni = (IsWindowUnicode(g_GameHwnd) != FALSE);
        g_HwndIsUnicode.store(isUni);
        LONG_PTR prev = isUni
            ? SetWindowLongPtrW(g_GameHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GameWindowProc))
            : SetWindowLongPtrA(g_GameHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GameWindowProc));
        if (prev && prev != reinterpret_cast<LONG_PTR>(GameWindowProc)) {
            g_OrigWndProc.store(reinterpret_cast<WNDPROC>(prev));
        } else {
            g_OrigWndProc.store(nullptr);
        }
        WriteOverlayLog("Resolved HWND=%p unicode=%d wndproc=%p",
                        g_GameHwnd, isUni ? 1 : 0, reinterpret_cast<void*>(g_OrigWndProc.load()));
    }

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NoMouseCursorChange;
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    LoadChineseFriendlyFont(17.0f);
    ApplyOnlineMenuStyle(g_Config.themeIdx);

    if (ImGui_ImplWin32_Init(g_GameHwnd) && ImGui_ImplDX9_Init(device)) {
        g_LastDevice = device;
        g_PrimaryDevUnk = curUnk;
        g_ImGuiInit = true;
        g_LastPrimaryFrameTick.store(GetTickCount64());
        WriteOverlayLog("ImGui DX9 initialized on device=%p (unk=%p) hwnd=%p", device, curUnk, g_GameHwnd);
    } else {
        ImGui::DestroyContext();
        WriteOverlayLog("FAILED ImGui_ImplWin32/DX9 init on device=%p", device);
    }
}

void RenderImGuiFrame(IDirect3DDevice9* device, bool inPresent) {
    if (!device || g_UnloadRequested.load() || tls_InRenderOverlay) return;
    tls_InRenderOverlay = true;

    std::lock_guard<std::recursive_mutex> lock(g_HookMutex);
    uint64_t nowMs = GetTickCount64();
    if (g_ImGuiInit) {
        IUnknown* curUnk = GetCanonicalUnknown(device);
        if (!IsPrimaryImGuiDevice(device, curUnk)) {
            if ((nowMs - g_LastPrimaryFrameTick.load()) < 1000) {
                tls_InRenderOverlay = false;
                return;
            }
        } else if (g_LastDevice) {
            device = g_LastDevice;
        }
    }

    EnsureImGuiInitialized(device);
    PollOverlayHotkey();

    bool menuOpen = g_MenuOpen.load();
    SyncCursorLockState(menuOpen);

    bool showBanner = g_Config.showHudOverlay || ((nowMs - g_AttachTick.load()) < 8000);

    if (g_ImGuiInit && (menuOpen || showBanner)) {
        if (SUCCEEDED(device->TestCooperativeLevel())) {
            IDirect3DSurface9* backbuffer = nullptr;
            IDirect3DStateBlock9* state = nullptr;
            if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer)) &&
                SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &state))) {
                state->Capture();
                D3DCAPS9 caps{};
                device->GetDeviceCaps(&caps);
                UINT rtCount = std::min<UINT>(4, caps.NumSimultaneousRTs);
                std::array<IDirect3DSurface9*, 4> oldRTs{};
                for (UINT i = 0; i < rtCount; ++i) device->GetRenderTarget(i, &oldRTs[i]);
                IDirect3DSurface9* oldDepth = nullptr;
                device->GetDepthStencilSurface(&oldDepth);

                device->SetDepthStencilSurface(nullptr);
                for (UINT i = 1; i < rtCount; ++i) device->SetRenderTarget(i, nullptr);
                device->SetRenderTarget(0, backbuffer);
                device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
                device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
                device->SetRenderState(D3DRS_TEXTUREFACTOR, 0xFFFFFFFF);
                device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
                device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
                device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                device->SetTextureStageState(0, D3DTSS_RESULTARG, D3DTA_CURRENT);
                device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
                for (DWORD s = 1; s < 8; ++s) device->SetTexture(s, nullptr);

                bool ownScene = inPresent ? SUCCEEDED(device->BeginScene()) : false;
                ImGui_ImplDX9_NewFrame();
                ImGui_ImplWin32_NewFrame();

                ImGuiIO& io = ImGui::GetIO();
                io.MouseDrawCursor = menuOpen;
                if (menuOpen && g_GameHwnd && IsGameWindowFocused()) {
                    ClipCursor(nullptr);
                    POINT pt{};
                    if (GetCursorPos(&pt) && ScreenToClient(g_GameHwnd, &pt)) {
                        io.AddMousePosEvent(static_cast<float>(pt.x), static_cast<float>(pt.y));
                    }
                }

                ImGui::NewFrame();
                DrawOnlineMenuUI(menuOpen);
                ImGui::EndFrame();
                ImGui::Render();
                ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
                if (ownScene) device->EndScene();

                for (UINT i = 0; i < rtCount; ++i) {
                    device->SetRenderTarget(i, oldRTs[i]);
                    if (oldRTs[i]) oldRTs[i]->Release();
                }
                device->SetDepthStencilSurface(oldDepth);
                if (oldDepth) oldDepth->Release();
                state->Apply();
                state->Release();
                backbuffer->Release();
                g_LastRenderTick.store(GetTickCount64());
                g_LastPrimaryFrameTick.store(GetTickCount64());
            } else {
                if (state) state->Release();
                if (backbuffer) backbuffer->Release();
            }
        }
    } else if (g_ImGuiInit) {
        g_LastRenderTick.store(nowMs);
        g_LastPrimaryFrameTick.store(nowMs);
    }

    tls_InRenderOverlay = false;
}

void __cdecl HookedScriptsProcess() {
    if (g_OrigScriptsProcess) g_OrigScriptsProcess();
    if (g_UnloadRequested.load()) return;

    PollOverlayHotkey();
    if (g_Globals.d3dDevicePtr && *g_Globals.d3dDevicePtr) {
        auto* activeDev = reinterpret_cast<IDirect3DDevice9*>(*g_Globals.d3dDevicePtr);
        if (activeDev != g_HookedDevice) {
            AttachDeviceHooks(activeDev);
        }
    }
    OnScriptTick();
}

HRESULT WINAPI HookedPresent(IDirect3DDevice9* device, const RECT* src, const RECT* dst, HWND wnd, const RGNDATA* dirty) {
    g_LastPresentTick.store(GetTickCount64());
    if (!tls_InPresentCall) {
        tls_InPresentCall = true;
        RenderImGuiFrame(device, true);
        HRESULT hr = g_OrigPresent ? g_OrigPresent(device, src, dst, wnd, dirty) : D3DERR_INVALIDCALL;
        tls_InPresentCall = false;
        return hr;
    }
    return g_OrigPresent ? g_OrigPresent(device, src, dst, wnd, dirty) : D3DERR_INVALIDCALL;
}

HRESULT WINAPI HookedPresentEx(IDirect3DDevice9Ex* device, const RECT* src, const RECT* dst, HWND wnd, const RGNDATA* dirty, DWORD flags) {
    g_LastPresentTick.store(GetTickCount64());
    if (!tls_InPresentCall) {
        tls_InPresentCall = true;
        RenderImGuiFrame(device, true);
        HRESULT hr = g_OrigPresentEx ? g_OrigPresentEx(device, src, dst, wnd, dirty, flags) : D3DERR_INVALIDCALL;
        tls_InPresentCall = false;
        return hr;
    }
    return g_OrigPresentEx ? g_OrigPresentEx(device, src, dst, wnd, dirty, flags) : D3DERR_INVALIDCALL;
}

HRESULT WINAPI HookedSwapPresent(IDirect3DSwapChain9* chain, const RECT* src, const RECT* dst, HWND wnd, const RGNDATA* dirty, DWORD flags) {
    g_LastPresentTick.store(GetTickCount64());
    if (!tls_InPresentCall && chain) {
        tls_InPresentCall = true;
        IDirect3DDevice9* dev = nullptr;
        if (SUCCEEDED(chain->GetDevice(&dev)) && dev) {
            RenderImGuiFrame(dev, true);
            dev->Release();
        }
        HRESULT hr = g_OrigSwapPresent ? g_OrigSwapPresent(chain, src, dst, wnd, dirty, flags) : D3DERR_INVALIDCALL;
        tls_InPresentCall = false;
        return hr;
    }
    return g_OrigSwapPresent ? g_OrigSwapPresent(chain, src, dst, wnd, dirty, flags) : D3DERR_INVALIDCALL;
}

HRESULT WINAPI HookedEndScene(IDirect3DDevice9* device) {
    // Only render from EndScene if Present/PresentEx/SwapPresent has not fired recently (e.g. wrapper hijack).
    if (!tls_InRenderOverlay && !tls_InPresentCall && (GetTickCount64() - g_LastPresentTick.load()) > 150) {
        RenderImGuiFrame(device, false);
    }
    return g_OrigEndScene ? g_OrigEndScene(device) : D3DERR_INVALIDCALL;
}

template <typename CallOrigFn>
HRESULT RunResetWithImGui(IDirect3DDevice9* device, CallOrigFn&& callOrig) {
    std::lock_guard<std::recursive_mutex> lock(g_HookMutex);
    const bool isPrimary = IsPrimaryImGuiDevice(device, GetCanonicalUnknown(device));
    if (isPrimary) ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = callOrig();
    if (SUCCEEDED(hr) && isPrimary) ImGui_ImplDX9_CreateDeviceObjects();
    return hr;
}

HRESULT WINAPI HookedReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* pp) {
    return RunResetWithImGui(device, [&]() {
        return g_OrigReset ? g_OrigReset(device, pp) : D3DERR_INVALIDCALL;
    });
}

HRESULT WINAPI HookedResetEx(IDirect3DDevice9Ex* device, D3DPRESENT_PARAMETERS* pp, D3DDISPLAYMODEEX* mode) {
    return RunResetWithImGui(device, [&]() {
        return g_OrigResetEx ? g_OrigResetEx(device, pp, mode) : D3DERR_INVALIDCALL;
    });
}

void ProbeDirectInputHooks() {
    for (const IID* iid : { &IID_IDirectInput8W, &IID_IDirectInput8A }) {
        IDirectInput8W* di = nullptr;
        if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, *iid, reinterpret_cast<void**>(&di), nullptr)) || !di) {
            continue;
        }
        for (const GUID& guid : { GUID_SysMouse, GUID_SysKeyboard }) {
            IDirectInputDevice8W* dev = nullptr;
            if (SUCCEEDED(di->CreateDevice(guid, &dev, nullptr)) && dev) {
                void** vtbl = *reinterpret_cast<void***>(dev);
                HookUnique(vtbl[7],  reinterpret_cast<void*>(&HookedDiAcquire),  reinterpret_cast<void**>(&g_OrigDiAcquire));
                HookUnique(vtbl[9],  reinterpret_cast<void*>(&HookedDiGetState), reinterpret_cast<void**>(&g_OrigDiGetState));
                HookUnique(vtbl[10], reinterpret_cast<void*>(&HookedDiGetData),  reinterpret_cast<void**>(&g_OrigDiGetData));
                dev->Release();
            }
        }
        di->Release();
    }
}
} // namespace

bool IsOverlayMenuOpen() {
    return g_MenuOpen.load();
}

void SetOverlayMenuOpen(bool open) {
    bool prev = g_MenuOpen.exchange(open);
    if (prev != open) {
        if (!open && ImGui::GetCurrentContext()) {
            ImGuiIO& io = ImGui::GetIO();
            io.ClearInputKeys();
            io.ClearInputMouse();
        }
        SyncCursorLockState(open);
        WriteOverlayLog("Menu state changed -> %s", open ? "OPEN" : "CLOSED");
    }
}

void PollOverlayHotkey() {
    std::lock_guard<std::mutex> lock(g_HotkeyMutex);
    bool focused = IsGameWindowFocused();
    bool insDown = focused && ((GetAsyncKeyState(VK_INSERT) & 0x8000) != 0);
    bool f4Down  = focused && ((GetAsyncKeyState(VK_F4)     & 0x8000) != 0);
    bool escDown = focused && ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0);

    if ((insDown && !g_PrevInsDown) || (f4Down && !g_PrevF4Down)) {
        SetOverlayMenuOpen(!g_MenuOpen.load());
    } else if (escDown && !g_PrevEscDown && g_MenuOpen.load()) {
        SetOverlayMenuOpen(false);
        g_ConsumeEscUntil.store(GetTickCount64() + 180);
    }

    g_PrevInsDown = insDown;
    g_PrevF4Down  = f4Down;
    g_PrevEscDown = escDown;
}

bool InitOverlayHooks(HMODULE selfModule) {
    g_SelfModule = selfModule;
    g_Config.languageIdx = DetectDefaultLanguageIdx();
    g_AttachTick.store(GetTickCount64());
    if (!g_Globals.d3dDevicePtr || !*g_Globals.d3dDevicePtr) return false;
    auto* dev = reinterpret_cast<IDirect3DDevice9*>(*g_Globals.d3dDevicePtr);

    if (MH_Initialize() != MH_OK) {
        WriteOverlayLog("MH_Initialize failed");
        return false;
    }

    bool hookScripts = false, hookCanFire = false, hookFireProc = false, hookFireTick = false;
    if (g_Globals.processScripts) {
        hookScripts = HookUnique(reinterpret_cast<void*>(g_Globals.processScripts),
                                 reinterpret_cast<void*>(&HookedScriptsProcess),
                                 reinterpret_cast<void**>(&g_OrigScriptsProcess));
    }
    if (g_Globals.canPlayerFire) {
        hookCanFire = HookUnique(reinterpret_cast<void*>(g_Globals.canPlayerFire),
                                 reinterpret_cast<void*>(&HookedCanPlayerFire),
                                 reinterpret_cast<void**>(&g_OrigCanPlayerFire));
    }
    if (g_Globals.fireGunProcessPed) {
        hookFireProc = HookUnique(reinterpret_cast<void*>(g_Globals.fireGunProcessPed),
                                  reinterpret_cast<void*>(&HookedFireGunProcessPed),
                                  reinterpret_cast<void**>(&g_OrigFireGunProcessPed));
    }
    if (g_Globals.fireGunTick) {
        hookFireTick = HookUnique(reinterpret_cast<void*>(g_Globals.fireGunTick),
                                  reinterpret_cast<void*>(&HookedFireGunTick),
                                  reinterpret_cast<void**>(&g_OrigFireGunTick));
    }
    ProbeDirectInputHooks();
    AttachDeviceHooks(dev);

    MH_STATUS enSt = MH_EnableHook(MH_ALL_HOOKS);
    bool ok = (enSt == MH_OK);
    WriteOverlayLog(
        "InitOverlayHooks ok=%d(st=%d) dev=%p scripts=%p(%d) canFire=%p(%d) fireProc=%p(%d) fireTick=%p(%d) doFire=%p wepFire=%p",
        ok ? 1 : 0, static_cast<int>(enSt), dev,
        reinterpret_cast<void*>(g_Globals.processScripts), hookScripts ? 1 : 0,
        reinterpret_cast<void*>(g_Globals.canPlayerFire), hookCanFire ? 1 : 0,
        reinterpret_cast<void*>(g_Globals.fireGunProcessPed), hookFireProc ? 1 : 0,
        reinterpret_cast<void*>(g_Globals.fireGunTick), hookFireTick ? 1 : 0,
        reinterpret_cast<void*>(g_Globals.fireGunDoFire),
        reinterpret_cast<void*>(g_Globals.weaponFire));
    return ok;
}

void ShutdownOverlayHooks() {
    std::lock_guard<std::recursive_mutex> lock(g_HookMutex);
    SetOverlayMenuOpen(false);
    DetachWindowHookLocked();
    CleanupMemoryPatchesOnUnload();
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
    if (g_ImGuiInit) {
        ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_ImGuiInit = false;
    }
    g_LastDevice = nullptr;
    g_PrimaryDevUnk = nullptr;
    g_HookedDevice = nullptr;
    g_LastPrimaryFrameTick.store(0);
    g_HookedTargets.clear();
    WriteOverlayLog("ShutdownOverlayHooks completed");
}

static DWORD WINAPI UnloadWorkerThread(LPVOID) {
    Sleep(120);
    ShutdownOverlayHooks();
    Sleep(100);
    FreeLibraryAndExitThread(g_SelfModule, 0);
    return 0;
}

void RequestOverlayUnload() {
    if (g_UnloadRequested.exchange(true)) return;
    HANDLE hThread = CreateThread(nullptr, 0, UnloadWorkerThread, nullptr, 0, nullptr);
    if (hThread) CloseHandle(hThread);
}

bool IsUnloadRequested() {
    return g_UnloadRequested.load();
}

} // namespace gta4::internal

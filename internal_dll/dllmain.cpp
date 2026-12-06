#include <windows.h>
#include "native_invoker.h"
#include "d3d9_overlay.h"

namespace {
DWORD WINAPI InitWorkerThread(LPVOID param) {
    HMODULE self = reinterpret_cast<HMODULE>(param);

    // Wait for game globals & D3D9 device (ensures Arxan decryption & device creation are finished)
    if (!gta4::internal::InitGlobals()) {
        FreeLibraryAndExitThread(self, 1);
        return 1;
    }

    for (int i = 0; i < 600; ++i) {
        if (gta4::internal::g_Globals.d3dDevicePtr && *gta4::internal::g_Globals.d3dDevicePtr) {
            break;
        }
        Sleep(50);
    }

    if (!gta4::internal::g_Globals.d3dDevicePtr || !*gta4::internal::g_Globals.d3dDevicePtr) {
        FreeLibraryAndExitThread(self, 2);
        return 2;
    }

    // Small settle delay when loaded at startup alongside FusionFix
    Sleep(250);
    // Re-scan globals once D3D9 device exists (ensures Arxan unpacking is finished)
    if (!gta4::internal::InitGlobals()) {
        FreeLibraryAndExitThread(self, 2);
        return 2;
    }
    if (!gta4::internal::InitOverlayHooks(self)) {
        FreeLibraryAndExitThread(self, 3);
        return 3;
    }
    return 0;
}
} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, InitWorkerThread, hModule, 0, nullptr);
        if (hThread) CloseHandle(hThread);
    }
    return TRUE;
}

#pragma once
#include <windows.h>

namespace gta4::internal {

bool InitOverlayHooks(HMODULE selfModule);
void ShutdownOverlayHooks();
void RequestOverlayUnload();
bool IsUnloadRequested();
bool IsOverlayMenuOpen();
void SetOverlayMenuOpen(bool open);
void PollOverlayHotkey();
void WriteOverlayLog(const char* fmt, ...);

} // namespace gta4::internal

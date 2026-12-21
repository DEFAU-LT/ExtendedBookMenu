#pragma once
// stand-in: only what engine/Clipboard.cpp uses
#include <cstddef>
using HANDLE = void*;
using HGLOBAL = void*;
using HWND = void*;
using BOOL = int;
using UINT = unsigned int;
inline constexpr UINT CF_UNICODETEXT = 13;
inline constexpr UINT GMEM_MOVEABLE = 2;
BOOL    IsClipboardFormatAvailable(UINT);
BOOL    OpenClipboard(HWND);
BOOL    CloseClipboard();
BOOL    EmptyClipboard();
HANDLE  GetClipboardData(UINT);
HANDLE  SetClipboardData(UINT, HANDLE);
HGLOBAL GlobalAlloc(UINT, std::size_t);
HGLOBAL GlobalFree(HGLOBAL);
void*   GlobalLock(HGLOBAL);
BOOL    GlobalUnlock(HGLOBAL);

// what external/SKSEMenuFramework/SKSEMenuFramework.h uses (it includes <windows.h>; check.sh adds
// that lower-case alias, since Windows file systems would not keep two names)
#include <cstdarg>
#include <cstdint>
#define __stdcall
#define __cdecl
#define CONST const
using HMODULE = void*;
using LPCSTR = const char*;
using FARPROC = void*;
HMODULE GetModuleHandleW(const wchar_t*);
FARPROC GetProcAddress(HMODULE, LPCSTR);

// what engine/KeyboardLayout.cpp uses
using DWORD = unsigned long;
using HKL = void*;
inline constexpr UINT MAPVK_VSC_TO_VK = 1;
HWND  GetForegroundWindow();
DWORD GetWindowThreadProcessId(HWND, DWORD*);
HKL   GetKeyboardLayout(DWORD);
UINT  MapVirtualKeyExW(UINT, UINT, HKL);

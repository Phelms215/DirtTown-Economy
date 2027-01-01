// Just enough of Windows for the company's window to run in test/screen/screen.cpp, without the game
#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#define __declspec(x)
#define WINAPI
#define CALLBACK
#define __try try
#define __except(x) catch (...)
using DWORD = unsigned; using LONG = long; using HWND = void*; using HMODULE = void*; using HINSTANCE = void*; using LPVOID = void*; using BOOL = int; using ULONGLONG = unsigned long long; using FARPROC = void*;
inline ULONGLONG clock_now = 100000; inline ULONGLONG GetTickCount64() { return clock_now; }
inline int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
struct MLApi; const MLApi* MLBind();      // the made-up loader
inline HMODULE GetModuleHandleA(const char*) { return nullptr; }
inline FARPROC GetProcAddress(HMODULE, const char*) { return nullptr; }

// Windows' side of os.h, and what only Windows needs. The Makefile builds this file for any x64 processor, unlike all others: it has to run before they can.
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <delayimp.h>
#include "gpu.h"
#include "os.h"

// In a laptop with two graphics cards: the fast one. The drivers of NVIDIA and AMD look for these names in the program's file
extern "C" { __declspec(dllexport) DWORD NvOptimusEnablement = 1; __declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1; }

static std::wstring wide(const std::string& s) { std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size())); return w; }
static std::wstring file() { std::wstring w(32768, 0); w.resize(GetModuleFileNameW(nullptr, w.data(), DWORD(w.size()))); return w; }

namespace os {
std::string self() { const std::wstring w = file(); std::string s(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr); for (char& c : s) if (c == '\\') c = '/'; return s; }
void leave(int code) { TerminateProcess(GetCurrentProcess(), code); __builtin_unreachable(); }      // not exit(), nor _exit(): both would let the graphics card's driver clean up while threads that it needs are gone already
void again(const char* option, const char* text) {
  std::string s = text; for (char& c : s) if (c == '"') c = '\''; std::wstring line = L'"' + file() + L"\" " + wide(option) + L" \"" + wide(s) + L'"'; STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi;
  if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); leave(3); }
}
const uint8_t* map(const char* path, size_t& size) {
  const HANDLE f = CreateFileW(wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return nullptr; LARGE_INTEGER n{}; void* p = nullptr;
  if (GetFileSizeEx(f, &n)) if (const HANDLE m = CreateFileMappingW(f, nullptr, PAGE_READONLY, 0, 0, nullptr)) { p = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); CloseHandle(m); }
  CloseHandle(f); size = size_t(n.QuadPart); return (const uint8_t*)p;
}
void unmap(const uint8_t* p, size_t) { UnmapViewOfFile(p); }
void box(const char* text) { MessageBoxW(nullptr, wide(text).c_str(), L"REAL TIME", MB_OK | MB_ICONERROR | MB_SETFOREGROUND); }
}  // namespace os

// SDL3.dll and vulkan-1.dll are loaded when the first of their functions is called (see the Makefile). One isn't there, or lacks a function:
static FARPROC WINAPI missing(unsigned, DelayLoadInfo* d) {
  if (!strcmp(d->szDll, "SDL3.dll")) { os::box("SDL3.dll is missing beside this program. Please unpack all zip files of REAL TIME into one and the same folder and start it there."); os::leave(3); }
  gpu::lacking("There is no driver for Vulkan here, or one that is too old.");
}
// Before anything else runs, the other files' global objects included
__attribute__((constructor(101))) static void first() {
  __pfnDliFailureHook2 = missing;
  __builtin_cpu_init(); if (!__builtin_cpu_supports("x86-64-v3")) { MessageBoxW(nullptr, L"REAL TIME needs a processor with AVX2 (most since 2015 have it).", L"REAL TIME", MB_OK | MB_ICONERROR); TerminateProcess(GetCurrentProcess(), 3); }
  // Started in a console: a program with windows of its own has to ask for that one before anybody can read what it says. A file or a program that listens stays as it is
  if (GetFileType(GetStdHandle(STD_ERROR_HANDLE)) == FILE_TYPE_UNKNOWN && AttachConsole(ATTACH_PARENT_PROCESS)) { freopen("CONOUT$", "w", stdout); freopen("CONOUT$", "w", stderr); }
  setvbuf(stderr, nullptr, _IONBF, 0);      // on its way into a file Windows would keep it back, and leave() lose it
}
#endif

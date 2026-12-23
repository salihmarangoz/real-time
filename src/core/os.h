// The few things that Linux and Windows do each in its own way: here for Linux, for Windows in os_windows.cpp. Paths are UTF-8 with / on both. Windows is told so in
// src/windows/real-time.manifest, and from then on fopen, stat, ifstream, SDL and the command line take and give them like this.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#ifdef _WIN32
#include <cstdlib>
#include <io.h>
#include <process.h>
#else
#include <csignal>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace os {
#ifdef _WIN32
std::string self();
void again(const char* option, const char* text);
[[noreturn]] void leave(int code);
const uint8_t* map(const char* path, size_t& size);
void unmap(const uint8_t* p, size_t size);
void box(const char* text);                                 // a message in a window, without SDL
inline FILE* pipe(const std::string& command) { return _popen(command.c_str(), "wb"); }
inline int close(FILE* pipe) { return _pclose(pipe); }
inline std::string quoted(const std::string& path) { return '"' + path + '"'; }
inline void set(const char* name, const char* value) { _putenv_s(name, value); }
#else
inline std::string self() { char p[4096]; const ssize_t n = readlink("/proc/self/exe", p, sizeof p); return std::string(p, n > 0 ? n : 0); }      // this program's file
inline void again(const char* option, const char* text) { execl("/proc/self/exe", "rt", option, text, nullptr); }                              // the program starts anew in place of this one, and with nothing of its memory
[[noreturn]] inline void leave(int code) { _exit(code); }      // ends at once: nothing is taken down that other threads still use
inline const uint8_t* map(const char* path, size_t& size) {    // a file as memory, to read; nullptr if there is none
  const int fd = ::open(path, O_RDONLY); if (fd < 0) return nullptr; struct stat st; void* p = MAP_FAILED; if (!fstat(fd, &st) && st.st_size) p = mmap(nullptr, size = st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
  ::close(fd); return p == MAP_FAILED ? nullptr : (const uint8_t*)p; }
inline void unmap(const uint8_t* p, size_t size) { munmap((void*)p, size); }
inline FILE* pipe(const std::string& command) { signal(SIGPIPE, SIG_IGN); return popen(command.c_str(), "w"); }      // a program that reads what is written here. If it ends early fwrite says so: the signal would end this program, too
inline int close(FILE* pipe) { return pclose(pipe); }
inline std::string quoted(const std::string& path) { return '\'' + path + '\''; }          // for such a command
inline void set(const char* name, const char* value) { setenv(name, value, 1); }
#endif
}  // namespace os

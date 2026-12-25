#pragma once
// The few Win32 names the shared runtime uses, for builds without Windows (Linux, Switch). Only what those files call:
// the Windows only sources (Direct3D, XAudio2, the main window, the runtime compiler) are not part of the port.
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <filesystem>
#include <thread>

#include "port.h"

using HWND = void*;
using HANDLE = void*;
using HMONITOR = void*;
using LONG = int32_t;
using UINT = uint32_t;
using UINT32 = uint32_t;
using DWORD = uint32_t;
using WORD = uint16_t;
using BOOL = int;
using HRESULT = int32_t;
using ULONGLONG = uint64_t;

struct RECT {
    LONG left, top, right, bottom;
};

#ifndef FALSE
#define FALSE 0
#define TRUE 1
#endif
#ifndef MAX_PATH
#define MAX_PATH 1024
#endif
#define SUCCEEDED(hr) (HRESULT(hr) >= 0)
#define FAILED(hr) (HRESULT(hr) < 0)
constexpr HRESULT S_OK = 0;
constexpr HRESULT E_FAIL = HRESULT(0x80004005);
constexpr HRESULT E_OUTOFMEMORY = HRESULT(0x8007000E);

// the size the frame is shown at
inline BOOL GetClientRect(HWND, RECT* r) {
    uint32_t w = 0, h = 0;
    port::DrawableSize(w, h);
    *r = {0, 0, LONG(w), LONG(h)};
    return TRUE;
}

inline void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline uint64_t GetTickCount64() {
    using namespace std::chrono;
    return uint64_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

struct SYSTEMTIME {
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
};
inline void GetLocalTime(SYSTEMTIME* t) {
    std::time_t now = std::time(nullptr);
    std::tm tm{};
    localtime_r(&now, &tm);
    *t = {WORD(tm.tm_year + 1900), WORD(tm.tm_mon + 1), WORD(tm.tm_wday), WORD(tm.tm_mday),
          WORD(tm.tm_hour), WORD(tm.tm_min), WORD(tm.tm_sec), 0};
}

constexpr DWORD MOVEFILE_REPLACE_EXISTING = 1, MOVEFILE_WRITE_THROUGH = 8;
// the SD card's rename does not replace a file
inline BOOL MoveFileExW(const char* from, const char* to, DWORD) {
#ifdef __SWITCH__
    std::remove(to);
#endif
    return std::rename(from, to) == 0;
}
inline BOOL DeleteFileW(const char* p) { return std::remove(p) == 0; }

// host paths are narrow here, the mode stays a wide literal in the shared code
inline FILE* _wfopen(const char* path, const wchar_t* mode) {
    char m[8] = {};
    for (size_t i = 0; i < sizeof(m) - 1 && mode[i]; i++) m[i] = char(mode[i]);
    return std::fopen(path, m);
}

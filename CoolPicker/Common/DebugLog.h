#pragma once
#ifndef COOLPICKER_DEBUG_LOG_H
#define COOLPICKER_DEBUG_LOG_H

#include <windows.h>
#include <stdio.h>
#include <stdarg.h>

// Set to 1 to enable file logging (0 in normal builds to avoid synchronous disk I/O during startup and drags)
#define ENABLE_PICKER_DISK_LOGGING 0

inline bool GetCoolPickerLogFilePath(const wchar_t* fileName, wchar_t* outPath, size_t maxChars)
{
    if (!fileName || !outPath || maxChars == 0) return false;

    wchar_t baseDir[MAX_PATH] = {};
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", baseDir, MAX_PATH);
    if (len > 0 && len < MAX_PATH - 64)
    {
        swprintf_s(outPath, maxChars, L"%s\\CoolPicker", baseDir);
        CreateDirectoryW(outPath, nullptr);
        swprintf_s(outPath, maxChars, L"%s\\CoolPicker\\%s", baseDir, fileName);
        return true;
    }

    len = GetTempPathW(MAX_PATH, baseDir);
    if (len > 0 && len < MAX_PATH - 64)
    {
        swprintf_s(outPath, maxChars, L"%s%s", baseDir, fileName);
        return true;
    }

    return false;
}

inline void LogPicker(const wchar_t* fmt, ...)
{
#if ENABLE_PICKER_DISK_LOGGING
    wchar_t logPath[MAX_PATH] = {};
    if (!GetCoolPickerLogFilePath(L"debug_picker.log", logPath, MAX_PATH)) return;

    FILE* f = nullptr;
    if (_wfopen_s(&f, logPath, L"a, ccs=UTF-8") == 0 && f)
    {
        SYSTEMTIME st;
        GetLocalTime(&st);
        fwprintf(f, L"[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
        va_list args;
        va_start(args, fmt);
        vfwprintf(f, fmt, args);
        va_end(args);
        fwprintf(f, L"\n");
        fclose(f);
    }
#else
    (void)fmt;
#endif
}

#endif // COOLPICKER_DEBUG_LOG_H

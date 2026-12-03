#pragma once
#ifndef COOLPICKER_PROFILER_H
#define COOLPICKER_PROFILER_H

#include "DebugLog.h"
#include <string>
#include <vector>

#ifndef ENABLE_PICKER_STARTUP_PROFILING
#define ENABLE_PICKER_STARTUP_PROFILING ENABLE_PICKER_DISK_LOGGING
#endif

namespace CoolPicker3 {
namespace Profiling {

struct ProfileRecord {
    std::wstring name;
    double durationMs;
    int indentLevel;
};

class StartupProfiler {
private:
    LARGE_INTEGER m_freq;
    LARGE_INTEGER m_tGlobalStart;
    std::wstring m_title;
    std::vector<ProfileRecord> m_records;

public:
    StartupProfiler(const wchar_t* title) : m_title(title ? title : L"Startup") {
        QueryPerformanceFrequency(&m_freq);
        QueryPerformanceCounter(&m_tGlobalStart);
    }

    void AddRecord(const wchar_t* name, double ms, int indentLevel = 0) {
#if ENABLE_PICKER_STARTUP_PROFILING
        m_records.push_back({ name ? name : L"", ms, indentLevel });
#else
        (void)name;
        (void)ms;
        (void)indentLevel;
#endif
    }

    void DumpLog(const wchar_t* invocationType) {
#if ENABLE_PICKER_STARTUP_PROFILING
        LARGE_INTEGER tNow;
        QueryPerformanceCounter(&tNow);
        double totalMs = (double)(tNow.QuadPart - m_tGlobalStart.QuadPart) * 1000.0 / (double)m_freq.QuadPart;

        wchar_t profPath[MAX_PATH] = {};
        if (GetCoolPickerLogFilePath(L"profiler_picker.log", profPath, MAX_PATH)) {
            FILE* f = nullptr;
            if (_wfopen_s(&f, profPath, L"a, ccs=UTF-8") == 0 && f) {
                WriteReport(f, invocationType, totalMs);
                fclose(f);
            }
        }
#if ENABLE_PICKER_DISK_LOGGING
        wchar_t dbgPath[MAX_PATH] = {};
        if (GetCoolPickerLogFilePath(L"debug_picker.log", dbgPath, MAX_PATH)) {
            FILE* f2 = nullptr;
            if (_wfopen_s(&f2, dbgPath, L"a, ccs=UTF-8") == 0 && f2) {
                WriteReport(f2, invocationType, totalMs);
                fclose(f2);
            }
        }
#endif
#else
        (void)invocationType;
#endif
    }

private:
    void WriteReport(FILE* f, const wchar_t* invocationType, double totalMs) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        fwprintf(f, L"\n======================================================================\n");
        fwprintf(f, L"[%02d:%02d:%02d.%03d] COOLPICKER 3.0 STARTUP PROFILER\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
        fwprintf(f, L"Invocation Mode: %s\n", invocationType ? invocationType : L"Unknown");
        fwprintf(f, L"Total Elapsed Time: %.2f ms\n", totalMs);
        fwprintf(f, L"----------------------------------------------------------------------\n");
        fwprintf(f, L"%-52s %12s %9s\n", L"Component / Step", L"Time (ms)", L"Share (%)");
        fwprintf(f, L"----------------------------------------------------------------------\n");
        for (const auto& rec : m_records) {
            std::wstring prefix = L"";
            for (int i = 0; i < rec.indentLevel; ++i) prefix += L"   ";
            if (rec.indentLevel > 0) prefix += L"- ";
            std::wstring fullItem = prefix + rec.name;
            double share = (totalMs > 0.001) ? (rec.durationMs / totalMs * 100.0) : 0.0;
            fwprintf(f, L"%-52s %9.2f ms %8.1f%%\n", fullItem.c_str(), rec.durationMs, share);
        }
        fwprintf(f, L"======================================================================\n\n");
        fflush(f);
    }
};

class ScopedTimer {
private:
    StartupProfiler* m_pProfiler;
    const wchar_t* m_name;
    int m_indentLevel;
    LARGE_INTEGER m_freq;
    LARGE_INTEGER m_t0;

public:
    ScopedTimer(StartupProfiler* profiler, const wchar_t* name, int indentLevel = 0)
        : m_pProfiler(profiler), m_name(name), m_indentLevel(indentLevel) {
#if ENABLE_PICKER_STARTUP_PROFILING
        QueryPerformanceFrequency(&m_freq);
        QueryPerformanceCounter(&m_t0);
#else
        m_freq.QuadPart = 0;
        m_t0.QuadPart = 0;
#endif
    }

    ~ScopedTimer() {
#if ENABLE_PICKER_STARTUP_PROFILING
        LARGE_INTEGER t1;
        QueryPerformanceCounter(&t1);
        double ms = (double)(t1.QuadPart - m_t0.QuadPart) * 1000.0 / (double)m_freq.QuadPart;
        if (m_pProfiler) {
            m_pProfiler->AddRecord(m_name, ms, m_indentLevel);
        }
#endif
    }
};

inline StartupProfiler*& GetActiveStartupProfiler() {
    static StartupProfiler* s_pActive = nullptr;
    return s_pActive;
}

} // namespace Profiling
} // namespace CoolPicker3

#endif // COOLPICKER_PROFILER_H

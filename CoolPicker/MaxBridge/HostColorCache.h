#pragma once
#ifndef COOLPICKER_HOST_COLOR_CACHE_H
#define COOLPICKER_HOST_COLOR_CACHE_H

#include <windows.h>
#include <string>
#include <vector>
#include "Max.h"

namespace CoolPicker3 {
namespace MaxBridge {

struct PickedColorCacheEntry {
    DWORD workDword;      // 8-bit quantized linear DWORD, e.g. 0x0034210D
    AColor workACol;      // Exact float linear color
    COLORREF dispColor;   // Exact display sRGB color
    HWND hOwner;          // Owner window handle
    void* pCallback;      // Callback pointer
    std::wstring paramName;
    ULONGLONG timestamp;  // Tick count when recorded
};

std::wstring GetColorCacheIniPath();
bool IsWithinDwordTolerance(DWORD a, DWORD b, int tol = 1);
void RecordPickedColor(
    COLORREF dispCol,
    const AColor& workCol,
    DWORD workDword,
    HWND hOwner,
    void* cb,
    const wchar_t* paramName = nullptr,
    bool persistToDisk = true);
bool ParseColorCacheVal(
    const wchar_t* buf,
    COLORREF& outDisp,
    AColor& outWork,
    DWORD& outDword,
    std::wstring& outName);
const std::vector<PickedColorCacheEntry>& GetColorHistoryCache();

} // namespace MaxBridge
} // namespace CoolPicker3

#endif // COOLPICKER_HOST_COLOR_CACHE_H

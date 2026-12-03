#include "HostColorCache.h"
#include "UI/PickerSettingsStore.h"
#include <Util/IniUtil.h>
#include <cstdio>
#include <cstdlib>

namespace CoolPicker3 {
namespace MaxBridge {

static std::vector<PickedColorCacheEntry> s_colorHistoryCache;

std::wstring GetColorCacheIniPath()
{
    return CoolPicker3::UI::PickerSettingsStore::BuildPluginIniPath(L"CoolPick_ColorCache.ini");
}

bool IsWithinDwordTolerance(DWORD a, DWORD b, int tol)
{
    return abs((int)GetRValue(a) - (int)GetRValue(b)) <= tol &&
           abs((int)GetGValue(a) - (int)GetGValue(b)) <= tol &&
           abs((int)GetBValue(a) - (int)GetBValue(b)) <= tol;
}

void RecordPickedColor(
    COLORREF dispCol,
    const AColor& workCol,
    DWORD workDword,
    HWND hOwner,
    void* cb,
    const wchar_t* paramName,
    bool persistToDisk)
{
    ULONGLONG now = GetTickCount64();
    std::wstring pName = paramName ? paramName : L"";

    // 1. In-memory update (update in-place for same slot identity instead of pushing duplicates)
    bool updatedExisting = false;
    for (int i = (int)s_colorHistoryCache.size() - 1; i >= 0; --i)
    {
        auto& entry = s_colorHistoryCache[i];
        if (entry.pCallback == cb && entry.hOwner == hOwner && entry.paramName == pName)
        {
            entry.dispColor = dispCol;
            entry.workACol = workCol;
            entry.workDword = workDword;
            entry.timestamp = now;
            updatedExisting = true;
            break;
        }
    }
    if (!updatedExisting)
    {
        if (s_colorHistoryCache.size() >= 64)
        {
            s_colorHistoryCache.erase(s_colorHistoryCache.begin());
        }
        s_colorHistoryCache.push_back({ workDword, workCol, dispCol, hOwner, cb, pName, now });
    }

    if (!persistToDisk) return;

    // 2. Persistent INI file update (survives proxy DLL reload!)
    std::wstring iniPath = GetColorCacheIniPath();
    wchar_t val[256];
    swprintf_s(val, L"%d,%d,%d,%.6f,%.6f,%.6f,0x%08X,%s",
        GetRValue(dispCol), GetGValue(dispCol), GetBValue(dispCol),
        workCol.r, workCol.g, workCol.b, workDword, pName.c_str());

    MaxSDK::Util::WritePrivateProfileString(L"ColorCache", L"LastConfirmed", val, iniPath.c_str());

    wchar_t keyDword[64];
    swprintf_s(keyDword, L"Dword_0x%08X", workDword);
    MaxSDK::Util::WritePrivateProfileString(L"ColorCache", keyDword, val, iniPath.c_str());

    if (!pName.empty())
    {
        wchar_t keyParam[128];
        swprintf_s(keyParam, L"Param_%s", pName.c_str());
        MaxSDK::Util::WritePrivateProfileString(L"ColorCache", keyParam, val, iniPath.c_str());
    }
}

bool ParseColorCacheVal(
    const wchar_t* buf,
    COLORREF& outDisp,
    AColor& outWork,
    DWORD& outDword,
    std::wstring& outName)
{
    if (!buf || wcslen(buf) < 10) return false;
    int dR = 0, dG = 0, dB = 0;
    float wR = 0.0f, wG = 0.0f, wB = 0.0f;
    unsigned int dw = 0;
    wchar_t nameBuf[128] = { 0 };
    int n = swscanf_s(buf, L"%d,%d,%d,%f,%f,%f,0x%X,%127s",
        &dR, &dG, &dB, &wR, &wG, &wB, &dw, nameBuf, (unsigned int)_countof(nameBuf));
    if (n >= 7)
    {
        outDisp = RGB(dR, dG, dB);
        outWork = AColor(wR, wG, wB, 1.0f);
        outDword = (DWORD)dw;
        if (n >= 8) outName = nameBuf;
        return true;
    }
    return false;
}

const std::vector<PickedColorCacheEntry>& GetColorHistoryCache()
{
    return s_colorHistoryCache;
}

} // namespace MaxBridge
} // namespace CoolPicker3

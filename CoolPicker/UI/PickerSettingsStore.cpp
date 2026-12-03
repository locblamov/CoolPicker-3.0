#include "PickerSettingsStore.h"
#include "Common/FastIni.h"
#include "Max.h"
#include <cstdio>

namespace CoolPicker3 {
namespace UI {

std::wstring PickerSettingsStore::BuildPluginIniPath(const wchar_t* fileName)
{
    if (!fileName || !fileName[0]) fileName = L"CoolPick.ini";

    wchar_t filename[MAX_PATH] = { 0 };
    Interface* ip = GetCOREInterface();
    if (ip)
    {
        WStr dirPath = ip->GetDir(APP_PLUGCFG_DIR);
        if (dirPath.data() && wcslen(dirPath.data()) > 0)
        {
            wcscpy_s(filename, MAX_PATH, dirPath.data());
            int len = (int)wcslen(filename);
            if (len && filename[len - 1] != L'\\') wcscat_s(filename, MAX_PATH, L"\\");
            wcscat_s(filename, MAX_PATH, fileName);
            return filename;
        }
    }

    wchar_t appData[MAX_PATH] = { 0 };
    if (GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH))
    {
        std::wstring p = std::wstring(appData) + L"\\CoolPicker";
        CreateDirectoryW(p.c_str(), NULL);
        return p + L"\\" + fileName;
    }

    return fileName;
}

std::wstring PickerSettingsStore::GetIniFilePath() const
{
    static std::wstring s_cachedIniPath;
    if (!s_cachedIniPath.empty()) return s_cachedIniPath;
    s_cachedIniPath = BuildPluginIniPath(L"CoolPick.ini");
    return s_cachedIniPath;
}

FastIni& PickerSettingsStore::EnsureLoaded() const
{
    FastIni& ini = FastIni::Instance();
    ini.EnsureLoaded(GetIniFilePath());
    return ini;
}

void PickerSettingsStore::LoadGeneral(Model::ColorRangeMode& outRangeMode, int& outCanvasMode) const
{
    FastIni& ini = EnsureLoaded();
    int rt = ini.GetInt(L"General", L"RangeType", 255);
    if (rt == 100) outRangeMode = Model::ColorRangeMode::Range100;
    else if (rt == 1) outRangeMode = Model::ColorRangeMode::RangeFloat;
    else outRangeMode = Model::ColorRangeMode::Range255;

    int cm = ini.GetInt(L"General", L"Mode", -1);
    if (cm < 0 || cm > 4)
    {
        cm = ini.GetInt(L"General", L"CanvasMode", 0);
    }
    outCanvasMode = (cm >= 0 && cm <= 4) ? cm : -1;
}

void PickerSettingsStore::SaveGeneral(Model::ColorRangeMode rangeMode, int canvasMode) const
{
    FastIni& ini = EnsureLoaded();
    int rt = (rangeMode == Model::ColorRangeMode::Range100) ? 100 :
             ((rangeMode == Model::ColorRangeMode::RangeFloat) ? 1 : 255);
    ini.SetInt(L"General", L"RangeType", rt);
    if (canvasMode >= 0 && canvasMode <= 4)
    {
        ini.SetInt(L"General", L"Mode", canvasMode);
        ini.SetInt(L"General", L"CanvasMode", canvasMode);
    }
}

int PickerSettingsStore::LoadPlaneSubmode() const
{
    int sub = EnsureLoaded().GetInt(L"Plane", L"Mode", 0);
    return (sub < 0 || sub > 8) ? 0 : sub;
}

void PickerSettingsStore::SavePlaneSubmode(int submode) const
{
    EnsureLoaded().SetInt(L"Plane", L"Mode", submode);
}

int PickerSettingsStore::LoadColorSpaceMode() const
{
    int mode = EnsureLoaded().GetInt(L"General", L"ColorSpaceMode", 0);
    return (mode < 0 || mode > 2) ? 0 : mode;
}

void PickerSettingsStore::SaveColorSpaceMode(int mode) const
{
    EnsureLoaded().SetInt(L"General", L"ColorSpaceMode", mode);
}

int PickerSettingsStore::LoadPickSampleIndex() const
{
    int idx = EnsureLoaded().GetInt(L"General", L"PickSampleIndex", 0);
    return (idx < 0 || idx > 4) ? 0 : idx;
}

void PickerSettingsStore::SavePickSampleIndex(int idx) const
{
    EnsureLoaded().SetInt(L"General", L"PickSampleIndex", idx);
}

int PickerSettingsStore::LoadHarmonyScheme() const
{
    int scheme = EnsureLoaded().GetInt(L"Harmony", L"Scheme", 0);
    return (scheme < 0 || scheme > 5) ? 0 : scheme;
}

void PickerSettingsStore::SaveHarmonyScheme(int scheme) const
{
    int clamped = (scheme < 0) ? 0 : ((scheme > 5) ? 5 : scheme);
    EnsureLoaded().SetInt(L"Harmony", L"Scheme", clamped);
}

int PickerSettingsStore::LoadMixerFlow() const
{
    int flow = EnsureLoaded().GetInt(L"Mixer", L"Flow", 70);
    return (flow < 0) ? 0 : ((flow > 100) ? 100 : flow);
}

void PickerSettingsStore::SaveMixerFlow(int flow) const
{
    int clamped = (flow < 0) ? 0 : ((flow > 100) ? 100 : flow);
    EnsureLoaded().SetInt(L"Mixer", L"Flow", clamped);
}

bool PickerSettingsStore::LoadAccordionExpand(const wchar_t* key, bool defaultExpanded) const
{
    return EnsureLoaded().GetInt(L"Sections", key, defaultExpanded ? 1 : 0) != 0;
}

void PickerSettingsStore::SaveAccordionExpand(const wchar_t* key, bool expanded) const
{
    EnsureLoaded().SetInt(L"Sections", key, expanded ? 1 : 0);
}

void PickerSettingsStore::LoadHistory(COLORREF* outColors, int count, const COLORREF* defaults) const
{
    if (!outColors || count <= 0) return;
    for (int i = 0; i < count; ++i)
    {
        outColors[i] = defaults ? defaults[i] : RGB(128, 128, 128);
    }
    FastIni& ini = EnsureLoaded();
    for (int i = 0; i < count; ++i)
    {
        wchar_t key[32];
        swprintf_s(key, 32, L"Color%d", i);
        std::wstring val = ini.GetString(L"History", key, L"");
        if (val.size() >= 7 && val[0] == L'#')
        {
            unsigned int hexVal = 0;
            if (swscanf_s(&val[1], L"%x", &hexVal) == 1)
            {
                int r = (hexVal >> 16) & 0xFF;
                int g = (hexVal >> 8) & 0xFF;
                int b = hexVal & 0xFF;
                outColors[i] = RGB(r, g, b);
            }
        }
    }
}

void PickerSettingsStore::SaveHistory(const COLORREF* colors, int count) const
{
    if (!colors || count <= 0) return;
    FastIni& ini = EnsureLoaded();
    for (int i = 0; i < count; ++i)
    {
        wchar_t key[32];
        swprintf_s(key, 32, L"Color%d", i);
        wchar_t val[32];
        COLORREF c = colors[i];
        swprintf_s(val, 32, L"#%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
        ini.SetString(L"History", key, val);
    }
}

} // namespace UI
} // namespace CoolPicker3

#pragma once
#ifndef COOLPICKER_SETTINGS_STORE_H
#define COOLPICKER_SETTINGS_STORE_H

#include <windows.h>
#include <string>
#include "Model/ColorState.h"

namespace CoolPicker3 {
class FastIni;
namespace UI {

class PickerSettingsStore {
public:
    static std::wstring BuildPluginIniPath(const wchar_t* fileName);
    std::wstring GetIniFilePath() const;
    FastIni& EnsureLoaded() const;

    void LoadGeneral(Model::ColorRangeMode& outRangeMode, int& outCanvasMode) const;
    void SaveGeneral(Model::ColorRangeMode rangeMode, int canvasMode) const;

    int LoadPlaneSubmode() const;
    void SavePlaneSubmode(int submode) const;

    int LoadColorSpaceMode() const;
    void SaveColorSpaceMode(int mode) const;

    int LoadPickSampleIndex() const;
    void SavePickSampleIndex(int idx) const;

    int LoadHarmonyScheme() const;
    void SaveHarmonyScheme(int scheme) const;

    int LoadMixerFlow() const;
    void SaveMixerFlow(int flow) const;

    bool LoadAccordionExpand(const wchar_t* key, bool defaultExpanded) const;
    void SaveAccordionExpand(const wchar_t* key, bool expanded) const;

    void LoadHistory(COLORREF* outColors, int count, const COLORREF* defaults) const;
    void SaveHistory(const COLORREF* colors, int count) const;
};

} // namespace UI
} // namespace CoolPicker3

#endif // COOLPICKER_SETTINGS_STORE_H

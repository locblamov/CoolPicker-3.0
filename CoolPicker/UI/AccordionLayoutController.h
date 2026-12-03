#pragma once
#ifndef COOLPICKER_ACCORDION_LAYOUT_CONTROLLER_H
#define COOLPICKER_ACCORDION_LAYOUT_CONTROLLER_H

#include <windows.h>
#include <map>
#include <vector>

namespace CoolPicker3 {
namespace UI {

class PickerSettingsStore;

struct AccordionRowDef {
    std::vector<int> controlIds;
};

struct AccordionSectionDef {
    int titleId;
    const wchar_t* titleText;
    const wchar_t* iniKey;
    bool bExpanded;
    RECT origTitleRc;
    std::vector<AccordionRowDef> rows;
    RECT cardRc;
};

class AccordionLayoutController {
private:
    std::vector<AccordionSectionDef> m_sections;
    std::map<int, RECT> m_origCtrlPositions;
    bool m_bInitialized = false;

    void LoadSettings(const PickerSettingsStore& settings);
    void SaveSettings(const PickerSettingsStore& settings) const;

public:
    void Init(HWND hDlg, const PickerSettingsStore& settings);
    void ApplyLayout(HWND hDlg, bool suppressRedraw);
    void DrawCards(HDC hdc) const;
    // Returns true if the toggled section became expanded.
    bool ToggleSection(HWND hDlg, int titleId, const PickerSettingsStore& settings);
    void Unsubclass(HWND hDlg);
    void Reset();
};

} // namespace UI
} // namespace CoolPicker3

#endif // COOLPICKER_ACCORDION_LAYOUT_CONTROLLER_H

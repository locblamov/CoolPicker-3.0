#pragma once
#ifndef COOLPICKER_HISTORY_PALETTE_PANEL_H
#define COOLPICKER_HISTORY_PALETTE_PANEL_H

#include <windows.h>

namespace CoolPicker3 {
namespace UI {

class PickerSettingsStore;

class HistoryPalettePanel {
public:
    static const int MAX_HISTORY = 12;

private:
    COLORREF m_history[MAX_HISTORY];
    HWND m_hTip = nullptr;

    void Save(const PickerSettingsStore& settings) const;

public:
    HistoryPalettePanel();

    void Init(HWND hDlg, HINSTANCE hInst, const PickerSettingsStore& settings);
    void AddColor(HWND hDlg, COLORREF col, const PickerSettingsStore& settings);
    void SetSlotColor(HWND hDlg, int idx, COLORREF col, const PickerSettingsStore& settings);
    void UpdateTooltips(HWND hDlg);
    COLORREF GetColor(int idx) const;
    bool DrawSwatch(const DRAWITEMSTRUCT* dis) const;
    void Destroy();
};

} // namespace UI
} // namespace CoolPicker3

#endif // COOLPICKER_HISTORY_PALETTE_PANEL_H

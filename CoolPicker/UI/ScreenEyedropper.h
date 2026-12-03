#pragma once
#ifndef COOLPICKER_SCREEN_EYEDROPPER_H
#define COOLPICKER_SCREEN_EYEDROPPER_H

#include <windows.h>

namespace CoolPicker3 {
namespace UI {

class PickerSettingsStore;

class ScreenEyedropper {
private:
    bool m_isPickingScreen = false;
    HCURSOR m_hOldCursor = nullptr;
    HCURSOR m_hPickCursor = nullptr;
    int m_pickSampleSize = 1;
    int m_pickSampleIndex = 0;
    COLORREF m_prePickColor = RGB(255, 255, 255);
    COLORREF m_liveSampledColor = RGB(255, 255, 255);
    POINT m_pickStartPos = { 0, 0 };
    bool m_pickHasDragged = false;

    void UpdateCursor();
    void UpdateLiveSampleAtCursor(HWND hDlg);

public:
    static constexpr UINT_PTR kTimerId = 9999;

    void SubclassButton(HWND hDlg);
    void UnhookButton(HWND hDlg);

    void InitSampleCombo(HWND hDlg, const PickerSettingsStore& settings);
    int OnSampleComboChanged(HWND hDlg, const PickerSettingsStore& settings);
    int GetSampleSize() const { return m_pickSampleSize; }

    void Start(HWND hDlg, COLORREF currentColor);
    bool Stop(HWND hDlg, bool applyColor, COLORREF* outPickedColor);

    void OnTimer(HWND hDlg);
    void OnMouseMove(HWND hDlg);
    bool HasDragged() const { return m_pickHasDragged; }

    bool HandleSetCursor() const;
    void DrawButton(LPDRAWITEMSTRUCT dis) const;
    void FreeCursor();

    bool IsPicking() const { return m_isPickingScreen; }
    COLORREF GetLiveSampledColor() const { return m_liveSampledColor; }

    static COLORREF SampleScreen(int screenX, int screenY, int sampleSize);
};

} // namespace UI
} // namespace CoolPicker3

#endif // COOLPICKER_SCREEN_EYEDROPPER_H

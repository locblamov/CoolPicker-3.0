#pragma once
#ifndef COOLPICKER_WINDOW_H
#define COOLPICKER_WINDOW_H

#include <windows.h>
#include <memory>
#include <string>
#include "Model/ColorState.h"
#include "Views/CanvasView.h"
#include "AccordionLayoutController.h"
#include "ChannelSlidersPanel.h"
#include "HistoryPalettePanel.h"
#include "PickerSettingsStore.h"
#include "ScreenEyedropper.h"

namespace CoolPicker3 {
namespace UI {

class ICoolPickerListener {
public:
    virtual ~ICoolPickerListener() = default;
    virtual void OnColorConfirmed(COLORREF color) = 0;
    virtual void OnColorCancelled(COLORREF originalColor) = 0;
    virtual void OnWindowClosing(POINT screenPos) = 0;
};

class CoolPickerWindow : public Model::IColorObserver {
private:
    HWND m_hWnd = nullptr;
    HWND m_hOwner = nullptr;
    ICoolPickerListener* m_pListener = nullptr;
    bool m_isModal = true;
    bool m_isObjColor = false;
    bool m_isConfirmed = false;
    bool m_isCancelled = false;
    bool m_inInitDialog = false;
    COLORREF m_resultColor = RGB(255, 255, 255);

    std::unique_ptr<Model::ColorState> m_state;
    Views::CanvasView m_canvasView;
    HWND m_hCanvasCtrl = nullptr;

    // Decomposed UI subsystems
    PickerSettingsStore m_settings;
    AccordionLayoutController m_accordion;
    HistoryPalettePanel m_historyPanel;
    ScreenEyedropper m_eyedropper;
    ChannelSlidersPanel m_slidersPanel;

    // Initial position & title tracking for atomic single-frame presentation
    POINT m_initPos = { 0, 0 };
    bool m_hasInitPos = false;
    std::wstring m_initTitle;

    // Plane submodes & canvas layout bounds
    RECT m_rcCanvasFull = { 0 };
    RECT m_rcCanvasPlane = { 0 };

    // Mixer, Harmony & Library child dialogs
    HWND m_hMixerDlg = nullptr;
    HWND m_hHarmonyDlg = nullptr;
    HWND m_hLibraryDlg = nullptr;

    // Color Space mode: 0 = sRGB (default), 1 = Linear, 2 = Rendering space
    int m_colorSpaceMode = 0;

    // Private coordinator helpers
    SliderSyncContext MakeSliderContext();
    void ApplyWindowPresentation(HWND hDlg, const wchar_t* title, const POINT* pInitPos, bool updateButtons);

    void InitPlaneCombo();
    void OnPlaneComboChanged();
    void UpdatePlaneControls();
    void UpdateCanvasLayout();
    void SyncChildTabWindow(HWND& hChildDlg, UINT resId, DLGPROC proc, bool active, LPARAM colorMsgParam);

    void InitColorSpaceCombo();
    void OnColorSpaceChanged();

    void OnInitDialog(HWND hWnd);
    void SyncControlsToState(Model::ColorChangeSource source = Model::ColorChangeSource::ExternalMax);
    void SyncChildDialogsAndRal();
    void OnCommand(WORD id, WORD notifyCode, HWND hCtrl);
    void OnDestroy();

    void OnRalCopy();
    void ToggleRalPopup();
    void OnAbout();
    void DrawPlaneSubmodeButton(const DRAWITEMSTRUCT* dis) const;

public:
    CoolPickerWindow();
    ~CoolPickerWindow() override;

    // Factory / Launcher
    static INT_PTR LaunchModal(HWND hParent, COLORREF initColor, const wchar_t* title, COLORREF* outColor = nullptr);
    static INT_PTR LaunchModalAColor(HWND hParent, const AColor& initDispAColor, const wchar_t* title, AColor* outDispAColor = nullptr, POINT* pInitOutPos = nullptr);
    static CoolPickerWindow* CreateModeless(HWND hParent, COLORREF initColor, const wchar_t* title, POINT* pInitPos = nullptr, bool isObjColor = false);
    static CoolPickerWindow* GetCachedInstance();
    static void CleanupCachedInstance();
    static CoolPickerWindow* GetActiveInstance();

    void PrepareForReuse(HWND hOwner, COLORREF initColor, const wchar_t* title, POINT* pInitPos, bool isObjColor);
    bool IsObjColor() const { return m_isObjColor; }
    void SetObjColor(bool b) { m_isObjColor = b; }

    void SetListener(ICoolPickerListener* listener) { m_pListener = listener; }
    HWND GetHwnd() const { return m_hWnd; }
    Model::ColorState* GetState() { return m_state.get(); }
    Views::CanvasView* GetCanvasView() { return &m_canvasView; }
    COLORREF GetResultColor() const { return m_resultColor; }

    void AddToHistory(COLORREF col);
    bool IsPickingScreen() const { return m_eyedropper.IsPicking(); }
    void CancelScreenPicker();
    COLORREF GetLiveSampledColor() const { return m_eyedropper.GetLiveSampledColor(); }

    void UpdateRamps(bool rebuildBitmaps = true, Model::ColorChangeSource source = Model::ColorChangeSource::ExternalMax);
    void UpdateMixRampBase(COLORREF newOrig);

    // IColorObserver callbacks
    void OnColorChanged(const Model::ColorState& state, Model::ColorChangeSource source) override;
    void OnModeChanged(const Model::ColorState& state) override;
    void OnRangeChanged(const Model::ColorState& state) override;

    // Window procedure dispatcher
    static INT_PTR CALLBACK DialogProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    INT_PTR ProcessMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
};

} // namespace UI
} // namespace CoolPicker3

#endif // COOLPICKER_WINDOW_H

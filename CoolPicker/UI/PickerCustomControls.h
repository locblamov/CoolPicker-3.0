#pragma once
#include <windows.h>

namespace CoolPicker3 {
namespace UI {

// Subclassed Win32 widgets and keyboard hook extracted from CoolPickerWindow.
void InstallModelessKeyboardHook(HWND hPickerWnd);
void UninstallModelessKeyboardHook();

void EnsureHexEditSubclassed(HWND hDlg);
void AttachMainCustomControls(HWND hDlg);
void DetachMainCustomControls(HWND hDlg);

// RAII guard preserving global control subclass state when a modal dialog opens over a modeless one.
struct ScopedCustomControlsState
{
    HWND prevHexInner = nullptr;
    HWND prevHexContainer = nullptr;
    WNDPROC prevOrigHexEditProc = nullptr;
    WNDPROC prevOrigValuesLabelProc = nullptr;
    WNDPROC prevOrigRadioProc = nullptr;

    ScopedCustomControlsState();
    ~ScopedCustomControlsState();
};

bool HandleMainDialogCtlColor(UINT msg, WPARAM wParam, LPARAM lParam, INT_PTR& outBrush);

} // namespace UI
} // namespace CoolPicker3

#pragma once
#include <windows.h>
#include <cstdint>

namespace CoolPicker3 {
namespace UI {

// Cached dark-theme GDI brushes shared across picker dialogs and tabs.
// Freed deterministically from DllMain on DLL_PROCESS_DETACH.
HBRUSH GetDlgBgBrush();       // RGB(68, 68, 68)
HBRUSH GetCardBgBrush();      // RGB(58, 58, 58)
HBRUSH GetEditBgBrush();      // RGB(45, 45, 45)
HBRUSH GetLibEditBgBrush();   // RGB(38, 38, 38)
void CleanupSharedUiBrushes();

// Common dark WM_CTLCOLORDLG / WM_CTLCOLORSTATIC / WM_CTLCOLOREDIT handler for tab dialogs.
// Returns true if msg was handled and sets outBrush.
bool HandleTabDarkCtlColor(UINT msg, WPARAM wParam, LPARAM lParam,
                           HWND hAccentStatic, COLORREF accentColor,
                           bool useLibEditBg, INT_PTR& outBrush);

void SetDwmBoolAttribute(HWND hWnd, DWORD attr, BOOL value);
void CopyUnicodeToClipboard(HWND hWnd, const wchar_t* text);

// Draws a black-outlined white crosshair centered at (cx, cy) and an optional
// black-outlined white averaging square when boxSize > 1.
void DrawCrosshairBoxPixels(uint32_t* pixels, int w, int h, int cx, int cy, int boxSize, int arm = 4);

// Creates a 32-bit ARGB cursor from pixel buffer (row-major, top-down).
HCURSOR CreateArgbCursor(int w, int h, int hotX, int hotY, const uint32_t* pixels);

struct RalRowDrawParams {
    RECT rcItem;
    COLORREF swatchColor;
    COLORREF bgColor;
    bool selected;
    const wchar_t* code;      // Primary label (left-aligned)
    const wchar_t* name;      // Optional secondary label (nullptr -> code spans middle area)
    const wchar_t* hex;       // Optional right-aligned hex string
    HFONT hFont;              // nullptr -> DEFAULT_GUI_FONT
    int swatchWidth;          // e.g. 18 (popup) or 20 (library)
    int codeWidth;            // width of code column when name != nullptr
};

void DrawRalCatalogRow(HDC hDC, const RalRowDrawParams& p);

// Selects the first listbox item whose LB_GETITEMDATA matches targetData.
// Returns the selected item index, or -1 if not found.
int SelectListBoxItemByData(HWND hList, int targetData);

} // namespace UI
} // namespace CoolPicker3

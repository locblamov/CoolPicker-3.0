#include "Win32UiHelpers.h"
#include <algorithm>
#include <cstring>

namespace CoolPicker3 {
namespace UI {

static HBRUSH s_hDlgBgBrush = nullptr;
static HBRUSH s_hCardBgBrush = nullptr;
static HBRUSH s_hEditBgBrush = nullptr;
static HBRUSH s_hLibEditBgBrush = nullptr;

HBRUSH GetDlgBgBrush()
{
    if (!s_hDlgBgBrush) s_hDlgBgBrush = CreateSolidBrush(RGB(68, 68, 68));
    return s_hDlgBgBrush;
}

HBRUSH GetCardBgBrush()
{
    if (!s_hCardBgBrush) s_hCardBgBrush = CreateSolidBrush(RGB(58, 58, 58));
    return s_hCardBgBrush;
}

HBRUSH GetEditBgBrush()
{
    if (!s_hEditBgBrush) s_hEditBgBrush = CreateSolidBrush(RGB(45, 45, 45));
    return s_hEditBgBrush;
}

HBRUSH GetLibEditBgBrush()
{
    if (!s_hLibEditBgBrush) s_hLibEditBgBrush = CreateSolidBrush(RGB(38, 38, 38));
    return s_hLibEditBgBrush;
}

void CleanupSharedUiBrushes()
{
    HBRUSH* brushes[] = { &s_hDlgBgBrush, &s_hCardBgBrush, &s_hEditBgBrush, &s_hLibEditBgBrush };
    for (HBRUSH* pb : brushes)
    {
        if (*pb)
        {
            DeleteObject(*pb);
            *pb = nullptr;
        }
    }
}

bool HandleTabDarkCtlColor(UINT msg, WPARAM wParam, LPARAM lParam,
                           HWND hAccentStatic, COLORREF accentColor,
                           bool useLibEditBg, INT_PTR& outBrush)
{
    if (msg == WM_CTLCOLORDLG)
    {
        outBrush = (INT_PTR)GetDlgBgBrush();
        return true;
    }
    if (msg == WM_CTLCOLORSTATIC)
    {
        HDC hdc = (HDC)wParam;
        HWND hCtrl = (HWND)lParam;
        SetTextColor(hdc, (hAccentStatic && hCtrl == hAccentStatic) ? accentColor : RGB(215, 215, 215));
        SetBkMode(hdc, TRANSPARENT);
        outBrush = (INT_PTR)GetDlgBgBrush();
        return true;
    }
    if (msg == WM_CTLCOLOREDIT)
    {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(255, 255, 255));
        SetBkColor(hdc, useLibEditBg ? RGB(38, 38, 38) : RGB(45, 45, 45));
        outBrush = (INT_PTR)(useLibEditBg ? GetLibEditBgBrush() : GetEditBgBrush());
        return true;
    }
    return false;
}

void SetDwmBoolAttribute(HWND hWnd, DWORD attr, BOOL value)
{
    if (!hWnd) return;
    typedef HRESULT(WINAPI* FnDwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
    static HMODULE s_hDwm = LoadLibraryW(L"dwmapi.dll");
    static FnDwmSetWindowAttribute s_pfnDwm = s_hDwm
        ? (FnDwmSetWindowAttribute)GetProcAddress(s_hDwm, "DwmSetWindowAttribute")
        : nullptr;
    if (s_pfnDwm)
    {
        s_pfnDwm(hWnd, attr, &value, sizeof(value));
    }
}

void CopyUnicodeToClipboard(HWND hWnd, const wchar_t* text)
{
    if (!text || !OpenClipboard(hWnd)) return;
    EmptyClipboard();
    size_t bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem)
    {
        void* pLocked = GlobalLock(hMem);
        if (pLocked)
        {
            memcpy(pLocked, text, bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
        else
        {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
}

void DrawCrosshairBoxPixels(uint32_t* pixels, int w, int h, int cx, int cy, int boxSize, int arm)
{
    if (!pixels || w <= 0 || h <= 0) return;

    auto setPix = [&](int x, int y, uint32_t color) {
        if (x >= 0 && x < w && y >= 0 && y < h)
            pixels[y * w + x] = color;
    };

    if (boxSize > 1)
    {
        int half = boxSize / 2;
        int x0 = cx - half, x1 = cx + half;
        int y0 = cy - half, y1 = cy + half;

        for (int x = x0 - 1; x <= x1 + 1; ++x) {
            setPix(x, y0 - 1, 0xFF000000);
            setPix(x, y1 + 1, 0xFF000000);
        }
        for (int y = y0 - 1; y <= y1 + 1; ++y) {
            setPix(x0 - 1, y, 0xFF000000);
            setPix(x1 + 1, y, 0xFF000000);
        }
        for (int x = x0; x <= x1; ++x) {
            setPix(x, y0, 0xFFFFFFFF);
            setPix(x, y1, 0xFFFFFFFF);
        }
        for (int y = y0; y <= y1; ++y) {
            setPix(x0, y, 0xFFFFFFFF);
            setPix(x1, y, 0xFFFFFFFF);
        }
    }

    for (int dx = -arm - 1; dx <= arm + 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            int px = cx + dx, py = cy + dy;
            if (px >= 0 && px < w && py >= 0 && py < h && pixels[py * w + px] != 0xFFFFFFFF)
                setPix(px, py, 0xFF000000);
        }
    }
    for (int dy = -arm - 1; dy <= arm + 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            int px = cx + dx, py = cy + dy;
            if (px >= 0 && px < w && py >= 0 && py < h && pixels[py * w + px] != 0xFFFFFFFF)
                setPix(px, py, 0xFF000000);
        }
    }
    for (int dx = -arm; dx <= arm; ++dx) setPix(cx + dx, cy, 0xFFFFFFFF);
    for (int dy = -arm; dy <= arm; ++dy) setPix(cx, cy + dy, 0xFFFFFFFF);
}

HCURSOR CreateArgbCursor(int w, int h, int hotX, int hotY, const uint32_t* pixels)
{
    if (!pixels || w <= 0 || h <= 0) return NULL;

    BITMAPV5HEADER bi = { 0 };
    bi.bV5Size = sizeof(BITMAPV5HEADER);
    bi.bV5Width = w;
    bi.bV5Height = -h;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask   = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask  = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    HDC hdc = GetDC(NULL);
    void* bits = nullptr;
    HBITMAP hbmColor = CreateDIBSection(hdc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, hdc);
    if (!hbmColor || !bits)
    {
        if (hbmColor) DeleteObject(hbmColor);
        return NULL;
    }

    memcpy(bits, pixels, (size_t)w * (size_t)h * sizeof(uint32_t));
    HBITMAP hbmMask = CreateBitmap(w, h, 1, 1, NULL);

    ICONINFO ii = { 0 };
    ii.fIcon = FALSE;
    ii.xHotspot = (DWORD)hotX;
    ii.yHotspot = (DWORD)hotY;
    ii.hbmMask = hbmMask;
    ii.hbmColor = hbmColor;

    HCURSOR hCur = CreateIconIndirect(&ii);
    DeleteObject(hbmColor);
    if (hbmMask) DeleteObject(hbmMask);
    return hCur;
}

void DrawRalCatalogRow(HDC hDC, const RalRowDrawParams& p)
{
    if (!hDC) return;

    const RECT& rc = p.rcItem;
    HBRUSH hBgBrush = CreateSolidBrush(p.bgColor);
    FillRect(hDC, &rc, hBgBrush);
    DeleteObject(hBgBrush);

    RECT rcSwatch;
    rcSwatch.left = rc.left + 4;
    rcSwatch.top = rc.top + 3;
    rcSwatch.right = rcSwatch.left + p.swatchWidth;
    rcSwatch.bottom = rcSwatch.top + 14;

    HBRUSH hSwatchBrush = CreateSolidBrush(p.swatchColor);
    FillRect(hDC, &rcSwatch, hSwatchBrush);
    DeleteObject(hSwatchBrush);

    HPEN hBoxPen = CreatePen(PS_SOLID, 1, RGB(25, 25, 25));
    HPEN hOldP = (HPEN)SelectObject(hDC, hBoxPen);
    HBRUSH hOldB = (HBRUSH)SelectObject(hDC, GetStockObject(NULL_BRUSH));
    Rectangle(hDC, rcSwatch.left, rcSwatch.top, rcSwatch.right, rcSwatch.bottom);
    SelectObject(hDC, hOldP);
    SelectObject(hDC, hOldB);
    DeleteObject(hBoxPen);

    SetBkMode(hDC, TRANSPARENT);
    HFONT hFont = p.hFont ? p.hFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    HFONT hOldFont = (HFONT)SelectObject(hDC, hFont);

    int middleLeft = rcSwatch.right + (p.hex ? 6 : 7);
    int middleRight = rc.right - 2;

    if (p.hex && p.hex[0])
    {
        RECT rcHex = rc;
        rcHex.left = rc.right - 54;
        rcHex.right = rc.right - 4;
        SetTextColor(hDC, p.selected ? RGB(225, 225, 225) : RGB(145, 145, 145));
        DrawTextW(hDC, p.hex, -1, &rcHex, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
        middleRight = rcHex.left - 4;
    }

    if (p.code && p.code[0])
    {
        if (p.name && p.name[0])
        {
            RECT rcCode = rc;
            rcCode.left = middleLeft;
            rcCode.right = (std::min)(middleRight, middleLeft + p.codeWidth);
            SetTextColor(hDC, p.selected ? RGB(255, 255, 255) : RGB(235, 235, 235));
            DrawTextW(hDC, p.code, -1, &rcCode, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

            if (rcCode.right < middleRight)
            {
                RECT rcName = rc;
                rcName.left = rcCode.right + 4;
                rcName.right = middleRight;
                SetTextColor(hDC, p.selected ? RGB(235, 235, 235) : RGB(180, 180, 180));
                DrawTextW(hDC, p.name, -1, &rcName, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
        }
        else
        {
            RECT rcCode = rc;
            rcCode.left = middleLeft;
            rcCode.right = middleRight;
            SetTextColor(hDC, p.selected ? RGB(255, 255, 255) : RGB(235, 235, 235));
            DrawTextW(hDC, p.code, -1, &rcCode, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        }
    }

    SelectObject(hDC, hOldFont);
}

int SelectListBoxItemByData(HWND hList, int targetData)
{
    if (!hList) return -1;
    int count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; ++i)
    {
        if ((int)SendMessage(hList, LB_GETITEMDATA, i, 0) == targetData)
        {
            SendMessage(hList, LB_SETCURSEL, i, 0);
            return i;
        }
    }
    return -1;
}

} // namespace UI
} // namespace CoolPicker3

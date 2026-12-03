#include "PickerCustomControls.h"
#include "CoolPickerWindow.h"
#include "Win32UiHelpers.h"
#include "resource.h"
#include "Max.h"
#include <cmath>

namespace CoolPicker3 {
namespace UI {

static WNDPROC s_origValuesLabelProc = nullptr;
static WNDPROC s_origRadioProc = nullptr;
static HWND s_hHexInner = nullptr;
static HWND s_hHexContainer = nullptr;
static WNDPROC s_origHexEditProc = nullptr;
static HHOOK s_hKeyboardHook = NULL;
static HWND s_hHookFallbackWnd = NULL;

static LRESULT CALLBACK ModelessKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode >= 0 && wParam == VK_ESCAPE && !(lParam & 0x80000000))
    {
        CoolPickerWindow* pActive = CoolPickerWindow::GetActiveInstance();
        HWND hPicker = pActive ? pActive->GetHwnd() : s_hHookFallbackWnd;
        if (hPicker && ::IsWindow(hPicker) && ::IsWindowVisible(hPicker))
        {
            HWND hFocus = GetFocus();
            HWND hFg = GetForegroundWindow();
            if (hFocus == hPicker || IsChild(hPicker, hFocus) ||
                hFg == hPicker || IsChild(hPicker, hFg))
            {
                if (pActive && pActive->IsPickingScreen())
                    pActive->CancelScreenPicker();
                else
                    PostMessage(hPicker, WM_COMMAND, MAKEWPARAM(IDCANCEL, 0), 0);
                return 1;
            }
        }
    }
    return CallNextHookEx(s_hKeyboardHook, nCode, wParam, lParam);
}

void InstallModelessKeyboardHook(HWND hPickerWnd)
{
    s_hHookFallbackWnd = hPickerWnd;
    if (!s_hKeyboardHook)
    {
        s_hKeyboardHook = SetWindowsHookEx(WH_KEYBOARD, ModelessKeyboardProc, NULL, GetCurrentThreadId());
    }
}

void UninstallModelessKeyboardHook()
{
    if (s_hKeyboardHook)
    {
        UnhookWindowsHookEx(s_hKeyboardHook);
        s_hKeyboardHook = NULL;
    }
    s_hHookFallbackWnd = NULL;
}

static LRESULT CALLBACK HexEditSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_GETDLGCODE:
        return DLGC_WANTALLKEYS | DLGC_WANTCHARS;
    case WM_SETFOCUS:
        DisableAccelerators();
        break;
    case WM_KILLFOCUS:
        EnableAccelerators();
        break;
    case WM_KEYDOWN:
        if (wParam == VK_RETURN)
        {
            HWND hRoot = GetAncestor(hWnd, GA_ROOT);
            if (hRoot)
                SendMessage(hRoot, WM_COMMAND, MAKEWPARAM(IDC_HEX_EDIT, EN_KILLFOCUS),
                            (LPARAM)(s_hHexContainer ? s_hHexContainer : hWnd));
            return 0;
        }
        if (wParam == VK_ESCAPE)
        {
            HWND hRoot = GetAncestor(hWnd, GA_ROOT);
            if (hRoot) SendMessage(hRoot, WM_COMMAND, MAKEWPARAM(IDCANCEL, 0), 0);
            return 0;
        }
        if (wParam == VK_TAB)
        {
            HWND hRoot = GetAncestor(hWnd, GA_ROOT);
            if (hRoot)
            {
                HWND hAnchor = s_hHexContainer ? s_hHexContainer : hWnd;
                SendMessage(hRoot, WM_COMMAND, MAKEWPARAM(IDC_HEX_EDIT, EN_KILLFOCUS), (LPARAM)hAnchor);
                BOOL prev = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                HWND hNext = GetNextDlgTabItem(hRoot, hAnchor, prev);
                if (hNext) SetFocus(hNext);
            }
            return 0;
        }
        break;
    case WM_CHAR:
        if (wParam == VK_RETURN || wParam == VK_TAB || wParam == VK_ESCAPE) return 0;
        break;
    }
    return CallWindowProc(s_origHexEditProc ? s_origHexEditProc : DefWindowProc, hWnd, uMsg, wParam, lParam);
}

void EnsureHexEditSubclassed(HWND hDlg)
{
    HWND hHex = GetDlgItem(hDlg, IDC_HEX_EDIT);
    if (!hHex) return;
    s_hHexContainer = hHex;
    HWND hInner = FindWindowEx(hHex, NULL, NULL, NULL);
    HWND hTarget = hInner ? hInner : hHex;
    if (hTarget && hTarget != s_hHexInner)
    {
        s_hHexInner = hTarget;
        SendMessage(hTarget, EM_SETLIMITTEXT, 32, 0);
        WNDPROC old = (WNDPROC)SetWindowLongPtr(hTarget, GWLP_WNDPROC, (LONG_PTR)HexEditSubclassProc);
        if (old && old != (WNDPROC)HexEditSubclassProc) s_origHexEditProc = old;
    }
}

static LRESULT CALLBACK ValuesLabelSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_ERASEBKGND) return 1;
    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rc;
        GetClientRect(hWnd, &rc);
        FillRect(hdc, &rc, GetDlgBgBrush());
        HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
        if (!hFont) hFont = (HFONT)SendMessage(GetParent(hWnd), WM_GETFONT, 0, 0);
        HFONT hOldFont = hFont ? (HFONT)SelectObject(hdc, hFont) : NULL;
        SetTextColor(hdc, RGB(226, 167, 38));
        SetBkColor(hdc, RGB(68, 68, 68));
        SetBkMode(hdc, TRANSPARENT);
        DrawTextW(hdc, L"Values:", -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (hOldFont) SelectObject(hdc, hOldFont);
        EndPaint(hWnd, &ps);
        return 0;
    }
    if (s_origValuesLabelProc)
        return CallWindowProc(s_origValuesLabelProc, hWnd, uMsg, wParam, lParam);
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

static LRESULT CALLBACK RadioBtnSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
        return 1;
    case BM_SETCHECK:
    {
        LRESULT res = CallWindowProc(s_origRadioProc ? s_origRadioProc : DefWindowProc, hWnd, uMsg, wParam, lParam);
        InvalidateRect(hWnd, NULL, FALSE);
        return res;
    }
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rc;
        GetClientRect(hWnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w > 0 && h > 0)
        {
            HDC memDC = CreateCompatibleDC(hdc);
            BITMAPINFO bmi = { 0 };
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            RGBQUAD* pPixels = nullptr;
            HBITMAP memBmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, (void**)&pPixels, NULL, 0);
            HBITMAP oldBmp = memBmp ? (HBITMAP)SelectObject(memDC, memBmp) : nullptr;
            if (pPixels)
            {
                int total = w * h;
                for (int i = 0; i < total; ++i)
                {
                    pPixels[i].rgbRed = 68;
                    pPixels[i].rgbGreen = 68;
                    pPixels[i].rgbBlue = 68;
                    pPixels[i].rgbReserved = 0;
                }
                BOOL bChecked = (SendMessage(hWnd, BM_GETCHECK, 0, 0) == BST_CHECKED);
                float cx = 6.5f;
                float cy = (float)h / 2.0f;
                float r_out = 5.5f;
                float r_in = 3.5f;
                int minX = 0;
                int maxX = (w < 15 ? w : 15);
                int minY = ((int)(cy - r_out - 2.0f) > 0 ? (int)(cy - r_out - 2.0f) : 0);
                int maxY = ((int)(cy + r_out + 3.0f) < h ? (int)(cy + r_out + 3.0f) : h);
                for (int y = minY; y < maxY; ++y)
                {
                    for (int x = minX; x < maxX; ++x)
                    {
                        float dx = ((float)x + 0.5f) - cx;
                        float dy = ((float)y + 0.5f) - cy;
                        float d = sqrtf(dx * dx + dy * dy);
                        BYTE c = 68;
                        if (bChecked)
                        {
                            if (d <= r_in - 0.5f) c = 220;
                            else if (d < r_in + 0.5f) { float t = d - (r_in - 0.5f); c = (BYTE)((1.0f - t) * 220.0f + t * 100.0f); }
                            else if (d <= r_out - 0.5f) c = 100;
                            else if (d < r_out + 0.5f) { float t = d - (r_out - 0.5f); c = (BYTE)((1.0f - t) * 100.0f + t * 68.0f); }
                        }
                        else
                        {
                            if (d <= r_out - 0.5f) c = 100;
                            else if (d < r_out + 0.5f) { float t = d - (r_out - 0.5f); c = (BYTE)((1.0f - t) * 100.0f + t * 68.0f); }
                        }
                        int idx = y * w + x;
                        pPixels[idx].rgbRed = c;
                        pPixels[idx].rgbGreen = c;
                        pPixels[idx].rgbBlue = c;
                    }
                }
            }
            WCHAR szText[64] = { 0 };
            GetWindowTextW(hWnd, szText, 64);
            if (szText[0] != L'\0')
            {
                HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
                if (!hFont) hFont = (HFONT)SendMessage(GetParent(hWnd), WM_GETFONT, 0, 0);
                HFONT oldFont = hFont ? (HFONT)SelectObject(memDC, hFont) : NULL;
                SetBkMode(memDC, TRANSPARENT);
                SetTextColor(memDC, RGB(226, 167, 38));
                RECT rcText = rc;
                rcText.left += 16;
                DrawTextW(memDC, szText, -1, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                if (oldFont) SelectObject(memDC, oldFont);
            }
            BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
            if (oldBmp) SelectObject(memDC, oldBmp);
            if (memBmp) DeleteObject(memBmp);
            DeleteDC(memDC);
        }
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_KEYUP:
    {
        LRESULT res = CallWindowProc(s_origRadioProc ? s_origRadioProc : DefWindowProc, hWnd, uMsg, wParam, lParam);
        HWND hParent = GetParent(hWnd);
        if (hParent)
        {
            InvalidateRect(GetDlgItem(hParent, IDC_RAD_R255), NULL, FALSE);
            InvalidateRect(GetDlgItem(hParent, IDC_RAD_R100), NULL, FALSE);
            InvalidateRect(GetDlgItem(hParent, IDC_RAD_R1FLOAT), NULL, FALSE);
        }
        return res;
    }
    default:
        break;
    }
    if (s_origRadioProc)
        return CallWindowProc(s_origRadioProc, hWnd, uMsg, wParam, lParam);
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

static LRESULT CALLBACK SwatchSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rc;
        GetClientRect(hWnd, &rc);
        HWND hParent = GetParent(hWnd);
        CoolPickerWindow* pWin = hParent ? (CoolPickerWindow*)GetWindowLongPtr(hParent, DWLP_USER) : nullptr;
        COLORREF col = RGB(128, 128, 128);
        int id = GetDlgCtrlID(hWnd);
        if (pWin && pWin->GetState())
        {
            if (id == IDC_ORIGINAL_SWATCH)
                col = pWin->GetState()->GetOriginalRgb();
            else if (id == IDC_CURRENT_SWATCH)
                col = pWin->IsPickingScreen() ? pWin->GetLiveSampledColor() : pWin->GetState()->GetSrgb();
        }
        HBRUSH hBrush = CreateSolidBrush(col);
        FillRect(hdc, &rc, hBrush);
        DeleteObject(hBrush);
        HBRUSH hBorder = CreateSolidBrush(RGB(50, 50, 50));
        FrameRect(hdc, &rc, hBorder);
        DeleteObject(hBorder);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (GetDlgCtrlID(hWnd) == IDC_ORIGINAL_SWATCH)
        {
            HWND hParent = GetParent(hWnd);
            if (hParent) SendMessage(hParent, WM_COMMAND, MAKEWPARAM(IDC_ORIGINAL_SWATCH, 0), (LPARAM)hWnd);
        }
        return 0;
    case WM_RBUTTONDOWN:
        if (GetDlgCtrlID(hWnd) == IDC_ORIGINAL_SWATCH)
        {
            HWND hParent = GetParent(hWnd);
            CoolPickerWindow* pWin = hParent ? (CoolPickerWindow*)GetWindowLongPtr(hParent, DWLP_USER) : nullptr;
            if (pWin && pWin->GetState())
            {
                COLORREF newOrig = pWin->GetState()->GetSrgb();
                pWin->GetState()->SetOriginalRgb(newOrig);
                pWin->UpdateMixRampBase(newOrig);
                InvalidateRect(hWnd, NULL, TRUE);
            }
        }
        return 0;
    case WM_SETCURSOR:
        if (GetDlgCtrlID(hWnd) == IDC_ORIGINAL_SWATCH)
        {
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    default:
        break;
    }
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

void AttachMainCustomControls(HWND hDlg)
{
    if (!hDlg) return;

    HWND hHexInit = GetDlgItem(hDlg, IDC_HEX_EDIT);
    if (hHexInit)
    {
        ICustEdit* ed = GetICustEdit(hHexInit);
        if (ed) { ed->WantReturn(TRUE); ReleaseICustEdit(ed); }
        EnsureHexEditSubclassed(hDlg);
    }

    HWND hEarlyValuesLbl = GetDlgItem(hDlg, IDC_LBL_SLIDERS);
    if (hEarlyValuesLbl)
    {
        WNDPROC oldP = (WNDPROC)SetWindowLongPtr(hEarlyValuesLbl, GWLP_WNDPROC, (LONG_PTR)ValuesLabelSubclassProc);
        if (oldP && oldP != (WNDPROC)ValuesLabelSubclassProc) s_origValuesLabelProc = oldP;
        InvalidateRect(hEarlyValuesLbl, NULL, TRUE);
    }

    static const int s_radioIds[3] = { IDC_RAD_R255, IDC_RAD_R100, IDC_RAD_R1FLOAT };
    for (int id : s_radioIds)
    {
        HWND hRad = GetDlgItem(hDlg, id);
        if (hRad)
        {
            WNDPROC oldP = (WNDPROC)SetWindowLongPtr(hRad, GWLP_WNDPROC, (LONG_PTR)RadioBtnSubclassProc);
            if (oldP && oldP != (WNDPROC)RadioBtnSubclassProc) s_origRadioProc = oldP;
            InvalidateRect(hRad, NULL, TRUE);
        }
    }

    HWND hOrigSw = GetDlgItem(hDlg, IDC_ORIGINAL_SWATCH);
    if (hOrigSw) SetWindowLongPtr(hOrigSw, GWLP_WNDPROC, (LONG_PTR)SwatchSubclassProc);
    HWND hCurSw = GetDlgItem(hDlg, IDC_CURRENT_SWATCH);
    if (hCurSw) SetWindowLongPtr(hCurSw, GWLP_WNDPROC, (LONG_PTR)SwatchSubclassProc);
}

ScopedCustomControlsState::ScopedCustomControlsState()
    : prevHexInner(s_hHexInner),
      prevHexContainer(s_hHexContainer),
      prevOrigHexEditProc(s_origHexEditProc),
      prevOrigValuesLabelProc(s_origValuesLabelProc),
      prevOrigRadioProc(s_origRadioProc)
{
}

ScopedCustomControlsState::~ScopedCustomControlsState()
{
    s_hHexInner = prevHexInner;
    s_hHexContainer = prevHexContainer;
    s_origHexEditProc = prevOrigHexEditProc;
    s_origValuesLabelProc = prevOrigValuesLabelProc;
    s_origRadioProc = prevOrigRadioProc;
}

void DetachMainCustomControls(HWND hDlg)
{
    HWND hDlgHex = hDlg ? GetDlgItem(hDlg, IDC_HEX_EDIT) : nullptr;
    if (s_origHexEditProc && s_hHexInner && ::IsWindow(s_hHexInner) &&
        (!hDlgHex || s_hHexContainer == hDlgHex))
    {
        SetWindowLongPtr(s_hHexInner, GWLP_WNDPROC, (LONG_PTR)s_origHexEditProc);
        s_origHexEditProc = nullptr;
        s_hHexInner = nullptr;
    }
    if (!hDlgHex || s_hHexContainer == hDlgHex)
        s_hHexContainer = nullptr;
    EnableAccelerators();

    if (s_origValuesLabelProc && hDlg)
    {
        HWND hLbl = GetDlgItem(hDlg, IDC_LBL_SLIDERS);
        if (hLbl) SetWindowLongPtr(hLbl, GWLP_WNDPROC, (LONG_PTR)s_origValuesLabelProc);
        s_origValuesLabelProc = nullptr;
    }
    if (s_origRadioProc && hDlg)
    {
        static const int s_radioIds[3] = { IDC_RAD_R255, IDC_RAD_R100, IDC_RAD_R1FLOAT };
        for (int id : s_radioIds)
        {
            HWND hRad = GetDlgItem(hDlg, id);
            if (hRad) SetWindowLongPtr(hRad, GWLP_WNDPROC, (LONG_PTR)s_origRadioProc);
        }
        s_origRadioProc = nullptr;
    }
}

bool HandleMainDialogCtlColor(UINT msg, WPARAM wParam, LPARAM lParam, INT_PTR& outBrush)
{
    if (msg == WM_CTLCOLORDLG || msg == WM_CTLCOLORBTN)
    {
        outBrush = (INT_PTR)GetDlgBgBrush();
        return true;
    }
    if (msg == WM_CTLCOLOREDIT)
    {
        HDC hdcEdit = (HDC)wParam;
        SetTextColor(hdcEdit, RGB(220, 220, 220));
        SetBkColor(hdcEdit, RGB(45, 45, 45));
        outBrush = (INT_PTR)GetEditBgBrush();
        return true;
    }
    if (msg == WM_CTLCOLORSTATIC)
    {
        HDC hdcStatic = (HDC)wParam;
        int ctlId = GetDlgCtrlID((HWND)lParam);
        if (ctlId == IDC_LBL_SLIDERS || (ctlId >= IDC_TITLE_RGB && ctlId <= IDC_TITLE_ADVANCED) ||
            ctlId == IDC_RAD_R255 || ctlId == IDC_RAD_R100 || ctlId == IDC_RAD_R1FLOAT)
        {
            SetTextColor(hdcStatic, RGB(226, 167, 38));
            SetBkColor(hdcStatic, RGB(68, 68, 68));
            SetBkMode(hdcStatic, TRANSPARENT);
            outBrush = (INT_PTR)GetDlgBgBrush();
            return true;
        }
        if (ctlId == IDC_LBL_RED || ctlId == IDC_LBL_GREEN || ctlId == IDC_LBL_BLUE ||
            ctlId == IDC_LBL_HUE || ctlId == IDC_LBL_SAT || ctlId == IDC_LBL_VAL ||
            ctlId == IDC_LBL_CYAN || ctlId == IDC_LBL_MAGENTA || ctlId == IDC_LBL_YELLOW || ctlId == IDC_LBL_BLACK ||
            ctlId == IDC_LBL_HEX || ctlId == IDC_LBL_TEMP || ctlId == IDC_LBL_ALBEDO || ctlId == IDC_LBL_RAL)
        {
            SetTextColor(hdcStatic, RGB(215, 215, 215));
            SetBkColor(hdcStatic, RGB(58, 58, 58));
            SetBkMode(hdcStatic, TRANSPARENT);
            outBrush = (INT_PTR)GetCardBgBrush();
            return true;
        }
        SetTextColor(hdcStatic, RGB(215, 215, 215));
        SetBkColor(hdcStatic, RGB(68, 68, 68));
        SetBkMode(hdcStatic, TRANSPARENT);
        outBrush = (INT_PTR)GetDlgBgBrush();
        return true;
    }
    return false;
}

} // namespace UI
} // namespace CoolPicker3

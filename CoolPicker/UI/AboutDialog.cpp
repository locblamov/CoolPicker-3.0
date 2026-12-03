#include "AboutDialog.h"
#include "Common/Version.h"
#include "resource.h"
#include <Max.h>
#include <custcont.h>
#include <string>

namespace CoolPicker3 {
namespace UI {

static WNDPROC s_pOldAboutEditProc = nullptr;
static HBRUSH s_hAboutBrush = nullptr;
static COLORREF s_aboutBg = RGB(68, 68, 68);
static COLORREF s_aboutTxt = RGB(220, 220, 220);

static LRESULT CALLBACK AboutEditSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_GETDLGCODE)
    {
        return DLGC_WANTALLKEYS | DLGC_WANTCHARS;
    }
    if (uMsg == WM_KEYDOWN)
    {
        if (wParam == 'A' && (GetKeyState(VK_CONTROL) & 0x8000))
        {
            SendMessage(hWnd, EM_SETSEL, 0, -1);
            return 0;
        }
        if (wParam == VK_ESCAPE || wParam == VK_RETURN)
        {
            EndDialog(GetParent(hWnd), wParam == VK_RETURN ? IDOK : IDCANCEL);
            return 0;
        }
    }
    return CallWindowProc(s_pOldAboutEditProc, hWnd, uMsg, wParam, lParam);
}

INT_PTR CALLBACK AboutDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;
    switch (message)
    {
    case WM_INITDIALOG:
    {
        LONG_PTR style = GetWindowLongPtr(hDlg, GWL_STYLE);
        SetWindowLongPtr(hDlg, GWL_STYLE, style);
        SetWindowPos(hDlg, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

        SetWindowTextW(hDlg, COOLPICKER_BUILD_NAME);

        if (ColorMan())
        {
            s_aboutBg = GetCustSysColor(COLOR_BTNFACE);
            s_aboutTxt = GetCustSysColor(COLOR_BTNTEXT);
        }
        else
        {
            s_aboutBg = RGB(68, 68, 68);
            s_aboutTxt = RGB(220, 220, 220);
        }

        if (s_hAboutBrush)
        {
            DeleteObject(s_hAboutBrush);
        }
        s_hAboutBrush = CreateSolidBrush(s_aboutBg);

        std::wstring aboutText =
            std::wstring(COOLPICKER_BUILD_NAME) + L"\r\n"
            L"by Kononenko Nikolay\r\n"
            L"212678@gmail.com\r\n"
            L"\r\n"
            L"Version 2.4 (Max 2024-2027 SDK port)\r\n"
            L"by Smiley-Mails\r\n"
            L"https://github.com/Smiley-Mails/CoolPicker\r\n"
            L"\r\n"
            L"Version 2.3 (mainly bug-fixes, 2010)\r\n"
            L"by David Baker\r\n"
            L"dave@maxplugins.de\r\n"
            L"\r\n"
            L"Version 2.04 (2005)\r\n"
            L"by Chris Johnson\r\n"
            L"info@idigitalhouse.com\r\n"
            L"\r\n"
            L"Version 1.0 (2001)\r\n"
            L"by Daniel Rind\r\n"
            L"daniel.rind@chello.at";

        HWND hEdit = GetDlgItem(hDlg, IDC_ABOUT_TEXT);
        if (hEdit)
        {
            ShowScrollBar(hEdit, SB_VERT, FALSE);
            HFONT hFont = (HFONT)SendMessage(hDlg, WM_GETFONT, 0, 0);
            if (hFont)
            {
                SendMessage(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
            }
            SendMessage(hEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(4, 4));
            SetWindowTextW(hEdit, aboutText.c_str());
            SendMessage(hEdit, EM_SETSEL, (WPARAM)-1, 0);
            s_pOldAboutEditProc = (WNDPROC)SetWindowLongPtr(hEdit, GWLP_WNDPROC, (LONG_PTR)AboutEditSubclassProc);
        }

        HWND hOk = GetDlgItem(hDlg, ID_ABOUTDLG_OK);
        if (hOk)
        {
            ICustButton* pOk = GetICustButton(hOk);
            if (pOk)
            {
                pOk->SetType(CBT_PUSH);
                ReleaseICustButton(pOk);
            }
            SetFocus(hOk);
        }
        return FALSE;
    }

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, s_aboutTxt);
        SetBkColor(hdc, s_aboutBg);
        return (INT_PTR)s_hAboutBrush;
    }

    case WM_DESTROY:
    {
        HWND hEdit = GetDlgItem(hDlg, IDC_ABOUT_TEXT);
        if (hEdit && s_pOldAboutEditProc)
        {
            SetWindowLongPtr(hEdit, GWLP_WNDPROC, (LONG_PTR)s_pOldAboutEditProc);
            s_pOldAboutEditProc = nullptr;
        }
        if (s_hAboutBrush)
        {
            DeleteObject(s_hAboutBrush);
            s_hAboutBrush = nullptr;
        }
        return TRUE;
    }

    case WM_CLOSE:
    {
        EndDialog(hDlg, FALSE);
        return TRUE;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case ID_ABOUTDLG_OK:
        case IDOK:
            EndDialog(hDlg, 0);
            return TRUE;
        case IDCANCEL:
            EndDialog(hDlg, FALSE);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

} // namespace UI
} // namespace CoolPicker3

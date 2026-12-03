#include "RalPopup.h"
#include "CoolPickerWindow.h"
#include "Win32UiHelpers.h"
#include "Data/RalClassic.h"
#include "Common/global_constants.h"
#include <stdio.h>

extern HINSTANCE hInstance;

namespace CoolPicker3 {
namespace UI {

#define IDC_RAL_POPUP_LIST 101

static HWND s_hRalPopup = nullptr;
static HWND s_hRalListBox = nullptr;
static HWND s_hActiveRalEdit = nullptr;
static HWND s_hActiveRalParent = nullptr;
static WNDPROC s_origRalListBoxProc = nullptr;
static int s_ralHoverIdx = -1;
static bool s_bRalTrackingMouse = false;
static bool s_bScrollbarClick = false;

static void ApplyRalSelection(const RalEntry& e)
{
    CoolPickerWindow* v3Win = CoolPickerWindow::GetActiveInstance();
    if (v3Win && v3Win->GetState())
    {
        v3Win->GetState()->SetRgb(RGB(e.r, e.g, e.b), Model::ColorChangeSource::RalSelection);
    }
    else if (s_hActiveRalParent && IsWindow(s_hActiveRalParent))
    {
        SendMessage(s_hActiveRalParent, CC_BIG_CHANGE, (WPARAM)RGB(e.r, e.g, e.b), 0);
    }
}

void DrawRalDropButton(LPDRAWITEMSTRUCT dis)
{
    if (!dis) return;
    HDC hDC = dis->hDC;
    RECT rc = dis->rcItem;

    BOOL bPressed = (dis->itemState & ODS_SELECTED);

    COLORREF bgCol = bPressed ? RGB(45, 45, 45) : RGB(65, 65, 65);
    HBRUSH hBgBrush = CreateSolidBrush(bgCol);
    FillRect(hDC, &rc, hBgBrush);
    DeleteObject(hBgBrush);

    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(35, 35, 35));
    HPEN hOldPen = (HPEN)SelectObject(hDC, hBorderPen);
    HBRUSH hOldBrush = (HBRUSH)SelectObject(hDC, GetStockObject(NULL_BRUSH));
    Rectangle(hDC, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hDC, hOldPen);
    DeleteObject(hBorderPen);

    int cx = (rc.left + rc.right) / 2;
    int cy = (rc.top + rc.bottom) / 2;
    if (bPressed) { cx += 1; cy += 1; }

    COLORREF arrowCol = RGB(190, 190, 190);
    HPEN hArrowPen = CreatePen(PS_SOLID, 1, arrowCol);
    SelectObject(hDC, hArrowPen);

    MoveToEx(hDC, cx - 2, cy - 1, nullptr); LineTo(hDC, cx + 3, cy - 1);
    MoveToEx(hDC, cx - 1, cy,     nullptr); LineTo(hDC, cx + 2, cy);
    MoveToEx(hDC, cx,     cy + 1, nullptr); LineTo(hDC, cx + 1, cy + 1);

    SelectObject(hDC, hOldPen);
    SelectObject(hDC, hOldBrush);
    DeleteObject(hArrowPen);
}

void HideRalPopup()
{
    s_ralHoverIdx = -1;
    s_bRalTrackingMouse = false;
    if (s_hRalPopup && IsWindow(s_hRalPopup) && IsWindowVisible(s_hRalPopup))
    {
        ShowWindow(s_hRalPopup, SW_HIDE);
    }
}

void CleanupRalPopup()
{
    HideRalPopup();
    if (s_hRalListBox && s_origRalListBoxProc && ::IsWindow(s_hRalListBox))
    {
        SetWindowLongPtr(s_hRalListBox, GWLP_WNDPROC, (LONG_PTR)s_origRalListBoxProc);
        s_origRalListBoxProc = nullptr;
    }
    if (s_hRalPopup && ::IsWindow(s_hRalPopup))
    {
        DestroyWindow(s_hRalPopup);
        s_hRalPopup = nullptr;
        s_hRalListBox = nullptr;
    }
    s_hActiveRalEdit = nullptr;
    s_hActiveRalParent = nullptr;
}

bool IsRalPopupVisible()
{
    return s_hRalPopup && IsWindow(s_hRalPopup) && IsWindowVisible(s_hRalPopup);
}

static LRESULT CALLBACK RalListBoxSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_MOUSEMOVE:
    {
        if (!s_bRalTrackingMouse)
        {
            TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0 };
            TrackMouseEvent(&tme);
            s_bRalTrackingMouse = true;
        }
        POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
        RECT rcClient;
        GetClientRect(hWnd, &rcClient);
        int newHover = -1;
        if (PtInRect(&rcClient, pt))
        {
            int item = (int)SendMessage(hWnd, LB_ITEMFROMPOINT, 0, lParam);
            if (!HIWORD(item))
            {
                newHover = LOWORD(item);
            }
        }
        if (newHover != s_ralHoverIdx)
        {
            int oldHover = s_ralHoverIdx;
            s_ralHoverIdx = newHover;
            if (oldHover >= 0)
            {
                RECT rcItem;
                if (SendMessage(hWnd, LB_GETITEMRECT, oldHover, (LPARAM)&rcItem) != LB_ERR)
                    InvalidateRect(hWnd, &rcItem, FALSE);
            }
            if (newHover >= 0)
            {
                RECT rcItem;
                if (SendMessage(hWnd, LB_GETITEMRECT, newHover, (LPARAM)&rcItem) != LB_ERR)
                    InvalidateRect(hWnd, &rcItem, FALSE);
            }
        }
        break;
    }

    case WM_MOUSELEAVE:
    {
        s_bRalTrackingMouse = false;
        if (s_ralHoverIdx >= 0)
        {
            int oldHover = s_ralHoverIdx;
            s_ralHoverIdx = -1;
            RECT rcItem;
            if (SendMessage(hWnd, LB_GETITEMRECT, oldHover, (LPARAM)&rcItem) != LB_ERR)
                InvalidateRect(hWnd, &rcItem, FALSE);
        }
        break;
    }

    case WM_NCLBUTTONDOWN:
        if (wParam == HTVSCROLL || wParam == HTHSCROLL)
        {
            s_bScrollbarClick = true;
        }
        break;

    case WM_NCLBUTTONUP:
    case WM_CAPTURECHANGED:
        s_bScrollbarClick = false;
        break;

    case WM_LBUTTONUP:
        if (s_bScrollbarClick)
        {
            s_bScrollbarClick = false;
            break;
        }
        {
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            RECT rcClient;
            GetClientRect(hWnd, &rcClient);
            if (PtInRect(&rcClient, pt))
            {
                int item = (int)SendMessage(hWnd, LB_ITEMFROMPOINT, 0, lParam);
                if (!HIWORD(item))
                {
                    int idx = LOWORD(item);
                    int count = (int)SendMessage(hWnd, LB_GETCOUNT, 0, 0);
                    if (idx >= 0 && idx < count)
                    {
                        SendMessage(hWnd, LB_SETCURSEL, idx, 0);
                        RalCatalog activeCat = GetActiveRalCatalog();
                        int ralIdx = (int)SendMessage(hWnd, LB_GETITEMDATA, idx, 0);
                        if (ralIdx >= 0 && ralIdx < GetRalCount(activeCat))
                        {
                            ApplyRalSelection(GetRalEntry(activeCat, ralIdx));
                        }
                        HideRalPopup();
                        if (s_hActiveRalEdit && IsWindow(s_hActiveRalEdit))
                        {
                            SetFocus(s_hActiveRalEdit);
                            SendMessage(s_hActiveRalEdit, EM_SETSEL, 0, -1);
                        }
                        return 0;
                    }
                }
            }
        }
        break;
    }
    return CallWindowProc(s_origRalListBoxProc, hWnd, msg, wParam, lParam);
}

static LRESULT CALLBACK RalPopupWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_MEASUREITEM:
    {
        LPMEASUREITEMSTRUCT mis = (LPMEASUREITEMSTRUCT)lParam;
        if (mis && mis->CtlID == IDC_RAL_POPUP_LIST)
        {
            mis->itemHeight = 20;
            return TRUE;
        }
        break;
    }

    case WM_DRAWITEM:
    {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        if (dis && dis->CtlID == IDC_RAL_POPUP_LIST)
        {
            if (dis->itemID == (UINT)-1) return TRUE;
            int ralIdx = (int)dis->itemData;
            RalCatalog activeCat = GetActiveRalCatalog();
            if (ralIdx < 0 || ralIdx >= GetRalCount(activeCat)) return TRUE;

            const RalEntry& e = GetRalEntry(activeCat, ralIdx);

            BOOL bSelected = (dis->itemState & ODS_SELECTED);
            BOOL bHover = ((int)dis->itemID == s_ralHoverIdx);
            COLORREF bgCol = bSelected ? RGB(30, 95, 160) : (bHover ? RGB(58, 68, 78) : RGB(40, 40, 40));

            wchar_t itemText[128];
            if (e.name && e.name[0] && _wcsicmp(e.code, e.name) != 0)
                swprintf_s(itemText, 128, L"%s  %s", GetRalNumberOnly(e.code), e.name);
            else
                swprintf_s(itemText, 128, L"%s", e.code);

            RalRowDrawParams p = {};
            p.rcItem = dis->rcItem;
            p.swatchColor = RGB(e.r, e.g, e.b);
            p.bgColor = bgCol;
            p.selected = (bSelected != FALSE);
            p.code = itemText;
            p.name = nullptr;
            p.hex = nullptr;
            p.hFont = nullptr;
            p.swatchWidth = 18;
            p.codeWidth = 0;
            DrawRalCatalogRow(dis->hDC, p);
            return TRUE;
        }
        break;
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDC_RAL_POPUP_LIST)
        {
            if (HIWORD(wParam) == LBN_SELCHANGE || HIWORD(wParam) == LBN_DBLCLK)
            {
                if (s_bScrollbarClick) return 0;
                int sel = (int)SendMessage(s_hRalListBox, LB_GETCURSEL, 0, 0);
                if (sel != LB_ERR)
                {
                    RalCatalog activeCat = GetActiveRalCatalog();
                    int ralIdx = (int)SendMessage(s_hRalListBox, LB_GETITEMDATA, sel, 0);
                    if (ralIdx >= 0 && ralIdx < GetRalCount(activeCat))
                    {
                        ApplyRalSelection(GetRalEntry(activeCat, ralIdx));
                    }
                    HideRalPopup();
                    if (s_hActiveRalEdit && IsWindow(s_hActiveRalEdit))
                    {
                        SetFocus(s_hActiveRalEdit);
                        SendMessage(s_hActiveRalEdit, EM_SETSEL, 0, -1);
                    }
                }
                return 0;
            }
        }
        break;
    }
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

void ShowRalPopupForWindow(HWND hParent, HWND hRalEdit, COLORREF curColor)
{
    if (!hRalEdit || !IsWindow(hRalEdit)) return;
    s_hActiveRalParent = hParent;
    s_hActiveRalEdit = hRalEdit;

    static bool s_classRegistered = false;
    if (!s_classRegistered)
    {
        WNDCLASSEX wc = { sizeof(WNDCLASSEX) };
        wc.lpfnWndProc = RalPopupWndProc;
        wc.hInstance = hInstance;
        wc.lpszClassName = L"CoolPickerRalPopup";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        RegisterClassEx(&wc);
        s_classRegistered = true;
    }

    if (!s_hRalPopup || !IsWindow(s_hRalPopup))
    {
        s_hRalPopup = CreateWindowEx(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            L"CoolPickerRalPopup", L"",
            WS_POPUP | WS_BORDER,
            0, 0, 100, 100,
            hParent, nullptr, hInstance, nullptr);

        s_hRalListBox = CreateWindowEx(
            0, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
            0, 0, 100, 100,
            s_hRalPopup, (HMENU)IDC_RAL_POPUP_LIST, hInstance, nullptr);
        s_origRalListBoxProc = (WNDPROC)SetWindowLongPtr(s_hRalListBox, GWLP_WNDPROC, (LONG_PTR)RalListBoxSubclassProc);
    }

    SendMessage(s_hRalListBox, WM_SETREDRAW, FALSE, 0);
    SendMessage(s_hRalListBox, LB_RESETCONTENT, 0, 0);

    RalCatalog activeCat = GetActiveRalCatalog();
    for (int i = 0; i < GetRalCount(activeCat); ++i)
    {
        const RalEntry& e = GetRalEntry(activeCat, i);
        int idx = (int)SendMessage(s_hRalListBox, LB_ADDSTRING, 0, (LPARAM)e.code);
        SendMessage(s_hRalListBox, LB_SETITEMDATA, idx, (LPARAM)i);
    }
    SendMessage(s_hRalListBox, WM_SETREDRAW, TRUE, 0);

    int count = (int)SendMessage(s_hRalListBox, LB_GETCOUNT, 0, 0);
    if (count == 0)
    {
        HideRalPopup();
        return;
    }

    float dE = 0.0f;
    int nearest = FindNearestRal(activeCat, GetRValue(curColor), GetGValue(curColor), GetBValue(curColor), &dE);
    int bestSel = 0;
    for (int i = 0; i < count; ++i)
    {
        if ((int)SendMessage(s_hRalListBox, LB_GETITEMDATA, i, 0) == nearest)
        {
            bestSel = i;
            break;
        }
    }
    SendMessage(s_hRalListBox, LB_SETCURSEL, bestSel, 0);
    SendMessage(s_hRalListBox, LB_SETTOPINDEX, (bestSel > 3 ? bestSel - 3 : 0), 0);

    RECT rcEdit;
    GetWindowRect(hRalEdit, &rcEdit);

    int visibleItems = count < 8 ? count : 8;
    int itemHeight = 20;
    int totalH = visibleItems * itemHeight + 4;
    int totalW = 200;

    HMONITOR hMon = MonitorFromWindow(hRalEdit, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfo(hMon, &mi);

    int posX = rcEdit.left;
    int posY = rcEdit.bottom + 2;
    if (posY + totalH > mi.rcWork.bottom)
    {
        posY = rcEdit.top - totalH - 2;
    }

    SetWindowPos(s_hRalPopup, nullptr, posX, posY, totalW, totalH, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    SetWindowPos(s_hRalListBox, nullptr, 0, 0, totalW - 2, totalH - 2, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(s_hRalPopup, nullptr, TRUE);
}

} // namespace UI
} // namespace CoolPicker3

#include "AccordionLayoutController.h"
#include "PickerSettingsStore.h"
#include "Win32UiHelpers.h"
#include "resource.h"

namespace CoolPicker3 {
namespace UI {

static WNDPROC s_origTitleLabelProc = nullptr;
static WNDPROC s_origStaticLabelProc = nullptr;

static LRESULT CALLBACK SectionLabelSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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
        FillRect(hdc, &rc, GetCardBgBrush());
        wchar_t text[64] = { 0 };
        GetWindowTextW(hWnd, text, 64);
        HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
        if (!hFont) hFont = (HFONT)SendMessage(GetParent(hWnd), WM_GETFONT, 0, 0);
        HFONT hOldFont = NULL;
        if (hFont) hOldFont = (HFONT)SelectObject(hdc, hFont);
        SetTextColor(hdc, RGB(215, 215, 215));
        SetBkColor(hdc, RGB(58, 58, 58));
        SetBkMode(hdc, TRANSPARENT);
        DrawTextW(hdc, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (hOldFont) SelectObject(hdc, hOldFont);
        EndPaint(hWnd, &ps);
        return 0;
    }
    default:
        break;
    }
    if (s_origStaticLabelProc)
        return CallWindowProc(s_origStaticLabelProc, hWnd, uMsg, wParam, lParam);
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

static LRESULT CALLBACK TitleLabelSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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
        FillRect(hdc, &rc, GetDlgBgBrush());
        wchar_t text[64] = { 0 };
        GetWindowTextW(hWnd, text, 64);
        HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
        if (!hFont) hFont = (HFONT)SendMessage(GetParent(hWnd), WM_GETFONT, 0, 0);
        if (!hFont) hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HFONT hOldFont = NULL;
        if (hFont) hOldFont = (HFONT)SelectObject(hdc, hFont);
        SetTextColor(hdc, RGB(226, 167, 38)); // 3ds Max gold/orange theme
        SetBkColor(hdc, RGB(68, 68, 68));
        SetBkMode(hdc, TRANSPARENT);
        DrawTextW(hdc, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (hOldFont) SelectObject(hdc, hOldFont);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
    {
        HWND hParent = GetParent(hWnd);
        if (hParent)
        {
            SendMessage(hParent, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(hWnd), STN_CLICKED), (LPARAM)hWnd);
        }
        return 0;
    }
    case WM_SETCURSOR:
        SetCursor(LoadCursor(NULL, IDC_HAND));
        return TRUE;
    default:
        break;
    }
    return CallWindowProc(s_origTitleLabelProc ? s_origTitleLabelProc : DefWindowProc, hWnd, uMsg, wParam, lParam);
}

void AccordionLayoutController::LoadSettings(const PickerSettingsStore& settings)
{
    static const bool s_defaults[4] = { true, true, false, true };
    for (size_t s = 0; s < m_sections.size() && s < 4; ++s)
    {
        m_sections[s].bExpanded = settings.LoadAccordionExpand(m_sections[s].iniKey, s_defaults[s]);
    }
}

void AccordionLayoutController::SaveSettings(const PickerSettingsStore& settings) const
{
    for (size_t s = 0; s < m_sections.size(); ++s)
    {
        settings.SaveAccordionExpand(m_sections[s].iniKey, m_sections[s].bExpanded);
    }
}

void AccordionLayoutController::Init(HWND hDlg, const PickerSettingsStore& settings)
{
    if (!hDlg) return;
    m_sections = {
        { IDC_TITLE_RGB, L"RGB", L"ExpandRGB", true, {0,0,0,0}, {
            { { IDC_LBL_RED, IDC_RED_RAMP, IDC_RED_EDIT, IDC_RED_SPIN } },
            { { IDC_LBL_GREEN, IDC_GREEN_RAMP, IDC_GREEN_EDIT, IDC_GREEN_SPIN } },
            { { IDC_LBL_BLUE, IDC_BLUE_RAMP, IDC_BLUE_EDIT, IDC_BLUE_SPIN } }
        }, {0,0,0,0} },
        { IDC_TITLE_HSV, L"HSV", L"ExpandHSV", true, {0,0,0,0}, {
            { { IDC_LBL_HUE, IDC_HUE_RAMP, IDC_HUE_EDIT, IDC_HUE_SPIN } },
            { { IDC_LBL_SAT, IDC_SAT_RAMP, IDC_SAT_EDIT, IDC_SAT_SPIN } },
            { { IDC_LBL_VAL, IDC_VAL_RAMP, IDC_VAL_EDIT, IDC_VAL_SPIN } }
        }, {0,0,0,0} },
        { IDC_TITLE_CMYK, L"CMYK", L"ExpandCMYK", false, {0,0,0,0}, {
            { { IDC_LBL_CYAN, IDC_CYAN_RAMP, IDC_CYAN_EDIT, IDC_CYAN_SPIN } },
            { { IDC_LBL_MAGENTA, IDC_MAGENTA_RAMP, IDC_MAGENTA_EDIT, IDC_MAGENTA_SPIN } },
            { { IDC_LBL_YELLOW, IDC_YELLOW_RAMP, IDC_YELLOW_EDIT, IDC_YELLOW_SPIN } },
            { { IDC_LBL_BLACK, IDC_BLACK_RAMP, IDC_BLACK_EDIT, IDC_BLACK_SPIN } }
        }, {0,0,0,0} },
        { IDC_TITLE_ADVANCED, L"Advanced", L"ExpandAdvanced", true, {0,0,0,0}, {
            { { IDC_LBL_TEMP, IDC_TEMP_RAMP, IDC_TEMP_EDIT, IDC_TEMP_SPIN } },
            { { IDC_LBL_ALBEDO, IDC_ALBEDO_RAMP, IDC_ALBEDO_EDIT, IDC_ALBEDO_SPIN } },
            { { IDC_LBL_HEX, IDC_HEX_EDIT, IDC_HEX_COPY } },
            { { IDC_LBL_RAL, IDC_RAL_EDIT, IDC_RAL_DROPBTN, IDC_RAL_COPY } }
        }, {0,0,0,0} }
    };

    m_origCtrlPositions.clear();
    for (size_t s = 0; s < m_sections.size(); ++s)
    {
        HWND hTitle = GetDlgItem(hDlg, m_sections[s].titleId);
        if (hTitle)
        {
            RECT rc;
            GetWindowRect(hTitle, &rc);
            MapWindowPoints(NULL, hDlg, (LPPOINT)&rc, 2);
            m_sections[s].origTitleRc = rc;
            WNDPROC oldP = (WNDPROC)SetWindowLongPtr(hTitle, GWLP_WNDPROC, (LONG_PTR)TitleLabelSubclassProc);
            if (oldP && oldP != (WNDPROC)TitleLabelSubclassProc) s_origTitleLabelProc = oldP;
        }
        for (size_t r = 0; r < m_sections[s].rows.size(); ++r)
        {
            const AccordionRowDef& row = m_sections[s].rows[r];
            for (size_t c = 0; c < row.controlIds.size(); ++c)
            {
                int ctlId = row.controlIds[c];
                HWND hCtrl = GetDlgItem(hDlg, ctlId);
                if (hCtrl)
                {
                    RECT rc;
                    GetWindowRect(hCtrl, &rc);
                    MapWindowPoints(NULL, hDlg, (LPPOINT)&rc, 2);
                    m_origCtrlPositions[ctlId] = rc;

                    if (c == 0 && (ctlId < IDC_TITLE_RGB || ctlId > IDC_TITLE_ADVANCED))
                    {
                        WNDPROC oldP = (WNDPROC)SetWindowLongPtr(hCtrl, GWLP_WNDPROC, (LONG_PTR)SectionLabelSubclassProc);
                        if (oldP && oldP != (WNDPROC)SectionLabelSubclassProc) s_origStaticLabelProc = oldP;
                    }
                }
            }
        }
    }

    m_bInitialized = true;
    LoadSettings(settings);
    ApplyLayout(hDlg, true);
}

void AccordionLayoutController::ApplyLayout(HWND hDlg, bool suppressRedraw)
{
    if (!m_bInitialized || !hDlg) return;
    SendMessage(hDlg, WM_SETREDRAW, FALSE, 0);

    int curY = m_sections[0].origTitleRc.top;
    int titleH = m_sections[0].origTitleRc.bottom - m_sections[0].origTitleRc.top;
    int titleW = m_sections[0].origTitleRc.right - m_sections[0].origTitleRc.left;
    int rowH = 15;
    if (!m_sections[0].rows.empty() && !m_sections[0].rows[0].controlIds.empty())
    {
        int id = m_sections[0].rows[0].controlIds[0];
        auto it = m_origCtrlPositions.find(id);
        if (it != m_origCtrlPositions.end())
        {
            rowH = it->second.bottom - it->second.top;
            if (rowH <= 0) rowH = 15;
        }
    }
    int rowStride = rowH + 2;

    HDWP hdwp = BeginDeferWindowPos(60);
    for (size_t s = 0; s < m_sections.size(); ++s)
    {
        HWND hTitle = GetDlgItem(hDlg, m_sections[s].titleId);
        if (hTitle)
        {
            wchar_t titleBuf[64];
            titleBuf[0] = m_sections[s].bExpanded ? (wchar_t)0x25BC : (wchar_t)0x25BA;
            titleBuf[1] = L' ';
            wcscpy_s(&titleBuf[2], 60, m_sections[s].titleText);
            SetWindowTextW(hTitle, titleBuf);
            if (hdwp)
            {
                hdwp = DeferWindowPos(hdwp, hTitle, NULL, m_sections[s].origTitleRc.left, curY,
                    titleW, titleH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            }
            else
            {
                SetWindowPos(hTitle, NULL, m_sections[s].origTitleRc.left, curY,
                    titleW, titleH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            }
        }
        curY += titleH;
        if (m_sections[s].bExpanded)
        {
            curY += 5;
            int cardTop = curY - 3;
            int minCtrlLeft = 99999;
            int maxCtrlRight = -99999;
            for (size_t r = 0; r < m_sections[s].rows.size(); ++r)
            {
                const AccordionRowDef& row = m_sections[s].rows[r];
                for (size_t c = 0; c < row.controlIds.size(); ++c)
                {
                    int ctlId = row.controlIds[c];
                    HWND hCtrl = GetDlgItem(hDlg, ctlId);
                    auto it = m_origCtrlPositions.find(ctlId);
                    if (hCtrl && it != m_origCtrlPositions.end())
                    {
                        const RECT& origRc = it->second;
                        int ctlW = origRc.right - origRc.left;
                        int ctlH = origRc.bottom - origRc.top;
                        if (hdwp)
                        {
                            hdwp = DeferWindowPos(hdwp, hCtrl, NULL, origRc.left, curY, ctlW, ctlH,
                                SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
                        }
                        else
                        {
                            SetWindowPos(hCtrl, NULL, origRc.left, curY, ctlW, ctlH,
                                SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
                        }
                        ShowWindow(hCtrl, SW_SHOW);
                        if (origRc.left < minCtrlLeft) minCtrlLeft = origRc.left;
                        if (origRc.right > maxCtrlRight) maxCtrlRight = origRc.right;
                    }
                }
                curY += rowStride;
            }
            int cardBottom = curY + 1;
            if (minCtrlLeft < maxCtrlRight)
            {
                int cardLeft = m_sections[s].origTitleRc.left;
                if (minCtrlLeft - 4 < cardLeft) cardLeft = minCtrlLeft - 4;
                m_sections[s].cardRc.left = cardLeft - 2;
                m_sections[s].cardRc.right = maxCtrlRight + 4;
                m_sections[s].cardRc.top = cardTop;
                m_sections[s].cardRc.bottom = cardBottom;
            }
            curY += 8;
        }
        else
        {
            m_sections[s].cardRc = { 0, 0, 0, 0 };
            for (size_t r = 0; r < m_sections[s].rows.size(); ++r)
            {
                const AccordionRowDef& row = m_sections[s].rows[r];
                for (size_t c = 0; c < row.controlIds.size(); ++c)
                {
                    HWND hCtrl = GetDlgItem(hDlg, row.controlIds[c]);
                    if (hCtrl) ShowWindow(hCtrl, SW_HIDE);
                }
            }
            curY += 4;
        }
    }
    if (hdwp) EndDeferWindowPos(hdwp);
    SendMessage(hDlg, WM_SETREDRAW, TRUE, 0);
    if (!suppressRedraw && ::IsWindowVisible(hDlg))
    {
        RedrawWindow(hDlg, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
}

void AccordionLayoutController::DrawCards(HDC hdc) const
{
    if (!m_bInitialized) return;
    HBRUSH hCardBrush = GetCardBgBrush(); // Cached solid brush RGB(58, 58, 58)
    HPEN hCardPen = CreatePen(PS_SOLID, 1, RGB(70, 70, 70));
    HBRUSH hOldB = (HBRUSH)SelectObject(hdc, hCardBrush);
    HPEN hOldP = (HPEN)SelectObject(hdc, hCardPen);
    for (size_t s = 0; s < m_sections.size(); ++s)
    {
        if (!m_sections[s].bExpanded) continue;
        const RECT& rcCard = m_sections[s].cardRc;
        if (rcCard.right > rcCard.left && rcCard.bottom > rcCard.top)
        {
            RoundRect(hdc, rcCard.left, rcCard.top, rcCard.right, rcCard.bottom, 6, 6);
        }
    }
    SelectObject(hdc, hOldP);
    SelectObject(hdc, hOldB);
    DeleteObject(hCardPen);
}

bool AccordionLayoutController::ToggleSection(HWND hDlg, int titleId, const PickerSettingsStore& settings)
{
    for (size_t s = 0; s < m_sections.size(); ++s)
    {
        if (m_sections[s].titleId == titleId)
        {
            m_sections[s].bExpanded = !m_sections[s].bExpanded;
            SaveSettings(settings);
            ApplyLayout(hDlg, false);
            return m_sections[s].bExpanded;
        }
    }
    return false;
}

void AccordionLayoutController::Unsubclass(HWND hDlg)
{
    if (!m_bInitialized || !hDlg || !::IsWindow(hDlg)) return;

    for (size_t s = 0; s < m_sections.size(); ++s)
    {
        if (s_origTitleLabelProc)
        {
            HWND hTitle = GetDlgItem(hDlg, m_sections[s].titleId);
            if (hTitle && ::IsWindow(hTitle))
            {
                SetWindowLongPtr(hTitle, GWLP_WNDPROC, (LONG_PTR)s_origTitleLabelProc);
            }
        }
        if (s_origStaticLabelProc)
        {
            for (size_t r = 0; r < m_sections[s].rows.size(); ++r)
            {
                const AccordionRowDef& row = m_sections[s].rows[r];
                for (size_t c = 0; c < row.controlIds.size(); ++c)
                {
                    int ctlId = row.controlIds[c];
                    if (c == 0 && (ctlId < IDC_TITLE_RGB || ctlId > IDC_TITLE_ADVANCED))
                    {
                        HWND hCtrl = GetDlgItem(hDlg, ctlId);
                        if (hCtrl && ::IsWindow(hCtrl))
                        {
                            SetWindowLongPtr(hCtrl, GWLP_WNDPROC, (LONG_PTR)s_origStaticLabelProc);
                        }
                    }
                }
            }
        }
    }
    s_origTitleLabelProc = nullptr;
    s_origStaticLabelProc = nullptr;
}

void AccordionLayoutController::Reset()
{
    m_sections.clear();
    m_origCtrlPositions.clear();
    m_bInitialized = false;
}

} // namespace UI
} // namespace CoolPicker3

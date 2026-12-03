#include "HistoryPalettePanel.h"
#include "PickerSettingsStore.h"
#include "resource.h"
#include <commctrl.h>
#include <cstdio>

namespace CoolPicker3 {
namespace UI {

static const COLORREF s_defaultHistory[HistoryPalettePanel::MAX_HISTORY] = {
    RGB(255, 255, 255),
    RGB(204, 204, 204),
    RGB(153, 153, 153),
    RGB(102, 102, 102),
    RGB(51, 51, 51),
    RGB(0, 0, 0),
    RGB(230, 40, 40),
    RGB(240, 140, 20),
    RGB(240, 210, 30),
    RGB(40, 180, 70),
    RGB(30, 130, 230),
    RGB(150, 50, 210)
};

HistoryPalettePanel::HistoryPalettePanel()
{
    for (int i = 0; i < MAX_HISTORY; ++i)
    {
        m_history[i] = s_defaultHistory[i];
    }
}

void HistoryPalettePanel::Save(const PickerSettingsStore& settings) const
{
    settings.SaveHistory(m_history, MAX_HISTORY);
}

void HistoryPalettePanel::Init(HWND hDlg, HINSTANCE hInst, const PickerSettingsStore& settings)
{
    settings.LoadHistory(m_history, MAX_HISTORY, s_defaultHistory);
    if (!hDlg || !::IsWindow(hDlg)) return;
    if (!m_hTip || !::IsWindow(m_hTip))
    {
        m_hTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
            WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
            hDlg, NULL, hInst, NULL);
        if (m_hTip)
        {
            SendMessageW(m_hTip, TTM_SETMAXTIPWIDTH, 0, 320);
        }
    }
    UpdateTooltips(hDlg);
}

void HistoryPalettePanel::AddColor(HWND hDlg, COLORREF col, const PickerSettingsStore& settings)
{
    if (m_history[0] == col) return;
    int existingIdx = -1;
    for (int i = 0; i < MAX_HISTORY; ++i)
    {
        if (m_history[i] == col)
        {
            existingIdx = i;
            break;
        }
    }
    int limit = (existingIdx != -1) ? existingIdx : (MAX_HISTORY - 1);
    for (int i = limit; i > 0; --i)
    {
        m_history[i] = m_history[i - 1];
    }
    m_history[0] = col;
    Save(settings);
    UpdateTooltips(hDlg);
    if (hDlg && ::IsWindow(hDlg))
    {
        for (int i = 0; i < MAX_HISTORY; ++i)
        {
            HWND hBtn = GetDlgItem(hDlg, IDC_HIST_SWATCH1 + i);
            if (hBtn) InvalidateRect(hBtn, NULL, TRUE);
        }
    }
}

void HistoryPalettePanel::SetSlotColor(HWND hDlg, int idx, COLORREF col, const PickerSettingsStore& settings)
{
    if (idx < 0 || idx >= MAX_HISTORY) return;
    m_history[idx] = col;
    Save(settings);
    UpdateTooltips(hDlg);
    if (hDlg && ::IsWindow(hDlg))
    {
        HWND hTarget = GetDlgItem(hDlg, IDC_HIST_SWATCH1 + idx);
        if (hTarget) InvalidateRect(hTarget, NULL, TRUE);
    }
}

void HistoryPalettePanel::UpdateTooltips(HWND hDlg)
{
    if (!hDlg || !m_hTip || !::IsWindow(m_hTip)) return;

    auto setTip = [&](HWND hTarget, const wchar_t* text) {
        if (!hTarget) return;
        TOOLINFOW ti = { 0 };
        ti.cbSize = sizeof(TOOLINFOW);
        ti.uFlags = TTF_SUBCLASS | TTF_IDISHWND;
        ti.hwnd = hDlg;
        ti.uId = (UINT_PTR)hTarget;
        ti.lpszText = const_cast<LPWSTR>(text);
        SendMessageW(m_hTip, TTM_DELTOOLW, 0, (LPARAM)&ti);
        SendMessageW(m_hTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    };

    for (int i = 0; i < MAX_HISTORY; ++i)
    {
        HWND hBtn = GetDlgItem(hDlg, IDC_HIST_SWATCH1 + i);
        if (!hBtn) continue;
        COLORREF c = m_history[i];
        wchar_t tipText[128];
        swprintf_s(tipText, 128, L"#%02X%02X%02X  (%d, %d, %d)\nLMB: Select color\nRMB: Save current color",
            GetRValue(c), GetGValue(c), GetBValue(c),
            GetRValue(c), GetGValue(c), GetBValue(c));
        setTip(hBtn, tipText);
    }
    setTip(GetDlgItem(hDlg, IDC_ORIGINAL_SWATCH),
        L"Original base color\nLMB: Click to restore\nRMB: Set current color as base");
    setTip(GetDlgItem(hDlg, IDC_CURRENT_SWATCH),
        L"Current active color");
    setTip(GetDlgItem(hDlg, IDC_MIX_RAMP),
        L"Color Transition Gradient\nDrag slider to mix between Original and Current color");
}

COLORREF HistoryPalettePanel::GetColor(int idx) const
{
    return (idx >= 0 && idx < MAX_HISTORY) ? m_history[idx] : RGB(128, 128, 128);
}

bool HistoryPalettePanel::DrawSwatch(const DRAWITEMSTRUCT* dis) const
{
    if (!dis || dis->CtlID < IDC_HIST_SWATCH1 || dis->CtlID > IDC_HIST_SWATCH12) return false;
    COLORREF c = GetColor((int)(dis->CtlID - IDC_HIST_SWATCH1));
    HBRUSH hBrush = CreateSolidBrush(c);
    FillRect(dis->hDC, &dis->rcItem, hBrush);
    DeleteObject(hBrush);
    COLORREF borderCol = (dis->itemState & ODS_SELECTED) ? RGB(200, 200, 200) : RGB(50, 50, 50);
    HBRUSH hBorderBrush = CreateSolidBrush(borderCol);
    FrameRect(dis->hDC, &dis->rcItem, hBorderBrush);
    DeleteObject(hBorderBrush);
    return true;
}

void HistoryPalettePanel::Destroy()
{
    if (m_hTip && ::IsWindow(m_hTip))
    {
        DestroyWindow(m_hTip);
        m_hTip = nullptr;
    }
}

} // namespace UI
} // namespace CoolPicker3

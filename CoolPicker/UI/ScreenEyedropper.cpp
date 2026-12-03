#include "ScreenEyedropper.h"
#include "PickerSettingsStore.h"
#include "Win32UiHelpers.h"
#include "Common/DebugLog.h"
#include "Data/PipetteIcon.h"
#include "resource.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace CoolPicker3 {
namespace UI {

static WNDPROC s_origPickBtnProc = nullptr;

static LRESULT CALLBACK PickButtonSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_LBUTTONDOWN)
    {
        HWND hDlg = GetParent(hWnd);
        if (hDlg)
        {
            PostMessage(hDlg, WM_COMMAND, MAKEWPARAM(IDC_PICK_BUTTON, BN_CLICKED), (LPARAM)hWnd);
        }
        return 0;
    }
    if (s_origPickBtnProc)
        return CallWindowProc(s_origPickBtnProc, hWnd, msg, wParam, lParam);
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

static HCURSOR CreateEyedropperCursor(int sampleSize)
{
    const int w = 32, h = 32;
    const int cx = 16, cy = 16;
    uint32_t pixels[32 * 32] = { 0 };
    DrawCrosshairBoxPixels(pixels, w, h, cx, cy, sampleSize);
    return CreateArgbCursor(w, h, cx, cy, pixels);
}

void ScreenEyedropper::SubclassButton(HWND hDlg)
{
    HWND hPickBtn = GetDlgItem(hDlg, IDC_PICK_BUTTON);
    if (hPickBtn)
    {
        WNDPROC oldP = (WNDPROC)SetWindowLongPtr(hPickBtn, GWLP_WNDPROC, (LONG_PTR)PickButtonSubclassProc);
        if (oldP && oldP != (WNDPROC)PickButtonSubclassProc) s_origPickBtnProc = oldP;
    }
}

void ScreenEyedropper::UnhookButton(HWND hDlg)
{
    if (s_origPickBtnProc && hDlg)
    {
        HWND hPick = GetDlgItem(hDlg, IDC_PICK_BUTTON);
        if (hPick) SetWindowLongPtr(hPick, GWLP_WNDPROC, (LONG_PTR)s_origPickBtnProc);
        s_origPickBtnProc = nullptr;
    }
}

void ScreenEyedropper::InitSampleCombo(HWND hDlg, const PickerSettingsStore& settings)
{
    HWND hCombo = GetDlgItem(hDlg, IDC_PICK_SAMPLE_COMBO);
    if (!hCombo) return;
    SendMessage(hCombo, WM_SETREDRAW, FALSE, 0);
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"Point Sample");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"3 by 3 Average");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"5 by 5 Average");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"11 by 11 Average");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"31 by 31 Average");

    m_pickSampleIndex = settings.LoadPickSampleIndex();
    static const int s_sizes[5] = { 1, 3, 5, 11, 31 };
    m_pickSampleSize = s_sizes[m_pickSampleIndex];
    SendMessage(hCombo, CB_SETCURSEL, m_pickSampleIndex, 0);
    SendMessage(hCombo, WM_SETREDRAW, TRUE, 0);
}

int ScreenEyedropper::OnSampleComboChanged(HWND hDlg, const PickerSettingsStore& settings)
{
    HWND hCombo = GetDlgItem(hDlg, IDC_PICK_SAMPLE_COMBO);
    if (!hCombo) return m_pickSampleSize;
    int sel = (int)SendMessage(hCombo, CB_GETCURSEL, 0, 0);
    if (sel >= 0 && sel <= 4)
    {
        m_pickSampleIndex = sel;
        static const int s_sizes[5] = { 1, 3, 5, 11, 31 };
        m_pickSampleSize = s_sizes[sel];
        settings.SavePickSampleIndex(m_pickSampleIndex);
        if (m_isPickingScreen)
        {
            UpdateCursor();
        }
    }
    return m_pickSampleSize;
}

void ScreenEyedropper::UpdateCursor()
{
    FreeCursor();
    m_hPickCursor = CreateEyedropperCursor(m_pickSampleSize);
    if (m_isPickingScreen && m_hPickCursor)
    {
        SetCursor(m_hPickCursor);
    }
}

void ScreenEyedropper::FreeCursor()
{
    if (m_hPickCursor)
    {
        DestroyIcon(m_hPickCursor);
        m_hPickCursor = nullptr;
    }
}

COLORREF ScreenEyedropper::SampleScreen(int screenX, int screenY, int sampleSize)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return RGB(128, 128, 128);
    int r = 128, g = 128, b = 128;
    if (sampleSize <= 1)
    {
        COLORREF clr = GetPixel(hdc, screenX, screenY);
        if (clr != CLR_INVALID)
        {
            r = GetRValue(clr);
            g = GetGValue(clr);
            b = GetBValue(clr);
        }
    }
    else
    {
        int half = sampleSize / 2;
        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP hbm = CreateCompatibleBitmap(hdc, sampleSize, sampleSize);
        if (memDC && hbm)
        {
            HBITMAP oldBm = (HBITMAP)SelectObject(memDC, hbm);
            BitBlt(memDC, 0, 0, sampleSize, sampleSize, hdc, screenX - half, screenY - half, SRCCOPY);
            SelectObject(memDC, oldBm); // Unselect before GetDIBits

            BITMAPINFO bmi = { 0 };
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = sampleSize;
            bmi.bmiHeader.biHeight = -sampleSize;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;

            std::vector<uint32_t> px((size_t)sampleSize * (size_t)sampleSize, 0);
            if (GetDIBits(hdc, hbm, 0, (UINT)sampleSize, px.data(), &bmi, DIB_RGB_COLORS) > 0)
            {
                unsigned long long sumR = 0, sumG = 0, sumB = 0;
                for (uint32_t c : px)
                {
                    sumR += (c >> 16) & 0xFF;
                    sumG += (c >> 8) & 0xFF;
                    sumB += c & 0xFF;
                }
                int count = (int)px.size();
                if (count > 0)
                {
                    r = (int)(sumR / count);
                    g = (int)(sumG / count);
                    b = (int)(sumB / count);
                }
            }
        }
        if (hbm) DeleteObject(hbm);
        if (memDC) DeleteDC(memDC);
    }
    ReleaseDC(NULL, hdc);
    return RGB(r, g, b);
}

void ScreenEyedropper::Start(HWND hDlg, COLORREF currentColor)
{
    LogPicker(L"[Eyedropper] Start: hDlg=%p isPicking=%d", hDlg, m_isPickingScreen ? 1 : 0);
    if (m_isPickingScreen) return;
    m_isPickingScreen = true;
    m_prePickColor = currentColor;
    m_liveSampledColor = currentColor;
    SetCapture(hDlg);
    SetTimer(hDlg, kTimerId, 15, NULL);
    UpdateCursor();
    m_hOldCursor = m_hPickCursor ? SetCursor(m_hPickCursor) : SetCursor(LoadCursor(NULL, IDC_CROSS));
    HWND hPickBtn = GetDlgItem(hDlg, IDC_PICK_BUTTON);
    if (hPickBtn) InvalidateRect(hPickBtn, NULL, TRUE);
    GetCursorPos(&m_pickStartPos);
    m_pickHasDragged = false;
    m_liveSampledColor = SampleScreen(m_pickStartPos.x, m_pickStartPos.y, m_pickSampleSize);
    HWND hCurSw = GetDlgItem(hDlg, IDC_CURRENT_SWATCH);
    if (hCurSw) { InvalidateRect(hCurSw, nullptr, FALSE); UpdateWindow(hCurSw); }
}

bool ScreenEyedropper::Stop(HWND hDlg, bool applyColor, COLORREF* outPickedColor)
{
    LogPicker(L"[Eyedropper] Stop: hDlg=%p isPicking=%d apply=%d", hDlg, m_isPickingScreen ? 1 : 0, applyColor ? 1 : 0);
    if (!m_isPickingScreen) return false;
    KillTimer(hDlg, kTimerId);
    ReleaseCapture();
    m_isPickingScreen = false;
    m_pickHasDragged = false;
    if (m_hOldCursor)
    {
        SetCursor(m_hOldCursor);
        m_hOldCursor = nullptr;
    }
    FreeCursor();
    if (applyColor)
    {
        if (outPickedColor) *outPickedColor = m_liveSampledColor;
    }
    else
    {
        HWND hCurSw = GetDlgItem(hDlg, IDC_CURRENT_SWATCH);
        if (hCurSw) { InvalidateRect(hCurSw, nullptr, FALSE); UpdateWindow(hCurSw); }
    }
    HWND hPickBtn = GetDlgItem(hDlg, IDC_PICK_BUTTON);
    if (hPickBtn) InvalidateRect(hPickBtn, NULL, TRUE);
    return applyColor;
}

void ScreenEyedropper::UpdateLiveSampleAtCursor(HWND hDlg)
{
    POINT pt;
    GetCursorPos(&pt);
    COLORREF sampled = SampleScreen(pt.x, pt.y, m_pickSampleSize);
    if (sampled != m_liveSampledColor)
    {
        m_liveSampledColor = sampled;
        HWND hCurSw = GetDlgItem(hDlg, IDC_CURRENT_SWATCH);
        if (hCurSw) { InvalidateRect(hCurSw, nullptr, FALSE); UpdateWindow(hCurSw); }
    }
}

void ScreenEyedropper::OnTimer(HWND hDlg)
{
    if (!m_isPickingScreen) return;
    UpdateLiveSampleAtCursor(hDlg);
}

void ScreenEyedropper::OnMouseMove(HWND hDlg)
{
    if (!m_isPickingScreen) return;
    POINT pt;
    GetCursorPos(&pt);
    if (abs(pt.x - m_pickStartPos.x) > 4 || abs(pt.y - m_pickStartPos.y) > 4)
    {
        m_pickHasDragged = true;
    }
    UpdateLiveSampleAtCursor(hDlg);
}

bool ScreenEyedropper::HandleSetCursor() const
{
    if (m_isPickingScreen && m_hPickCursor)
    {
        SetCursor(m_hPickCursor);
        return true;
    }
    return false;
}

void ScreenEyedropper::DrawButton(LPDRAWITEMSTRUCT dis) const
{
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    BOOL bPressed = (dis->itemState & ODS_SELECTED) || m_isPickingScreen;

    COLORREF bgCol = bPressed ? RGB(45, 45, 45) : RGB(68, 68, 68);
    HBRUSH hBgBrush = CreateSolidBrush(bgCol);
    FillRect(hdc, &rc, hBgBrush);
    DeleteObject(hBgBrush);

    COLORREF borderCol = m_isPickingScreen ? RGB(226, 167, 38) : (bPressed ? RGB(35, 35, 35) : RGB(90, 90, 90));
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, borderCol);
    HPEN hOldPen = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, hOldBrush);
    SelectObject(hdc, hOldPen);
    DeleteObject(hBorderPen);

    BITMAPINFO bmi = { 0 };
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = 32;
    bmi.bmiHeader.biHeight = -32;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    HDC memDC = CreateCompatibleDC(hdc);
    void* pBits = NULL;
    HBITMAP hBmp = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
    if (hBmp && pBits)
    {
        memcpy(pBits, s_pipette32, sizeof(s_pipette32));
        HBITMAP hOldBmp = (HBITMAP)SelectObject(memDC, hBmp);
        int btnW = rc.right - rc.left;
        int btnH = rc.bottom - rc.top;
        int iconSz = btnH - 4;
        if (iconSz > btnW - 6) iconSz = btnW - 6;
        if (iconSz < 8) iconSz = 8;
        int dstX = rc.left + (btnW - iconSz) / 2 + (bPressed ? 1 : 0);
        int dstY = rc.top + (btnH - iconSz) / 2 + (bPressed ? 1 : 0);
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        SetStretchBltMode(hdc, HALFTONE);
        AlphaBlend(hdc, dstX, dstY, iconSz, iconSz, memDC, 0, 0, 32, 32, bf);
        SelectObject(memDC, hOldBmp);
        DeleteObject(hBmp);
    }
    DeleteDC(memDC);
}

} // namespace UI
} // namespace CoolPicker3

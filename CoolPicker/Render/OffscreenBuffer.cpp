#include "OffscreenBuffer.h"
#include <algorithm>

namespace CoolPicker3 {
namespace Render {

void OffscreenBuffer::Cleanup()
{
    if (m_hdc)
    {
        if (m_hOldBitmap)
        {
            SelectObject(m_hdc, m_hOldBitmap);
            m_hOldBitmap = nullptr;
        }
        DeleteDC(m_hdc);
        m_hdc = nullptr;
    }
    if (m_hBitmap)
    {
        DeleteObject(m_hBitmap);
        m_hBitmap = nullptr;
    }
    m_pixels = nullptr;
    m_width = 0;
    m_height = 0;
}

bool OffscreenBuffer::Resize(int width, int height)
{
    if (width <= 0 || height <= 0) return false;
    if (m_hdc && m_hBitmap && m_width == width && m_height == height)
    {
        return true; // Already correct size
    }

    Cleanup();

    HDC screenDC = ::GetDC(nullptr);
    if (!screenDC) return false;

    m_hdc = CreateCompatibleDC(screenDC);
    ::ReleaseDC(nullptr, screenDC);

    if (!m_hdc) return false;

    BITMAPINFO bmi = { 0 };
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height; // Top-down DIB: row 0 is at the top
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    m_hBitmap = CreateDIBSection(m_hdc, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    if (!m_hBitmap || !pBits)
    {
        Cleanup();
        return false;
    }

    m_hOldBitmap = (HBITMAP)SelectObject(m_hdc, m_hBitmap);
    m_pixels = (uint32_t*)pBits;
    m_width = width;
    m_height = height;

    return true;
}

void OffscreenBuffer::BlitTo(HDC destDC, int x, int y) const
{
    if (!destDC || !m_hdc || m_width <= 0 || m_height <= 0) return;
    BitBlt(destDC, x, y, m_width, m_height, m_hdc, 0, 0, SRCCOPY);
}

void OffscreenBuffer::BlitTo(HDC destDC, int destX, int destY, int w, int h, int srcX, int srcY) const
{
    if (!destDC || !m_hdc) return;
    BitBlt(destDC, destX, destY, w, h, m_hdc, srcX, srcY, SRCCOPY);
}

void OffscreenBuffer::Clear(COLORREF col)
{
    if (m_pixels && m_width > 0 && m_height > 0)
    {
        uint32_t val = ((uint32_t)GetRValue(col) << 16) | ((uint32_t)GetGValue(col) << 8) | (uint32_t)GetBValue(col);
        std::fill_n(m_pixels, static_cast<size_t>(m_width) * static_cast<size_t>(m_height), val);
        return;
    }
    if (!m_hdc || m_width <= 0 || m_height <= 0) return;
    RECT rc = { 0, 0, m_width, m_height };
    HBRUSH hBrush = CreateSolidBrush(col);
    FillRect(m_hdc, &rc, hBrush);
    DeleteObject(hBrush);
}

} // namespace Render
} // namespace CoolPicker3

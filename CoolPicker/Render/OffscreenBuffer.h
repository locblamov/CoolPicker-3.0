#pragma once
#ifndef COOLPICKER_OFFSCREEN_BUFFER_H
#define COOLPICKER_OFFSCREEN_BUFFER_H

#include <windows.h>
#include <cstdint>

namespace CoolPicker3 {
namespace Render {

class OffscreenBuffer {
private:
    HDC m_hdc = nullptr;
    HBITMAP m_hBitmap = nullptr;
    HBITMAP m_hOldBitmap = nullptr;
    uint32_t* m_pixels = nullptr;
    int m_width = 0;
    int m_height = 0;

    void Cleanup();

public:
    OffscreenBuffer() = default;
    ~OffscreenBuffer() { Cleanup(); }

    // Non-copyable
    OffscreenBuffer(const OffscreenBuffer&) = delete;
    OffscreenBuffer& operator=(const OffscreenBuffer&) = delete;

    // Resizes buffer if needed. Returns true if buffer is ready.
    bool Resize(int width, int height);

    HDC GetDC() const { return m_hdc; }
    uint32_t* GetPixels() const { return m_pixels; }
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }

    // Direct pixel set (0x00RRGGBB)
    inline void SetPixelFast(int x, int y, uint32_t rgb)
    {
        if (x >= 0 && x < m_width && y >= 0 && y < m_height && m_pixels)
        {
            // Note: Windows DIB top-down vs bottom-up. We use top-down (negative height)
            m_pixels[y * m_width + x] = rgb;
        }
    }

    // Single atomic Blt to physical screen DC
    void BlitTo(HDC destDC, int x = 0, int y = 0) const;
    void BlitTo(HDC destDC, int destX, int destY, int w, int h, int srcX = 0, int srcY = 0) const;

    // Clear buffer with solid color
    void Clear(COLORREF col);
};

} // namespace Render
} // namespace CoolPicker3

#endif // COOLPICKER_OFFSCREEN_BUFFER_H

#include "VectorPrimitives.h"
#include "OffscreenBuffer.h"
#include <cmath>

namespace CoolPicker3 {
namespace Render {

void DrawAAMarker(OffscreenBuffer& buf, float cx, float cy, float radius)
{
    uint32_t* pixels = buf.GetPixels();
    int w = buf.GetWidth();
    int h = buf.GetHeight();
    if (!pixels || w <= 0 || h <= 0) return;

    // Vector marker: radius + white core (0.65px) + dark contrast outline (1.0px) + 1.5px AA padding
    int rBox = (int)(radius + 3.5f);
    int xMin = (int)(cx - rBox);
    int xMax = (int)(cx + rBox + 1.0f);
    int yMin = (int)(cy - rBox);
    int yMax = (int)(cy + rBox + 1.0f);

    if (xMin < 0) xMin = 0;
    if (xMax >= w) xMax = w - 1;
    if (yMin < 0) yMin = 0;
    if (yMax >= h) yMax = h - 1;

    // 4x4 subpixel grid (16 samples per pixel) for studio-grade vector smoothness
    const float offsets[4] = { -0.375f, -0.125f, 0.125f, 0.375f };
    const float rWhite = 0.65f; // half-width of white ring core (total width ~1.3px)
    const float rDark = 1.65f;  // outer edge of dark contrast ring (total width ~1.0px)

    for (int y = yMin; y <= yMax; ++y)
    {
        for (int x = xMin; x <= xMax; ++x)
        {
            int countWhite = 0;
            int countDark = 0;

            for (int sy = 0; sy < 4; ++sy)
            {
                float py = (float)y + offsets[sy] - cy;
                for (int sx = 0; sx < 4; ++sx)
                {
                    float px = (float)x + offsets[sx] - cx;
                    float dist = sqrtf(px * px + py * py);
                    float diff = fabsf(dist - radius);

                    if (diff <= rWhite)
                    {
                        countWhite++;
                    }
                    else if (diff <= rDark)
                    {
                        countDark++;
                    }
                }
            }

            if (countWhite == 0 && countDark == 0) continue;

            float covW = (float)countWhite / 16.0f;
            float covD = (float)countDark / 16.0f;

            uint32_t bg = pixels[y * w + x];
            float bgR = (float)((bg >> 16) & 0xFF);
            float bgG = (float)((bg >> 8) & 0xFF);
            float bgB = (float)(bg & 0xFF);

            float bgWeight = 1.0f - covW - covD * 0.85f;
            if (bgWeight < 0.0f) bgWeight = 0.0f;

            float outR = bgR * bgWeight + 255.0f * covW;
            float outG = bgG * bgWeight + 255.0f * covW;
            float outB = bgB * bgWeight + 255.0f * covW;

            int ir = (int)(outR + 0.5f); if (ir > 255) ir = 255;
            int ig = (int)(outG + 0.5f); if (ig > 255) ig = 255;
            int ib = (int)(outB + 0.5f); if (ib > 255) ib = 255;

            pixels[y * w + x] = (ir << 16) | (ig << 8) | ib;
        }
    }
}

void DrawCircleMarker(HDC hdc, int cx, int cy, int radius)
{
    if (!hdc) return;

    // 1. Outer black ring (radius + 1)
    HPEN hBlackPen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
    HPEN hOldPen = (HPEN)SelectObject(hdc, hBlackPen);
    HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    int rOut = radius + 1;
    Ellipse(hdc, cx - rOut, cy - rOut, cx + rOut + 1, cy + rOut + 1);

    // 2. Middle white ring (radius)
    HPEN hWhitePen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    SelectObject(hdc, hWhitePen);
    Ellipse(hdc, cx - radius, cy - radius, cx + radius + 1, cy + radius + 1);

    // 3. Inner black ring (radius - 1)
    SelectObject(hdc, hBlackPen);
    int rIn = radius - 1;
    if (rIn > 0)
    {
        Ellipse(hdc, cx - rIn, cy - rIn, cx + rIn + 1, cy + rIn + 1);
    }

    SelectObject(hdc, hOldBrush);
    SelectObject(hdc, hOldPen);
    DeleteObject(hWhitePen);
    DeleteObject(hBlackPen);
}

void DrawBorder(HDC hdc, int x, int y, int w, int h, COLORREF color)
{
    if (!hdc || w <= 0 || h <= 0) return;
    HPEN hPen = CreatePen(PS_SOLID, 1, color);
    HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
    HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    Rectangle(hdc, x, y, x + w, y + h);

    SelectObject(hdc, hOldBrush);
    SelectObject(hdc, hOldPen);
    DeleteObject(hPen);
}

} // namespace Render
} // namespace CoolPicker3

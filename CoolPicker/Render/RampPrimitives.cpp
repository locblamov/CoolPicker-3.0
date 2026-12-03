#include "RampPrimitives.h"
#include "Math/ColorTempMath.h"
#include <vector>

namespace CoolPicker3 {
namespace Render {

void FillRampPixelsDC(HDC hDC, const RECT& rect, const std::vector<DWORD>& pixels)
{
	if (!hDC) return;
	int w = rect.right - rect.left;
	int h = rect.bottom - rect.top;
	if (w <= 0 || h <= 0 || pixels.empty()) return;

	BITMAPINFO bmi = { 0 };
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = (LONG)pixels.size();
	bmi.bmiHeader.biHeight = 1;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	SetStretchBltMode(hDC, COLORONCOLOR);
	StretchDIBits(hDC, rect.left, rect.top, w, h, 0, 0, (int)pixels.size(), 1, pixels.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
}

void FillGradientDC(HDC hDC, const RECT& rect, COLORREF c1, COLORREF c2, COLORREF c3)
{
	if (!hDC) return;

	TRIVERTEX trivert[4];
	GRADIENT_RECT gRect[2];

	trivert[0].Alpha = 0x0000;
	trivert[0].Blue = GetBValue(c1) << 8;
	trivert[0].Green = GetGValue(c1) << 8;
	trivert[0].Red = GetRValue(c1) << 8;
	trivert[0].x = rect.left;
	trivert[0].y = rect.top;

	trivert[1].Alpha = 0x0000;
	trivert[1].Blue = GetBValue(c3) << 8;
	trivert[1].Green = GetGValue(c3) << 8;
	trivert[1].Red = GetRValue(c3) << 8;
	trivert[1].x = rect.left + (rect.right - rect.left) / 2;
	trivert[1].y = rect.bottom;

	trivert[2].Alpha = 0x0000;
	trivert[2].Blue = GetBValue(c3) << 8;
	trivert[2].Green = GetGValue(c3) << 8;
	trivert[2].Red = GetRValue(c3) << 8;
	trivert[2].x = rect.left + (rect.right - rect.left) / 2;
	trivert[2].y = rect.top;

	trivert[3].Alpha = 0x0000;
	trivert[3].Blue = GetBValue(c2) << 8;
	trivert[3].Green = GetGValue(c2) << 8;
	trivert[3].Red = GetRValue(c2) << 8;
	trivert[3].x = rect.right;
	trivert[3].y = rect.bottom;

	gRect[0].UpperLeft = 0;
	gRect[0].LowerRight = 1;
	gRect[1].UpperLeft = 2;
	gRect[1].LowerRight = 3;

	GradientFill(hDC, trivert, 4, gRect, 2, GRADIENT_FILL_RECT_H);
}

void FillTempRampDC(HDC hDC, const RECT& rect)
{
	if (!hDC) return;
	int w = rect.right - rect.left;
	int h = rect.bottom - rect.top;
	if (w <= 0 || h <= 0) return;

	BITMAPINFO bmi = { 0 };
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = w;
	bmi.bmiHeader.biHeight = 1;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	static std::vector<DWORD> cachedTempPixels;
	static int cachedW = 0;
	if (cachedW != w || cachedTempPixels.size() != (size_t)w)
	{
		cachedTempPixels.resize(w);
		cachedW = w;
		for (int x = 0; x < w; ++x)
		{
			float t = (w > 1) ? (float)x / (float)(w - 1) : 0.0f;
			float kelvin = 1700.0f + t * 13300.0f;
			int r = 0, g = 0, b = 0;
			CoolPicker3::Math::KelvinToRgb(kelvin, r, g, b);
			cachedTempPixels[x] = RGB(b, g, r); // DIB 32-bit: B, G, R, 0
		}
	}

	SetStretchBltMode(hDC, COLORONCOLOR);
	StretchDIBits(hDC, rect.left, rect.top, w, h, 0, 0, w, 1, cachedTempPixels.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
}

void DrawRampThumb(HDC hDC, int cx, int bottom, int top)
{
	int h = 9;
	int halfW = 4;
	int yBase = bottom - 1;
	int yApex = yBase - h;
	if (yApex < top) yApex = top;
	int yShoulder = yApex + 4;

	POINT pts[5] = {
		{ cx, yApex },
		{ cx + halfW, yShoulder },
		{ cx + halfW, yBase },
		{ cx - halfW, yBase },
		{ cx - halfW, yShoulder }
	};

	HPEN hDarkPen = CreatePen(PS_SOLID, 1, RGB(45, 45, 45));
	HPEN hOldPen = (HPEN)SelectObject(hDC, hDarkPen);
	HBRUSH hOldBrush = (HBRUSH)SelectObject(hDC, GetStockObject(WHITE_BRUSH));

	Polygon(hDC, pts, 5);

	SelectObject(hDC, hOldBrush);
	SelectObject(hDC, hOldPen);
	DeleteObject(hDarkPen);
}

} // namespace Render
} // namespace CoolPicker3

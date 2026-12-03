#pragma once
#ifndef COOLPICKER_RAMP_PRIMITIVES_H
#define COOLPICKER_RAMP_PRIMITIVES_H

#include <windows.h>
#include <vector>

namespace CoolPicker3 {
namespace Render {

void FillGradientDC(HDC hDC, const RECT& rect, COLORREF c1, COLORREF c2, COLORREF c3);
void FillTempRampDC(HDC hDC, const RECT& rect);
void FillRampPixelsDC(HDC hDC, const RECT& rect, const std::vector<DWORD>& pixels);
void DrawRampThumb(HDC hDC, int cx, int bottom, int top);

} // namespace Render
} // namespace CoolPicker3

#endif // COOLPICKER_RAMP_PRIMITIVES_H

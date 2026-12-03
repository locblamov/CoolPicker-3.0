#pragma once
#ifndef COOLPICKER_VECTOR_PRIMITIVES_H
#define COOLPICKER_VECTOR_PRIMITIVES_H

#include <windows.h>

namespace CoolPicker3 {
namespace Render {

class OffscreenBuffer;

// Draws a studio-grade anti-aliased subpixel dual-contrast marker ring directly into pixel buffer
void DrawAAMarker(OffscreenBuffer& buf, float cx, float cy, float radius = 5.0f);

// Draws a standard dual-ring marker visible on both black and white backgrounds
void DrawCircleMarker(HDC hdc, int cx, int cy, int radius = 5);

// Draws a 1px border around a rectangle
void DrawBorder(HDC hdc, int x, int y, int w, int h, COLORREF color);

} // namespace Render
} // namespace CoolPicker3

#endif // COOLPICKER_VECTOR_PRIMITIVES_H

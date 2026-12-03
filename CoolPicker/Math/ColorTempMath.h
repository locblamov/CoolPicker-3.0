#pragma once
#ifndef COOLPICKER_COLOR_TEMP_MATH_H
#define COOLPICKER_COLOR_TEMP_MATH_H

#include <windows.h>

namespace CoolPicker3 {
namespace Math {

struct TempPreset {
    const wchar_t* name;
    float kelvin;
};

// Preset illuminants list
extern const TempPreset g_TempPresets[];
extern const int g_NumTempPresets;

// Converts Kelvin color temperature (1700K - 15000K) to sRGB
void KelvinToRgb(float kelvin, int& outR, int& outG, int& outB);

inline COLORREF KelvinToRgbColor(float kelvin)
{
    int r = 0, g = 0, b = 0;
    KelvinToRgb(kelvin, r, g, b);
    return RGB(r, g, b);
}

} // namespace Math
} // namespace CoolPicker3

#endif // COOLPICKER_COLOR_TEMP_MATH_H

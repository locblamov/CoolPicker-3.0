#pragma once
#ifndef COOLPICKER_COLOR_HARMONY_MATH_H
#define COOLPICKER_COLOR_HARMONY_MATH_H

#include <windows.h>
#include <vector>

namespace CoolPicker3 {
namespace Math {

enum HarmonyScheme {
    HARMONY_COMPLEMENTARY = 0,
    HARMONY_ANALOGOUS,
    HARMONY_TRIADIC,
    HARMONY_SPLIT_COMPLEMENTARY,
    HARMONY_TETRADIC,
    HARMONY_SQUARE,
    HARMONY_MONOCHROMATIC,
    HARMONY_CUSTOM,
    HARMONY_SCHEME_COUNT
};

struct HarmonyColorResult {
    COLORREF color;
    float hueDeg;
    float satNorm;
    float valNorm;
};

// Computes list of harmonious colors based on base hue (degrees 0..360), sat (0..1), val (0..1)
std::vector<HarmonyColorResult> CalculateHarmony(HarmonyScheme scheme, float baseHueDeg, float satNorm, float valNorm);

} // namespace Math
} // namespace CoolPicker3

#endif // COOLPICKER_COLOR_HARMONY_MATH_H

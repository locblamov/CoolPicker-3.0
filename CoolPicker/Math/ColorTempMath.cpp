#include "ColorTempMath.h"
#include "ColorMath.h"
#include "KelvinTable.h"
#include <cmath>
#include <algorithm>

namespace CoolPicker3 {
namespace Math {

const TempPreset g_TempPresets[] = {
    { L"Candle (1900K)", 1900.0f },
    { L"Incandescent (2700K)", 2700.0f },
    { L"Studio Halogen (3200K)", 3200.0f },
    { L"Warm White LED (3000K)", 3000.0f },
    { L"Moonlight (4100K)", 4100.0f },
    { L"Direct Sunlight (5000K)", 5000.0f },
    { L"Daylight D55 (5500K)", 5500.0f },
    { L"Daylight D65 (6500K)", 6500.0f },
    { L"Overcast Sky (7000K)", 7000.0f },
    { L"Clear Blue Sky (10000K)", 10000.0f }
};
const int g_NumTempPresets = (int)(sizeof(g_TempPresets) / sizeof(g_TempPresets[0]));

// Native high-precision Planckian Blackbody calculation (100% standalone, no external dependencies)
void KelvinToRgb(float kelvin, int& outR, int& outG, int& outB)
{
    float k = Math::Clamp(kelvin, 1700.0f, 15000.0f);
    int idx = (int)k - 1700;
    float frac = k - (float)(idx + 1700);

    if (idx >= 0 && idx < 13300 && frac > 0.0001f)
    {
        const auto& c1 = g_KelvinRgbTable[idx];
        const auto& c2 = g_KelvinRgbTable[idx + 1];
        outR = Math::Clamp((int)(c1.r + (c2.r - c1.r) * frac + 0.5f), 0, 255);
        outG = Math::Clamp((int)(c1.g + (c2.g - c1.g) * frac + 0.5f), 0, 255);
        outB = Math::Clamp((int)(c1.b + (c2.b - c1.b) * frac + 0.5f), 0, 255);
    }
    else
    {
        idx = Math::Clamp(idx, 0, 13300);
        outR = g_KelvinRgbTable[idx].r;
        outG = g_KelvinRgbTable[idx].g;
        outB = g_KelvinRgbTable[idx].b;
    }
}

} // namespace Math
} // namespace CoolPicker3

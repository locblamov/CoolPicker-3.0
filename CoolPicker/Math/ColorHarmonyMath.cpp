#include "ColorHarmonyMath.h"
#include "ColorMath.h"
#include <cmath>

namespace CoolPicker3 {
namespace Math {

static float WrapHue(float deg)
{
    if (std::isnan(deg) || std::isinf(deg)) return 0.0f;
    deg = fmodf(deg, 360.0f);
    if (deg < 0.0f) deg += 360.0f;
    return deg;
}

std::vector<HarmonyColorResult> CalculateHarmony(HarmonyScheme scheme, float baseHueDeg, float satNorm, float valNorm)
{
    std::vector<HarmonyColorResult> res;
    baseHueDeg = WrapHue(baseHueDeg);
    satNorm = Clamp(satNorm, 0.0f, 1.0f);
    valNorm = Clamp(valNorm, 0.0f, 1.0f);

    auto addEntry = [&](float h, float s, float v) {
        h = WrapHue(h);
        s = Clamp(s, 0.0f, 1.0f);
        v = Clamp(v, 0.0f, 1.0f);
        COLORREF col = HsvToRgbDirect(h, s, v);
        res.push_back({ col, h, s, v });
    };

    // Primary color is always index 0
    addEntry(baseHueDeg, satNorm, valNorm);

    switch (scheme)
    {
    case HARMONY_COMPLEMENTARY:
        addEntry(baseHueDeg + 180.0f, satNorm, valNorm);
        break;

    case HARMONY_ANALOGOUS:
        addEntry(baseHueDeg - 30.0f, satNorm, valNorm);
        addEntry(baseHueDeg + 30.0f, satNorm, valNorm);
        break;

    case HARMONY_TRIADIC:
        addEntry(baseHueDeg + 120.0f, satNorm, valNorm);
        addEntry(baseHueDeg + 240.0f, satNorm, valNorm);
        break;

    case HARMONY_SPLIT_COMPLEMENTARY:
        addEntry(baseHueDeg + 150.0f, satNorm, valNorm);
        addEntry(baseHueDeg + 210.0f, satNorm, valNorm);
        break;

    case HARMONY_TETRADIC:
        addEntry(baseHueDeg + 60.0f, satNorm, valNorm);
        addEntry(baseHueDeg + 180.0f, satNorm, valNorm);
        addEntry(baseHueDeg + 240.0f, satNorm, valNorm);
        break;

    case HARMONY_SQUARE:
        addEntry(baseHueDeg + 90.0f, satNorm, valNorm);
        addEntry(baseHueDeg + 180.0f, satNorm, valNorm);
        addEntry(baseHueDeg + 270.0f, satNorm, valNorm);
        break;

    case HARMONY_MONOCHROMATIC:
        addEntry(baseHueDeg, satNorm * 0.5f, valNorm);
        addEntry(baseHueDeg, satNorm, valNorm * 0.6f);
        addEntry(baseHueDeg, satNorm * 0.7f, valNorm * 0.8f);
        break;

    case HARMONY_CUSTOM:
    default:
        // By default custom mirrors complementary
        addEntry(baseHueDeg + 180.0f, satNorm, valNorm);
        break;
    }

    return res;
}

} // namespace Math
} // namespace CoolPicker3

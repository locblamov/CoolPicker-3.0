#include <cstdio>
#include <cmath>
#include <string>
#include <vector>

#include "Math/ColorMath.h"
#include "Math/ColorTempMath.h"
#include "Math/ColorSpaceUtil.h"
#include "Model/ColorState.h"

using namespace CoolPicker3;
using namespace CoolPicker3::Math;
using namespace CoolPicker3::ColorSpace;
using namespace CoolPicker3::Model;

static int g_passed = 0;
static int g_failed = 0;

#define EXPECT_TRUE(cond, msg) do { \
    if (!(cond)) { \
        printf("[FAIL] %s (line %d)\n", msg, __LINE__); \
        ++g_failed; \
    } else { \
        ++g_passed; \
    } \
} while (0)

#define EXPECT_EQ_INT(actual, expected, msg) do { \
    int _a = (actual), _e = (expected); \
    if (_a != _e) { \
        printf("[FAIL] %s: got %d, expected %d (line %d)\n", msg, _a, _e, __LINE__); \
        ++g_failed; \
    } else { \
        ++g_passed; \
    } \
} while (0)

#define EXPECT_NEAR(actual, expected, eps, msg) do { \
    float _a = (actual), _e = (expected); \
    if (std::fabs(_a - _e) > (eps)) { \
        printf("[FAIL] %s: got %.6f, expected %.6f (eps=%.6f, line %d)\n", msg, _a, _e, (float)(eps), __LINE__); \
        ++g_failed; \
    } else { \
        ++g_passed; \
    } \
} while (0)

static void TestKelvinTable()
{
    int r = 0, g = 0, b = 0;
    // 6500K should be near neutral white (255, 255, 255 or within 2 units in Corona table)
    KelvinToRgb(6500.0f, r, g, b);
    EXPECT_TRUE(r >= 250 && g >= 245 && b >= 245, "Kelvin 6500K is near white");

    // Warm 2000K: R > G > B
    KelvinToRgb(2000.0f, r, g, b);
    EXPECT_TRUE(r > g && g > b && r == 255, "Kelvin 2000K is warm (R > G > B)");

    // Cool 12000K: B >= G >= R
    KelvinToRgb(12000.0f, r, g, b);
    EXPECT_TRUE(b >= g && g >= r && b == 255, "Kelvin 12000K is cool (B >= G >= R)");

    // Boundary clamping
    int rLow = 0, gLow = 0, bLow = 0;
    KelvinToRgb(500.0f, rLow, gLow, bLow);
    KelvinToRgb(1700.0f, r, g, b);
    EXPECT_EQ_INT(rLow, r, "Kelvin < 1700 clamps to 1700 R");
    EXPECT_EQ_INT(gLow, g, "Kelvin < 1700 clamps to 1700 G");
    EXPECT_EQ_INT(bLow, b, "Kelvin < 1700 clamps to 1700 B");

    int rHi = 0, gHi = 0, bHi = 0;
    KelvinToRgb(50000.0f, rHi, gHi, bHi);
    KelvinToRgb(15000.0f, r, g, b);
    EXPECT_EQ_INT(rHi, r, "Kelvin > 15000 clamps to 15000 R");
    EXPECT_EQ_INT(gHi, g, "Kelvin > 15000 clamps to 15000 G");
    EXPECT_EQ_INT(bHi, b, "Kelvin > 15000 clamps to 15000 B");
}

static void TestGamma22RoundTrip()
{
    const float samples[] = { 0.0f, 0.05f, 0.18f, 0.5f, 0.73f, 1.0f };
    for (float v : samples)
    {
        float lin = DisplayToLinearGamma22(v);
        float back = LinearToDisplayGamma22(lin);
        EXPECT_NEAR(back, v, 1e-5f, "Gamma 2.2 round-trip");
    }
}

static void TestAlbedoPreservesHueAndSat()
{
    float hDeg = 207.0f;
    float sNorm = 0.61f;
    float v1 = 0.85f;
    float r1, g1, b1;
    HsvToFloatRgb(hDeg, sNorm, v1, &r1, &g1, &b1);
    float aMax = (powf(r1 / v1, 2.2f) + powf(g1 / v1, 2.2f) + powf(b1 / v1, 2.2f)) / 3.0f;
    float targetAlbedo = 0.25f;
    float vNew = powf(Clamp(targetAlbedo / aMax, 0.0f, 1.0f), 1.0f / 2.2f);
    float r2, g2, b2;
    HsvToFloatRgb(hDeg, sNorm, vNew, &r2, &g2, &b2);

    float actualAlbedo = (powf(r2, 2.2f) + powf(g2, 2.2f) + powf(b2, 2.2f)) / 3.0f;
    EXPECT_NEAR(actualAlbedo, targetAlbedo, 1e-4f, "Analytical Albedo matches target");

    int outH = 0; float outS = 0.0f, outV = 0.0f;
    RgbFloatToHsv(r2, g2, b2, &outH, &outS, &outV);
    EXPECT_EQ_INT(outH, 207, "Albedo change preserves Hue");
    EXPECT_NEAR(outS, sNorm, 1e-4f, "Albedo change preserves Saturation");
}

static void TestHue360AndHueAnchor()
{
    ColorState state;
    // Hue = 360 must stay 360, not wrap to 0
    state.SetHsvNorm(1.0f, 0.8f, 0.7f, ColorChangeSource::SliderHsv);
    EXPECT_EQ_INT(state.GetHueDeg(), 360, "Hue=360 preserved");

    // Set distinct Hue = 207
    state.SetRgb(RGB(70, 130, 180), ColorChangeSource::ExternalMax);
    EXPECT_EQ_INT(state.GetHueDeg(), 207, "Initial Hue=207");

    // Pass through black, white, gray -> Hue anchor must remain 207
    state.SetRgb(RGB(0, 0, 0), ColorChangeSource::SliderRgb);
    EXPECT_EQ_INT(state.GetHueDeg(), 207, "Hue anchor preserved at Black");
    state.SetRgb(RGB(255, 255, 255), ColorChangeSource::SliderRgb);
    EXPECT_EQ_INT(state.GetHueDeg(), 207, "Hue anchor preserved at White");
    state.SetRgb(RGB(128, 128, 128), ColorChangeSource::SliderRgb);
    EXPECT_EQ_INT(state.GetHueDeg(), 207, "Hue anchor preserved at Gray");
}

static void TestOriginalAColorResetNoQuantization()
{
    ColorState state;
    AColor orig(0.274512f, 0.509804f, 0.705882f, 0.42f);
    state.SetOriginalAColor(orig);
    state.SetAColorExact(AColor(0.9f, 0.1f, 0.2f, 0.42f), ColorChangeSource::SliderRgb);
    state.ResetToOriginal();

    AColor after = state.GetAColor();
    EXPECT_NEAR(after.r, orig.r, 1e-6f, "Reset restores exact float R");
    EXPECT_NEAR(after.g, orig.g, 1e-6f, "Reset restores exact float G");
    EXPECT_NEAR(after.b, orig.b, 1e-6f, "Reset restores exact float B");
    EXPECT_NEAR(after.a, orig.a, 1e-6f, "Reset restores exact float A");
}

static void TestCmykIndependence()
{
    ColorState state;
    state.SetCmykNorm(0.35f, 0.55f, 0.25f, 0.20f, ColorChangeSource::SliderCmyk);
    // Change only C -> M, Y, K must stay identical
    state.SetCmykNorm(0.80f, state.GetMNorm(), state.GetYNorm(), state.GetKNorm(), ColorChangeSource::SliderCmyk);
    EXPECT_NEAR(state.GetCNorm(), 0.80f, 1e-5f, "CMYK C updated");
    EXPECT_NEAR(state.GetMNorm(), 0.55f, 1e-5f, "CMYK M independent");
    EXPECT_NEAR(state.GetYNorm(), 0.25f, 1e-5f, "CMYK Y independent");
    EXPECT_NEAR(state.GetKNorm(), 0.20f, 1e-5f, "CMYK K independent");
}

static void TestHexParsingAndRoundTrip()
{
    COLORREF rgb = 0;
    EXPECT_TRUE(HexToRgb(L"#A84148", rgb), "HexToRgb with #");
    EXPECT_EQ_INT(GetRValue(rgb), 0xA8, "Hex R");
    EXPECT_EQ_INT(GetGValue(rgb), 0x41, "Hex G");
    EXPECT_EQ_INT(GetBValue(rgb), 0x48, "Hex B");

    EXPECT_TRUE(HexToRgb(L"a84148", rgb), "HexToRgb lowercase without #");
    EXPECT_TRUE(RgbToHex(rgb, false) == L"A84148", "RgbToHex uppercase without #");
    EXPECT_TRUE(RgbToHex(rgb, true) == L"#A84148", "RgbToHex uppercase with #");
}

static void TestLinearAndHsvRoundingConsistency()
{
    // Test continuous float RGB -> Hue rounding matches ColorState
    ColorState state;
    // Choose a color whose exact Hue is 206.7 deg -> should round to 207 in BOTH ColorState and RgbFloatToHsv
    float r, g, b;
    HsvToFloatRgb(206.7f, 0.6f, 0.7f, &r, &g, &b);
    state.SetAColorExact(AColor(r, g, b, 1.0f), ColorChangeSource::ExternalMax);

    int hFromUtil = 0; float sUtil = 0.0f, vUtil = 0.0f;
    RgbFloatToHsv(r, g, b, &hFromUtil, &sUtil, &vUtil);
    EXPECT_EQ_INT(hFromUtil, state.GetHueDeg(), "RgbFloatToHsv Hue matches ColorState rounding (no 1 deg drift)");
}

int main()
{
    printf("=== CoolPicker 3.0 Math & State Unit Tests ===\n");
    TestKelvinTable();
    TestGamma22RoundTrip();
    TestAlbedoPreservesHueAndSat();
    TestHue360AndHueAnchor();
    TestOriginalAColorResetNoQuantization();
    TestCmykIndependence();
    TestHexParsingAndRoundTrip();
    TestLinearAndHsvRoundingConsistency();
    printf("=== SUMMARY: %d passed, %d failed ===\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}

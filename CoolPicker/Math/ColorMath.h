#pragma once
#ifndef COOLPICKER_COLOR_MATH_H
#define COOLPICKER_COLOR_MATH_H

#include <windows.h>
#include <string>
#include <algorithm>
#include <cmath>
#include <max.h>

namespace CoolPicker3 {
namespace Math {

// Clamp helper
template <typename T>
inline T Clamp(T val, T minVal, T maxVal)
{
    return (val < minVal) ? minVal : ((val > maxVal) ? maxVal : val);
}

// -------------------------------------------------------------
// Single Source of Truth: Float RGB <-> HSV
// -------------------------------------------------------------
inline void RgbFloatToHsv(
    float r, float g, float b,
    int* outHdeg,
    float* outSnorm,
    float* outVnorm,
    float* outHnorm = nullptr,
    bool preserveHueOnAchromatic = false)
{
    float maxVal = (std::max)({ r, g, b });
    float minVal = (std::min)({ r, g, b });
    float delta = maxVal - minVal;

    if (outVnorm) *outVnorm = maxVal;
    if (outSnorm) *outSnorm = (maxVal > 0.00001f) ? (delta / maxVal) : 0.0f;

    if (delta > 0.0005f && maxVal > 0.0005f)
    {
        float h = 0.0f;
        if (maxVal == r)
            h = 60.0f * std::fmod((g - b) / delta, 6.0f);
        else if (maxVal == g)
            h = 60.0f * (((b - r) / delta) + 2.0f);
        else
            h = 60.0f * (((r - g) / delta) + 4.0f);

        if (h < 0.0f) h += 360.0f;
        if (h >= 360.0f) h -= 360.0f;

        if (outHnorm) *outHnorm = h / 360.0f;
        if (outHdeg)
        {
            int hDeg = (int)(h + 0.5f);
            if (hDeg >= 360) hDeg = 0;
            *outHdeg = hDeg;
        }
    }
    else if (!preserveHueOnAchromatic)
    {
        if (outHnorm) *outHnorm = 0.0f;
        if (outHdeg) *outHdeg = 0;
    }
}

inline void RgbToHsvPrecise(
    DWORD rgb,
    int* outHdeg, int* outS255, int* outV255,
    float* outHnorm = nullptr, float* outSnorm = nullptr, float* outVnorm = nullptr)
{
    float sNorm = 0.0f, vNorm = 0.0f;
    RgbFloatToHsv(
        GetRValue(rgb) / 255.0f,
        GetGValue(rgb) / 255.0f,
        GetBValue(rgb) / 255.0f,
        outHdeg, &sNorm, &vNorm, outHnorm, true);

    if (outS255) *outS255 = Clamp((int)(sNorm * 255.0f + 0.5f), 0, 255);
    if (outV255) *outV255 = Clamp((int)(vNorm * 255.0f + 0.5f), 0, 255);
    if (outSnorm) *outSnorm = sNorm;
    if (outVnorm) *outVnorm = vNorm;
}

inline void HsvToFloatRgb(float hDeg, float sNorm, float vNorm, float* outR, float* outG, float* outB)
{
    while (hDeg < 0.0f) hDeg += 360.0f;
    while (hDeg >= 360.0f) hDeg -= 360.0f;
    float s = Clamp(sNorm, 0.0f, 1.0f);
    float v = Clamp(vNorm, 0.0f, 1.0f);

    float c = v * s;
    float x = c * (1.0f - std::fabs(std::fmod(hDeg / 60.0f, 2.0f) - 1.0f));
    float m = v - c;

    float rf = 0.0f, gf = 0.0f, bf = 0.0f;
    if (hDeg < 60.0f)       { rf = c; gf = x; bf = 0.0f; }
    else if (hDeg < 120.0f) { rf = x; gf = c; bf = 0.0f; }
    else if (hDeg < 180.0f) { rf = 0.0f; gf = c; bf = x; }
    else if (hDeg < 240.0f) { rf = 0.0f; gf = x; bf = c; }
    else if (hDeg < 300.0f) { rf = x; gf = 0.0f; bf = c; }
    else                    { rf = c; gf = 0.0f; bf = x; }

    if (outR) *outR = Clamp(rf + m, 0.0f, 1.0f);
    if (outG) *outG = Clamp(gf + m, 0.0f, 1.0f);
    if (outB) *outB = Clamp(bf + m, 0.0f, 1.0f);
}

COLORREF HsvToRgbDirect(float hDeg, float sNorm, float vNorm);

// -------------------------------------------------------------
// Single Source of Truth: Float RGB <-> CMYK
// -------------------------------------------------------------
inline void RgbFloatToCmyk(
    float r, float g, float b,
    float* outC, float* outM, float* outY, float* outK,
    bool preserveCmyOnBlack = false)
{
    float maxVal = (std::max)({ r, g, b });
    float k = 1.0f - maxVal;
    if (outK) *outK = Clamp(k, 0.0f, 1.0f);

    if (maxVal <= 0.00001f)
    {
        if (!preserveCmyOnBlack)
        {
            if (outC) *outC = 0.0f;
            if (outM) *outM = 0.0f;
            if (outY) *outY = 0.0f;
        }
        return;
    }

    if (outC) *outC = Clamp((maxVal - r) / maxVal, 0.0f, 1.0f);
    if (outM) *outM = Clamp((maxVal - g) / maxVal, 0.0f, 1.0f);
    if (outY) *outY = Clamp((maxVal - b) / maxVal, 0.0f, 1.0f);
}

void RgbToCmyk(COLORREF rgb, int* outC, int* outM, int* outY, int* outK);
COLORREF CmykToRgb(int c, int m, int y, int k);
COLORREF CmykNormToRgb(float c, float m, float y, float k);

// -------------------------------------------------------------
// Continuous Float AColor Helpers (Single Source of Truth)
// -------------------------------------------------------------
inline ::AColor HsvToAColor(float hDeg, float sNorm, float vNorm)
{
    float r = 0.0f, g = 0.0f, b = 0.0f;
    HsvToFloatRgb(hDeg, sNorm, vNorm, &r, &g, &b);
    return ::AColor(r, g, b, 1.0f);
}

inline ::AColor CmykNormToAColor(float c, float m, float y, float k)
{
    float r = (1.0f - Clamp(c, 0.0f, 1.0f)) * (1.0f - Clamp(k, 0.0f, 1.0f));
    float g = (1.0f - Clamp(m, 0.0f, 1.0f)) * (1.0f - Clamp(k, 0.0f, 1.0f));
    float b = (1.0f - Clamp(y, 0.0f, 1.0f)) * (1.0f - Clamp(k, 0.0f, 1.0f));
    return ::AColor(r, g, b, 1.0f);
}

// -------------------------------------------------------------
// LIQ <-> RGB
// -------------------------------------------------------------
void RgbToLiq(COLORREF rgb, int* outL, int* outI, int* outQ);
COLORREF LiqToRgb(int l, int i, int q);

// -------------------------------------------------------------
// Hex Format
// -------------------------------------------------------------
std::wstring RgbToHex(COLORREF rgb, bool includeHash = true);
bool HexToRgb(const wchar_t* hexStr, COLORREF& outRgb);

// -------------------------------------------------------------
// Photometric / Albedo (Single Source of Truth)
// -------------------------------------------------------------
inline float ComputeLinearLuminance(float rLin, float gLin, float bLin)
{
    return rLin * 0.2126f + gLin * 0.7152f + bLin * 0.0722f;
}

inline float CalculatePhysicalAlbedo(int r, int g, int b)
{
    float rf = r / 255.0f;
    float gf = g / 255.0f;
    float bf = b / 255.0f;
    return (powf(rf, 2.2f) + powf(gf, 2.2f) + powf(bf, 2.2f)) / 3.0f;
}

inline float CalculatePhotometricLuminance(int r, int g, int b)
{
    return ComputeLinearLuminance(
        powf(r / 255.0f, 2.2f),
        powf(g / 255.0f, 2.2f),
        powf(b / 255.0f, 2.2f));
}

} // namespace Math
} // namespace CoolPicker3

#endif // COOLPICKER_COLOR_MATH_H

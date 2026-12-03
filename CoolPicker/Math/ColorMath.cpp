#include "ColorMath.h"
#include <cwctype>

namespace CoolPicker3 {
namespace Math {

COLORREF HsvToRgbDirect(float hDeg, float sNorm, float vNorm)
{
    float rf = 0.0f, gf = 0.0f, bf = 0.0f;
    HsvToFloatRgb(hDeg, sNorm, vNorm, &rf, &gf, &bf);
    return RGB(
        Clamp((int)(rf * 255.0f + 0.5f), 0, 255),
        Clamp((int)(gf * 255.0f + 0.5f), 0, 255),
        Clamp((int)(bf * 255.0f + 0.5f), 0, 255)
    );
}

void RgbToCmyk(COLORREF rgb, int* outC, int* outM, int* outY, int* outK)
{
    float fc = outC ? (*outC / 255.0f) : 0.0f;
    float fm = outM ? (*outM / 255.0f) : 0.0f;
    float fy = outY ? (*outY / 255.0f) : 0.0f;
    float fk = 0.0f;
    RgbFloatToCmyk(
        GetRValue(rgb) / 255.0f,
        GetGValue(rgb) / 255.0f,
        GetBValue(rgb) / 255.0f,
        &fc, &fm, &fy, &fk, true);

    if (outC) *outC = Clamp((int)(fc * 255.0f + 0.5f), 0, 255);
    if (outM) *outM = Clamp((int)(fm * 255.0f + 0.5f), 0, 255);
    if (outY) *outY = Clamp((int)(fy * 255.0f + 0.5f), 0, 255);
    if (outK) *outK = Clamp((int)(fk * 255.0f + 0.5f), 0, 255);
}

COLORREF CmykToRgb(int c, int m, int y, int k)
{
    return CmykNormToRgb(c / 255.0f, m / 255.0f, y / 255.0f, k / 255.0f);
}

COLORREF CmykNormToRgb(float c, float m, float y, float k)
{
    ::AColor col = CmykNormToAColor(c, m, y, k);
    return RGB(
        Clamp((int)(col.r * 255.0f + 0.5f), 0, 255),
        Clamp((int)(col.g * 255.0f + 0.5f), 0, 255),
        Clamp((int)(col.b * 255.0f + 0.5f), 0, 255)
    );
}

void RgbToLiq(COLORREF rgb, int* outL, int* outI, int* outQ)
{
    float r = (float)GetRValue(rgb);
    float g = (float)GetGValue(rgb);
    float b = (float)GetBValue(rgb);

    float l2 = 16.0f + (1.0f / 256.0f) * ((65.738f * r) + (129.057f * g) + (25.064f * b));
    float i2 = 128.0f + (1.0f / 256.0f) * ((-37.945f * r) + (-74.494f * g) + (112.439f * b));
    float q2 = 128.0f + (1.0f / 256.0f) * ((112.439f * r) + (-94.154f * g) + (-18.285f * b));

    if (outL) *outL = Clamp((int)l2, 0, 255);
    if (outI) *outI = Clamp((int)i2, 0, 255);
    if (outQ) *outQ = Clamp((int)q2, 0, 255);
}

COLORREF LiqToRgb(int l, int i, int q)
{
    float l2 = (float)l;
    float i2 = (float)i;
    float q2 = (float)q;
    float y = 298.082f * (l2 - 16.0f);

    float r = (1.0f / 256.0f) * (y + 408.583f * (q2 - 128.0f));
    float g = (1.0f / 256.0f) * (y + (-100.291f * (i2 - 128.0f)) + (-208.120f * (q2 - 128.0f)));
    float b = (1.0f / 256.0f) * (y + 516.411f * (i2 - 128.0f));

    return RGB(
        Clamp((int)r, 0, 255),
        Clamp((int)g, 0, 255),
        Clamp((int)b, 0, 255)
    );
}

std::wstring RgbToHex(COLORREF rgb, bool includeHash)
{
    wchar_t buf[16];
    if (includeHash) {
        swprintf_s(buf, L"#%02X%02X%02X", GetRValue(rgb), GetGValue(rgb), GetBValue(rgb));
    } else {
        swprintf_s(buf, L"%02X%02X%02X", GetRValue(rgb), GetGValue(rgb), GetBValue(rgb));
    }
    return std::wstring(buf);
}

bool HexToRgb(const wchar_t* hexStr, COLORREF& outRgb)
{
    if (!hexStr) return false;
    while (*hexStr == L' ' || *hexStr == L'\t') ++hexStr;
    if (*hexStr == L'#') ++hexStr;

    size_t len = wcslen(hexStr);
    if (len != 6) return false;

    auto hexVal = [](wchar_t c) -> int {
        if (c >= L'0' && c <= L'9') return c - L'0';
        if (c >= L'a' && c <= L'f') return c - L'a' + 10;
        if (c >= L'A' && c <= L'F') return c - L'A' + 10;
        return -1;
    };

    int r1 = hexVal(hexStr[0]), r2 = hexVal(hexStr[1]);
    int g1 = hexVal(hexStr[2]), g2 = hexVal(hexStr[3]);
    int b1 = hexVal(hexStr[4]), b2 = hexVal(hexStr[5]);

    if (r1 < 0 || r2 < 0 || g1 < 0 || g2 < 0 || b1 < 0 || b2 < 0) return false;

    int r = (r1 << 4) | r2;
    int g = (g1 << 4) | g2;
    int b = (b1 << 4) | b2;

    outRgb = RGB(r, g, b);
    return true;
}

} // namespace Math
} // namespace CoolPicker3

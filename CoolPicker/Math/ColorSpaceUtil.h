#pragma once
#ifndef COOLPICKER_COLOR_SPACE_UTIL_H
#define COOLPICKER_COLOR_SPACE_UTIL_H

#include <windows.h>
#include <cmath>
#include <gamma.h>
#if MAX_RELEASE >= 26000
#include <ColorManagement/IColorPipelineMgr.h>
#include <ColorManagement/IColorPipeline.h>
#include <ColorManagement/ColorConverter.h>
#endif
#include "ColorMath.h"

namespace CoolPicker3 {
namespace ColorSpace {

inline COLORREF Float01ToRgb(float r, float g, float b)
{
    return RGB(
        (int)(Math::Clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f),
        (int)(Math::Clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f),
        (int)(Math::Clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f)
    );
}

inline float DisplayToLinearGamma22(float v)
{
    if (v <= 0.0f) return 0.0f;
    if (v >= 1.0f) return 1.0f;
    return powf(v, 2.2f);
}

inline float LinearToDisplayGamma22(float v)
{
    if (v <= 0.0f) return 0.0f;
    if (v >= 1.0f) return 1.0f;
    return powf(v, 1.0f / 2.2f);
}

// Real OpenColorIO (OCIO) conversion via 3ds Max IColorPipelineMgr (Max 2024-2027).
// Returns true ONLY when an active OCIO pipeline is enabled and succeeds.
// Otherwise returns false so callers fall back cleanly to pure Gamma 2.2 (1:1 with Corona/V-Ray).
inline bool TryConvertWithColorPipeline(float r, float g, float b, bool toLinear, float* outR, float* outG, float* outB)
{
#if MAX_RELEASE >= 26000
    try
    {
        auto* mgr = MaxSDK::ColorManagement::IColorPipelineMgr::GetInstance();
        if (mgr)
        {
            auto mode = mgr->GetColorPipelineMode();
            if (mode == MaxSDK::ColorManagement::ColorPipelineMode::kOCIO_DEFAULT ||
                mode == MaxSDK::ColorManagement::ColorPipelineMode::kOCIO_CUSTOM)
            {
                auto pipeline = mgr->GetDefaultViewingPipeline(
                    MaxSDK::ColorManagement::DisplayViewTarget::kCOLOR_PICKER,
                    toLinear /* inverse: true = Display->Rendering, false = Rendering->Display */);
                if (pipeline)
                {
                    auto converter = pipeline->GetColorConverter<AColor, AColor>();
                    if (converter)
                    {
                        AColor res = converter->ConvertColor(AColor(r, g, b, 1.0f));
                        if (outR) *outR = res.r;
                        if (outG) *outG = res.g;
                        if (outB) *outB = res.b;
                        return true;
                    }
                }
            }
        }
    }
    catch (...)
    {
        // Fall back to Gamma 2.2 if OCIO config is invalid or unavailable.
    }
#else
    (void)r; (void)g; (void)b; (void)toLinear; (void)outR; (void)outG; (void)outB;
#endif
    return false;
}

inline void ConvertDisplayRgbToWorkingFloat(COLORREF srgb, bool useColorPipeline, float* outR, float* outG, float* outB, bool clampOutput = true)
{
    float r = GetRValue(srgb) / 255.0f;
    float g_val = GetGValue(srgb) / 255.0f;
    float b = GetBValue(srgb) / 255.0f;

    float convR = 0.0f, convG = 0.0f, convB = 0.0f;
    if (useColorPipeline && TryConvertWithColorPipeline(r, g_val, b, true, &convR, &convG, &convB))
    {
        if (clampOutput)
        {
            convR = Math::Clamp(convR, 0.0f, 1.0f);
            convG = Math::Clamp(convG, 0.0f, 1.0f);
            convB = Math::Clamp(convB, 0.0f, 1.0f);
        }
        if (outR) *outR = convR;
        if (outG) *outG = convG;
        if (outB) *outB = convB;
        return;
    }

    float wr = DisplayToLinearGamma22(r);
    float wg = DisplayToLinearGamma22(g_val);
    float wb = DisplayToLinearGamma22(b);
    if (clampOutput)
    {
        wr = Math::Clamp(wr, 0.0f, 1.0f);
        wg = Math::Clamp(wg, 0.0f, 1.0f);
        wb = Math::Clamp(wb, 0.0f, 1.0f);
    }
    if (outR) *outR = wr;
    if (outG) *outG = wg;
    if (outB) *outB = wb;
}

inline COLORREF ConvertWorkingFloatToDisplayRgb(float r, float g_val, float b, bool useColorPipeline)
{
    float convR = 0.0f, convG = 0.0f, convB = 0.0f;
    if (useColorPipeline && TryConvertWithColorPipeline(r, g_val, b, false, &convR, &convG, &convB))
    {
        return Float01ToRgb(convR, convG, convB);
    }

    float dr = LinearToDisplayGamma22(r);
    float dg = LinearToDisplayGamma22(g_val);
    float db = LinearToDisplayGamma22(b);
    return Float01ToRgb(dr, dg, db);
}

inline COLORREF DisplayToSliderRgb(COLORREF srgb, int mode)
{
    if (mode != 1 && mode != 2) return srgb; // 0: sRGB
    float r = 0.0f, g = 0.0f, b = 0.0f;
    ConvertDisplayRgbToWorkingFloat(srgb, true, &r, &g, &b, true);
    return Float01ToRgb(r, g, b);
}

inline COLORREF SliderRgbToDisplay(COLORREF sliderRgb, int mode)
{
    if (mode != 1 && mode != 2) return sliderRgb; // 0: sRGB
    return ConvertWorkingFloatToDisplayRgb(
        GetRValue(sliderRgb) / 255.0f,
        GetGValue(sliderRgb) / 255.0f,
        GetBValue(sliderRgb) / 255.0f,
        true);
}

inline void DisplayToSliderRgbFloat(COLORREF srgb, int mode, float* outR, float* outG, float* outB)
{
    if (mode == 1 || mode == 2)
    {
        ConvertDisplayRgbToWorkingFloat(srgb, true, outR, outG, outB, true);
        return;
    }
    if (outR) *outR = GetRValue(srgb) / 255.0f;
    if (outG) *outG = GetGValue(srgb) / 255.0f;
    if (outB) *outB = GetBValue(srgb) / 255.0f;
}

inline void DisplayToSliderRgbFloat(const AColor& dispCol, int mode, float* outR, float* outG, float* outB)
{
    if (mode == 1 || mode == 2)
    {
        float convR = 0.0f, convG = 0.0f, convB = 0.0f;
        if (TryConvertWithColorPipeline(dispCol.r, dispCol.g, dispCol.b, true, &convR, &convG, &convB))
        {
            if (outR) *outR = Math::Clamp(convR, 0.0f, 1.0f);
            if (outG) *outG = Math::Clamp(convG, 0.0f, 1.0f);
            if (outB) *outB = Math::Clamp(convB, 0.0f, 1.0f);
        }
        else
        {
            if (outR) *outR = DisplayToLinearGamma22(dispCol.r);
            if (outG) *outG = DisplayToLinearGamma22(dispCol.g);
            if (outB) *outB = DisplayToLinearGamma22(dispCol.b);
        }
        return;
    }
    if (outR) *outR = dispCol.r;
    if (outG) *outG = dispCol.g;
    if (outB) *outB = dispCol.b;
}

inline void SliderRgbFloatToDisplay(float r, float g, float b, int mode, float* outR, float* outG, float* outB)
{
    if (mode == 1 || mode == 2)
    {
        float convR = 0.0f, convG = 0.0f, convB = 0.0f;
        if (TryConvertWithColorPipeline(r, g, b, false, &convR, &convG, &convB))
        {
            if (outR) *outR = Math::Clamp(convR, 0.0f, 1.0f);
            if (outG) *outG = Math::Clamp(convG, 0.0f, 1.0f);
            if (outB) *outB = Math::Clamp(convB, 0.0f, 1.0f);
        }
        else
        {
            if (outR) *outR = LinearToDisplayGamma22(r);
            if (outG) *outG = LinearToDisplayGamma22(g);
            if (outB) *outB = LinearToDisplayGamma22(b);
        }
        return;
    }
    if (outR) *outR = r;
    if (outG) *outG = g;
    if (outB) *outB = b;
}

// Re-export Single Source of Truth from CoolPicker3::Math
using Math::RgbFloatToHsv;
using Math::RgbFloatToCmyk;

} // namespace ColorSpace
} // namespace CoolPicker3

#endif // COOLPICKER_COLOR_SPACE_UTIL_H

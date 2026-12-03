#include "ColorState.h"
#include "Common/DebugLog.h"
#include "Math/ColorSpaceUtil.h"
#include <algorithm>

namespace CoolPicker3 {
namespace Model {

ColorState::ColorState()
{
    // Initialize master from default
    SyncAllFromAColor(ColorChangeSource::ExternalMax);
}

void ColorState::AddObserver(IColorObserver* observer)
{
    if (observer && std::find(m_observers.begin(), m_observers.end(), observer) == m_observers.end())
    {
        m_observers.push_back(observer);
    }
}

void ColorState::RemoveObserver(IColorObserver* observer)
{
    auto it = std::find(m_observers.begin(), m_observers.end(), observer);
    if (it != m_observers.end())
    {
        m_observers.erase(it);
    }
}

void ColorState::SyncAllFromAColor(ColorChangeSource source)
{
    // 1. Update projection cache (m_srgb) - Keep simple for UI, logic is now handled in UI rendering
    m_srgb = RGB(
        Math::Clamp((int)(m_aColor.r * 255.0f + 0.5f), 0, 255),
        Math::Clamp((int)(m_aColor.g * 255.0f + 0.5f), 0, 255),
        Math::Clamp((int)(m_aColor.b * 255.0f + 0.5f), 0, 255)
    );

    // 2. Call existing sync to keep UI components updated
    SyncAllFromRgb(source);
}

void ColorState::SyncAllFromRgb(ColorChangeSource source)
{
    m_r = GetRValue(m_srgb);
    m_g = GetGValue(m_srgb);
    m_b = GetBValue(m_srgb);

    // HSV: If source is CanvasTri, CanvasPlane, CanvasHarmony or SliderHsv, m_hNorm, m_sNorm, m_vNorm are the EXACT continuous floats!
    if (source != ColorChangeSource::SliderHsv && 
        source != ColorChangeSource::CanvasTri && 
        source != ColorChangeSource::CanvasPlane && 
        source != ColorChangeSource::CanvasHarmony)
    {
        Math::RgbFloatToHsv(
            m_aColor.r, m_aColor.g, m_aColor.b,
            &m_hDeg, &m_sNorm, &m_vNorm, &m_hNorm, true /* preserve Hue anchor on achromatic */);
        m_s255 = (int)(m_sNorm * 255.0f + 0.5f);
        m_v255 = (int)(m_vNorm * 255.0f + 0.5f);
    }
    else
    {
        m_hDeg = (int)(m_hNorm * 360.0f + 0.5f);
        if (m_hDeg > 360) m_hDeg = 360;
        m_s255 = (int)(m_sNorm * 255.0f + 0.5f);
        m_v255 = (int)(m_vNorm * 255.0f + 0.5f);
    }

    // CMYK sync from float
    if (source != ColorChangeSource::SliderCmyk)
    {
        Math::RgbFloatToCmyk(m_aColor.r, m_aColor.g, m_aColor.b, &m_cNorm, &m_mNorm, &m_yNorm, &m_kNorm);
        m_c = (int)(m_cNorm * 255.0f + 0.5f);
        m_m = (int)(m_mNorm * 255.0f + 0.5f);
        m_y = (int)(m_yNorm * 255.0f + 0.5f);
        m_k = (int)(m_kNorm * 255.0f + 0.5f);
    }

    // LIQ
    Math::RgbToLiq(m_srgb, &m_l, &m_i, &m_q);
    m_hex = Math::RgbToHex(m_srgb, false);

    // Notify observers
    if (!m_isNotifying)
    {
        m_isNotifying = true;
        for (auto* obs : m_observers)
        {
            if (obs) obs->OnColorChanged(*this, source);
        }
        m_isNotifying = false;
    }
}

void ColorState::SetRgb(COLORREF rgb, ColorChangeSource source)
{
    AColor newAColor(
        GetRValue(rgb) / 255.0f,
        GetGValue(rgb) / 255.0f,
        GetBValue(rgb) / 255.0f,
        m_aColor.a
    );

    if (m_aColor == newAColor && 
        source != ColorChangeSource::SliderHsv && 
        source != ColorChangeSource::CanvasTri &&
        source != ColorChangeSource::CanvasPlane &&
        source != ColorChangeSource::CanvasHarmony) return;
    
    m_aColor = newAColor;
    SyncAllFromAColor(source);
}

void ColorState::SetAColorExact(const AColor& newAColor, ColorChangeSource source)
{
    m_aColor = newAColor;
    m_srgb = RGB(
        Math::Clamp((int)(m_aColor.r * 255.0f + 0.5f), 0, 255),
        Math::Clamp((int)(m_aColor.g * 255.0f + 0.5f), 0, 255),
        Math::Clamp((int)(m_aColor.b * 255.0f + 0.5f), 0, 255)
    );
    SyncAllFromRgb(source);
}

void ColorState::SetRgbChannels(int r, int g, int b, ColorChangeSource source)
{
    SetRgb(RGB(Math::Clamp(r, 0, 255), Math::Clamp(g, 0, 255), Math::Clamp(b, 0, 255)), source);
}

void ColorState::SetHsvNorm(float hNorm, float sNorm, float vNorm, ColorChangeSource source)
{
    m_hNorm = Math::Clamp(hNorm, 0.0f, 1.0f);
    m_sNorm = Math::Clamp(sNorm, 0.0f, 1.0f);
    m_vNorm = Math::Clamp(vNorm, 0.0f, 1.0f);

    m_aColor = Math::HsvToAColor(m_hNorm * 360.0f, m_sNorm, m_vNorm);
    SyncAllFromAColor(source);
}

void ColorState::SetCmykNorm(float cNorm, float mNorm, float yNorm, float kNorm, ColorChangeSource source)
{
    m_cNorm = Math::Clamp(cNorm, 0.0f, 1.0f);
    m_mNorm = Math::Clamp(mNorm, 0.0f, 1.0f);
    m_yNorm = Math::Clamp(yNorm, 0.0f, 1.0f);
    m_kNorm = Math::Clamp(kNorm, 0.0f, 1.0f);
    m_c = (int)(m_cNorm * 255.0f + 0.5f);
    m_m = (int)(m_mNorm * 255.0f + 0.5f);
    m_y = (int)(m_yNorm * 255.0f + 0.5f);
    m_k = (int)(m_kNorm * 255.0f + 0.5f);

    m_aColor = Math::CmykNormToAColor(m_cNorm, m_mNorm, m_yNorm, m_kNorm);
    SyncAllFromAColor(source);
}

void ColorState::SetKelvin(float kelvin, ColorChangeSource source)
{
    m_kelvin = Math::Clamp(kelvin, 1700.0f, 15000.0f);
    int r = 0, g = 0, b = 0;
    Math::KelvinToRgb(m_kelvin, r, g, b);
    SetRgb(RGB(r, g, b), source);
}

void ColorState::SetHex(const wchar_t* hexStr, ColorChangeSource source)
{
    COLORREF rgb;
    if (Math::HexToRgb(hexStr, rgb))
    {
        SetRgb(rgb, source);
    }
}

void ColorState::SetOriginalRgb(COLORREF origRgb)
{
    m_originalSrgb = origRgb;
    m_hasOriginalAColor = false;
    m_originalAColor = AColor(GetRValue(origRgb) / 255.0f, GetGValue(origRgb) / 255.0f, GetBValue(origRgb) / 255.0f, 1.0f);
}

void ColorState::SetOriginalAColor(const AColor& origAColor)
{
    m_originalAColor = origAColor;
    m_hasOriginalAColor = true;
    m_originalSrgb = RGB(
        Math::Clamp((int)(origAColor.r * 255.0f + 0.5f), 0, 255),
        Math::Clamp((int)(origAColor.g * 255.0f + 0.5f), 0, 255),
        Math::Clamp((int)(origAColor.b * 255.0f + 0.5f), 0, 255)
    );
}

void ColorState::ResetToOriginal()
{
    if (m_hasOriginalAColor)
    {
        SetAColorExact(m_originalAColor, ColorChangeSource::ResetOriginal);
    }
    else
    {
        SetRgb(m_originalSrgb, ColorChangeSource::ResetOriginal);
    }
}

void ColorState::SetCanvasMode(CanvasMode mode)
{
    if (m_canvasMode == mode) return;
    m_canvasMode = mode;
    for (auto* obs : m_observers)
    {
        if (obs) obs->OnModeChanged(*this);
    }
}

void ColorState::SetPlaneSubmode(PlaneSubmode submode)
{
    if (m_planeSubmode == submode) return;
    m_planeSubmode = submode;
    for (auto* obs : m_observers)
    {
        if (obs) obs->OnModeChanged(*this);
    }
}

void ColorState::SetRangeMode(ColorRangeMode mode)
{
    if (m_rangeMode == mode) return;
    m_rangeMode = mode;
    for (auto* obs : m_observers)
    {
        if (obs) obs->OnRangeChanged(*this);
    }
}

} // namespace Model
} // namespace CoolPicker3
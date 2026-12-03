#pragma once
#ifndef COOLPICKER_COLOR_STATE_H
#define COOLPICKER_COLOR_STATE_H

#include "ColorEvents.h"
#include "Math/ColorMath.h"
#include "Math/ColorTempMath.h"
#include <vector>
#include <string>
#if MAX_RELEASE >= 26000
#include <Geom/acolor.h>
#else
#include <acolor.h>
#endif

namespace CoolPicker3 {
namespace Model {

class ColorState {
private:
    // Core color values (Master)
    AColor m_aColor = AColor(1.0f, 1.0f, 1.0f, 1.0f);
    AColor m_originalAColor = AColor(1.0f, 1.0f, 1.0f, 1.0f);
    bool m_hasOriginalAColor = false;
    
    // Cached values for Win32 UI compatibility (Projection)
    COLORREF m_srgb = RGB(255, 255, 255);
    COLORREF m_originalSrgb = RGB(255, 255, 255);
    float m_alpha = 1.0f;

    // ... (rest of the fields keep for UI compatibility until fully refactored)
    int m_r = 255, m_g = 255, m_b = 255;
    int m_hDeg = 0, m_s255 = 0, m_v255 = 255;
    float m_hNorm = 0.0f, m_sNorm = 0.0f, m_vNorm = 1.0f;
    int m_c = 0, m_m = 0, m_y = 0, m_k = 0;
    float m_cNorm = 0.0f, m_mNorm = 0.0f, m_yNorm = 0.0f, m_kNorm = 0.0f;
    int m_l = 255, m_i = 128, m_q = 128;
    float m_kelvin = 6500.0f;
    std::wstring m_hex = L"FFFFFF";

    // ... (rest of the class)
    CanvasMode m_canvasMode = CanvasMode::Plane;
    PlaneSubmode m_planeSubmode = PlaneSubmode::HV;
    ColorRangeMode m_rangeMode = ColorRangeMode::Range255;

    std::vector<IColorObserver*> m_observers;
    bool m_isNotifying = false;

    // New Master Sync
    void SyncAllFromAColor(ColorChangeSource source);
    
    // Legacy sync preserved for UI compatibility
    void SyncAllFromRgb(ColorChangeSource source);

public:
    ColorState();
    ~ColorState() = default;

    // ... (rest of public API remains identical)

    // Observers registration
    void AddObserver(IColorObserver* observer);
    void RemoveObserver(IColorObserver* observer);

    // Color setters (atomic updates across all representations)
    void SetRgb(COLORREF rgb, ColorChangeSource source);
    void SetRgbChannels(int r, int g, int b, ColorChangeSource source);
    void SetHsvNorm(float hNorm, float sNorm, float vNorm, ColorChangeSource source);
    void SetHsvNormOnly(float hNorm, float sNorm, float vNorm)
    {
        m_hNorm = Math::Clamp(hNorm, 0.0f, 1.0f);
        m_sNorm = Math::Clamp(sNorm, 0.0f, 1.0f);
        m_vNorm = Math::Clamp(vNorm, 0.0f, 1.0f);
        m_hDeg = (int)(m_hNorm * 360.0f + 0.5f);
        if (m_hDeg > 360) m_hDeg = 0;
        m_s255 = (int)(m_sNorm * 255.0f + 0.5f);
        m_v255 = (int)(m_vNorm * 255.0f + 0.5f);
    }
    void SetCmykNorm(float cNorm, float mNorm, float yNorm, float kNorm, ColorChangeSource source);
    void SetCmykNormOnly(float cNorm, float mNorm, float yNorm, float kNorm)
    {
        m_cNorm = Math::Clamp(cNorm, 0.0f, 1.0f);
        m_mNorm = Math::Clamp(mNorm, 0.0f, 1.0f);
        m_yNorm = Math::Clamp(yNorm, 0.0f, 1.0f);
        m_kNorm = Math::Clamp(kNorm, 0.0f, 1.0f);
        m_c = (int)(m_cNorm * 255.0f + 0.5f);
        m_m = (int)(m_mNorm * 255.0f + 0.5f);
        m_y = (int)(m_yNorm * 255.0f + 0.5f);
        m_k = (int)(m_kNorm * 255.0f + 0.5f);
    }
    void SetAColorExact(const AColor& newAColor, ColorChangeSource source);
    void SetKelvin(float kelvin, ColorChangeSource source);
    void SetHex(const wchar_t* hexStr, ColorChangeSource source);

    // Original color (for comparison & reset)
    void SetOriginalRgb(COLORREF origRgb);
    void SetOriginalAColor(const AColor& origAColor);
    COLORREF GetOriginalRgb() const { return m_originalSrgb; }
    AColor GetOriginalAColor() const { return m_originalAColor; }
    void ResetToOriginal();

    // Getters
    COLORREF GetSrgb() const { return m_srgb; }
    AColor GetAColor() const { return m_aColor; }
    float GetAlpha() const { return m_alpha; }

    int GetR() const { return m_r; }
    int GetG() const { return m_g; }
    int GetB() const { return m_b; }

    int GetHueDeg() const { return m_hDeg; }
    int GetSat255() const { return m_s255; }
    int GetVal255() const { return m_v255; }
    float GetHueNorm() const { return m_hNorm; }
    float GetSatNorm() const { return m_sNorm; }
    float GetValNorm() const { return m_vNorm; }
    float GetHueDegFloat() const { return m_hNorm * 360.0f; }

    int GetC() const { return m_c; }
    int GetM() const { return m_m; }
    int GetY() const { return m_y; }
    int GetK() const { return m_k; }
    float GetCNorm() const { return m_cNorm; }
    float GetMNorm() const { return m_mNorm; }
    float GetYNorm() const { return m_yNorm; }
    float GetKNorm() const { return m_kNorm; }

    int GetL() const { return m_l; }
    int GetI() const { return m_i; }
    int GetQ() const { return m_q; }

    float GetKelvin() const { return m_kelvin; }
    const std::wstring& GetHex() const { return m_hex; }

    // Mode accessors
    CanvasMode GetCanvasMode() const { return m_canvasMode; }
    void SetCanvasMode(CanvasMode mode);

    PlaneSubmode GetPlaneSubmode() const { return m_planeSubmode; }
    void SetPlaneSubmode(PlaneSubmode submode);

    ColorRangeMode GetRangeMode() const { return m_rangeMode; }
    void SetRangeMode(ColorRangeMode mode);
};

} // namespace Model
} // namespace CoolPicker3

#endif // COOLPICKER_COLOR_STATE_H

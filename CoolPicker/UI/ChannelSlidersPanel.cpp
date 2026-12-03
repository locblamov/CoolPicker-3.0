#include "ChannelSlidersPanel.h"
#include "PickerSettingsStore.h"
#include "Math/ColorMath.h"
#include "Math/ColorSpaceUtil.h"
#include "Common/DebugLog.h"
#include "Views/IColRamp.h"
#include "resource.h"
#include <cmath>
#include <cstdio>
#include <cwctype>
#include <string>
#include <vector>

namespace CoolPicker3 {
namespace UI {

static ISpinnerControl* InitSpinnerInt(HWND hWnd, int spinId, int editId, int minVal, int maxVal, int curVal)
{
    HWND hSpin = GetDlgItem(hWnd, spinId);
    HWND hEdit = GetDlgItem(hWnd, editId);
    if (!hSpin || !hEdit) return nullptr;
    ISpinnerControl* spin = GetISpinner(hSpin);
    if (spin)
    {
        spin->LinkToEdit(hEdit, EDITTYPE_INT);
        spin->SetLimits(minVal, maxVal, FALSE);
        spin->SetValue(curVal, FALSE);
        spin->SetScale(1.0f);
    }
    return spin;
}

static ISpinnerControl* InitSpinnerFloat(HWND hWnd, int spinId, int editId, float minVal, float maxVal, float curVal, float scale = 0.005f)
{
    HWND hSpin = GetDlgItem(hWnd, spinId);
    HWND hEdit = GetDlgItem(hWnd, editId);
    if (!hSpin || !hEdit) return nullptr;
    ISpinnerControl* spin = GetISpinner(hSpin);
    if (spin)
    {
        spin->LinkToEdit(hEdit, EDITTYPE_FLOAT);
        spin->SetLimits(minVal, maxVal, FALSE);
        spin->SetValue(curVal, FALSE);
        spin->SetScale(scale);
    }
    return spin;
}

static void SetSpinnerVal(ISpinnerControl* spin, float normVal, Model::ColorRangeMode mode)
{
    if (!spin) return;
    if (mode == Model::ColorRangeMode::RangeFloat)
    {
        spin->SetValue(normVal, FALSE);
    }
    else if (mode == Model::ColorRangeMode::Range100)
    {
        spin->SetValue((int)(normVal * 100.0f + 0.5f), FALSE);
    }
    else
    {
        spin->SetValue((int)(normVal * 255.0f + 0.5f), FALSE);
    }
}

static void SetCustEditVal(HWND hDlg, int editId, float normVal, Model::ColorRangeMode mode)
{
    HWND hCtrl = GetDlgItem(hDlg, editId);
    if (!hCtrl) return;
    ICustEdit* ed = GetICustEdit(hCtrl);
    if (ed)
    {
        if (mode == Model::ColorRangeMode::RangeFloat)
        {
            wchar_t buf[32];
            swprintf_s(buf, 32, L"%.3f", normVal);
            ed->SetText(buf);
        }
        else if (mode == Model::ColorRangeMode::Range100)
        {
            ed->SetText((int)(normVal * 100.0f + 0.5f));
        }
        else
        {
            ed->SetText((int)(normVal * 255.0f + 0.5f));
        }
        ReleaseICustEdit(ed);
    }
}

static void SetCustEditInt(HWND hDlg, int editId, int val)
{
    HWND hCtrl = GetDlgItem(hDlg, editId);
    if (!hCtrl) return;
    ICustEdit* ed = GetICustEdit(hCtrl);
    if (ed)
    {
        ed->SetText(val);
        ReleaseICustEdit(ed);
    }
}

static float GetSpinnerNorm(ISpinnerControl* spin, Model::ColorRangeMode mode)
{
    if (!spin) return 0.0f;
    if (mode == Model::ColorRangeMode::RangeFloat)
        return Math::Clamp(spin->GetFVal(), 0.0f, 1.0f);
    if (mode == Model::ColorRangeMode::Range100)
        return Math::Clamp((float)spin->GetIVal() / 100.0f, 0.0f, 1.0f);
    return Math::Clamp((float)spin->GetIVal() / 255.0f, 0.0f, 1.0f);
}

static float ComputeSrgbAlbedo(const Model::ColorState& state)
{
    return Math::CalculatePhysicalAlbedo(state.GetR(), state.GetG(), state.GetB());
}

void ChannelSlidersPanel::InitRamps(HWND hDlg)
{
    if (!hDlg) return;
    m_rampR = GetIColRamp(GetDlgItem(hDlg, IDC_RED_RAMP));
    m_rampG = GetIColRamp(GetDlgItem(hDlg, IDC_GREEN_RAMP));
    m_rampB = GetIColRamp(GetDlgItem(hDlg, IDC_BLUE_RAMP));
    m_rampH = GetIColRamp(GetDlgItem(hDlg, IDC_HUE_RAMP));
    m_rampS = GetIColRamp(GetDlgItem(hDlg, IDC_SAT_RAMP));
    m_rampV = GetIColRamp(GetDlgItem(hDlg, IDC_VAL_RAMP));
    m_rampC = GetIColRamp(GetDlgItem(hDlg, IDC_CYAN_RAMP));
    m_rampM = GetIColRamp(GetDlgItem(hDlg, IDC_MAGENTA_RAMP));
    m_rampY = GetIColRamp(GetDlgItem(hDlg, IDC_YELLOW_RAMP));
    m_rampK = GetIColRamp(GetDlgItem(hDlg, IDC_BLACK_RAMP));
    m_rampTemp = GetIColRamp(GetDlgItem(hDlg, IDC_TEMP_RAMP));
    if (m_rampTemp) m_rampTemp->isTemp = TRUE;
    m_rampAlbedo = GetIColRamp(GetDlgItem(hDlg, IDC_ALBEDO_RAMP));
    m_rampMix = GetIColRamp(GetDlgItem(hDlg, IDC_MIX_RAMP));
}

void ChannelSlidersPanel::ReleaseRamps()
{
    IColRamp** ramps[] = {
        &m_rampR, &m_rampG, &m_rampB,
        &m_rampH, &m_rampS, &m_rampV,
        &m_rampC, &m_rampM, &m_rampY, &m_rampK,
        &m_rampTemp, &m_rampAlbedo, &m_rampMix
    };
    for (IColRamp** pp : ramps)
    {
        if (*pp) { ReleaseIColRamp(*pp); *pp = nullptr; }
    }
}

void ChannelSlidersPanel::InitSpinners(HWND hDlg, const Model::ColorState& state, int colorSpaceMode)
{
    if (!hDlg) return;
    COLORREF sliderRgb = ColorSpace::DisplayToSliderRgb(state.GetSrgb(), colorSpaceMode);
    float rNorm = GetRValue(sliderRgb) / 255.0f;
    float gNorm = GetGValue(sliderRgb) / 255.0f;
    float bNorm = GetBValue(sliderRgb) / 255.0f;
    int curH = (int)state.GetHueDeg();
    float sNorm = state.GetSatNorm();
    float vNorm = state.GetValNorm();
    float cNorm = state.GetCNorm();
    float mNorm = state.GetMNorm();
    float yNorm = state.GetYNorm();
    float kNorm = state.GetKNorm();

    if (colorSpaceMode != 0)
    {
        float fR = 0.0f, fG = 0.0f, fB = 0.0f;
        ColorSpace::DisplayToSliderRgbFloat(state.GetSrgb(), colorSpaceMode, &fR, &fG, &fB);
        rNorm = fR;
        gNorm = fG;
        bNorm = fB;
        int tempH = 0;
        float tempS = 0.0f, tempV = 0.0f;
        ColorSpace::RgbFloatToHsv(fR, fG, fB, &tempH, &tempS, &tempV);
        vNorm = tempV;
        if (tempV > 0.00001f) sNorm = tempS;
        if (tempS > 0.00001f && tempV > 0.00001f) curH = tempH;
        ColorSpace::RgbFloatToCmyk(fR, fG, fB, &cNorm, &mNorm, &yNorm, &kNorm);
        m_activeCNorm = cNorm;
        m_activeMNorm = mNorm;
        m_activeYNorm = yNorm;
        m_activeKNorm = kNorm;
    }
    else
    {
        float hDeg = state.GetHueNorm() * 360.0f;
        if (hDeg > 360.0f) hDeg = 360.0f;
        curH = (int)(hDeg + 0.5f);
        if (curH > 360) curH = 360;
    }

    struct SpinSpec { ISpinnerControl** out; int spinId; int editId; float norm; };
    const SpinSpec specs[9] = {
        { &m_spinR, IDC_RED_SPIN,     IDC_RED_EDIT,     rNorm },
        { &m_spinG, IDC_GREEN_SPIN,   IDC_GREEN_EDIT,   gNorm },
        { &m_spinB, IDC_BLUE_SPIN,    IDC_BLUE_EDIT,    bNorm },
        { &m_spinS, IDC_SAT_SPIN,     IDC_SAT_EDIT,     sNorm },
        { &m_spinV, IDC_VAL_SPIN,     IDC_VAL_EDIT,     vNorm },
        { &m_spinC, IDC_CYAN_SPIN,    IDC_CYAN_EDIT,    cNorm },
        { &m_spinM, IDC_MAGENTA_SPIN, IDC_MAGENTA_EDIT, mNorm },
        { &m_spinY, IDC_YELLOW_SPIN,  IDC_YELLOW_EDIT,  yNorm },
        { &m_spinK, IDC_BLACK_SPIN,   IDC_BLACK_EDIT,   kNorm }
    };
    const int intMax = (m_rangeMode == Model::ColorRangeMode::Range100) ? 100 : 255;
    for (const SpinSpec& sp : specs)
    {
        if (m_rangeMode == Model::ColorRangeMode::RangeFloat)
            *(sp.out) = InitSpinnerFloat(hDlg, sp.spinId, sp.editId, 0.0f, 1.0f, sp.norm, 0.005f);
        else
            *(sp.out) = InitSpinnerInt(hDlg, sp.spinId, sp.editId, 0, intMax, (int)(sp.norm * (float)intMax + 0.5f));
    }

    m_spinH = InitSpinnerInt(hDlg, IDC_HUE_SPIN, IDC_HUE_EDIT, 0, 360, curH);
    m_spinKelvin = InitSpinnerInt(hDlg, IDC_TEMP_SPIN, IDC_TEMP_EDIT, 1700, 15000, (int)state.GetKelvin());
    m_spinAlbedo = InitSpinnerFloat(hDlg, IDC_ALBEDO_SPIN, IDC_ALBEDO_EDIT, 0.0f, 1.0f, ComputeSrgbAlbedo(state), 0.005f);
}

void ChannelSlidersPanel::ReleaseSpinners()
{
    ISpinnerControl** spins[] = {
        &m_spinR, &m_spinG, &m_spinB,
        &m_spinH, &m_spinS, &m_spinV,
        &m_spinC, &m_spinM, &m_spinY, &m_spinK,
        &m_spinKelvin, &m_spinAlbedo
    };
    for (ISpinnerControl** pp : spins)
    {
        if (*pp) { ReleaseISpinner(*pp); *pp = nullptr; }
    }
}

void ChannelSlidersPanel::SetRangeMode(const SliderSyncContext& ctx, const PickerSettingsStore& settings, Model::ColorRangeMode mode, bool bFromInit)
{
    if (!bFromInit && m_rangeMode == mode && m_spinR != nullptr) return;
    m_rangeMode = mode;
    m_isUpdatingUI = true;
    if (ctx.state) ctx.state->SetRangeMode(mode);
    if (ctx.hDlg && ::IsWindow(ctx.hDlg))
    {
        SendMessage(ctx.hDlg, WM_SETREDRAW, FALSE, 0);
        CheckDlgButton(ctx.hDlg, IDC_RAD_R255, (mode == Model::ColorRangeMode::Range255) ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(ctx.hDlg, IDC_RAD_R100, (mode == Model::ColorRangeMode::Range100) ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(ctx.hDlg, IDC_RAD_R1FLOAT, (mode == Model::ColorRangeMode::RangeFloat) ? BST_CHECKED : BST_UNCHECKED);
        ReleaseSpinners();
        if (ctx.state) InitSpinners(ctx.hDlg, *ctx.state, ctx.colorSpaceMode);
        if (!bFromInit)
        {
            m_isUpdatingUI = false;
            SyncControlsToState(ctx, Model::ColorChangeSource::ExternalMax);
            m_isUpdatingUI = true;
        }
        SendMessage(ctx.hDlg, WM_SETREDRAW, TRUE, 0);
        if (!bFromInit)
        {
            RedrawWindow(ctx.hDlg, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
        }
    }
    m_isUpdatingUI = false;
    if (!bFromInit && ctx.state)
    {
        settings.SaveGeneral(m_rangeMode, (int)ctx.state->GetCanvasMode());
    }
}

void ChannelSlidersPanel::BuildRampPixels(IColRamp* ramp, int rampType, const Model::ColorState& state, int colorSpaceMode) const
{
    if (!ramp) return;
    HWND hRampWnd = ramp->GetHwnd();
    if (!hRampWnd || !IsWindow(hRampWnd)) return;
    RECT rc;
    GetClientRect(hRampWnd, &rc);
    int w = rc.right - rc.left;
    if (w <= 0) w = 256;

    COLORREF sliderCol = ColorSpace::DisplayToSliderRgb(state.GetSrgb(), colorSpaceMode);
    int slR = GetRValue(sliderCol);
    int slG = GetGValue(sliderCol);
    int slB = GetBValue(sliderCol);
    int hDeg = (int)state.GetHueDeg();
    float sNorm = state.GetSatNorm();
    float vNorm = state.GetValNorm();
    int cVal = state.GetC();
    int mVal = state.GetM();
    int yVal = state.GetY();
    int kVal = state.GetK();

    if (colorSpaceMode != 0)
    {
        float fR = 0.0f, fG = 0.0f, fB = 0.0f;
        ColorSpace::DisplayToSliderRgbFloat(state.GetAColor(), colorSpaceMode, &fR, &fG, &fB);
        if (m_hasActiveHsv)
        {
            hDeg = (int)(m_activeHueNorm * 360.0f + 0.5f);
            if (hDeg > 360) hDeg = 360;
            sNorm = m_activeSatNorm;
            vNorm = m_activeValNorm;
        }
        else
        {
            int tempH = 0;
            float tempS = 0.0f, tempV = 0.0f;
            ColorSpace::RgbFloatToHsv(fR, fG, fB, &tempH, &tempS, &tempV);
            vNorm = tempV;
            if (tempV > 0.00001f) sNorm = tempS;
            hDeg = (int)(state.GetHueNorm() * 360.0f + 0.5f);
            if (hDeg > 360) hDeg = 360;
        }
        float cN = 0.0f, mN = 0.0f, yN = 0.0f, kN = 0.0f;
        if (m_hasActiveCmyk)
        {
            cN = m_activeCNorm;
            mN = m_activeMNorm;
            yN = m_activeYNorm;
            kN = m_activeKNorm;
        }
        else
        {
            ColorSpace::RgbFloatToCmyk(fR, fG, fB, &cN, &mN, &yN, &kN);
        }
        cVal = (int)(cN * 255.0f + 0.5f);
        mVal = (int)(mN * 255.0f + 0.5f);
        yVal = (int)(yN * 255.0f + 0.5f);
        kVal = (int)(kN * 255.0f + 0.5f);
    }
    else
    {
        float hD = state.GetHueNorm() * 360.0f;
        if (hD > 360.0f) hD = 360.0f;
        hDeg = (int)(hD + 0.5f);
        if (hDeg > 360) hDeg = 360;
    }

    int usableW = w - 1;
    std::vector<DWORD> pixels(w);
    for (int i = 0; i < w; ++i)
    {
        float t = (usableW > 0) ? Math::Clamp((float)i / (float)usableW, 0.0f, 1.0f) : 0.0f;
        COLORREF col = 0;
        switch (rampType)
        {
        case 0: col = ColorSpace::SliderRgbToDisplay(RGB((int)(t * 255.0f + 0.5f), slG, slB), colorSpaceMode); break;
        case 1: col = ColorSpace::SliderRgbToDisplay(RGB(slR, (int)(t * 255.0f + 0.5f), slB), colorSpaceMode); break;
        case 2: col = ColorSpace::SliderRgbToDisplay(RGB(slR, slG, (int)(t * 255.0f + 0.5f)), colorSpaceMode); break;
        case 3: col = ColorSpace::SliderRgbToDisplay(Math::HsvToRgbDirect(t * 360.0f, sNorm, vNorm), colorSpaceMode); break;
        case 4: col = ColorSpace::SliderRgbToDisplay(Math::HsvToRgbDirect((float)hDeg, t, vNorm), colorSpaceMode); break;
        case 5: col = ColorSpace::SliderRgbToDisplay(Math::HsvToRgbDirect((float)hDeg, sNorm, t), colorSpaceMode); break;
        case 6: col = ColorSpace::SliderRgbToDisplay(Math::CmykToRgb((int)(t * 255.0f + 0.5f), mVal, yVal, kVal), colorSpaceMode); break;
        case 7: col = ColorSpace::SliderRgbToDisplay(Math::CmykToRgb(cVal, (int)(t * 255.0f + 0.5f), yVal, kVal), colorSpaceMode); break;
        case 8: col = ColorSpace::SliderRgbToDisplay(Math::CmykToRgb(cVal, mVal, (int)(t * 255.0f + 0.5f), kVal), colorSpaceMode); break;
        case 9: col = ColorSpace::SliderRgbToDisplay(Math::CmykToRgb(cVal, mVal, yVal, (int)(t * 255.0f + 0.5f)), colorSpaceMode); break;
        default: col = RGB(128, 128, 128); break;
        }
        pixels[i] = (GetRValue(col) << 16) | (GetGValue(col) << 8) | GetBValue(col);
    }
    ramp->SetPixels(pixels);
}

void ChannelSlidersPanel::UpdateRamps(const Model::ColorState& state, int colorSpaceMode, bool rebuildBitmaps, Model::ColorChangeSource source)
{
    float rNorm = 0.0f, gNorm = 0.0f, bNorm = 0.0f;
    float hNorm = 0.0f, sNorm = 0.0f, vNorm = 0.0f;
    float cNorm = 0.0f, mNorm = 0.0f, yNorm = 0.0f, kNorm = 0.0f;

    if (colorSpaceMode != 0)
    {
        float fR = 0.0f, fG = 0.0f, fB = 0.0f;
        ColorSpace::DisplayToSliderRgbFloat(state.GetAColor(), colorSpaceMode, &fR, &fG, &fB);
        rNorm = fR;
        gNorm = fG;
        bNorm = fB;

        if (source == Model::ColorChangeSource::SliderHsv)
        {
            hNorm = m_activeHueNorm;
            sNorm = m_activeSatNorm;
            vNorm = m_activeValNorm;
        }
        else
        {
            int tempH = 0;
            float tempS = 0.0f, tempV = 0.0f;
            ColorSpace::RgbFloatToHsv(fR, fG, fB, &tempH, &tempS, &tempV);
            hNorm = state.GetHueNorm();
            sNorm = tempS;
            vNorm = tempV;
        }

        if (source == Model::ColorChangeSource::SliderCmyk || m_hasActiveCmyk)
        {
            cNorm = m_activeCNorm;
            mNorm = m_activeMNorm;
            yNorm = m_activeYNorm;
            kNorm = m_activeKNorm;
        }
        else
        {
            float cN = 0.0f, mN = 0.0f, yN = 0.0f, kN = 0.0f;
            ColorSpace::RgbFloatToCmyk(fR, fG, fB, &cN, &mN, &yN, &kN);
            m_activeCNorm = cN;
            m_activeMNorm = mN;
            m_activeYNorm = yN;
            m_activeKNorm = kN;
            cNorm = cN;
            mNorm = mN;
            yNorm = yN;
            kNorm = kN;
        }
    }
    else
    {
        AColor curACol = state.GetAColor();
        rNorm = curACol.r;
        gNorm = curACol.g;
        bNorm = curACol.b;
        hNorm = state.GetHueNorm();
        sNorm = state.GetSatNorm();
        vNorm = state.GetValNorm();
        cNorm = state.GetCNorm();
        mNorm = state.GetMNorm();
        yNorm = state.GetYNorm();
        kNorm = state.GetKNorm();
    }

    auto syncRamp = [&](IColRamp* r, int type, float pos) {
        if (!r) return;
        r->SetPos(pos);
        if (::IsWindowVisible(r->GetHwnd()))
        {
            if (rebuildBitmaps) BuildRampPixels(r, type, state, colorSpaceMode);
            r->UpdateRamp();
        }
    };

    syncRamp(m_rampR, 0, rNorm);
    syncRamp(m_rampG, 1, gNorm);
    syncRamp(m_rampB, 2, bNorm);
    syncRamp(m_rampH, 3, hNorm);
    syncRamp(m_rampS, 4, sNorm);
    syncRamp(m_rampV, 5, vNorm);
    syncRamp(m_rampC, 6, cNorm);
    syncRamp(m_rampM, 7, mNorm);
    syncRamp(m_rampY, 8, yNorm);
    syncRamp(m_rampK, 9, kNorm);

    if (m_rampTemp && (source == Model::ColorChangeSource::SliderTemp || source == Model::ColorChangeSource::ExternalMax))
    {
        float kelvin = state.GetKelvin();
        int pos = (int)((kelvin - 1700.0f) / 13300.0f * 255.0f);
        m_rampTemp->SetPos(Math::Clamp(pos, 0, 255));
        if (::IsWindowVisible(m_rampTemp->GetHwnd())) m_rampTemp->UpdateRamp();
    }
    if (m_rampAlbedo && source != Model::ColorChangeSource::SliderAlbedo)
    {
        float curAlbedo = ComputeSrgbAlbedo(state);
        m_rampAlbedo->SetPos(Math::Clamp((int)(curAlbedo * 255.0f + 0.5f), 0, 255));
        if (rebuildBitmaps) m_rampAlbedo->SetColors(RGB(0, 0, 0), RGB(255, 255, 255), RGB(128, 128, 128));
        if (::IsWindowVisible(m_rampAlbedo->GetHwnd())) m_rampAlbedo->UpdateRamp();
    }
    if (m_rampMix && source != Model::ColorChangeSource::MixRamp)
    {
        m_mixTargetColor = state.GetSrgb();
        COLORREF cOrig = state.GetOriginalRgb();
        COLORREF cCur = m_mixTargetColor;
        COLORREF cMid = RGB(
            (GetRValue(cOrig) + GetRValue(cCur)) / 2,
            (GetGValue(cOrig) + GetGValue(cCur)) / 2,
            (GetBValue(cOrig) + GetBValue(cCur)) / 2
        );
        m_rampMix->SetColors(cOrig, cCur, cMid);
        m_rampMix->SetPos(255);
        m_rampMix->UpdateRamp();
    }
}

void ChannelSlidersPanel::UpdateMixRampBase(COLORREF newOrig, bool hasState)
{
    if (m_rampMix && hasState)
    {
        COLORREF cCur = m_mixTargetColor;
        COLORREF cMid = RGB(
            (GetRValue(newOrig) + GetRValue(cCur)) / 2,
            (GetGValue(newOrig) + GetGValue(cCur)) / 2,
            (GetBValue(newOrig) + GetBValue(cCur)) / 2
        );
        m_rampMix->SetColors(newOrig, cCur, cMid);
        m_rampMix->UpdateRamp();
    }
}

void ChannelSlidersPanel::SyncControlsToState(const SliderSyncContext& ctx, Model::ColorChangeSource source)
{
    if (!ctx.hDlg || !::IsWindow(ctx.hDlg) || m_isUpdatingUI || !ctx.state) return;
    m_isUpdatingUI = true;

    float rNorm = 0.0f, gNorm = 0.0f, bNorm = 0.0f;
    ColorSpace::DisplayToSliderRgbFloat(ctx.state->GetAColor(), ctx.colorSpaceMode, &rNorm, &gNorm, &bNorm);

    SetSpinnerVal(m_spinR, rNorm, m_rangeMode);
    SetSpinnerVal(m_spinG, gNorm, m_rangeMode);
    SetSpinnerVal(m_spinB, bNorm, m_rangeMode);
    if (m_rangeMode == Model::ColorRangeMode::RangeFloat)
    {
        SetCustEditVal(ctx.hDlg, IDC_RED_EDIT, rNorm, m_rangeMode);
        SetCustEditVal(ctx.hDlg, IDC_GREEN_EDIT, gNorm, m_rangeMode);
        SetCustEditVal(ctx.hDlg, IDC_BLUE_EDIT, bNorm, m_rangeMode);
    }

    int slH = (int)ctx.state->GetHueDeg();
    float sNorm = ctx.state->GetSatNorm();
    float vNorm = ctx.state->GetValNorm();
    float cNorm = ctx.state->GetCNorm();
    float mNorm = ctx.state->GetMNorm();
    float yNorm = ctx.state->GetYNorm();
    float kNorm = ctx.state->GetKNorm();

    if (ctx.colorSpaceMode != 0)
    {
        AColor curACol = ctx.state->GetAColor();
        float fR = 0.0f, fG = 0.0f, fB = 0.0f;
        ColorSpace::DisplayToSliderRgbFloat(curACol, ctx.colorSpaceMode, &fR, &fG, &fB);
        if (source == Model::ColorChangeSource::SliderHsv)
        {
            slH = (int)(m_activeHueNorm * 360.0f + 0.5f);
            if (slH > 360) slH = 360;
            sNorm = m_activeSatNorm;
            vNorm = m_activeValNorm;
        }
        else if (source == Model::ColorChangeSource::CanvasTri || 
                 source == Model::ColorChangeSource::CanvasPlane || 
                 source == Model::ColorChangeSource::CanvasHarmony)
        {
            float tempS = 0.0f, tempV = 0.0f;
            int tempH = 0;
            ColorSpace::RgbFloatToHsv(fR, fG, fB, &tempH, &tempS, &tempV);
            slH = (int)(ctx.state->GetHueNorm() * 360.0f + 0.5f);
            if (slH > 360) slH = 360;
            sNorm = tempS;
            vNorm = tempV;
            m_activeHueNorm = ctx.state->GetHueNorm();
            m_activeSatNorm = sNorm;
            m_activeValNorm = vNorm;
        }
        else
        {
            m_hasActiveHsv = false;
            if (ctx.canvasView) ctx.canvasView->ClearCanvasHsv();
            int tempH = 0;
            float tempS = 0.0f, tempV = 0.0f;
            ColorSpace::RgbFloatToHsv(fR, fG, fB, &tempH, &tempS, &tempV);
            vNorm = tempV;
            if (tempV > 0.00001f) sNorm = tempS;
            slH = (int)(ctx.state->GetHueNorm() * 360.0f + 0.5f);
            if (slH > 360) slH = 360;
            m_activeHueNorm = slH / 360.0f;
            m_activeSatNorm = sNorm;
            m_activeValNorm = vNorm;
        }
        if (source == Model::ColorChangeSource::SliderCmyk || m_hasActiveCmyk)
        {
            cNorm = m_activeCNorm;
            mNorm = m_activeMNorm;
            yNorm = m_activeYNorm;
            kNorm = m_activeKNorm;
        }
        else
        {
            float cN = 0.0f, mN = 0.0f, yN = 0.0f, kN = 0.0f;
            ColorSpace::RgbFloatToCmyk(fR, fG, fB, &cN, &mN, &yN, &kN);
            m_activeCNorm = cN;
            m_activeMNorm = mN;
            m_activeYNorm = yN;
            m_activeKNorm = kN;
            cNorm = cN;
            mNorm = mN;
            yNorm = yN;
            kNorm = kN;
        }
    }
    else
    {
        float hDeg = ctx.state->GetHueNorm() * 360.0f;
        if (hDeg > 360.0f) hDeg = 360.0f;
        slH = (int)(hDeg + 0.5f);
        if (slH > 360) slH = 360;
    }

    if (m_spinH) m_spinH->SetValue(slH, FALSE);
    SetCustEditInt(ctx.hDlg, IDC_HUE_EDIT, slH);
    SetSpinnerVal(m_spinS, sNorm, m_rangeMode);
    SetSpinnerVal(m_spinV, vNorm, m_rangeMode);
    if (m_rangeMode == Model::ColorRangeMode::RangeFloat)
    {
        SetCustEditVal(ctx.hDlg, IDC_SAT_EDIT, sNorm, m_rangeMode);
        SetCustEditVal(ctx.hDlg, IDC_VAL_EDIT, vNorm, m_rangeMode);
    }

    SetSpinnerVal(m_spinC, cNorm, m_rangeMode);
    SetSpinnerVal(m_spinM, mNorm, m_rangeMode);
    SetSpinnerVal(m_spinY, yNorm, m_rangeMode);
    SetSpinnerVal(m_spinK, kNorm, m_rangeMode);
    if (m_rangeMode == Model::ColorRangeMode::RangeFloat)
    {
        SetCustEditVal(ctx.hDlg, IDC_CYAN_EDIT, cNorm, m_rangeMode);
        SetCustEditVal(ctx.hDlg, IDC_MAGENTA_EDIT, mNorm, m_rangeMode);
        SetCustEditVal(ctx.hDlg, IDC_YELLOW_EDIT, yNorm, m_rangeMode);
        SetCustEditVal(ctx.hDlg, IDC_BLACK_EDIT, kNorm, m_rangeMode);
    }

    if (ctx.canvasView) ctx.canvasView->SetColorSpaceMode(ctx.colorSpaceMode);

    if (source == Model::ColorChangeSource::SliderTemp || source == Model::ColorChangeSource::ExternalMax)
    {
        if (m_spinKelvin) m_spinKelvin->SetValue((int)ctx.state->GetKelvin(), FALSE);
        SetCustEditInt(ctx.hDlg, IDC_TEMP_EDIT, (int)ctx.state->GetKelvin());
    }

    if (source != Model::ColorChangeSource::SliderAlbedo)
    {
        float curAlbedo = ComputeSrgbAlbedo(*ctx.state);
        if (m_spinAlbedo) m_spinAlbedo->SetValue(curAlbedo, FALSE);
        HWND hAlbedoEd = GetDlgItem(ctx.hDlg, IDC_ALBEDO_EDIT);
        if (hAlbedoEd)
        {
            ICustEdit* ed = GetICustEdit(hAlbedoEd);
            if (ed)
            {
                wchar_t buf[32];
                swprintf_s(buf, 32, L"%.3f", curAlbedo);
                ed->SetText(buf);
                ReleaseICustEdit(ed);
            }
        }
    }

    if (source != Model::ColorChangeSource::HexInput)
    {
        HWND hHex = GetDlgItem(ctx.hDlg, IDC_HEX_EDIT);
        if (hHex && ::IsWindow(hHex))
        {
            HWND hFocus = GetFocus();
            HWND hInner = FindWindowEx(hHex, NULL, NULL, NULL);
            if (hFocus != hHex && hFocus != hInner)
            {
                ICustEdit* ed = GetICustEdit(hHex);
                if (ed)
                {
                    ed->SetText(ctx.state->GetHex().c_str());
                    ReleaseICustEdit(ed);
                }
                else
                {
                    SetWindowTextW(hHex, ctx.state->GetHex().c_str());
                }
            }
        }
    }

    if (source != Model::ColorChangeSource::SliderHsv)
    {
        m_hasActiveHsv = false;
    }
    if (source != Model::ColorChangeSource::SliderCmyk)
    {
        m_hasActiveCmyk = false;
    }

    UpdateRamps(*ctx.state, ctx.colorSpaceMode, true, source);
    m_isUpdatingUI = false;
}

void ChannelSlidersPanel::ApplyRgbChannelNorm(const SliderSyncContext& ctx, int channelIdx, float normVal)
{
    if (ctx.colorSpaceMode != 0)
    {
        AColor curACol = ctx.state->GetAColor();
        float rNorm = 0.0f, gNorm = 0.0f, bNorm = 0.0f;
        ColorSpace::DisplayToSliderRgbFloat(curACol, ctx.colorSpaceMode, &rNorm, &gNorm, &bNorm);
        if (channelIdx == 0) rNorm = normVal;
        else if (channelIdx == 1) gNorm = normVal;
        else if (channelIdx == 2) bNorm = normVal;

        float rDisp = 0.0f, gDisp = 0.0f, bDisp = 0.0f;
        ColorSpace::SliderRgbFloatToDisplay(rNorm, gNorm, bNorm, ctx.colorSpaceMode, &rDisp, &gDisp, &bDisp);
        ctx.state->SetAColorExact(AColor(rDisp, gDisp, bDisp, 1.0f), Model::ColorChangeSource::SliderRgb);
    }
    else
    {
        AColor curACol = ctx.state->GetAColor();
        float rNorm = (channelIdx == 0) ? normVal : curACol.r;
        float gNorm = (channelIdx == 1) ? normVal : curACol.g;
        float bNorm = (channelIdx == 2) ? normVal : curACol.b;
        ctx.state->SetAColorExact(AColor(rNorm, gNorm, bNorm, 1.0f), Model::ColorChangeSource::SliderRgb);
    }
}

void ChannelSlidersPanel::ApplyHsvChannelNorm(const SliderSyncContext& ctx, int channelIdx, float normVal)
{
    if (ctx.colorSpaceMode == 0)
    {
        float hNorm = (channelIdx == 0) ? normVal : ctx.state->GetHueNorm();
        float sNorm = (channelIdx == 1) ? normVal : ctx.state->GetSatNorm();
        float vNorm = (channelIdx == 2) ? normVal : ctx.state->GetValNorm();
        ctx.state->SetHsvNorm(hNorm, sNorm, vNorm, Model::ColorChangeSource::SliderHsv);
        return;
    }

    if (!m_hasActiveHsv)
    {
        AColor curACol = ctx.state->GetAColor();
        float fR = 0.0f, fG = 0.0f, fB = 0.0f;
        ColorSpace::DisplayToSliderRgbFloat(curACol, ctx.colorSpaceMode, &fR, &fG, &fB);
        int tempH = 0;
        float tempS = 0.0f, tempV = 0.0f;
        ColorSpace::RgbFloatToHsv(fR, fG, fB, &tempH, &tempS, &tempV);
        m_activeValNorm = tempV;
        if (tempV > 0.00001f) m_activeSatNorm = tempS;
        else m_activeSatNorm = ctx.state->GetSatNorm();
        if (tempS > 0.002f && tempV > 0.002f) m_activeHueNorm = tempH / 360.0f;
        else m_activeHueNorm = ctx.state->GetHueNorm();
        m_anchorCanvasHueNorm = ctx.state->GetHueNorm();
        m_anchorCanvasSatNorm = ctx.state->GetSatNorm();
        m_anchorCanvasValNorm = ctx.state->GetValNorm();
        m_hasActiveHsv = true;
    }
    if (channelIdx == 0) m_activeHueNorm = normVal;
    else if (channelIdx == 1) m_activeSatNorm = normVal;
    else if (channelIdx == 2) m_activeValNorm = normVal;

    float rLin = 0.0f, gLin = 0.0f, bLin = 0.0f;
    Math::HsvToFloatRgb(m_activeHueNorm * 360.0f, m_activeSatNorm, m_activeValNorm, &rLin, &gLin, &bLin);
    float rDisp = 0.0f, gDisp = 0.0f, bDisp = 0.0f;
    ColorSpace::SliderRgbFloatToDisplay(rLin, gLin, bLin, ctx.colorSpaceMode, &rDisp, &gDisp, &bDisp);

    float maxD = (std::max)({ rDisp, gDisp, bDisp });
    float minD = (std::min)({ rDisp, gDisp, bDisp });
    float deltaD = maxD - minD;
    float vDisp = maxD;
    float sDisp = (maxD > 0.0001f) ? (deltaD / maxD) : 0.0f;

    ctx.state->SetHsvNormOnly(m_activeHueNorm, sDisp, vDisp);
    ctx.state->SetAColorExact(AColor(rDisp, gDisp, bDisp, 1.0f), Model::ColorChangeSource::SliderHsv);

    if (ctx.canvasView)
    {
        ctx.canvasView->SetCanvasHsv(m_activeHueNorm, sDisp, vDisp);
    }
}

void ChannelSlidersPanel::ApplyCmykChannelNorm(const SliderSyncContext& ctx, int channelIdx, float normVal)
{
    if (!m_hasActiveCmyk)
    {
        if (ctx.colorSpaceMode != 0)
        {
            AColor curACol = ctx.state->GetAColor();
            float fR = 0.0f, fG = 0.0f, fB = 0.0f;
            ColorSpace::DisplayToSliderRgbFloat(curACol, ctx.colorSpaceMode, &fR, &fG, &fB);
            ColorSpace::RgbFloatToCmyk(fR, fG, fB, &m_activeCNorm, &m_activeMNorm, &m_activeYNorm, &m_activeKNorm);
        }
        else
        {
            m_activeCNorm = ctx.state->GetCNorm();
            m_activeMNorm = ctx.state->GetMNorm();
            m_activeYNorm = ctx.state->GetYNorm();
            m_activeKNorm = ctx.state->GetKNorm();
        }
        m_hasActiveCmyk = true;
    }

    if (channelIdx == 0) m_activeCNorm = normVal;
    else if (channelIdx == 1) m_activeMNorm = normVal;
    else if (channelIdx == 2) m_activeYNorm = normVal;
    else if (channelIdx == 3) m_activeKNorm = normVal;

    if (ctx.colorSpaceMode != 0)
    {
        float rLin = (1.0f - m_activeCNorm) * (1.0f - m_activeKNorm);
        float gLin = (1.0f - m_activeMNorm) * (1.0f - m_activeKNorm);
        float bLin = (1.0f - m_activeYNorm) * (1.0f - m_activeKNorm);
        float rDisp = 0.0f, gDisp = 0.0f, bDisp = 0.0f;
        ColorSpace::SliderRgbFloatToDisplay(rLin, gLin, bLin, ctx.colorSpaceMode, &rDisp, &gDisp, &bDisp);
        ctx.state->SetCmykNormOnly(m_activeCNorm, m_activeMNorm, m_activeYNorm, m_activeKNorm);
        ctx.state->SetAColorExact(AColor(rDisp, gDisp, bDisp, 1.0f), Model::ColorChangeSource::SliderCmyk);
    }
    else
    {
        ctx.state->SetCmykNorm(m_activeCNorm, m_activeMNorm, m_activeYNorm, m_activeKNorm, Model::ColorChangeSource::SliderCmyk);
    }
}

void ChannelSlidersPanel::OnAlbedoChanged(const SliderSyncContext& ctx, float targetAlbedo)
{
    if (m_isUpdatingUI || !ctx.state) return;
    targetAlbedo = Math::Clamp(targetAlbedo, 0.0f, 1.0f);
    float curHNorm = ctx.state->GetHueNorm();
    float curSNorm = ctx.state->GetSatNorm();

    COLORREF chromaCol = Math::HsvToRgbDirect(curHNorm * 360.0f, curSNorm, 1.0f);
    float maxAlbedo = Math::CalculatePhysicalAlbedo(GetRValue(chromaCol), GetGValue(chromaCol), GetBValue(chromaCol));
    if (maxAlbedo <= 0.0001f) maxAlbedo = 1.0f;

    float newSNorm = curSNorm;
    float newVNorm = 0.0f;
    if (targetAlbedo <= maxAlbedo)
    {
        newVNorm = Math::Clamp(powf(targetAlbedo / maxAlbedo, 1.0f / 2.2f), 0.0f, 1.0f);
    }
    else
    {
        newVNorm = 1.0f;
        float lowS = 0.0f;
        float highS = curSNorm;
        newSNorm = lowS;
        for (int iter = 0; iter < 8; ++iter)
        {
            float midS = (lowS + highS) * 0.5f;
            COLORREF c = Math::HsvToRgbDirect(curHNorm * 360.0f, midS, 1.0f);
            float a = Math::CalculatePhysicalAlbedo(GetRValue(c), GetGValue(c), GetBValue(c));
            if (a < targetAlbedo) highS = midS;
            else lowS = midS;
            newSNorm = midS;
        }
        newSNorm = Math::Clamp(newSNorm, 0.0f, 1.0f);
    }
    ctx.state->SetHsvNorm(curHNorm, newSNorm, newVNorm, Model::ColorChangeSource::SliderAlbedo);
}

void ChannelSlidersPanel::OnSpinnerChanged(const SliderSyncContext& ctx, int ctrlId, ISpinnerControl* spin)
{
    if (m_isUpdatingUI || !ctx.state || !spin) return;
    LogPicker(L"[Window] OnSpinnerChanged: ctrlId=%d, val=%d", ctrlId, spin->GetIVal());
    if (ctrlId == IDC_RED_SPIN || ctrlId == IDC_GREEN_SPIN || ctrlId == IDC_BLUE_SPIN)
    {
        int ch = (ctrlId == IDC_RED_SPIN) ? 0 : ((ctrlId == IDC_GREEN_SPIN) ? 1 : 2);
        ApplyRgbChannelNorm(ctx, ch, GetSpinnerNorm(spin, m_rangeMode));
    }
    else if (ctrlId == IDC_HUE_SPIN || ctrlId == IDC_SAT_SPIN || ctrlId == IDC_VAL_SPIN)
    {
        int ch = (ctrlId == IDC_HUE_SPIN) ? 0 : ((ctrlId == IDC_SAT_SPIN) ? 1 : 2);
        float normVal = 0.0f;
        if (ch == 0)
        {
            int val = spin->GetIVal();
            if (val > 360) val = 360;
            if (val < 0) val = 0;
            normVal = val / 360.0f;
        }
        else
        {
            normVal = GetSpinnerNorm(spin, m_rangeMode);
        }
        ApplyHsvChannelNorm(ctx, ch, normVal);
    }
    else if (ctrlId == IDC_CYAN_SPIN || ctrlId == IDC_MAGENTA_SPIN || ctrlId == IDC_YELLOW_SPIN || ctrlId == IDC_BLACK_SPIN)
    {
        int ch = (ctrlId == IDC_CYAN_SPIN) ? 0 : ((ctrlId == IDC_MAGENTA_SPIN) ? 1 : ((ctrlId == IDC_YELLOW_SPIN) ? 2 : 3));
        ApplyCmykChannelNorm(ctx, ch, GetSpinnerNorm(spin, m_rangeMode));
    }
    else if (ctrlId == IDC_TEMP_SPIN)
    {
        float kelvin = (float)spin->GetIVal();
        if (m_rampTemp)
        {
            int pos = (int)((kelvin - 1700.0f) / 13300.0f * 255.0f);
            m_rampTemp->SetPos(Math::Clamp(pos, 0, 255));
            if (::IsWindowVisible(m_rampTemp->GetHwnd())) m_rampTemp->UpdateRamp();
        }
        ctx.state->SetKelvin(kelvin, Model::ColorChangeSource::SliderTemp);
    }
    else if (ctrlId == IDC_ALBEDO_SPIN)
    {
        float targetAlbedo = Math::Clamp(spin->GetFVal(), 0.0f, 1.0f);
        if (m_rampAlbedo)
        {
            m_rampAlbedo->SetPos(Math::Clamp((int)(targetAlbedo * 255.0f + 0.5f), 0, 255));
            if (::IsWindowVisible(m_rampAlbedo->GetHwnd())) m_rampAlbedo->UpdateRamp();
        }
        OnAlbedoChanged(ctx, targetAlbedo);
    }
}

void ChannelSlidersPanel::OnCustEditEnter(const SliderSyncContext& ctx, int editId)
{
    struct EditToSpin { int editId; int spinId; ISpinnerControl* spin; };
    const EditToSpin map[] = {
        { IDC_RED_EDIT,     IDC_RED_SPIN,     m_spinR },
        { IDC_GREEN_EDIT,   IDC_GREEN_SPIN,   m_spinG },
        { IDC_BLUE_EDIT,    IDC_BLUE_SPIN,    m_spinB },
        { IDC_HUE_EDIT,     IDC_HUE_SPIN,     m_spinH },
        { IDC_SAT_EDIT,     IDC_SAT_SPIN,     m_spinS },
        { IDC_VAL_EDIT,     IDC_VAL_SPIN,     m_spinV },
        { IDC_CYAN_EDIT,    IDC_CYAN_SPIN,    m_spinC },
        { IDC_MAGENTA_EDIT, IDC_MAGENTA_SPIN, m_spinM },
        { IDC_YELLOW_EDIT,  IDC_YELLOW_SPIN,  m_spinY },
        { IDC_BLACK_EDIT,   IDC_BLACK_SPIN,   m_spinK },
        { IDC_TEMP_EDIT,    IDC_TEMP_SPIN,    m_spinKelvin },
        { IDC_ALBEDO_EDIT,  IDC_ALBEDO_SPIN,  m_spinAlbedo }
    };
    for (const EditToSpin& item : map)
    {
        if (item.editId == editId && item.spin)
        {
            OnSpinnerChanged(ctx, item.spinId, item.spin);
            return;
        }
    }
}

void ChannelSlidersPanel::OnRampChanged(const SliderSyncContext& ctx, HWND hRamp, int pos)
{
    if (m_isUpdatingUI || !ctx.state) return;
    int id = GetDlgCtrlID(hRamp);
    if (id == IDC_RED_RAMP || id == IDC_GREEN_RAMP || id == IDC_BLUE_RAMP)
    {
        int ch = (id == IDC_RED_RAMP) ? 0 : ((id == IDC_GREEN_RAMP) ? 1 : 2);
        ApplyRgbChannelNorm(ctx, ch, pos / 255.0f);
    }
    else if (id == IDC_HUE_RAMP || id == IDC_SAT_RAMP || id == IDC_VAL_RAMP)
    {
        int ch = (id == IDC_HUE_RAMP) ? 0 : ((id == IDC_SAT_RAMP) ? 1 : 2);
        ApplyHsvChannelNorm(ctx, ch, pos / 255.0f);
    }
    else if (id == IDC_CYAN_RAMP || id == IDC_MAGENTA_RAMP || id == IDC_YELLOW_RAMP || id == IDC_BLACK_RAMP)
    {
        int ch = (id == IDC_CYAN_RAMP) ? 0 : ((id == IDC_MAGENTA_RAMP) ? 1 : ((id == IDC_YELLOW_RAMP) ? 2 : 3));
        ApplyCmykChannelNorm(ctx, ch, pos / 255.0f);
    }
    else if (id == IDC_TEMP_RAMP)
    {
        float kelvin = 1700.0f + (pos / 255.0f) * 13300.0f;
        if (m_spinKelvin) m_spinKelvin->SetValue((int)kelvin, FALSE);
        SetCustEditInt(ctx.hDlg, IDC_TEMP_EDIT, (int)kelvin);
        ctx.state->SetKelvin(kelvin, Model::ColorChangeSource::SliderTemp);
    }
    else if (id == IDC_ALBEDO_RAMP)
    {
        if (m_rampAlbedo)
        {
            m_rampAlbedo->SetPos(pos);
            if (::IsWindowVisible(m_rampAlbedo->GetHwnd())) m_rampAlbedo->UpdateRamp();
        }
        float targetAlbedo = pos / 255.0f;
        if (m_spinAlbedo) m_spinAlbedo->SetValue(targetAlbedo, FALSE);
        HWND hAlbedoEd = GetDlgItem(ctx.hDlg, IDC_ALBEDO_EDIT);
        if (hAlbedoEd)
        {
            ICustEdit* ed = GetICustEdit(hAlbedoEd);
            if (ed)
            {
                wchar_t buf[32];
                swprintf_s(buf, 32, L"%.3f", targetAlbedo);
                ed->SetText(buf);
                ReleaseICustEdit(ed);
            }
        }
        OnAlbedoChanged(ctx, targetAlbedo);
    }
    else if (id == IDC_MIX_RAMP)
    {
        float coeff = Math::Clamp(pos / 255.0f, 0.0f, 1.0f);
        COLORREF cOrig = ctx.state->GetOriginalRgb();
        COLORREF cTarget = m_mixTargetColor;
        int r = (int)(GetRValue(cOrig) * (1.0f - coeff) + GetRValue(cTarget) * coeff + 0.5f);
        int g = (int)(GetGValue(cOrig) * (1.0f - coeff) + GetGValue(cTarget) * coeff + 0.5f);
        int b = (int)(GetBValue(cOrig) * (1.0f - coeff) + GetBValue(cTarget) * coeff + 0.5f);
        m_isMixingRamp = true;
        ctx.state->SetRgbChannels(r, g, b, Model::ColorChangeSource::MixRamp);
        m_isMixingRamp = false;
        if (m_rampMix)
        {
            m_rampMix->SetPos(pos);
            m_rampMix->UpdateRamp();
        }
    }
}

void ChannelSlidersPanel::ApplyHexEditInput(HWND hDlg, Model::ColorState* state)
{
    HWND hHex = GetDlgItem(hDlg, IDC_HEX_EDIT);
    if (!hHex || !state) return;
    wchar_t buf[64] = { 0 };
    ICustEdit* ed = GetICustEdit(hHex);
    if (ed)
    {
        ed->GetText(buf, 64);
        ReleaseICustEdit(ed);
    }
    else
    {
        GetWindowTextW(hHex, buf, 64);
    }

    std::wstring str = buf;
    while (!str.empty() && iswspace(str.front())) str.erase(str.begin());
    while (!str.empty() && iswspace(str.back())) str.pop_back();
    if (!str.empty() && str.front() == L'#')
    {
        str.erase(str.begin());
    }

    bool isHex6 = (str.length() == 6);
    if (isHex6)
    {
        for (wchar_t c : str)
        {
            if (!iswxdigit(c)) { isHex6 = false; break; }
        }
    }
    if (isHex6)
    {
        for (wchar_t& c : str) c = (wchar_t)towupper(c);
        if (str != state->GetHex())
        {
            state->SetHex(str.c_str(), Model::ColorChangeSource::HexInput);
        }
    }
}

} // namespace UI
} // namespace CoolPicker3

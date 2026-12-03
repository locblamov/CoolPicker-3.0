#pragma once
#ifndef COOLPICKER_CHANNEL_SLIDERS_PANEL_H
#define COOLPICKER_CHANNEL_SLIDERS_PANEL_H

#include <windows.h>
#include "Model/ColorState.h"
#include "Views/CanvasView.h"
#include "custcont.h"

class IColRamp;

namespace CoolPicker3 {
namespace UI {

class PickerSettingsStore;

struct SliderSyncContext {
    HWND hDlg = nullptr;
    Model::ColorState* state = nullptr;
    Views::CanvasView* canvasView = nullptr;
    int colorSpaceMode = 0;
};

class ChannelSlidersPanel {
private:
    // 3ds Max SDK native spinners
    ISpinnerControl* m_spinR = nullptr;
    ISpinnerControl* m_spinG = nullptr;
    ISpinnerControl* m_spinB = nullptr;
    ISpinnerControl* m_spinH = nullptr;
    ISpinnerControl* m_spinS = nullptr;
    ISpinnerControl* m_spinV = nullptr;
    ISpinnerControl* m_spinC = nullptr;
    ISpinnerControl* m_spinM = nullptr;
    ISpinnerControl* m_spinY = nullptr;
    ISpinnerControl* m_spinK = nullptr;
    ISpinnerControl* m_spinKelvin = nullptr;
    ISpinnerControl* m_spinAlbedo = nullptr;

    // Gradient Ramps
    IColRamp* m_rampR = nullptr;
    IColRamp* m_rampG = nullptr;
    IColRamp* m_rampB = nullptr;
    IColRamp* m_rampH = nullptr;
    IColRamp* m_rampS = nullptr;
    IColRamp* m_rampV = nullptr;
    IColRamp* m_rampC = nullptr;
    IColRamp* m_rampM = nullptr;
    IColRamp* m_rampY = nullptr;
    IColRamp* m_rampK = nullptr;
    IColRamp* m_rampTemp = nullptr;
    IColRamp* m_rampAlbedo = nullptr;
    IColRamp* m_rampMix = nullptr;

    COLORREF m_mixTargetColor = RGB(255, 255, 255);
    bool m_isMixingRamp = false;
    bool m_isUpdatingUI = false;

    Model::ColorRangeMode m_rangeMode = Model::ColorRangeMode::Range255;

    float m_activeHueNorm = 0.0f;
    float m_activeSatNorm = 0.0f;
    float m_activeValNorm = 1.0f;
    bool m_hasActiveHsv = false;
    float m_anchorCanvasHueNorm = 0.0f;
    float m_anchorCanvasSatNorm = 0.0f;
    float m_anchorCanvasValNorm = 1.0f;

    float m_activeCNorm = 0.0f;
    float m_activeMNorm = 0.0f;
    float m_activeYNorm = 0.0f;
    float m_activeKNorm = 0.0f;
    bool m_hasActiveCmyk = false;

    void BuildRampPixels(IColRamp* ramp, int rampType, const Model::ColorState& state, int colorSpaceMode) const;
    void ApplyRgbChannelNorm(const SliderSyncContext& ctx, int channelIdx, float normVal);
    void ApplyHsvChannelNorm(const SliderSyncContext& ctx, int channelIdx, float normVal);
    void ApplyCmykChannelNorm(const SliderSyncContext& ctx, int channelIdx, float normVal);
    void OnAlbedoChanged(const SliderSyncContext& ctx, float targetAlbedo);

public:
    void InitRamps(HWND hDlg);
    void ReleaseRamps();

    void InitSpinners(HWND hDlg, const Model::ColorState& state, int colorSpaceMode);
    void ReleaseSpinners();
    bool HasSpinners() const { return m_spinR != nullptr; }

    void SetRangeModeValue(Model::ColorRangeMode mode) { m_rangeMode = mode; }
    Model::ColorRangeMode GetRangeMode() const { return m_rangeMode; }
    void SetRangeMode(const SliderSyncContext& ctx, const PickerSettingsStore& settings, Model::ColorRangeMode mode, bool bFromInit);

    void SyncControlsToState(const SliderSyncContext& ctx, Model::ColorChangeSource source);
    void UpdateRamps(const Model::ColorState& state, int colorSpaceMode, bool rebuildBitmaps, Model::ColorChangeSource source = Model::ColorChangeSource::ExternalMax);
    void UpdateMixRampBase(COLORREF newOrig, bool hasState);
    void SetInitialMixTarget(COLORREF col) { m_mixTargetColor = col; }

    void OnSpinnerChanged(const SliderSyncContext& ctx, int ctrlId, ISpinnerControl* spin);
    void OnCustEditEnter(const SliderSyncContext& ctx, int editId);
    void OnRampChanged(const SliderSyncContext& ctx, HWND hRamp, int pos);

    void ApplyHexEditInput(HWND hDlg, Model::ColorState* state);

    void ResetActiveHsv() { m_hasActiveHsv = false; }
    void SetUpdatingUI(bool updating) { m_isUpdatingUI = updating; }
    bool IsUpdatingUI() const { return m_isUpdatingUI; }
    bool IsMixingRamp() const { return m_isMixingRamp; }
};

} // namespace UI
} // namespace CoolPicker3

#endif // COOLPICKER_CHANNEL_SLIDERS_PANEL_H

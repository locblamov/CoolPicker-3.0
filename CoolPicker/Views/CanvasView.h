#pragma once
#ifndef COOLPICKER_CANVAS_VIEW_H
#define COOLPICKER_CANVAS_VIEW_H

#include <windows.h>
#include "Model/ColorState.h"
#include "Render/OffscreenBuffer.h"
#include "Render/VectorPrimitives.h"

namespace CoolPicker3 {
namespace Views {

class CanvasView : public Model::IColorObserver {
private:
    HWND m_hWnd = nullptr;
    Model::ColorState* m_state = nullptr;
    Render::OffscreenBuffer m_backbuffer;
    Render::OffscreenBuffer m_gradientCache;

    enum class DragPart { None, Plane, Wheel, Triangle };
    DragPart m_dragPart = DragPart::None;
    bool m_isDragging = false;

    int m_dragX = 0;
    int m_dragY = 0;
    bool m_isDirty = true;
    bool m_isCacheDirty = true;
    int m_cachedHue = -1;
    int m_cachedSat = -1;
    int m_cachedVal = -1;
    int m_colorSpaceMode = 0;

    // Active color space coordinates for high-precision synchronization in Linear mode
    float m_activeHueNorm = 0.0f;
    float m_activeSatNorm = 0.0f;
    float m_activeValNorm = 1.0f;
    bool m_hasActiveHsv = false;

    // Canvas marker anchor coordinates for interactive HSV slider dragging in Linear mode
    float m_canvasHueNorm = 0.0f;
    float m_canvasSatNorm = 0.0f;
    float m_canvasValNorm = 1.0f;
    bool m_hasCanvasHsv = false;

    // Direct mouse tracking positions during drag to eliminate 100% quantization jitter
    int m_directMarkerX = -1;
    int m_directMarkerY = -1;
    int m_directWheelX = -1;
    int m_directWheelY = -1;
    int m_directTriX = -1;
    int m_directTriY = -1;

    // Tri drag smoothing to eliminate stair-step integer grid jitter and cross-coupling oscillation
    float m_triSmoothX = 0.0f;
    float m_triSmoothY = 0.0f;
    bool m_hasTriSmooth = false;

    // Internal rendering routines
    void RenderPlane();
    void RenderTriCircle();
    void RenderActiveMode();

    // Mouse coordinate mapping
    void HandlePlaneDrag(int mouseX, int mouseY);
    void HandleTriDrag(int mouseX, int mouseY);

public:
    CanvasView();
    ~CanvasView() override;

    // Attach to existing Win32 control HWND
    void Attach(HWND hWnd, Model::ColorState* state);
    void Detach();

    HWND GetHwnd() const { return m_hWnd; }
    bool IsDragging() const { return m_isDragging; }

    void SetColorSpaceMode(int mode)
    {
        if (m_colorSpaceMode != mode)
        {
            m_colorSpaceMode = mode;
            m_hasActiveHsv = false;
            m_hasCanvasHsv = false;
            m_isCacheDirty = true;
            m_cachedHue = -1;
            m_cachedSat = -1;
            m_cachedVal = -1;
            m_isDirty = true;
            if (m_hWnd && ::IsWindow(m_hWnd))
            {
                InvalidateRect(m_hWnd, nullptr, FALSE);
            }
        }
    }
    int GetColorSpaceMode() const { return m_colorSpaceMode; }

    void SetCanvasHsv(float hNorm, float sNorm, float vNorm)
    {
        m_canvasHueNorm = hNorm;
        m_canvasSatNorm = sNorm;
        m_canvasValNorm = vNorm;
        m_hasCanvasHsv = true;
        m_isDirty = true;
        if (m_hWnd && ::IsWindow(m_hWnd))
        {
            InvalidateRect(m_hWnd, nullptr, FALSE);
        }
    }
    void ClearCanvasHsv()
    {
        m_hasCanvasHsv = false;
        m_isDirty = true;
        if (m_hWnd && ::IsWindow(m_hWnd))
        {
            InvalidateRect(m_hWnd, nullptr, FALSE);
        }
    }
    bool HasCanvasHsv() const { return m_hasCanvasHsv; }

    void SetActiveHsv(float hNorm, float sNorm, float vNorm)
    {
        m_activeHueNorm = hNorm;
        m_activeSatNorm = sNorm;
        m_activeValNorm = vNorm;
        m_hasActiveHsv = true;
        SetCanvasHsv(hNorm, sNorm, vNorm);
    }
    float GetActiveHueNorm() const { return m_activeHueNorm; }
    float GetActiveSatNorm() const { return m_activeSatNorm; }
    float GetActiveValNorm() const { return m_activeValNorm; }
    bool HasActiveHsv() const { return m_hasActiveHsv; }

    // Direct blit for instantaneous 60+ FPS responsive dragging
    void RenderCurrentFrameDirect(HWND hWnd);

    // IColorObserver implementation
    void OnColorChanged(const Model::ColorState& state, Model::ColorChangeSource source) override;
    void OnModeChanged(const Model::ColorState& state) override;
    void OnRangeChanged(const Model::ColorState& state) override;

    // Message handler to be called from WndProc
    LRESULT HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, bool& handled);
};

} // namespace Views
} // namespace CoolPicker3

#endif // COOLPICKER_CANVAS_VIEW_H

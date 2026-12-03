#include "CanvasView.h"
#include "UI/CoolPickerWindow.h"
#include "Math/ColorSpaceUtil.h"
#include "Common/DebugLog.h"
#include <windowsx.h>

namespace CoolPicker3 {
namespace Views {

CanvasView::CanvasView()
{
}

CanvasView::~CanvasView()
{
    Detach();
}

void CanvasView::Attach(HWND hWnd, Model::ColorState* state)
{
    Detach();
    m_hWnd = hWnd;
    m_state = state;
    m_isDragging = false;
    m_dragPart = DragPart::None;
    m_isCacheDirty = true;
    m_cachedHue = -1;
    m_directMarkerX = m_directMarkerY = -1;
    m_directWheelX = m_directWheelY = -1;
    m_directTriX = m_directTriY = -1;
    if (m_state)
    {
        m_state->AddObserver(this);
    }
    m_isDirty = true;
    if (m_hWnd && ::IsWindow(m_hWnd))
    {
        RECT rc;
        GetClientRect(m_hWnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        LogPicker(L"[Canvas] Attach: hWnd=%p, clientSize=(%d,%d)", m_hWnd, w, h);
        if (w > 0 && h > 0)
        {
            m_backbuffer.Resize(w, h);
        }
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void CanvasView::Detach()
{
    m_isDragging = false;
    m_dragPart = DragPart::None;
    m_cachedHue = -1;
    m_cachedSat = -1;
    m_cachedVal = -1;
    m_hasActiveHsv = false;
    m_hasCanvasHsv = false;
    m_directMarkerX = m_directMarkerY = -1;
    m_directWheelX = m_directWheelY = -1;
    m_directTriX = m_directTriY = -1;
    if (m_state)
    {
        m_state->RemoveObserver(this);
        m_state = nullptr;
    }
    m_hWnd = nullptr;
}

static void InvalidateAndUpdateIfVisible(HWND hWnd)
{
    if (hWnd && ::IsWindow(hWnd))
    {
        InvalidateRect(hWnd, nullptr, FALSE);
        // Flush paint immediately when visible so slider/spinner drags update canvas smoothly,
        // while keeping hidden startup init non-blocking.
        if (::IsWindowVisible(hWnd))
        {
            UpdateWindow(hWnd);
        }
    }
}

void CanvasView::OnColorChanged(const Model::ColorState& state, Model::ColorChangeSource source)
{
    LogPicker(L"[Canvas] OnColorChanged: src=%d, isDragging=%d, mode=%d", (int)source, m_isDragging ? 1 : 0, (int)state.GetCanvasMode());
    if (m_isDragging)
    {
        return; // Mouse drag loop directly renders onto backbuffer and blits; avoid re-entrant redraws
    }

    if (source != Model::ColorChangeSource::SliderHsv)
    {
        m_hasCanvasHsv = false;
        m_hasActiveHsv = false;
    }

    int curH = state.GetHueDeg();
    int curS = (int)(state.GetSatNorm() * 255.0f + 0.5f);
    int curV = (int)(state.GetValNorm() * 255.0f + 0.5f);

    if (state.GetCanvasMode() == Model::CanvasMode::Plane)
    {
        Model::PlaneSubmode sub = state.GetPlaneSubmode();
        if (sub == Model::PlaneSubmode::HV)
        {
            if (m_cachedSat != curS)
            {
                m_isCacheDirty = true;
                m_cachedSat = curS;
            }
        }
        else if (sub == Model::PlaneSubmode::HS)
        {
            if (m_cachedVal != curV)
            {
                m_isCacheDirty = true;
                m_cachedVal = curV;
            }
        }
        else if (sub == Model::PlaneSubmode::VS)
        {
            if (m_cachedHue != curH)
            {
                m_isCacheDirty = true;
                m_cachedHue = curH;
            }
        }
        else
        {
            m_isCacheDirty = true;
        }
    }
    else if (state.GetCanvasMode() == Model::CanvasMode::TriCircle)
    {
        if (m_cachedHue != curH)
        {
            m_isCacheDirty = true;
            m_cachedHue = curH;
        }
    }
    else
    {
        m_isCacheDirty = true;
    }

    m_isDirty = true;
    InvalidateAndUpdateIfVisible(m_hWnd);
}

void CanvasView::OnModeChanged(const Model::ColorState& /*state*/)
{
    m_isCacheDirty = true;
    m_isDirty = true;
    InvalidateAndUpdateIfVisible(m_hWnd);
}

void CanvasView::OnRangeChanged(const Model::ColorState& /*state*/)
{
    m_isDirty = true;
    InvalidateAndUpdateIfVisible(m_hWnd);
}

void CanvasView::RenderCurrentFrameDirect(HWND hWnd)
{
    if (!hWnd || !m_state) return;
    RECT rc;
    GetClientRect(hWnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    m_backbuffer.Resize(w, h);
    RenderActiveMode();

    HDC hdc = GetDC(hWnd);
    if (hdc)
    {
        m_backbuffer.BlitTo(hdc, 0, 0);
        ReleaseDC(hWnd, hdc);
    }
}

void CanvasView::RenderPlane()
{
    if (!m_state) return;
    int w = m_backbuffer.GetWidth();
    int h = m_backbuffer.GetHeight();
    if (w <= 0 || h <= 0) return;

    COLORREF srgbCol = m_state->GetSrgb();
    int rVal = GetRValue(srgbCol);
    int gVal = GetGValue(srgbCol);
    int bVal = GetBValue(srgbCol);

    float hNorm = m_state->GetHueNorm();
    float sNorm = m_state->GetSatNorm();
    float vNorm = m_state->GetValNorm();
    float cNorm = m_state->GetCNorm();
    float mNorm = m_state->GetMNorm();
    float yNorm = m_state->GetYNorm();
    float kNorm = m_state->GetKNorm();

    // 1. Rebuild cached gradient if dirty
    if (m_isCacheDirty || m_gradientCache.GetWidth() != w || m_gradientCache.GetHeight() != h)
    {
        m_gradientCache.Resize(w, h);
        uint32_t* pixels = m_gradientCache.GetPixels();
        if (pixels)
        {
            Model::PlaneSubmode submode = m_state->GetPlaneSubmode();

            for (int y = 0; y < h; ++y)
            {
                float yNormCoord = (h > 1) ? (1.0f - (float)y / (float)(h - 1)) : 0.0f; // 0 at bottom, 1 at top
                for (int x = 0; x < w; ++x)
                {
                    float xNormCoord = (w > 1) ? ((float)x / (float)(w - 1)) : 0.0f; // 0 at left, 1 at right
                    COLORREF col = 0;

                    switch (submode)
                    {
                    case Model::PlaneSubmode::HV:
                        col = Math::HsvToRgbDirect(xNormCoord * 360.0f, sNorm, yNormCoord);
                        break;
                    case Model::PlaneSubmode::HS:
                        col = Math::HsvToRgbDirect(xNormCoord * 360.0f, yNormCoord, vNorm);
                        break;
                    case Model::PlaneSubmode::VS:
                        col = Math::HsvToRgbDirect(hNorm * 360.0f, yNormCoord, xNormCoord);
                        break;
                    case Model::PlaneSubmode::RG:
                        col = RGB((int)(xNormCoord * 255.0f + 0.5f), (int)(yNormCoord * 255.0f + 0.5f), bVal);
                        break;
                    case Model::PlaneSubmode::GB:
                        col = RGB(rVal, (int)(xNormCoord * 255.0f + 0.5f), (int)(yNormCoord * 255.0f + 0.5f));
                        break;
                    case Model::PlaneSubmode::RB:
                        col = RGB((int)(xNormCoord * 255.0f + 0.5f), gVal, (int)(yNormCoord * 255.0f + 0.5f));
                        break;
                    case Model::PlaneSubmode::CM:
                        col = Math::CmykToRgb((int)(xNormCoord * 255.0f + 0.5f), (int)(yNormCoord * 255.0f + 0.5f), (int)(yNorm * 255.0f + 0.5f), (int)(kNorm * 255.0f + 0.5f));
                        break;
                    case Model::PlaneSubmode::MY:
                        col = Math::CmykToRgb((int)(cNorm * 255.0f + 0.5f), (int)(xNormCoord * 255.0f + 0.5f), (int)(yNormCoord * 255.0f + 0.5f), (int)(kNorm * 255.0f + 0.5f));
                        break;
                    case Model::PlaneSubmode::CY:
                        col = Math::CmykToRgb((int)(xNormCoord * 255.0f + 0.5f), (int)(mNorm * 255.0f + 0.5f), (int)(yNormCoord * 255.0f + 0.5f), (int)(kNorm * 255.0f + 0.5f));
                        break;
                    case Model::PlaneSubmode::LI:
                        col = Math::LiqToRgb((int)(xNormCoord * 255.0f + 0.5f), (int)(yNormCoord * 255.0f + 0.5f), m_state->GetQ());
                        break;
                    case Model::PlaneSubmode::IQ:
                        col = Math::LiqToRgb(m_state->GetL(), (int)(xNormCoord * 255.0f + 0.5f), (int)(yNormCoord * 255.0f + 0.5f));
                        break;
                    case Model::PlaneSubmode::LQ:
                        col = Math::LiqToRgb((int)(xNormCoord * 255.0f + 0.5f), m_state->GetI(), (int)(yNormCoord * 255.0f + 0.5f));
                        break;
                    default:
                        col = Math::HsvToRgbDirect(xNormCoord * 360.0f, sNorm, yNormCoord);
                        break;
                    }

                    // Direct perceptual display sRGB matching swatch
                    pixels[y * w + x] = (GetRValue(col) << 16) | (GetGValue(col) << 8) | GetBValue(col);
                }
            }
        }
        m_cachedSat = (int)(sNorm * 255.0f + 0.5f);
        m_cachedVal = (int)(vNorm * 255.0f + 0.5f);
        m_cachedHue = (int)(hNorm * 360.0f + 0.5f);
        m_isCacheDirty = false;
    }

    // 2. Blit cached gradient to backbuffer
    m_gradientCache.BlitTo(m_backbuffer.GetDC(), 0, 0);

    // 3. Draw border
    Render::DrawBorder(m_backbuffer.GetDC(), 0, 0, w, h, RGB(72, 72, 72));

    // 4. Calculate marker position: high precision bijective float mapping using normalized coordinates
    float markerH = hNorm;
    float markerS = sNorm;
    float markerV = vNorm;
    if (m_hasCanvasHsv)
    {
        markerH = m_canvasHueNorm;
        markerS = m_canvasSatNorm;
        markerV = m_canvasValNorm;
    }

    float fx = 0.0f;
    float fy = 0.0f;
    Model::PlaneSubmode submode = m_state->GetPlaneSubmode();
    switch (submode)
    {
    case Model::PlaneSubmode::HV:
        fx = markerH * (float)(w - 1);
        fy = (1.0f - markerV) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::HS:
        fx = markerH * (float)(w - 1);
        fy = (1.0f - markerS) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::VS:
        fx = markerV * (float)(w - 1);
        fy = (1.0f - markerS) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::RG:
        fx = (rVal / 255.0f) * (float)(w - 1);
        fy = (1.0f - (gVal / 255.0f)) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::GB:
        fx = (gVal / 255.0f) * (float)(w - 1);
        fy = (1.0f - (bVal / 255.0f)) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::RB:
        fx = (rVal / 255.0f) * (float)(w - 1);
        fy = (1.0f - (bVal / 255.0f)) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::CM:
        fx = cNorm * (float)(w - 1);
        fy = (1.0f - mNorm) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::MY:
        fx = mNorm * (float)(w - 1);
        fy = (1.0f - yNorm) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::CY:
        fx = cNorm * (float)(w - 1);
        fy = (1.0f - yNorm) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::LI:
        fx = (m_state->GetL() / 255.0f) * (float)(w - 1);
        fy = (1.0f - (m_state->GetI() / 255.0f)) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::IQ:
        fx = (m_state->GetI() / 255.0f) * (float)(w - 1);
        fy = (1.0f - (m_state->GetQ() / 255.0f)) * (float)(h - 1);
        break;
    case Model::PlaneSubmode::LQ:
        fx = (m_state->GetL() / 255.0f) * (float)(w - 1);
        fy = (1.0f - (m_state->GetQ() / 255.0f)) * (float)(h - 1);
        break;
    default:
        fx = markerH * (float)(w - 1);
        fy = (1.0f - markerV) * (float)(h - 1);
        break;
    }

    // 5. Draw studio-grade anti-aliased subpixel marker directly on backbuffer pixels
    LogPicker(L"[Canvas] RenderPlane: marker=(%.2f,%.2f), w=%d, h=%d, H=%.4f, V=%.4f",
        fx, fy, w, h, hNorm, vNorm);
    Render::DrawAAMarker(m_backbuffer, fx, fy, 5.0f);
}

void CanvasView::RenderTriCircle()
{
    if (!m_state) return;
    int w = m_backbuffer.GetWidth();
    int h = m_backbuffer.GetHeight();
    if (w <= 0 || h <= 0) return;

    float currentHueNorm = m_state->GetHueNorm();
    float currentSatNorm = m_state->GetSatNorm();
    float currentValNorm = m_state->GetValNorm();

    int currentHue = m_state->GetHueDeg();

    // 1. Rebuild cached wheel + triangle if dirty or size changed or hue changed
    if (m_isCacheDirty || m_gradientCache.GetWidth() != w || m_gradientCache.GetHeight() != h || m_cachedHue != currentHue)
    {
        m_gradientCache.Resize(w, h);
        m_gradientCache.Clear(RGB(68, 68, 68));
        uint32_t* pixels = m_gradientCache.GetPixels();
        if (pixels)
        {
            float cx = w / 2.0f;
            float cy = (h / 2.0f) - 10.0f;
            float rOuter = (w < h ? w : h) / 2.0f - 8.0f;
            float ringWidth = 22.0f;
            float rInner = rOuter - ringWidth;

            float rTri = rInner - 4.0f;
            float ledge = cx - rTri * 0.5f;
            float redge = cx + rTri;
            float tedge = cy - rTri * 0.86602f;
            float bedge = cy + rTri * 0.86602f;
            float triW = redge - ledge;
            float triH = bedge - tedge;

            // A. Hue wheel ring with anti-aliasing
            int yMinWheel = (int)(cy - rOuter - 2.0f);
            int yMaxWheel = (int)(cy + rOuter + 2.0f);
            int xMinWheel = (int)(cx - rOuter - 2.0f);
            int xMaxWheel = (int)(cx + rOuter + 2.0f);
            if (yMinWheel < 0) yMinWheel = 0;
            if (yMaxWheel >= h) yMaxWheel = h - 1;
            if (xMinWheel < 0) xMinWheel = 0;
            if (xMaxWheel >= w) xMaxWheel = w - 1;

            for (int y = yMinWheel; y <= yMaxWheel; ++y)
            {
                float dy = (float)y - cy;
                for (int x = xMinWheel; x <= xMaxWheel; ++x)
                {
                    float dx = (float)x - cx;
                    float d = sqrtf(dx * dx + dy * dy);

                    if (d >= rInner - 1.0f && d <= rOuter + 1.0f)
                    {
                        float angle = atan2f(dy, dx);
                        if (angle < 0.0f) angle += 6.28318530718f;
                        float hNorm = angle / 6.28318530718f;
                        DWORD col = Math::HsvToRgbDirect(hNorm * 360.0f, 1.0f, 1.0f);

                        float aOut = Math::Clamp(rOuter - d + 0.5f, 0.0f, 1.0f);
                        float aIn = Math::Clamp(d - rInner + 0.5f, 0.0f, 1.0f);
                        float alpha = (aOut < aIn) ? aOut : aIn;

                        int r = (int)(GetRValue(col) * alpha + 68.0f * (1.0f - alpha) + 0.5f);
                        int g = (int)(GetGValue(col) * alpha + 68.0f * (1.0f - alpha) + 0.5f);
                        int b = (int)(GetBValue(col) * alpha + 68.0f * (1.0f - alpha) + 0.5f);
                        pixels[y * w + x] = (r << 16) | (g << 8) | b;
                    }
                }
            }

            // B. Inner triangle (Saturation / Value) using linear affine barycentric math
            int yMinTri = (int)tedge;
            int yMaxTri = (int)bedge + 1;
            int xMinTri = (int)ledge;
            int xMaxTri = (int)redge + 1;
            if (yMinTri < 0) yMinTri = 0;
            if (yMaxTri >= h) yMaxTri = h - 1;
            if (xMinTri < 0) xMinTri = 0;
            if (xMaxTri >= w) xMaxTri = w - 1;

            for (int y = yMinTri; y <= yMaxTri; ++y)
            {
                float yf = (float)y;
                for (int x = xMinTri; x <= xMaxTri; ++x)
                {
                    float xf = (float)x;
                    float u = (triW > 0.001f) ? (xf - ledge) / triW : 0.0f;
                    if (u < 0.0f || u > 1.0f) continue;

                    float yTop = tedge + u * (cy - tedge);
                    float yBot = bedge - u * (bedge - cy);

                    if (yf >= yTop - 0.5f && yf <= yBot + 0.5f)
                    {
                        float wW = (triH > 0.001f) ? (yBot - yf) / triH : 0.0f;
                        float v = Math::Clamp(wW + u, 0.0f, 1.0f);
                        float s = (v > 0.001f) ? Math::Clamp(u / v, 0.0f, 1.0f) : 0.0f;

                        DWORD rgbCol = Math::HsvToRgbDirect((float)currentHue, s, v);
                        // Direct perceptual display sRGB matching swatch
                        pixels[y * w + x] = (GetRValue(rgbCol) << 16) | (GetGValue(rgbCol) << 8) | GetBValue(rgbCol);
                    }
                }
            }
        }
        m_cachedHue = currentHue;
        m_isCacheDirty = false;
    }

    // 2. Blit cached gradient to backbuffer
    m_gradientCache.BlitTo(m_backbuffer.GetDC(), 0, 0);

    // 3. Draw border
    Render::DrawBorder(m_backbuffer.GetDC(), 0, 0, w, h, RGB(72, 72, 72));

    // 4. Calculate markers
    float cx = w / 2.0f;
    float cy = (h / 2.0f) - 10.0f;
    float rOuter = (w < h ? w : h) / 2.0f - 8.0f;
    float ringWidth = 22.0f;
    float rInner = rOuter - ringWidth;
    float rTri = rInner - 4.0f;
    float ledge = cx - rTri * 0.5f;
    float redge = cx + rTri;
    float tedge = cy - rTri * 0.86602f;
    float bedge = cy + rTri * 0.86602f;
    float triW = redge - ledge;
    float triH = bedge - tedge;

    float markerH = currentHueNorm;
    float markerS = currentSatNorm;
    float markerV = currentValNorm;
    if (m_hasCanvasHsv)
    {
        markerH = m_canvasHueNorm;
        markerS = m_canvasSatNorm;
        markerV = m_canvasValNorm;
    }

    // Wheel marker: exact smooth angle tracking via markerH
    float angle = markerH * 6.28318530718f;
    float rMid = (rInner + rOuter) / 2.0f;
    float wheelX = cx + cosf(angle) * rMid;
    float wheelY = cy + sinf(angle) * rMid;
    Render::DrawAAMarker(m_backbuffer, wheelX, wheelY, 5.0f);

    // Triangle marker: exact smooth affine barycentric tracking via normalized Sat and Val
    float sn = markerS;
    float vn = markerV;
    float u = sn * vn;
    float triX = ledge + u * triW;
    float yBot = bedge - u * (bedge - cy);
    float wW = vn - u;
    float triY = yBot - wW * triH;
    LogPicker(L"[Canvas] RenderTri: wheel=(%.2f,%.2f), tri=(%.2f,%.2f), w=%d, h=%d, H=%.4f, S=%.4f, V=%.4f",
        wheelX, wheelY, triX, triY, w, h, markerH, sn, vn);
    Render::DrawAAMarker(m_backbuffer, triX, triY, 5.0f);
}

void CanvasView::RenderActiveMode()
{
    if (!m_state) return;
    if (m_state->GetCanvasMode() == Model::CanvasMode::TriCircle)
        RenderTriCircle();
    else
        RenderPlane();
}

void CanvasView::HandleTriDrag(int mouseX, int mouseY)
{
    if (!m_state) return;
    int w = m_backbuffer.GetWidth();
    int h = m_backbuffer.GetHeight();
    if (w <= 1 || h <= 1)
    {
        if (m_hWnd && ::IsWindow(m_hWnd))
        {
            RECT rc;
            GetClientRect(m_hWnd, &rc);
            w = rc.right - rc.left;
            h = rc.bottom - rc.top;
        }
    }
    if (w <= 1 || h <= 1) return;

    float cx = w / 2.0f;
    float cy = (h / 2.0f) - 10.0f;
    float rOuter = (w < h ? w : h) / 2.0f - 8.0f;
    float ringWidth = 22.0f;
    float rInner = rOuter - ringWidth;

    float dx = (float)mouseX - cx;
    float dy = (float)mouseY - cy;
    float d = sqrtf(dx * dx + dy * dy);

    if (m_dragPart == DragPart::Wheel || (m_dragPart == DragPart::None && d >= rInner - 2.0f))
    {
        m_dragPart = DragPart::Wheel;
        float angle = atan2f(dy, dx);
        if (angle < 0.0f) angle += 6.28318530718f;
        float hNorm = angle / 6.28318530718f;
        if (hNorm < (1.0f / 360.0f) || hNorm > (359.0f / 360.0f)) hNorm = 0.0f;

        m_hasCanvasHsv = false;
        m_hasActiveHsv = false;
        // Wheel adjusts ONLY Hue! Saturation and Value are strictly preserved.
        m_state->SetHsvNorm(hNorm, m_state->GetSatNorm(), m_state->GetValNorm(), Model::ColorChangeSource::CanvasTri);
    }
    else
    {
        m_dragPart = DragPart::Triangle;
        float fx = (float)mouseX;
        float fy = (float)mouseY;
        if (m_hasTriSmooth)
        {
            float dist = hypotf(fx - m_triSmoothX, fy - m_triSmoothY);
            float alpha = (dist >= 12.0f) ? 1.0f : (0.35f + 0.65f * (dist / 12.0f));
            m_triSmoothX += alpha * (fx - m_triSmoothX);
            m_triSmoothY += alpha * (fy - m_triSmoothY);
            fx = m_triSmoothX;
            fy = m_triSmoothY;
        }
        else
        {
            m_triSmoothX = fx;
            m_triSmoothY = fy;
            m_hasTriSmooth = true;
        }

        float rTri = rInner - 4.0f;
        float ledge = cx - rTri * 0.5f;
        float redge = cx + rTri;
        float tedge = cy - rTri * 0.86602f;
        float bedge = cy + rTri * 0.86602f;
        float triW = redge - ledge;
        float triH = bedge - tedge;

        float u = (triW > 0.001f) ? Math::Clamp((fx - ledge) / triW, 0.0f, 1.0f) : 0.0f;
        float yTop = tedge + u * (cy - tedge);
        float yBot = bedge - u * (bedge - cy);
        float clampedY = Math::Clamp(fy, yTop, yBot);

        float wW = (triH > 0.001f) ? (yBot - clampedY) / triH : 0.0f;
        float vNorm = Math::Clamp(wW + u, 0.0f, 1.0f);
        float sNorm = (vNorm > 0.0001f) ? Math::Clamp(u / vNorm, 0.0f, 1.0f) : 0.0f;

        m_hasCanvasHsv = false;
        m_hasActiveHsv = false;
        // Triangle adjusts ONLY Saturation and Value! Hue is strictly preserved and frozen.
        m_state->SetHsvNorm(m_state->GetHueNorm(), sNorm, vNorm, Model::ColorChangeSource::CanvasTri);
    }
}

void CanvasView::HandlePlaneDrag(int mouseX, int mouseY)
{
    if (!m_state) return;
    int w = m_backbuffer.GetWidth();
    int h = m_backbuffer.GetHeight();
    if (w <= 1 || h <= 1)
    {
        if (m_hWnd && ::IsWindow(m_hWnd))
        {
            RECT rc;
            GetClientRect(m_hWnd, &rc);
            w = rc.right - rc.left;
            h = rc.bottom - rc.top;
        }
    }
    if (w <= 1 || h <= 1) return;

    float xNorm = Math::Clamp((float)mouseX / (float)(w - 1), 0.0f, 1.0f);
    float yNorm = Math::Clamp(1.0f - ((float)mouseY / (float)(h - 1)), 0.0f, 1.0f);

    m_hasCanvasHsv = false;
    m_hasActiveHsv = false;
    Model::PlaneSubmode submode = m_state->GetPlaneSubmode();
    switch (submode)
    {
    case Model::PlaneSubmode::HV:
        m_state->SetHsvNorm(xNorm, m_state->GetSatNorm(), yNorm, Model::ColorChangeSource::CanvasPlane);
        break;
    case Model::PlaneSubmode::HS:
        m_state->SetHsvNorm(xNorm, yNorm, m_state->GetValNorm(), Model::ColorChangeSource::CanvasPlane);
        break;
    case Model::PlaneSubmode::VS:
        m_state->SetHsvNorm(m_state->GetHueNorm(), yNorm, xNorm, Model::ColorChangeSource::CanvasPlane);
        break;
    case Model::PlaneSubmode::RG:
    {
        COLORREF curCol = m_state->GetSrgb();
        m_state->SetRgbChannels((int)(xNorm * 255.0f + 0.5f), (int)(yNorm * 255.0f + 0.5f), GetBValue(curCol), Model::ColorChangeSource::CanvasPlane);
        break;
    }
    case Model::PlaneSubmode::GB:
    {
        COLORREF curCol = m_state->GetSrgb();
        m_state->SetRgbChannels(GetRValue(curCol), (int)(xNorm * 255.0f + 0.5f), (int)(yNorm * 255.0f + 0.5f), Model::ColorChangeSource::CanvasPlane);
        break;
    }
    case Model::PlaneSubmode::RB:
    {
        COLORREF curCol = m_state->GetSrgb();
        m_state->SetRgbChannels((int)(xNorm * 255.0f + 0.5f), GetGValue(curCol), (int)(yNorm * 255.0f + 0.5f), Model::ColorChangeSource::CanvasPlane);
        break;
    }
    case Model::PlaneSubmode::CM:
        m_state->SetCmykNorm(xNorm, yNorm, m_state->GetYNorm(), m_state->GetKNorm(), Model::ColorChangeSource::CanvasPlane);
        break;
    case Model::PlaneSubmode::MY:
        m_state->SetCmykNorm(m_state->GetCNorm(), xNorm, yNorm, m_state->GetKNorm(), Model::ColorChangeSource::CanvasPlane);
        break;
    case Model::PlaneSubmode::CY:
        m_state->SetCmykNorm(xNorm, m_state->GetMNorm(), yNorm, m_state->GetKNorm(), Model::ColorChangeSource::CanvasPlane);
        break;
    case Model::PlaneSubmode::LI:
    {
        COLORREF c = Math::LiqToRgb((int)(xNorm * 255.0f + 0.5f), (int)(yNorm * 255.0f + 0.5f), m_state->GetQ());
        m_state->SetRgb(c, Model::ColorChangeSource::CanvasPlane);
        break;
    }
    case Model::PlaneSubmode::IQ:
    {
        COLORREF c = Math::LiqToRgb(m_state->GetL(), (int)(xNorm * 255.0f + 0.5f), (int)(yNorm * 255.0f + 0.5f));
        m_state->SetRgb(c, Model::ColorChangeSource::CanvasPlane);
        break;
    }
    case Model::PlaneSubmode::LQ:
    {
        COLORREF c = Math::LiqToRgb((int)(xNorm * 255.0f + 0.5f), m_state->GetI(), (int)(yNorm * 255.0f + 0.5f));
        m_state->SetRgb(c, Model::ColorChangeSource::CanvasPlane);
        break;
    }
    default:
        m_state->SetHsvNorm(xNorm, m_state->GetSatNorm(), yNorm, Model::ColorChangeSource::CanvasPlane);
        break;
    }
}

LRESULT CanvasView::HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, bool& handled)
{
    handled = false;
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rc;
        GetClientRect(hWnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;

        LogPicker(L"[Canvas] WM_PAINT: clientSize=(%d,%d), backbuffer=(%d,%d)",
            w, h, m_backbuffer.GetWidth(), m_backbuffer.GetHeight());

        if (w > 0 && h > 0)
        {
            m_backbuffer.Resize(w, h);
            RenderActiveMode();
            // Single atomic blit to screen! Zero jitter!
            m_backbuffer.BlitTo(hdc, 0, 0);
        }
        EndPaint(hWnd, &ps);
        handled = true;
        return 0;
    }

    case WM_ERASEBKGND:
    {
        handled = true;
        return 1;
    }

    case WM_LBUTTONDOWN:
        SetCapture(hWnd);
        m_isDragging = true;
        m_dragPart = DragPart::None;
        m_hasTriSmooth = false;
        m_dragX = GET_X_LPARAM(lParam);
        m_dragY = GET_Y_LPARAM(lParam);
        if (m_state && m_state->GetCanvasMode() == Model::CanvasMode::TriCircle)
            HandleTriDrag(m_dragX, m_dragY);
        else
            HandlePlaneDrag(m_dragX, m_dragY);
        RenderCurrentFrameDirect(hWnd);
        handled = true;
        return 0;

    case WM_SETCURSOR:
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        handled = true;
        return TRUE;

    case WM_MOUSEMOVE:
        if (m_isDragging)
        {
            if ((GetKeyState(VK_LBUTTON) & 0x8000) == 0 && (wParam & MK_LBUTTON) == 0)
            {
                ReleaseCapture();
                m_isDragging = false;
                m_dragPart = DragPart::None;
                m_hasTriSmooth = false;
                RenderCurrentFrameDirect(hWnd);
                HWND hParent = GetParent(hWnd);
                if (hParent)
                {
                    UI::CoolPickerWindow* pWin = (UI::CoolPickerWindow*)GetWindowLongPtr(hParent, DWLP_USER);
                    if (pWin) pWin->UpdateRamps(true);
                }
                handled = true;
                return 0;
            }

            m_dragX = GET_X_LPARAM(lParam);
            m_dragY = GET_Y_LPARAM(lParam);
            if (m_state && m_state->GetCanvasMode() == Model::CanvasMode::TriCircle)
                HandleTriDrag(m_dragX, m_dragY);
            else
                HandlePlaneDrag(m_dragX, m_dragY);
            RenderCurrentFrameDirect(hWnd);
            handled = true;
            return 0;
        }
        break;

    case WM_CAPTURECHANGED:
        if (m_isDragging && (HWND)lParam != hWnd)
        {
            m_isDragging = false;
            m_dragPart = DragPart::None;
            m_hasTriSmooth = false;
            RenderCurrentFrameDirect(hWnd);
            handled = true;
            return 0;
        }
        break;

    case WM_LBUTTONUP:
        if (m_isDragging)
        {
            ReleaseCapture();
            m_isDragging = false;
            m_dragPart = DragPart::None;
            m_hasTriSmooth = false;
            m_directMarkerX = m_directMarkerY = -1;
            m_directWheelX = m_directWheelY = -1;
            m_directTriX = m_directTriY = -1;
            RenderCurrentFrameDirect(hWnd);

            HWND hParent = GetParent(hWnd);
            if (hParent)
            {
                UI::CoolPickerWindow* pWin = (UI::CoolPickerWindow*)GetWindowLongPtr(hParent, DWLP_USER);
                if (pWin)
                {
                    pWin->UpdateRamps(true);
                }
            }
            handled = true;
            return 0;
        }
        break;

    default:
        break;
    }

    return 0;
}

} // namespace Views
} // namespace CoolPicker3

#include "MaxColPickAdapter.h"
#include "HostColorCache.h"
#include "HostSwatchLookup.h"
#include "UI/CoolPickerWindow.h"
#include "UI/PickerCustomControls.h"
#include "UI/PickerSettingsStore.h"
#include "Math/ColorSpaceUtil.h"
#include "Common/Version.h"
#include "Common/DebugLog.h"
#include <notify.h>
#include <custcont.h>
#include <cmath>
#include <algorithm>

namespace CoolPicker3 {
namespace MaxBridge {

#if MAX_RELEASE >= 29000
class CoolPicker3ModelessWrapper2027;
static std::vector<CoolPicker3ModelessWrapper2027*> s_activeWrappers2027;
#else
class CoolPicker3ModelessWrapper;
static std::vector<CoolPicker3ModelessWrapper*> s_activeWrappers;
#endif



static inline bool ShouldBypassColorManagement(ColorContext ctx)
{
#if MAX_RELEASE >= 26000
    return (ctx == ColorContext::COLOR_SPACE_CONTEXT_DATA ||
            ctx == ColorContext::COLOR_SPACE_CONTEXT_SRGB);
#else
    (void)ctx;
    return false;
#endif
}

static AColor WorkingToDisplayExactAColor(const AColor& workCol, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
{
    if (ShouldBypassColorManagement(ctx))
    {
        return workCol;
    }
    float wr = workCol.r, wg = workCol.g, wb = workCol.b;
    float convR = 0.0f, convG = 0.0f, convB = 0.0f;
    if (CoolPicker3::ColorSpace::TryConvertWithColorPipeline(wr, wg, wb, false, &convR, &convG, &convB))
    {
        return AColor(convR, convG, convB, workCol.a);
    }
    return AColor(
        CoolPicker3::ColorSpace::LinearToDisplayGamma22(wr),
        CoolPicker3::ColorSpace::LinearToDisplayGamma22(wg),
        CoolPicker3::ColorSpace::LinearToDisplayGamma22(wb),
        workCol.a
    );
}

static AColor DisplayToWorkingAColor(const AColor& acol, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
{
    if (ShouldBypassColorManagement(ctx))
    {
        return acol;
    }
    float wr = acol.r, wg = acol.g, wb = acol.b;
    if (CoolPicker3::ColorSpace::TryConvertWithColorPipeline(acol.r, acol.g, acol.b, true, &wr, &wg, &wb))
    {
        return AColor(wr, wg, wb, acol.a);
    }
    wr = CoolPicker3::ColorSpace::DisplayToLinearGamma22(acol.r);
    wg = CoolPicker3::ColorSpace::DisplayToLinearGamma22(acol.g);
    wb = CoolPicker3::ColorSpace::DisplayToLinearGamma22(acol.b);
    return AColor(wr, wg, wb, acol.a);
}

static AColor DisplayToWorkingAColor(COLORREF col, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
{
    AColor acol(GetRValue(col) / 255.0f, GetGValue(col) / 255.0f, GetBValue(col) / 255.0f, 1.0f);
    return DisplayToWorkingAColor(acol, ctx);
}

static COLORREF DisplayToWorking(COLORREF col, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
{
    AColor acol = DisplayToWorkingAColor(col, ctx);
    return CoolPicker3::ColorSpace::Float01ToRgb(acol.r, acol.g, acol.b);
}

static COLORREF WorkingToDisplayAColor(const AColor& workCol, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
{
    if (ShouldBypassColorManagement(ctx))
    {
        return CoolPicker3::ColorSpace::Float01ToRgb(workCol.r, workCol.g, workCol.b);
    }
    float convR = 0.0f, convG = 0.0f, convB = 0.0f;
    if (CoolPicker3::ColorSpace::TryConvertWithColorPipeline(workCol.r, workCol.g, workCol.b, false, &convR, &convG, &convB))
    {
        return CoolPicker3::ColorSpace::Float01ToRgb(convR, convG, convB);
    }
    return CoolPicker3::ColorSpace::ConvertWorkingFloatToDisplayRgb(workCol.r, workCol.g, workCol.b, false);
}

static COLORREF WorkingToDisplay(COLORREF col, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
{
    return WorkingToDisplayAColor(AColor(GetRValue(col) / 255.0f, GetGValue(col) / 255.0f, GetBValue(col) / 255.0f, 1.0f), ctx);
}

static inline void SafeRedrawViews(bool interactive = false)
{
    Interface* ip = GetCOREInterface();
    if (ip)
    {
        ip->RedrawViews(ip->GetTime(), interactive ? REDRAW_INTERACTIVE : REDRAW_NORMAL);
    }
}

#if MAX_RELEASE >= 29000
// =============================================================================
// 3ds Max 2027 SDK Bridge (ColorPickerCallback + ColorPicker::Flags + ColorContext)
// =============================================================================
class CoolPicker3ModelessWrapper2027 : public ColorPicker, public UI::ICoolPickerListener, public Model::IColorObserver {
private:
    UI::CoolPickerWindow* m_pWin = nullptr;
    HWND m_hOwner = nullptr;
    ColorPickerCallback* m_pCallback = nullptr;
    IPoint2 m_pos = IPoint2(0, 0);
    std::wstring m_title;
    bool m_isUpdatingMax = false;
    AColor m_origAColor = AColor(0.0f, 0.0f, 0.0f, 1.0f);
    ColorContext m_colorContext = ColorContext::COLOR_SPACE_CONTEXT_NONE;

    void AttachWindow()
    {
        if (!m_pWin) return;
        m_pWin->SetListener(this);
        if (m_pWin->GetState())
        {
            m_pWin->GetState()->AddObserver(this);
        }
    }

    static void OnMaxSceneResetNotify(void* param, NotifyInfo* /*info*/)
    {
        auto* wrapper = static_cast<CoolPicker3ModelessWrapper2027*>(param);
        if (wrapper) wrapper->OnSceneReset();
    }

    void OnSceneReset()
    {
        LogPicker(L"[Adapter2027] OnSceneReset: Detaching callback, unhooking and hiding window");
        m_pCallback = nullptr;
        CoolPicker3::UI::UninstallModelessKeyboardHook();
        if (m_pWin && m_pWin->GetHwnd() && ::IsWindow(m_pWin->GetHwnd()))
        {
            ::ShowWindow(m_pWin->GetHwnd(), SW_HIDE);
        }
    }

public:
    CoolPicker3ModelessWrapper2027(HWND hOwner, const AColor& initColor, ColorPicker::Flags /*flags*/, IPoint2* rp, ColorPickerCallback* cb, const wchar_t* name, ColorContext ctx)
        : m_hOwner(hOwner), m_pCallback(cb), m_origAColor(initColor), m_colorContext(ctx)
    {
        if (rp) m_pos = *rp;
        if (name) m_title = name;

        COLORREF displayColor = WorkingToDisplayAColor(initColor, m_colorContext);
        POINT pt = { m_pos.x, m_pos.y };
        POINT* pPt = (rp && (rp->x != 0 || rp->y != 0)) ? &pt : nullptr;

        UI::CoolPickerWindow* cached = UI::CoolPickerWindow::GetCachedInstance();
        if (cached && ::IsWindow(cached->GetHwnd()))
        {
            m_pWin = cached;
            AttachWindow();
            m_pWin->PrepareForReuse(m_hOwner, displayColor, m_title.c_str(), pPt, false);
        }
        else
        {
            m_pWin = UI::CoolPickerWindow::CreateModeless(m_hOwner, displayColor, m_title.c_str(), pPt, false);
            AttachWindow();
        }

        if (m_pWin && m_pWin->GetState())
        {
            AColor dispACol = WorkingToDisplayExactAColor(initColor, m_colorContext);
            m_pWin->GetState()->SetOriginalAColor(dispACol);
            m_pWin->GetState()->SetAColorExact(dispACol, Model::ColorChangeSource::ExternalMax);
        }

        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_RESET);
        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_NEW);
        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_FILE_PRE_OPEN);
        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_SHUTDOWN);
        s_activeWrappers2027.push_back(this);
    }

    void UnregisterAllNotifications()
    {
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_RESET);
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_NEW);
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_FILE_PRE_OPEN);
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_SHUTDOWN);
    }

    ~CoolPicker3ModelessWrapper2027() override
    {
        UnregisterAllNotifications();
        s_activeWrappers2027.erase(std::remove(s_activeWrappers2027.begin(), s_activeWrappers2027.end(), this), s_activeWrappers2027.end());
        if (m_pWin)
        {
            m_pWin->SetListener(nullptr);
            if (m_pWin->GetState()) m_pWin->GetState()->RemoveObserver(this);
            HWND hWnd = m_pWin->GetHwnd();
            if (hWnd && ::IsWindow(hWnd)) ::ShowWindow(hWnd, SW_HIDE);
            m_pWin = nullptr;
        }
    }

    // UI::ICoolPickerListener
    void OnColorConfirmed(COLORREF /*color*/) override
    {
        if (m_isUpdatingMax || !m_pCallback) return;
        m_isUpdatingMax = true;
        if (m_pWin && m_pWin->GetState())
        {
            AColor workACol = DisplayToWorkingAColor(m_pWin->GetState()->GetAColor(), m_colorContext);
            workACol.a = m_origAColor.a;
            try
            {
                m_pCallback->ColorChanged(workACol, TRUE);
                m_pCallback->OnOK();
            }
            catch (...)
            {
                LogPicker(L"[Adapter2027] Exception intercepted in OnColorConfirmed");
            }
        }
        SafeRedrawViews(false);
        m_isUpdatingMax = false;
    }

    void OnColorCancelled(COLORREF /*color*/) override
    {
        if (m_isUpdatingMax || !m_pCallback) return;
        m_isUpdatingMax = true;
        try
        {
            m_pCallback->ColorChanged(m_origAColor, TRUE);
            m_pCallback->OnCancel();
        }
        catch (...)
        {
            LogPicker(L"[Adapter2027] Exception intercepted in OnColorCancelled");
        }
        SafeRedrawViews(false);
        m_isUpdatingMax = false;
    }

    void OnWindowClosing(POINT lastPos) override
    {
        m_pos = IPoint2(lastPos.x, lastPos.y);
        if (m_pCallback)
        {
            ColorPickerCallback* cb = m_pCallback;
            m_pCallback = nullptr;
            try { cb->BeingDestroyed(m_pos); }
            catch (...) { LogPicker(L"[Adapter2027] Exception intercepted in BeingDestroyed"); }
        }
    }

    // Model::IColorObserver
    void OnColorChanged(const Model::ColorState& state, Model::ColorChangeSource source) override
    {
        if (source == Model::ColorChangeSource::ExternalMax || !m_pCallback || m_isUpdatingMax) return;
        m_isUpdatingMax = true;
        AColor workACol = DisplayToWorkingAColor(state.GetAColor(), m_colorContext);
        workACol.a = m_origAColor.a;
        try
        {
            m_pCallback->ColorChanged(workACol, FALSE);
        }
        catch (...)
        {
            LogPicker(L"[Adapter2027] Exception intercepted in OnColorChanged");
        }
        SafeRedrawViews(true);
        m_isUpdatingMax = false;
    }
    void OnModeChanged(const Model::ColorState&) override {}
    void OnRangeChanged(const Model::ColorState&) override {}

    // 3ds Max 2027 ColorPicker interface
    void ModifyColor(const AColor& color, ColorPicker::Flags /*flags*/) override
    {
        if (m_isUpdatingMax || ::GetCapture() != nullptr) return;
        if (m_pWin && m_pWin->GetState())
        {
            AColor dispACol = WorkingToDisplayExactAColor(color, m_colorContext);
            AColor curACol = m_pWin->GetState()->GetAColor();
            if (fabsf(dispACol.r - curACol.r) < 0.0005f &&
                fabsf(dispACol.g - curACol.g) < 0.0005f &&
                fabsf(dispACol.b - curACol.b) < 0.0005f)
            {
                return;
            }
            m_pWin->GetState()->SetAColorExact(dispACol, Model::ColorChangeSource::ExternalMax);
        }
    }

    void SetNewColor(const AColor& color, ColorPicker::Flags flags) override
    {
        SetNewColor(color, flags, m_title.c_str(), m_colorContext);
    }

    void SetNewColor(const AColor& color, ColorPicker::Flags /*flags*/, const wchar_t* name, ColorContext context) override
    {
        m_colorContext = context;
        m_origAColor = color;
        if (name) SetName(name);
        if (m_pWin && m_pWin->GetState())
        {
            AColor dispACol = WorkingToDisplayExactAColor(color, m_colorContext);
            m_pWin->GetState()->SetOriginalAColor(dispACol);
            m_pWin->GetState()->SetAColorExact(dispACol, Model::ColorChangeSource::ExternalMax);
        }
    }

    void SetName(const wchar_t* name) override
    {
        if (name) m_title = name;
        if (m_pWin && m_pWin->GetHwnd() && ::IsWindow(m_pWin->GetHwnd()))
        {
            std::wstring fullTitle = std::wstring(COOLPICKER_BUILD_NAME);
            if (!m_title.empty()) fullTitle += L" - " + m_title;
            ::SetWindowTextW(m_pWin->GetHwnd(), fullTitle.c_str());
        }
    }

    bool InColorSamplerMode() const override { return false; }
    IPoint2 GetPosition() const override { return m_pos; }

    RECT GetRect() const override
    {
        RECT rc = { 0, 0, 0, 0 };
        if (m_pWin && m_pWin->GetHwnd()) GetWindowRect(m_pWin->GetHwnd(), &rc);
        return rc;
    }

    void RefreshUI() override
    {
        if (m_pWin && m_pWin->GetHwnd()) InvalidateRect(m_pWin->GetHwnd(), nullptr, FALSE);
    }

    BaseInterface* GetInterface(Interface_ID /*id*/) override { return nullptr; }

    AColor GetAColor() const
    {
        if (!m_pWin || !m_pWin->GetState()) return m_origAColor;
        AColor w = DisplayToWorkingAColor(m_pWin->GetState()->GetAColor(), m_colorContext);
        w.a = m_origAColor.a;
        return w;
    }

    void Destroy() { delete this; }
};

INT_PTR LaunchModal2027(HWND hwndOwner, AColor& initColor, ColorPicker::Flags /*flags*/, IPoint2* rp, ColorPickerCallback* pCallback, const wchar_t* name, ColorContext context)
{
    AColor initDispACol = WorkingToDisplayExactAColor(initColor, context);
    AColor resultDispACol = initDispACol;
    POINT pt = { rp ? rp->x : 0, rp ? rp->y : 0 };
    INT_PTR res = UI::CoolPickerWindow::LaunchModalAColor(hwndOwner, initDispACol, name, &resultDispACol, rp ? &pt : nullptr);
    if (res == IDOK)
    {
        AColor workCol = DisplayToWorkingAColor(resultDispACol, context);
        workCol.a = initColor.a;
        initColor = workCol;
        if (rp) *rp = IPoint2(pt.x, pt.y);
        if (pCallback)
        {
            try { pCallback->ColorChanged(initColor, TRUE); }
            catch (...) { LogPicker(L"[Adapter2027] Exception intercepted in LaunchModal2027 callback"); }
        }
    }
    return res;
}

ColorPicker* LaunchModeless2027(HWND hwndOwner, const AColor& initColor, ColorPicker::Flags flags, IPoint2* rp, ColorPickerCallback* pCallback, const wchar_t* name, ColorContext context, BOOL /*bModal*/)
{
    return new CoolPicker3ModelessWrapper2027(hwndOwner, initColor, flags, rp, pCallback, name, context);
}

void CleanupAllNotifications()
{
    for (auto* w : s_activeWrappers2027)
    {
        if (w) w->UnregisterAllNotifications();
    }
    s_activeWrappers2027.clear();
}

#else // MAX_RELEASE < 29000

static inline void DispatchColorChanged(HSVCallback* cb, const AColor& workACol, DWORD dwordCol, BOOL buttonUp, HWND hSwatch = nullptr)
{
    if (cb)
    {
        try
        {
            cb->ColorChanged(dwordCol, buttonUp);
        }
        catch (...)
        {
            LogPicker(L"[Adapter] Exception intercepted in cb->ColorChanged(DWORD)");
        }
        try
        {
            cb->ColorChanged(workACol, buttonUp);
        }
        catch (...)
        {
            LogPicker(L"[Adapter] Exception intercepted in cb->ColorChanged(AColor)");
        }
    }
    if (hSwatch && ::IsWindow(hSwatch) && IsValidHostColorSwatch(hSwatch))
    {
        try
        {
            IColorSwatch* sw = GetIColorSwatch(hSwatch);
            if (sw)
            {
                sw->SetAColor(workACol, TRUE);
                ReleaseIColorSwatch(sw);
            }
        }
        catch (...)
        {
            LogPicker(L"[Adapter] Exception intercepted in sw->SetAColor");
        }
    }
}

// ============================================================================
// Callback Memory Introspection (Resolve Float Color from Host Control)
// ============================================================================

static bool ScanCandidateForColor(void* pObj, int rInit, int gInit, int bInit, DWORD initColor, AColor& outCol, int ci)
{
    if (!pObj) return false;
    __try
    {
        char* pByte = (char*)pObj;
        for (size_t off = 0; off <= 0x240; off += 4)
        {
            float* pF = (float*)(pByte + off);
            if (pF[0] >= 0.0f && pF[0] <= 10.0f &&
                pF[1] >= 0.0f && pF[1] <= 10.0f &&
                pF[2] >= 0.0f && pF[2] <= 10.0f)
            {
                if (pF[0] == 0.0f && pF[1] == 0.0f && pF[2] == 0.0f && initColor != 0) continue;

                int rTest = (int)(pF[0] * 255.0f + 0.5f);
                int gTest = (int)(pF[1] * 255.0f + 0.5f);
                int bTest = (int)(pF[2] * 255.0f + 0.5f);

                if (rTest == rInit && gTest == gInit && bTest == bInit)
                {
                    outCol = AColor(pF[0], pF[1], pF[2], 1.0f);
                    LogPicker(L"[Adapter] TryGetAColorFromCallback: SUCCESS MATCH at cand[%d]=%p + 0x%IX: (%.6f, %.6f, %.6f)",
                        ci, pByte, off, outCol.r, outCol.g, outCol.b);
                    return true;
                }
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        // Safe to ignore: unmapped page boundary on this individual candidate
    }
    return false;
}

static bool TryGetAColorFromCallback(HSVCallback* cb, DWORD initColor, AColor& outCol)
{
    LogPicker(L"[Adapter] TryGetAColorFromCallback: ENTER, cb=%p, initColor=0x%08X", cb, initColor);
    if (!cb)
    {
        LogPicker(L"[Adapter] TryGetAColorFromCallback: cb is null");
        return false;
    }
    __try
    {
        void* vtable = *(void**)cb;
        LogPicker(L"[Adapter] cb=%p, vtable=%p", cb, vtable);

        void* candidatePointers[48] = { (void*)cb };
        int candCount = 1;

        for (int i = 0; i < 24 && candCount < 32; ++i)
        {
            void* ptr = ((void**)cb)[i];
            if (ptr && (ULONG_PTR)ptr > 0x10000 && (ULONG_PTR)ptr < 0x7FFFFFFFFFF0)
            {
                bool dup = false;
                for (int c = 0; c < candCount; ++c) {
                    if (candidatePointers[c] == ptr) { dup = true; break; }
                }
                if (!dup) candidatePointers[candCount++] = ptr;
            }
        }

        int baseCount = (candCount < 5) ? candCount : 5;
        for (int b = 1; b < baseCount && candCount < 40; ++b)
        {
            void** pBase = (void**)candidatePointers[b];
            for (int j = 0; j < 8 && candCount < 40; ++j)
            {
                void* ptr2 = pBase[j];
                if (ptr2 && (ULONG_PTR)ptr2 > 0x10000 && (ULONG_PTR)ptr2 < 0x7FFFFFFFFFF0)
                {
                    bool dup = false;
                    for (int c = 0; c < candCount; ++c) {
                        if (candidatePointers[c] == ptr2) { dup = true; break; }
                    }
                    if (!dup) candidatePointers[candCount++] = ptr2;
                }
            }
        }

        int rInit = GetRValue(initColor);
        int gInit = GetGValue(initColor);
        int bInit = GetBValue(initColor);

        for (int ci = 0; ci < candCount; ++ci)
        {
            if (ScanCandidateForColor(candidatePointers[ci], rInit, gInit, bInit, initColor, outCol, ci))
            {
                return true;
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        LogPicker(L"[Adapter] TryGetAColorFromCallback: EXCEPTION intercepted");
    }
    LogPicker(L"[Adapter] TryGetAColorFromCallback: FAILED TO MATCH");
    return false;
}

struct InitialColorResult {
    AColor workCol;
    COLORREF dispCol;
    HWND hSwatchWnd;
};

static InitialColorResult ResolveInitialColor(HWND hOwner, DWORD initColor, IPoint2* spos, HSVCallback* cb, const wchar_t* paramName = nullptr)
{
    LogPicker(L"[Adapter] ResolveInitialColor ENTER: hOwner=%p, initColor=0x%08X (R=%d,G=%d,B=%d), spos=%p, cb=%p, name=%s",
        hOwner, initColor, GetRValue(initColor), GetGValue(initColor), GetBValue(initColor), spos, cb, paramName ? paramName : L"null");

    HWND hSwatchFound = FindColorSwatchInHierarchy(hOwner, spos);
    ULONGLONG now = GetTickCount64();
    std::wstring pName = paramName ? paramName : L"";

    // Fast-path: Check if context is AutoCAD ACI palette (which uses raw 8-bit display colors with no gamma)
    if (IsAutoCadPaletteContext(hOwner))
    {
        COLORREF dispCol = initColor;
        AColor workCol = DisplayToWorkingAColor(dispCol);
        LogPicker(L"[Adapter] ResolveInitialColor: AUTOCAD context: disp=0x%08X (R=%d,G=%d,B=%d)",
            dispCol, GetRValue(dispCol), GetGValue(dispCol), GetBValue(dispCol));
        RecordPickedColor(dispCol, workCol, initColor, hOwner, cb, paramName);
        return { workCol, dispCol, hSwatchFound };
    }

    // Check if context is 3ds Max Object Color dialog (3ds Max palette tab or Custom Colors)
    // 3ds Max stores DWORDs in linear working space.
    if (FindObjectColorDialog(hOwner) != nullptr)
    {
        const auto& historyCache = GetColorHistoryCache();
        for (int i = (int)historyCache.size() - 1; i >= 0; --i)
        {
            const auto& entry = historyCache[i];
            if (IsWithinDwordTolerance(entry.workDword, initColor))
            {
                LogPicker(L"[Adapter] ResolveInitialColor: 3ds Max palette MATCHED MEMORY CACHE: disp=0x%08X (R=%d,G=%d,B=%d), work=(%.6f,%.6f,%.6f)",
                    entry.dispColor, GetRValue(entry.dispColor), GetGValue(entry.dispColor), GetBValue(entry.dispColor),
                    entry.workACol.r, entry.workACol.g, entry.workACol.b);
                return { entry.workACol, entry.dispColor, hSwatchFound };
            }
        }
        COLORREF dispCol = WorkingToDisplay(initColor);
        AColor workCol = AColor(GetRValue(initColor) / 255.0f, GetGValue(initColor) / 255.0f, GetBValue(initColor) / 255.0f, 1.0f);
        LogPicker(L"[Adapter] ResolveInitialColor: 3ds Max palette context: linear=0x%08X -> disp=0x%08X (R=%d,G=%d,B=%d)",
            initColor, dispCol, GetRValue(dispCol), GetGValue(dispCol), GetBValue(dispCol));
        RecordPickedColor(dispCol, workCol, initColor, hOwner, cb, paramName);
        return { workCol, dispCol, hSwatchFound };
    }

    // Step 1 (Authoritative SDK source): Check verified host IColorSwatch FIRST before any heuristics/cache
    AColor foundCol;
    if (hSwatchFound && IsValidHostColorSwatch(hSwatchFound))
    {
        IColorSwatch* sw = GetIColorSwatch(hSwatchFound);
        if (sw)
        {
            foundCol = sw->GetAColor();
            ReleaseIColorSwatch(sw);
            if (IsWithinDwordTolerance(foundCol.toRGB(), initColor))
            {
                COLORREF dispCol = WorkingToDisplayAColor(foundCol);
                LogPicker(L"[Adapter] ResolveInitialColor: MATCHED via authoritative IColorSwatch (%p): disp=0x%08X (R=%d,G=%d,B=%d), work=(%.6f,%.6f,%.6f)",
                    hSwatchFound, dispCol, GetRValue(dispCol), GetGValue(dispCol), GetBValue(dispCol),
                    foundCol.r, foundCol.g, foundCol.b);
                RecordPickedColor(dispCol, foundCol, initColor, hOwner, cb, paramName);
                return { foundCol, dispCol, hSwatchFound };
            }
        }
    }

    // Step 2: Check in-memory cache with strict identity match (same callback, or same owner + same paramName)
    const auto& historyCache = GetColorHistoryCache();
    for (int i = (int)historyCache.size() - 1; i >= 0; --i)
    {
        const auto& entry = historyCache[i];
        bool cbMatch = (cb != nullptr && entry.pCallback == cb);
        bool ownerAndNameMatch = (hOwner != nullptr && entry.hOwner == hOwner && !pName.empty() && entry.paramName == pName);
        if (cbMatch || ownerAndNameMatch)
        {
            if (IsWithinDwordTolerance(entry.workDword, initColor))
            {
                LogPicker(L"[Adapter] ResolveInitialColor: MATCHED MEMORY CACHE by %s: disp=0x%08X (R=%d,G=%d,B=%d), work=(%.6f,%.6f,%.6f)",
                    cbMatch ? L"callback" : L"owner+name", entry.dispColor, GetRValue(entry.dispColor), GetGValue(entry.dispColor), GetBValue(entry.dispColor),
                    entry.workACol.r, entry.workACol.g, entry.workACol.b);
                return { entry.workACol, entry.dispColor, hSwatchFound };
            }
        }
    }

    // Step 3: Check PERSISTENT INI CACHE by paramName (only when name is known)
    std::wstring iniPath = GetColorCacheIniPath();
    wchar_t buf[256] = { 0 };
    COLORREF cDisp = 0; AColor cWork; DWORD cDw = 0; std::wstring cName;
    if (!pName.empty())
    {
        wchar_t keyParam[128];
        swprintf_s(keyParam, L"Param_%s", pName.c_str());
        buf[0] = 0;
        MaxSDK::Util::GetPrivateProfileString(L"ColorCache", keyParam, L"", buf, 256, iniPath.c_str());
        if (ParseColorCacheVal(buf, cDisp, cWork, cDw, cName))
        {
            if (IsWithinDwordTolerance(cDw, initColor))
            {
                LogPicker(L"[Adapter] ResolveInitialColor: MATCHED PERSISTENT INI by %s (tol<=1): disp=0x%08X (R=%d,G=%d,B=%d), work=(%.6f,%.6f,%.6f)",
                    keyParam, cDisp, GetRValue(cDisp), GetGValue(cDisp), GetBValue(cDisp), cWork.r, cWork.g, cWork.b);
                return { cWork, cDisp, hSwatchFound };
            }
        }
    }

    // Step 4: Deep inspection of cb in memory (fallback when no host IColorSwatch was found)
    if (TryGetAColorFromCallback(cb, initColor, foundCol))
    {
        COLORREF dispCol = WorkingToDisplayAColor(foundCol);
        LogPicker(L"[Adapter] ResolveInitialColor: MATCHED via TryGetAColorFromCallback: disp=0x%08X (R=%d,G=%d,B=%d), work=(%.6f,%.6f,%.6f)",
            dispCol, GetRValue(dispCol), GetGValue(dispCol), GetBValue(dispCol),
            foundCol.r, foundCol.g, foundCol.b);
        RecordPickedColor(dispCol, foundCol, initColor, hOwner, cb, paramName);
        return { foundCol, dispCol, hSwatchFound };
    }

    // Step 6: Fallback standard decode
    // In OCIO mode, initColor sent from host controls/materials is often already in linear working space.
    // Convert it to Display sRGB so the UI sliders and triangle show the intended visually matched color!
    foundCol = AColor(GetRValue(initColor) / 255.0f, GetGValue(initColor) / 255.0f, GetBValue(initColor) / 255.0f, 1.0f);
    COLORREF dispCol = WorkingToDisplayAColor(foundCol);
    LogPicker(L"[Adapter] ResolveInitialColor: FALLBACK to standard decode: linear=(%.4f,%.4f,%.4f) -> disp=0x%08X (R=%d,G=%d,B=%d)",
        foundCol.r, foundCol.g, foundCol.b, dispCol, GetRValue(dispCol), GetGValue(dispCol), GetBValue(dispCol));
    RecordPickedColor(dispCol, foundCol, initColor, hOwner, cb, paramName);
    return { foundCol, dispCol, hSwatchFound };
}

// ============================================================================
// CoolPicker3ModelessWrapper (3ds Max ColorPicker Bridge)
// ============================================================================

class CoolPicker3ModelessWrapper : public ColorPicker, public Model::IColorObserver, public UI::ICoolPickerListener {
private:
    UI::CoolPickerWindow* m_pWin = nullptr;
    HSVCallback* m_pCallback = nullptr;
    IPoint2 m_pos = IPoint2(0, 0);
    HWND m_hOwner = nullptr;
    HWND m_hSwatchWnd = nullptr;
    std::wstring m_title;
    bool m_isUpdatingMax = false;
    bool m_isObjColor = false;
    bool m_isAColor = true;
    bool m_hasPendingDiskPersist = false;
    AColor m_origAColor = AColor(0.0f, 0.0f, 0.0f, 1.0f);
    DWORD m_origDword = 0;
    ColorContext m_colorContext = ColorContext::COLOR_SPACE_CONTEXT_NONE;

    HWND GetOrFindSwatchWnd()
    {
        if (m_hSwatchWnd && ::IsWindow(m_hSwatchWnd) && IsValidHostColorSwatch(m_hSwatchWnd))
        {
            return m_hSwatchWnd;
        }
        m_hSwatchWnd = nullptr;
        return nullptr;
    }

    void AttachWindow()
    {
        if (!m_pWin) return;
        m_pWin->SetListener(this);
        if (m_pWin->GetState())
        {
            m_pWin->GetState()->AddObserver(this);
        }
    }

    void FlushPendingColorPersist()
    {
        if (!m_hasPendingDiskPersist || !m_pWin || !m_pWin->GetState()) return;
        AColor dispACol = m_pWin->GetState()->GetAColor();
        COLORREF dispCol = m_pWin->GetState()->GetSrgb();
        AColor workingACol = DisplayToWorkingAColor(dispACol, m_colorContext);
        DWORD workingDword = workingACol.toRGB();
        RecordPickedColor(dispCol, workingACol, workingDword, m_hOwner, m_pCallback, m_title.c_str(), true);
        m_hasPendingDiskPersist = false;
    }

    bool IsAutoCadPaletteContext() const
    {
        HWND hTarget = (m_hOwner && ::IsWindow(m_hOwner)) ? m_hOwner : (m_pWin ? m_pWin->GetHwnd() : nullptr);
        return CoolPicker3::MaxBridge::IsAutoCadPaletteContext(hTarget);
    }

    bool IsAnyObjectColorDialog() const
    {
        if (m_isObjColor) return true;
        HWND hTarget = (m_hOwner && ::IsWindow(m_hOwner)) ? m_hOwner : (m_pWin ? m_pWin->GetHwnd() : nullptr);
        if (FindObjectColorDialog(hTarget) != nullptr) return true;
        if (!m_title.empty() && (m_title == L"Modify Color" || m_title == L"Add Color")) return true;
        return false;
    }

    CoolPicker3ModelessWrapper(HWND hOwner, const AColor& initColor, COLORREF displayColor, IPoint2* spos, HSVCallback* cb, const MCHAR* name, BOOL isObjColor, bool isAColor, HWND hSwatchWnd = nullptr, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
        : m_hOwner(hOwner), m_hSwatchWnd(hSwatchWnd), m_pCallback(cb), m_isObjColor(isObjColor != 0), m_isAColor(isAColor),
          m_origAColor(initColor), m_origDword(const_cast<AColor&>(initColor).toRGB()), m_colorContext(ctx)
    {
        if (!m_hSwatchWnd)
        {
            m_hSwatchWnd = FindColorSwatchInHierarchy(m_hOwner, spos);
        }
        if (m_hSwatchWnd || (!m_isObjColor && !IsAutoCadPaletteContext()))
        {
            m_isAColor = true;
        }

        LogPicker(L"[Adapter] ModelessWrapper ctor: isACol=%d, swWnd=%p, work=(%.4f,%.4f,%.4f) -> dispColor=0x%08X (R=%d,G=%d,B=%d), isObjColor=%d, name=%s",
            m_isAColor ? 1 : 0, m_hSwatchWnd, initColor.r, initColor.g, initColor.b, displayColor, GetRValue(displayColor), GetGValue(displayColor), GetBValue(displayColor), m_isObjColor ? 1 : 0, name ? name : L"null");
        if (spos) m_pos = *spos;
        if (name) m_title = name;

        POINT pt = { m_pos.x, m_pos.y };
        POINT* pPt = (spos && (spos->x != 0 || spos->y != 0)) ? &pt : nullptr;

        UI::CoolPickerWindow* cached = UI::CoolPickerWindow::GetCachedInstance();
        if (cached && ::IsWindow(cached->GetHwnd()))
        {
            m_pWin = cached;
            AttachWindow();
            m_pWin->PrepareForReuse(m_hOwner, displayColor, m_title.c_str(), pPt, m_isObjColor);
        }
        else
        {
            m_pWin = UI::CoolPickerWindow::CreateModeless(m_hOwner, displayColor, m_title.c_str(), pPt, m_isObjColor);
            AttachWindow();
        }

        if (m_isAColor && m_pWin && m_pWin->GetState())
        {
            AColor dispACol = WorkingToDisplayExactAColor(initColor, m_colorContext);
            m_pWin->GetState()->SetOriginalAColor(dispACol);
            m_pWin->GetState()->SetAColorExact(dispACol, Model::ColorChangeSource::ExternalMax);
        }

        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_RESET);
        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_NEW);
        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_FILE_PRE_OPEN);
        RegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_SHUTDOWN);
        s_activeWrappers.push_back(this);
    }

    static void OnMaxSceneResetNotify(void* param, NotifyInfo* /*info*/)
    {
        CoolPicker3ModelessWrapper* wrapper = static_cast<CoolPicker3ModelessWrapper*>(param);
        if (wrapper)
        {
            wrapper->OnSceneReset();
        }
    }

    void OnSceneReset()
    {
        LogPicker(L"[Adapter] OnSceneReset: Detaching callback, unhooking and hiding window");
        m_pCallback = nullptr;
        CoolPicker3::UI::UninstallModelessKeyboardHook();
        if (m_pWin && m_pWin->GetHwnd() && ::IsWindow(m_pWin->GetHwnd()))
        {
            ::ShowWindow(m_pWin->GetHwnd(), SW_HIDE);
        }
    }

public:
    CoolPicker3ModelessWrapper(HWND hOwner, const AColor& initColor, IPoint2* spos, HSVCallback* cb, const MCHAR* name, BOOL isObjColor = FALSE, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
        : CoolPicker3ModelessWrapper(hOwner, initColor, WorkingToDisplayAColor(initColor, ctx), spos, cb, name, isObjColor, true, FindColorSwatchInHierarchy(hOwner, spos), ctx)
    {
    }

    CoolPicker3ModelessWrapper(HWND hOwner, DWORD initColor, IPoint2* spos, HSVCallback* cb, const MCHAR* name, BOOL isObjColor, const InitialColorResult& res, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
        : CoolPicker3ModelessWrapper(hOwner, res.workCol, res.dispCol, spos, cb, name, isObjColor, !isObjColor && !CoolPicker3::MaxBridge::IsAutoCadPaletteContext(hOwner), res.hSwatchWnd, ctx)
    {
    }

    CoolPicker3ModelessWrapper(HWND hOwner, DWORD initColor, IPoint2* spos, HSVCallback* cb, const MCHAR* name, BOOL isObjColor = FALSE, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE)
        : CoolPicker3ModelessWrapper(hOwner, initColor, spos, cb, name, isObjColor, ResolveInitialColor(hOwner, initColor, spos, cb, name), ctx)
    {
    }

    void UnregisterAllNotifications()
    {
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_RESET);
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_PRE_NEW);
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_FILE_PRE_OPEN);
        UnRegisterNotification(OnMaxSceneResetNotify, this, NOTIFY_SYSTEM_SHUTDOWN);
    }

    ~CoolPicker3ModelessWrapper() override
    {
        UnregisterAllNotifications();
        s_activeWrappers.erase(std::remove(s_activeWrappers.begin(), s_activeWrappers.end(), this), s_activeWrappers.end());

        FlushPendingColorPersist();
        if (m_pWin)
        {
            m_pWin->SetListener(nullptr);
            if (m_pWin->GetState())
            {
                m_pWin->GetState()->RemoveObserver(this);
            }
            HWND hWnd = m_pWin->GetHwnd();
            if (hWnd && ::IsWindow(hWnd))
            {
                ::ShowWindow(hWnd, SW_HIDE);
            }
            m_pWin = nullptr;
        }
    }

    void CommitOrRevertColor(COLORREF dispColor, bool isConfirm)
    {
        if (!isConfirm && m_isObjColor)
        {
            return;
        }
        if (m_isUpdatingMax) return;
        m_isUpdatingMax = true;

        AColor workingACol;
        DWORD workingDword = 0;
        DWORD dwordToPass = 0;
        bool hasPrepared = false;
        auto prepareColor = [&]() {
            if (hasPrepared) return;
            if (m_isAColor && m_pWin && m_pWin->GetState())
            {
                workingACol = DisplayToWorkingAColor(m_pWin->GetState()->GetAColor(), m_colorContext);
            }
            else
            {
                workingACol = DisplayToWorkingAColor(dispColor, m_colorContext);
            }
            workingDword = RGB(
                Math::Clamp((int)(workingACol.r * 255.0f + 0.5f), 0, 255),
                Math::Clamp((int)(workingACol.g * 255.0f + 0.5f), 0, 255),
                Math::Clamp((int)(workingACol.b * 255.0f + 0.5f), 0, 255)
            );
            dwordToPass = IsAutoCadPaletteContext() ? dispColor : workingDword;
            RecordPickedColor(dispColor, workingACol, workingDword, m_hOwner, m_pCallback, m_title.c_str());
            m_hasPendingDiskPersist = false;
            hasPrepared = true;
        };

        if (isConfirm)
        {
            prepareColor();
            LogPicker(L"[Adapter] OnColorConfirmed: isObjColor=%d, isACol=%d, workACol=(%.6f,%.6f,%.6f), workDword=0x%08X, passDword=0x%08X",
                m_isObjColor ? 1 : 0, m_isAColor ? 1 : 0, workingACol.r, workingACol.g, workingACol.b, workingDword, dwordToPass);

            if (m_isObjColor)
            {
                HWND hTarget = (m_hOwner && ::IsWindow(m_hOwner)) ? m_hOwner : (m_pWin ? m_pWin->GetHwnd() : nullptr);
                HWND targetWnd = FindObjectColorDialog(hTarget);
                if (!targetWnd || !::IsWindow(targetWnd)) targetWnd = m_hOwner;
                if (targetWnd && ::IsWindow(targetWnd))
                {
#ifndef WM_ADD_COLOR
#define WM_ADD_COLOR (WM_USER + 2321)
#endif
                    ::SendMessage(targetWnd, WM_ADD_COLOR, (WPARAM)workingDword, 0);
                }
                if (m_pWin && m_pWin->GetState())
                {
                    m_pWin->GetState()->SetOriginalRgb(dispColor);
                    m_pWin->UpdateMixRampBase(dispColor);
                }
                if (targetWnd && ::IsWindow(targetWnd))
                {
                    ::InvalidateRect(targetWnd, NULL, TRUE);
                    ::UpdateWindow(targetWnd);
                }
                SafeRedrawViews(false);
                m_isUpdatingMax = false;
                return;
            }
        }

        if (!isConfirm)
        {
            if (m_pCallback)
            {
                LogPicker(L"[Adapter] OnColorCancelled: isACol=%d, restoring orig workACol=(%.6f,%.6f,%.6f), workDword=0x%08X",
                    m_isAColor ? 1 : 0, m_origAColor.r, m_origAColor.g, m_origAColor.b, m_origDword);
                try
                {
                    DispatchColorChanged(m_pCallback, m_origAColor, m_origDword, TRUE, GetOrFindSwatchWnd());
                    m_pCallback->OnCancel();
                }
                catch (...)
                {
                    LogPicker(L"[Adapter] Exception intercepted during OnColorCancelled callback");
                }
            }
            if (IsAnyObjectColorDialog())
            {
                if (m_hOwner && ::IsWindow(m_hOwner))
                {
                    ::InvalidateRect(m_hOwner, NULL, TRUE);
                }
                SafeRedrawViews(false);
            }
            m_isUpdatingMax = false;
            return;
        }

        if (m_pCallback)
        {
            prepareColor();
            try
            {
                DispatchColorChanged(m_pCallback, workingACol, dwordToPass, TRUE, GetOrFindSwatchWnd());
                m_pCallback->OnOK();
            }
            catch (...)
            {
                LogPicker(L"[Adapter] Exception intercepted during OnColorConfirmed callback");
            }
        }
        if (IsAnyObjectColorDialog())
        {
            if (m_hOwner && ::IsWindow(m_hOwner))
            {
                ::InvalidateRect(m_hOwner, NULL, TRUE);
            }
            SafeRedrawViews(false);
        }
        m_isUpdatingMax = false;
    }

    // UI::ICoolPickerListener implementation
    void OnColorConfirmed(COLORREF color) override
    {
        CommitOrRevertColor(color, true);
    }

    void OnColorCancelled(COLORREF originalColor) override
    {
        CommitOrRevertColor(originalColor, false);
    }

    void OnWindowClosing(POINT screenPos) override
    {
        m_pos = IPoint2(screenPos.x, screenPos.y);
        FlushPendingColorPersist();
        if (m_pCallback)
        {
            HSVCallback* cb = m_pCallback;
            m_pCallback = nullptr;
            try
            {
                cb->BeingDestroyed(m_pos);
            }
            catch (...)
            {
                LogPicker(L"[Adapter] Exception intercepted during BeingDestroyed callback");
            }
        }
    }

    // Model::IColorObserver implementation
    void OnColorChanged(const Model::ColorState& state, Model::ColorChangeSource source) override
    {
        if (m_isObjColor) return;
        if (source != Model::ColorChangeSource::ExternalMax && m_pCallback)
        {
            if (m_isUpdatingMax) return;
            m_isUpdatingMax = true;
            AColor dispACol = state.GetAColor();
            COLORREF dispCol = state.GetSrgb();
            AColor workingACol = DisplayToWorkingAColor(dispACol, m_colorContext);
            DWORD workingDword = RGB(
                Math::Clamp((int)(workingACol.r * 255.0f + 0.5f), 0, 255),
                Math::Clamp((int)(workingACol.g * 255.0f + 0.5f), 0, 255),
                Math::Clamp((int)(workingACol.b * 255.0f + 0.5f), 0, 255)
            );
            DWORD dwordToPass = IsAutoCadPaletteContext() ? dispCol : workingDword;
            RecordPickedColor(dispCol, workingACol, workingDword, m_hOwner, m_pCallback, m_title.c_str(), false);
            m_hasPendingDiskPersist = true;
            LogPicker(L"[Adapter] OnColorChanged: src=%d, isACol=%d, dispRgb=0x%08X, workACol=(%.6f,%.6f,%.6f), workDword=0x%08X, passDword=0x%08X",
                (int)source, m_isAColor ? 1 : 0, dispCol, workingACol.r, workingACol.g, workingACol.b, workingDword, dwordToPass);
            try
            {
                DispatchColorChanged(m_pCallback, workingACol, dwordToPass, FALSE, GetOrFindSwatchWnd());
            }
            catch (...)
            {
                LogPicker(L"[Adapter] Exception intercepted during OnColorChanged callback");
            }
            SafeRedrawViews(true);
            m_isUpdatingMax = false;
        }
    }
    void OnModeChanged(const Model::ColorState& /*state*/) override {}
    void OnRangeChanged(const Model::ColorState& /*state*/) override {}

    // ColorPicker interface implementation
    void ModifyColor(DWORD color) override
    {
        if (m_isUpdatingMax || ::GetCapture() != nullptr) return;
        HWND hTarget = (m_hOwner && ::IsWindow(m_hOwner)) ? m_hOwner : (m_pWin ? m_pWin->GetHwnd() : nullptr);
        HWND hObjDlg = FindObjectColorDialog(hTarget);
        if (hObjDlg || m_isObjColor)
        {
            if (IsAutoCadPaletteContext())
            {
                if (m_pWin && m_pWin->GetState())
                {
                    if (m_pWin->GetState()->GetSrgb() == color) return;
                    m_pWin->GetState()->SetRgb(color, Model::ColorChangeSource::ExternalMax);
                }
                return;
            }
            else
            {
                DWORD dispCol = WorkingToDisplay(color);
                if (m_pWin && m_pWin->GetState())
                {
                    if (m_pWin->GetState()->GetSrgb() == dispCol) return;
                    m_pWin->GetState()->SetRgb(dispCol, Model::ColorChangeSource::ExternalMax);
                }
                return;
            }
        }
        // Suppress 8-bit DWORD echo from 3ds Max 2021 swatches/VRayColor after we pushed a float color:
        // if incoming 8-bit working DWORD matches our current float color's 8-bit projection, do not quantize back!
        if (m_pWin && m_pWin->GetState())
        {
            AColor curWork = DisplayToWorkingAColor(m_pWin->GetState()->GetAColor(), m_colorContext);
            DWORD curWorkDword = curWork.toRGB();
            if (curWorkDword == color)
            {
                return;
            }
        }
        InitialColorResult res = ResolveInitialColor(m_hOwner, color, nullptr, m_pCallback, m_title.c_str());
        ModifyColor(res.workCol);
    }

    void ModifyColor(AColor color) override
    {
        if (m_isUpdatingMax || ::GetCapture() != nullptr) return;
        DWORD displayColor = WorkingToDisplayAColor(color);
        LogPicker(L"[Adapter] ModifyColor(AColor): work=(%.4f,%.4f,%.4f) -> disp=0x%08X", color.r, color.g, color.b, displayColor);
        if (m_pWin && m_pWin->GetState())
        {
            AColor dispACol = WorkingToDisplayExactAColor(color);
            AColor curACol = m_pWin->GetState()->GetAColor();
            if (fabsf(dispACol.r - curACol.r) < 0.0005f &&
                fabsf(dispACol.g - curACol.g) < 0.0005f &&
                fabsf(dispACol.b - curACol.b) < 0.0005f)
            {
                return;
            }
            m_pWin->GetState()->SetAColorExact(dispACol, Model::ColorChangeSource::ExternalMax);
        }
    }

    void SetNewColor(DWORD color, const MCHAR* name) override
    {
        InitialColorResult res = ResolveInitialColor(m_hOwner, color, nullptr, m_pCallback, name);
        SetNewColorInternal(res.workCol, res.dispCol, name);
    }

    void SetNewColor(AColor color, const MCHAR* name) override
    {
        SetNewColorInternal(color, WorkingToDisplayAColor(color), name);
    }

    void SetNewColorInternal(const AColor& color, COLORREF displayColor, const MCHAR* name)
    {
        LogPicker(L"[Adapter] SetNewColor: work=(%.4f,%.4f,%.4f) -> disp=0x%08X, name=%s", color.r, color.g, color.b, displayColor, name ? name : L"null");
        if (name) m_title = name;
        m_origAColor = color;
        m_origDword = IsAutoCadPaletteContext() ? displayColor : const_cast<AColor&>(color).toRGB();
        if (m_pWin && m_pWin->GetState())
        {
            if (m_isAColor)
            {
                AColor dispACol = WorkingToDisplayExactAColor(color);
                m_pWin->GetState()->SetOriginalAColor(dispACol);
                m_pWin->GetState()->SetAColorExact(dispACol, Model::ColorChangeSource::ExternalMax);
            }
            else
            {
                m_pWin->GetState()->SetOriginalRgb(displayColor);
                m_pWin->GetState()->SetRgb(displayColor, Model::ColorChangeSource::ExternalMax);
            }
            if (m_pWin->GetHwnd() && ::IsWindow(m_pWin->GetHwnd()))
            {
                std::wstring fullTitle = std::wstring(COOLPICKER_BUILD_NAME);
                if (!m_title.empty())
                {
                    fullTitle += L" - " + m_title;
                }
                ::SetWindowTextW(m_pWin->GetHwnd(), fullTitle.c_str());
            }
        }
    }

    bool IsColorSamplerMode() const override { return false; }
    IPoint2 GetPosition() override { return m_pos; }

    void InstallNewCBInternal(AColor col, COLORREF dispCol, HSVCallback* pcb, const MCHAR* name, HWND newSwatchWnd, bool newIsAColor)
    {
        DWORD displayColor = dispCol;
        LogPicker(L"[Adapter] InstallNewCB: isACol=%d, work=(%.4f,%.4f,%.4f) -> disp=0x%08X, name=%s",
            newIsAColor ? 1 : 0, col.r, col.g, col.b, displayColor, name ? name : L"null");
        // IMPORTANT: Flush previous callback using the PREVIOUS m_hSwatchWnd BEFORE updating m_hSwatchWnd!
        if (m_pCallback && m_pCallback != pcb) FlushPendingColorPersist();
        if (m_pCallback && m_pCallback != pcb && m_pWin && m_pWin->GetState())
        {
            m_isUpdatingMax = true;
            AColor dispACol = m_pWin->GetState()->GetAColor();
            COLORREF dispSrgb = m_pWin->GetState()->GetSrgb();
            AColor workingACol = DisplayToWorkingAColor(dispACol, m_colorContext);
            DWORD workingDword = workingACol.toRGB();
            DWORD dwordToPass = IsAutoCadPaletteContext() ? dispSrgb : workingDword;
            try
            {
                DispatchColorChanged(m_pCallback, workingACol, dwordToPass, TRUE, GetOrFindSwatchWnd());
            }
            catch (...)
            {
                LogPicker(L"[Adapter] Exception intercepted during InstallNewCB callback");
            }
            m_isUpdatingMax = false;
        }
        // Now safely bind to the new callback & new swatch!
        m_pCallback = pcb;
        m_hSwatchWnd = newSwatchWnd;
        m_isAColor = newIsAColor;
        if (name) m_title = name;
        m_origAColor = col;
        m_origDword = IsAutoCadPaletteContext() ? dispCol : col.toRGB();

        if (m_pWin && m_pWin->GetHwnd() && ::IsWindow(m_pWin->GetHwnd()))
        {
            m_pWin->PrepareForReuse(m_hOwner, displayColor, m_title.c_str(), nullptr, m_isObjColor);
        }
        else
        {
            if (m_pWin)
            {
                delete m_pWin;
                m_pWin = nullptr;
            }
            POINT pt = { m_pos.x, m_pos.y };
            m_pWin = UI::CoolPickerWindow::CreateModeless(m_hOwner, displayColor, m_title.c_str(), (m_pos.x != 0 || m_pos.y != 0) ? &pt : nullptr);
            AttachWindow();
        }

        if (m_isAColor && m_pWin && m_pWin->GetState())
        {
            AColor dispACol = WorkingToDisplayExactAColor(col, m_colorContext);
            m_pWin->GetState()->SetOriginalAColor(dispACol);
            m_pWin->GetState()->SetAColorExact(dispACol, Model::ColorChangeSource::ExternalMax);
        }
    }

#if MAX_RELEASE >= 26000
    void InstallNewCB(DWORD col, HSVCallback* pcb, const MCHAR* name, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE) override
    {
        m_colorContext = ctx;
        InitialColorResult res = ResolveInitialColor(m_hOwner, col, nullptr, pcb, name);
        bool newIsACol = !m_isObjColor && !IsAutoCadPaletteContext();
        HWND newSw = res.hSwatchWnd ? res.hSwatchWnd : FindColorSwatchInHierarchy(m_hOwner, nullptr);
        InstallNewCBInternal(res.workCol, res.dispCol, pcb, name, newSw, newIsACol);
    }

    void InstallNewCB(AColor col, HSVCallback* pcb, const MCHAR* name, ColorContext ctx = ColorContext::COLOR_SPACE_CONTEXT_NONE) override
    {
        m_colorContext = ctx;
        HWND newSw = FindColorSwatchInHierarchy(m_hOwner, nullptr);
        InstallNewCBInternal(col, WorkingToDisplayAColor(col, ctx), pcb, name, newSw, true);
    }
#else
    void InstallNewCB(DWORD col, HSVCallback* pcb, const MCHAR* name) override
    {
        InitialColorResult res = ResolveInitialColor(m_hOwner, col, nullptr, pcb, name);
        bool newIsACol = !m_isObjColor && !IsAutoCadPaletteContext();
        HWND newSw = res.hSwatchWnd ? res.hSwatchWnd : FindColorSwatchInHierarchy(m_hOwner, nullptr);
        InstallNewCBInternal(res.workCol, res.dispCol, pcb, name, newSw, newIsACol);
    }

    void InstallNewCB(AColor col, HSVCallback* pcb, const MCHAR* name) override
    {
        HWND newSw = FindColorSwatchInHierarchy(m_hOwner, nullptr);
        InstallNewCBInternal(col, WorkingToDisplayAColor(col), pcb, name, newSw, true);
    }
#endif

    DWORD GetColor() override
    {
        if (!m_pWin || !m_pWin->GetState()) return 0;
        COLORREF srgb = m_pWin->GetState()->GetSrgb();
        return IsAutoCadPaletteContext() ? srgb : DisplayToWorking(srgb, m_colorContext);
    }

    AColor GetAColor() override
    {
        return (m_pWin && m_pWin->GetState()) ? DisplayToWorkingAColor(m_pWin->GetState()->GetAColor(), m_colorContext) : AColor(0, 0, 0, 1);
    }

    void Destroy() override
    {
        delete this;
    }

    RECT GetRect() const override
    {
        RECT rc = { 0, 0, 0, 0 };
        if (m_pWin && m_pWin->GetHwnd())
        {
            GetWindowRect(m_pWin->GetHwnd(), &rc);
        }
        return rc;
    }

    void RefreshUI() override
    {
        if (m_pWin && m_pWin->GetHwnd())
        {
            InvalidateRect(m_pWin->GetHwnd(), nullptr, FALSE);
        }
    }

    BaseInterface* GetInterface(Interface_ID /*id*/) override { return nullptr; }
};

INT_PTR LaunchModalDword(HWND hwndOwner, DWORD* lpc, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, ColorContext context)
{
    DWORD initWork = lpc ? *lpc : RGB(255, 255, 255);
    InitialColorResult initRes = ResolveInitialColor(hwndOwner, initWork, spos, callBack, name);
    COLORREF resultDisp = initRes.dispCol;
    INT_PTR res = UI::CoolPickerWindow::LaunchModal(hwndOwner, initRes.dispCol, name, &resultDisp);
    if (res == IDOK && lpc)
    {
        AColor workCol = DisplayToWorkingAColor(resultDisp, context);
        DWORD dwordToPass = IsAutoCadPaletteContext(hwndOwner) ? resultDisp : workCol.toRGB();
        *lpc = dwordToPass;
        RecordPickedColor(resultDisp, workCol, *lpc, hwndOwner, callBack, name);
        if (callBack)
        {
            DispatchColorChanged(callBack, workCol, *lpc, TRUE, initRes.hSwatchWnd);
        }
    }
    return res;
}

INT_PTR LaunchModalAColor(HWND hwndOwner, AColor* lpc, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, ColorContext context)
{
    AColor initWork = lpc ? *lpc : AColor(1.0f, 1.0f, 1.0f, 1.0f);
    AColor initDispACol = WorkingToDisplayExactAColor(initWork, context);
    AColor resultDispACol = initDispACol;
    POINT pt = { spos ? spos->x : 0, spos ? spos->y : 0 };
    HWND hSwatch = FindColorSwatchInHierarchy(hwndOwner, spos);
    INT_PTR res = UI::CoolPickerWindow::LaunchModalAColor(hwndOwner, initDispACol, name, &resultDispACol, spos ? &pt : nullptr);
    if (res == IDOK && lpc)
    {
        AColor workCol = DisplayToWorkingAColor(resultDispACol, context);
        workCol.a = initWork.a; // Preserve original alpha channel
        *lpc = workCol;
        COLORREF resultDispRgb = CoolPicker3::ColorSpace::Float01ToRgb(resultDispACol.r, resultDispACol.g, resultDispACol.b);
        RecordPickedColor(resultDispRgb, *lpc, (*lpc).toRGB(), hwndOwner, callBack, name);
        if (callBack)
        {
            DispatchColorChanged(callBack, *lpc, (*lpc).toRGB(), TRUE, hSwatch);
        }
    }
    return res;
}

ColorPicker* LaunchModelessDword(HWND hwndOwner, DWORD initColor, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, BOOL isObjColor, ColorContext context)
{
    return new CoolPicker3ModelessWrapper(hwndOwner, initColor, spos, callBack, name, isObjColor, context);
}

ColorPicker* LaunchModelessAColor(HWND hwndOwner, AColor initColor, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, BOOL isObjColor, ColorContext context)
{
    return new CoolPicker3ModelessWrapper(hwndOwner, initColor, spos, callBack, name, isObjColor, context);
}

void CleanupAllNotifications()
{
    for (auto* w : s_activeWrappers)
    {
        if (w) w->UnregisterAllNotifications();
    }
    s_activeWrappers.clear();
}

#endif // MAX_RELEASE >= 29000

} // namespace MaxBridge
} // namespace CoolPicker3

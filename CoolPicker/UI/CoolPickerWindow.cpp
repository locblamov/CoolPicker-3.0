#include "CoolPickerWindow.h"
#include "RalPopup.h"
#include "AboutDialog.h"
#include "Win32UiHelpers.h"
#include "PickerCustomControls.h"
#include "resource.h"
#include "Common/global_constants.h"
#include "Views/IPickerMixer.h"
#include "Views/IPickerHarmony.h"
#include "Views/IPickerLibrary.h"
#include "Data/RalClassic.h"
#include "Common/Version.h"
#include "Common/DebugLog.h"
#include "Common/Profiler.h"
#include "Max.h"
#include <cmath>
#include <cstdio>

#if MAX_RELEASE >= 26000
#include <ColorManagement/IColorPipelineMgr.h>
using namespace MaxSDK::ColorManagement;
#endif

extern HINSTANCE hInstance;

namespace CoolPicker3 {
namespace UI {

static CoolPickerWindow* s_pActiveInstance = nullptr;
static CoolPickerWindow* s_cachedModelessWindow = nullptr;
static WNDPROC s_origCanvasProc = nullptr;

CoolPickerWindow* CoolPickerWindow::GetActiveInstance()
{
    return s_pActiveInstance;
}

static LRESULT CALLBACK CanvasSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    HWND hParent = GetParent(hWnd);
    if (hParent)
    {
        CoolPickerWindow* pWin = reinterpret_cast<CoolPickerWindow*>(GetWindowLongPtr(hParent, DWLP_USER));
        if (pWin)
        {
            Views::CanvasView* cv = pWin->GetCanvasView();
            if (cv && cv->GetHwnd() == hWnd)
            {
                bool handled = false;
                LRESULT res = cv->HandleMessage(hWnd, msg, wParam, lParam, handled);
                if (handled) return res;
            }
        }
    }
    return CallWindowProc(s_origCanvasProc ? s_origCanvasProc : DefWindowProc, hWnd, msg, wParam, lParam);
}

CoolPickerWindow::CoolPickerWindow()
{
    m_state = std::make_unique<Model::ColorState>();
    m_state->AddObserver(this);
}

CoolPickerWindow::~CoolPickerWindow()
{
    OnDestroy();
}

SliderSyncContext CoolPickerWindow::MakeSliderContext()
{
    SliderSyncContext ctx;
    ctx.hDlg = m_hWnd;
    ctx.state = m_state.get();
    ctx.canvasView = &m_canvasView;
    ctx.colorSpaceMode = m_colorSpaceMode;
    return ctx;
}

void CoolPickerWindow::AddToHistory(COLORREF col)
{
    m_historyPanel.AddColor(m_hWnd, col, m_settings);
}

void CoolPickerWindow::CancelScreenPicker()
{
    m_eyedropper.Stop(m_hWnd, false, nullptr);
}

void CoolPickerWindow::UpdateRamps(bool rebuildBitmaps, Model::ColorChangeSource source)
{
    if (!m_state) return;
    m_slidersPanel.UpdateRamps(*m_state, m_colorSpaceMode, rebuildBitmaps, source);
}

void CoolPickerWindow::UpdateMixRampBase(COLORREF newOrig)
{
    m_slidersPanel.UpdateMixRampBase(newOrig, m_state != nullptr);
}

void CoolPickerWindow::OnDestroy()
{
    LogPicker(L"[Window] OnDestroy: hWnd=%p, s_cachedModelessWindow=%p", m_hWnd, s_cachedModelessWindow);
    if (m_state)
    {
        m_settings.SaveGeneral(m_slidersPanel.GetRangeMode(), (int)m_state->GetCanvasMode());
    }
    if (s_pActiveInstance == this) s_pActiveInstance = nullptr;
    if (s_cachedModelessWindow == this) s_cachedModelessWindow = nullptr;

    HWND* childDlgs[] = { &m_hMixerDlg, &m_hHarmonyDlg, &m_hLibraryDlg };
    for (HWND* ph : childDlgs)
    {
        if (*ph && ::IsWindow(*ph))
        {
            DestroyWindow(*ph);
            *ph = nullptr;
        }
    }
    HideRalPopup();
    m_historyPanel.Destroy();
    m_accordion.Unsubclass(m_hWnd);
    m_accordion.Reset();

    if (m_pListener)
    {
        POINT pt = { 0, 0 };
        if (m_hWnd && ::IsWindow(m_hWnd))
        {
            RECT rc;
            GetWindowRect(m_hWnd, &rc);
            pt.x = rc.left;
            pt.y = rc.top;
        }
        m_pListener->OnWindowClosing(pt);
        m_pListener = nullptr;
    }

    m_eyedropper.Stop(m_hWnd, false, nullptr);
    m_eyedropper.FreeCursor();
    m_eyedropper.UnhookButton(m_hWnd);
    m_slidersPanel.ReleaseRamps();
    m_slidersPanel.ReleaseSpinners();

    if (!m_isModal && m_hWnd)
    {
        UninstallModelessKeyboardHook();
        Interface* ip = GetCOREInterface();
        if (ip) ip->UnRegisterDlgWnd(m_hWnd);
    }
    DetachMainCustomControls(m_hWnd);
    if (m_hCanvasCtrl && s_origCanvasProc)
    {
        SetWindowLongPtr(m_hCanvasCtrl, GWLP_WNDPROC, (LONG_PTR)s_origCanvasProc);
    }
    m_canvasView.Detach();
    if (m_state) m_state->RemoveObserver(this);
    m_hWnd = nullptr;
}

void CoolPickerWindow::InitColorSpaceCombo()
{
    HWND hCombo = GetDlgItem(m_hWnd, IDC_COLOR_SPACE_COMBO);
    if (!hCombo) return;
    SendMessage(hCombo, WM_SETREDRAW, FALSE, 0);
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);

    bool hasOcioSpace = false;
    std::wstring ocioItemLabel;
#if MAX_RELEASE >= 26000
    auto mgr = IColorPipelineMgr::GetInstance();
    if (mgr)
    {
        ColorPipelineMode mode = mgr->GetColorPipelineMode();
        if (mode == ColorPipelineMode::kOCIO_DEFAULT || mode == ColorPipelineMode::kOCIO_CUSTOM)
        {
            std::wstring renderSpaceName = L"scene-linear rec.709-srgb";
            auto settings = mgr->Settings();
            if (settings)
            {
                MSTR cs = settings->GetCurrentRenderingColorSpace();
                if (!cs.isNull() && cs.Length() > 0) renderSpaceName = cs.data();
            }
            ocioItemLabel = L"Rendering space (" + renderSpaceName + L")";
            hasOcioSpace = true;
        }
    }
#endif

    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)(hasOcioSpace ? L"sRGB" : L"sRGB (Gamma 2.2)"));
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"Linear");
    if (hasOcioSpace)
    {
        SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)ocioItemLabel.c_str());
        SendMessage(hCombo, CB_SETDROPPEDWIDTH, 260, 0);
    }

    m_colorSpaceMode = m_settings.LoadColorSpaceMode();
    if (!hasOcioSpace && m_colorSpaceMode >= 2)
    {
        m_colorSpaceMode = 0;
    }
    SendMessage(hCombo, CB_SETCURSEL, m_colorSpaceMode, 0);
    SendMessage(hCombo, WM_SETREDRAW, TRUE, 0);
}

void CoolPickerWindow::OnColorSpaceChanged()
{
    HWND hCombo = GetDlgItem(m_hWnd, IDC_COLOR_SPACE_COMBO);
    if (!hCombo) return;
    int sel = (int)SendMessage(hCombo, CB_GETCURSEL, 0, 0);
    if (sel >= 0 && sel <= 2)
    {
        m_colorSpaceMode = sel;
        m_slidersPanel.ResetActiveHsv();
        m_canvasView.ClearCanvasHsv();
        LogPicker(L"[Window] OnColorSpaceChanged: mode=%d", m_colorSpaceMode);
        m_settings.SaveColorSpaceMode(m_colorSpaceMode);
        m_canvasView.SetColorSpaceMode(m_colorSpaceMode);
        SyncControlsToState();
        UpdateRamps(true);
        if (m_hCanvasCtrl && ::IsWindow(m_hCanvasCtrl))
        {
            InvalidateRect(m_hCanvasCtrl, NULL, FALSE);
            UpdateWindow(m_hCanvasCtrl);
        }
        InvalidateRect(m_hWnd, NULL, FALSE);
    }
}

void CoolPickerWindow::InitPlaneCombo()
{
    HWND hCombo = GetDlgItem(m_hWnd, IDC_PLANE_COMBO);
    if (!hCombo) return;
    SendMessage(hCombo, WM_SETREDRAW, FALSE, 0);
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);
    static const wchar_t* s_planeItems[9] = {
        L"HV - Hue vs. Value",
        L"HS - Hue vs. Saturation",
        L"SV - Saturation vs. Value",
        L"RG - Red vs. Green",
        L"GB - Green vs. Blue",
        L"RB - Red vs. Blue",
        L"CM - Cyan vs. Magenta",
        L"MY - Magenta vs. Yellow",
        L"CY - Cyan vs. Yellow"
    };
    for (const wchar_t* label : s_planeItems)
    {
        SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)label);
    }
    int sel = m_state ? (int)m_state->GetPlaneSubmode() : 0;
    if (sel < 0 || sel > 11) sel = 0;
    SendMessage(hCombo, CB_SETCURSEL, sel, 0);
    SendMessage(hCombo, WM_SETREDRAW, TRUE, 0);
}

void CoolPickerWindow::OnPlaneComboChanged()
{
    HWND hCombo = GetDlgItem(m_hWnd, IDC_PLANE_COMBO);
    if (!hCombo) return;
    int sel = (int)SendMessage(hCombo, CB_GETCURSEL, 0, 0);
    if (sel >= 0 && sel <= 8 && m_state)
    {
        m_state->SetPlaneSubmode((Model::PlaneSubmode)sel);
        m_settings.SavePlaneSubmode(sel);
        UpdatePlaneControls();
        if (m_hCanvasCtrl && ::IsWindow(m_hCanvasCtrl))
            InvalidateRect(m_hCanvasCtrl, NULL, FALSE);
    }
}

void CoolPickerWindow::UpdatePlaneControls()
{
    HWND hCombo = GetDlgItem(m_hWnd, IDC_PLANE_COMBO);
    if (hCombo && m_state) SendMessage(hCombo, CB_SETCURSEL, (int)m_state->GetPlaneSubmode(), 0);
    static const int s_btns[3] = { IDC_PLANE_BTN_HS, IDC_PLANE_BTN_HV, IDC_PLANE_BTN_SV };
    for (int id : s_btns)
    {
        HWND hBtn = GetDlgItem(m_hWnd, id);
        if (hBtn) InvalidateRect(hBtn, NULL, TRUE);
    }
}

void CoolPickerWindow::SyncChildTabWindow(HWND& hChildDlg, UINT resId, DLGPROC proc, bool active, LPARAM colorMsgParam)
{
    if (active)
    {
        if (!hChildDlg || !::IsWindow(hChildDlg))
            hChildDlg = CreateDialogParam(hInstance, MAKEINTRESOURCE(resId), m_hWnd, proc, 0);
        if (hChildDlg && ::IsWindow(hChildDlg))
        {
            SetWindowPos(hChildDlg, HWND_TOP,
                m_rcCanvasFull.left, m_rcCanvasFull.top,
                m_rcCanvasFull.right - m_rcCanvasFull.left,
                m_rcCanvasFull.bottom - m_rcCanvasFull.top,
                SWP_SHOWWINDOW);
            ShowWindow(hChildDlg, SW_SHOW);
            if (m_state) SendMessage(hChildDlg, CC_BIG_COLORCHANGED, (WPARAM)colorMsgParam, 0);
        }
    }
    else if (hChildDlg && ::IsWindow(hChildDlg))
    {
        ShowWindow(hChildDlg, SW_HIDE);
    }
}

void CoolPickerWindow::UpdateCanvasLayout()
{
    if (!m_hCanvasCtrl || !::IsWindow(m_hCanvasCtrl)) return;
    if (m_hWnd && ::IsWindow(m_hWnd)) SendMessage(m_hWnd, WM_SETREDRAW, FALSE, 0);

    Model::CanvasMode canvasMode = m_state ? m_state->GetCanvasMode() : Model::CanvasMode::Plane;
    bool isPlane = (canvasMode == Model::CanvasMode::Plane);
    int showPlaneCmd = isPlane ? SW_SHOW : SW_HIDE;
    static const int s_planeCtrlIds[4] = { IDC_PLANE_BTN_HS, IDC_PLANE_BTN_HV, IDC_PLANE_BTN_SV, IDC_PLANE_COMBO };
    for (int id : s_planeCtrlIds)
    {
        HWND hCtrl = GetDlgItem(m_hWnd, id);
        if (hCtrl) ShowWindow(hCtrl, showPlaneCmd);
    }

    COLORREF curSrgb = m_state ? m_state->GetSrgb() : RGB(255, 255, 255);
    LPARAM harmonyParam = 0;
    if (m_state)
    {
        int h255 = (int)((m_state->GetHueNorm() * 255.0f) + 0.5f);
        if (h255 > 255) h255 = 255;
        harmonyParam = (LPARAM)RGB(h255, m_state->GetSat255(), m_state->GetVal255());
    }
    SyncChildTabWindow(m_hMixerDlg, IDD_BIG_MIXER, ColorMixerProc, canvasMode == Model::CanvasMode::Mixer, (LPARAM)curSrgb);
    SyncChildTabWindow(m_hHarmonyDlg, IDD_BIG_PALETTE, ColorHarmonyProc, canvasMode == Model::CanvasMode::Harmony, harmonyParam);
    SyncChildTabWindow(m_hLibraryDlg, IDD_BIG_LIBRARY, ColorLibraryProc, canvasMode == Model::CanvasMode::Library, (LPARAM)curSrgb);

    if (isPlane || canvasMode == Model::CanvasMode::TriCircle)
    {
        ShowWindow(m_hCanvasCtrl, SW_SHOW);
        RECT targetRc = isPlane ? m_rcCanvasPlane : m_rcCanvasFull;
        SetWindowPos(m_hCanvasCtrl, NULL,
            targetRc.left, targetRc.top,
            targetRc.right - targetRc.left, targetRc.bottom - targetRc.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        UpdatePlaneControls();
        InvalidateRect(m_hCanvasCtrl, NULL, FALSE);
    }
    else
    {
        ShowWindow(m_hCanvasCtrl, SW_HIDE);
    }

    if (m_hWnd && ::IsWindow(m_hWnd))
    {
        SendMessage(m_hWnd, WM_SETREDRAW, TRUE, 0);
        if (IsWindowVisible(m_hWnd))
            RedrawWindow(m_hWnd, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    }
}

void CoolPickerWindow::OnInitDialog(HWND hWnd)
{
    using namespace CoolPicker3::Profiling;
    StartupProfiler* pProf = GetActiveStartupProfiler();
    m_hWnd = hWnd;
    s_pActiveInstance = this;
    LogPicker(L"[Window] OnInitDialog: hWnd=%p", hWnd);
    SetWindowLongPtr(hWnd, DWLP_USER, (LONG_PTR)this);
    ApplyWindowPresentation(hWnd, m_initTitle.empty() ? nullptr : m_initTitle.c_str(), nullptr, false);
    SetDlgItemTextW(hWnd, IDC_LBL_HEX, L"HEX");

    if (!m_isModal)
    {
        Interface* ip = GetCOREInterface();
        if (ip) ip->RegisterDlgWnd(m_hWnd);
        InstallModelessKeyboardHook(m_hWnd);
    }

    AttachMainCustomControls(m_hWnd);

    {
        ScopedTimer tDwm(pProf, L"DWM setup & positioning", 1);
        SetDwmBoolAttribute(hWnd, 3 /* DWMWA_TRANSITIONS_FORCEDISABLED */, FALSE);
        if (m_isModal)
        {
            SetDwmBoolAttribute(hWnd, 13 /* DWMWA_CLOAK */, TRUE);
            PostMessage(hWnd, WM_APP + 999, 0, 0);
        }
        if (m_hasInitPos && (m_initPos.x != 0 || m_initPos.y != 0) && m_initPos.x != -1 && m_initPos.y != -1)
        {
            SetWindowPos(hWnd, NULL, m_initPos.x, m_initPos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        else if (m_hOwner && ::IsWindow(m_hOwner))
        {
            RECT rcOwner, rcDlg;
            GetWindowRect(m_hOwner, &rcOwner);
            GetWindowRect(hWnd, &rcDlg);
            int w = rcDlg.right - rcDlg.left;
            int h = rcDlg.bottom - rcDlg.top;
            int x = rcOwner.left + (rcOwner.right - rcOwner.left - w) / 2;
            int y = rcOwner.top + (rcOwner.bottom - rcOwner.top - h) / 2;
            SetWindowPos(hWnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    {
        ScopedTimer tIni(pProf, L"LoadSettings (CoolPick.ini)", 1);
        Model::ColorRangeMode rangeMode = Model::ColorRangeMode::Range255;
        int canvasMode = -1;
        m_settings.LoadGeneral(rangeMode, canvasMode);
        m_slidersPanel.SetRangeModeValue(rangeMode);
        if (canvasMode >= 0 && canvasMode <= 4 && m_state)
            m_state->SetCanvasMode((Model::CanvasMode)canvasMode);
        if (m_state)
            m_state->SetPlaneSubmode((Model::PlaneSubmode)m_settings.LoadPlaneSubmode());
    }
    {
        ScopedTimer tCanvas(pProf, L"Canvas Attach & Subclassing", 1);
        m_hCanvasCtrl = GetDlgItem(hWnd, IDC_BIG_PICKER);
        if (m_hCanvasCtrl)
        {
            RECT rc;
            GetWindowRect(m_hCanvasCtrl, &rc);
            MapWindowPoints(NULL, hWnd, (LPPOINT)&rc, 2);
            m_rcCanvasFull = rc;
            HWND hCombo = GetDlgItem(hWnd, IDC_PLANE_COMBO);
            if (hCombo)
            {
                RECT rcCombo;
                GetWindowRect(hCombo, &rcCombo);
                MapWindowPoints(NULL, hWnd, (LPPOINT)&rcCombo, 2);
                int comboH = rcCombo.bottom - rcCombo.top;
                int comboY = rcCombo.top;
                const int btnIds[3] = { IDC_PLANE_BTN_HS, IDC_PLANE_BTN_HV, IDC_PLANE_BTN_SV };
                for (int id : btnIds)
                {
                    HWND hB = GetDlgItem(hWnd, id);
                    if (hB)
                    {
                        RECT rcB;
                        GetWindowRect(hB, &rcB);
                        MapWindowPoints(NULL, hWnd, (LPPOINT)&rcB, 2);
                        SetWindowPos(hB, NULL, rcB.left, comboY, rcB.right - rcB.left, comboH, SWP_NOZORDER | SWP_NOACTIVATE);
                    }
                }
                m_rcCanvasPlane = m_rcCanvasFull;
                m_rcCanvasPlane.bottom = comboY - 2;
            }
            else
            {
                m_rcCanvasPlane = m_rcCanvasFull;
                m_rcCanvasPlane.bottom -= 22;
            }
            m_canvasView.Attach(m_hCanvasCtrl, m_state.get());
            WNDPROC oldCanvasProc = (WNDPROC)SetWindowLongPtr(m_hCanvasCtrl, GWLP_WNDPROC, (LONG_PTR)CanvasSubclassProc);
            if (oldCanvasProc && oldCanvasProc != CanvasSubclassProc) s_origCanvasProc = oldCanvasProc;
        }
    }
    {
        ScopedTimer tBtns(pProf, L"Mode Buttons Setup", 1);
        Model::CanvasMode curCanvasMode = m_state ? m_state->GetCanvasMode() : Model::CanvasMode::Plane;
        struct ModeBtnDef { int id; Model::CanvasMode mode; };
        static const ModeBtnDef s_modeBtns[5] = {
            { IDC_MODE_PLANE,   Model::CanvasMode::Plane },
            { IDC_MODE_TRI,     Model::CanvasMode::TriCircle },
            { IDC_MODE_MIXER,   Model::CanvasMode::Mixer },
            { IDC_MODE_HARMONY, Model::CanvasMode::Harmony },
            { IDC_MODE_LIBRARY, Model::CanvasMode::Library }
        };
        for (const ModeBtnDef& mb : s_modeBtns)
        {
            ICustButton* btn = GetICustButton(GetDlgItem(hWnd, mb.id));
            if (btn) { btn->SetType(CBT_CHECK); btn->SetCheck(curCanvasMode == mb.mode); ReleaseICustButton(btn); }
        }
    }
    if (m_isObjColor)
    {
        SetDlgItemTextW(hWnd, IDOK, L"Add Color");
        SetDlgItemTextW(hWnd, IDCANCEL, L"Close");
    }

    m_slidersPanel.SetInitialMixTarget(m_state ? m_state->GetSrgb() : RGB(255, 255, 255));
    m_slidersPanel.SetUpdatingUI(true);
    m_inInitDialog = true;
    {
        ScopedTimer tRamps(pProf, L"InitRamps (11 CustColorRamp controls)", 1);
        m_slidersPanel.InitRamps(hWnd);
    }
    {
        ScopedTimer tAcc(pProf, L"InitAccordion (Layout math)", 1);
        m_accordion.Init(hWnd, m_settings);
    }
    m_inInitDialog = false;
    {
        ScopedTimer tCombos(pProf, L"Combos (ColorSpace, Sample, Plane)", 1);
        InitColorSpaceCombo();
        m_eyedropper.InitSampleCombo(hWnd, m_settings);
        SetMixerSampleSize(m_eyedropper.GetSampleSize());
        InitPlaneCombo();
    }
    {
        ScopedTimer tLayout(pProf, L"UpdateCanvasLayout", 1);
        UpdateCanvasLayout();
    }
    {
        ScopedTimer tRange(pProf, L"SetRangeMode & Spinners", 1);
        m_slidersPanel.SetRangeMode(MakeSliderContext(), m_settings, m_slidersPanel.GetRangeMode(), true);
    }
    {
        ScopedTimer tHist(pProf, L"History & Tooltips", 1);
        m_historyPanel.Init(hWnd, hInstance, m_settings);
    }
    m_slidersPanel.SetUpdatingUI(false);
    {
        ScopedTimer tSubclass(pProf, L"Extra Subclassing (Labels, Radios, PickBtn)", 1);
        m_eyedropper.SubclassButton(hWnd);
    }
    {
        ScopedTimer tSync(pProf, L"Initial SyncControlsToState", 1);
        m_canvasView.SetColorSpaceMode(m_colorSpaceMode);
        SyncControlsToState(Model::ColorChangeSource::ExternalMax);
    }
}

void CoolPickerWindow::SyncChildDialogsAndRal()
{
    if (!m_hWnd || !m_state) return;
    HWND hCurSw = GetDlgItem(m_hWnd, IDC_CURRENT_SWATCH);
    if (hCurSw) { InvalidateRect(hCurSw, nullptr, FALSE); UpdateWindow(hCurSw); }
    HWND hOrigSw = GetDlgItem(m_hWnd, IDC_ORIGINAL_SWATCH);
    if (hOrigSw) InvalidateRect(hOrigSw, nullptr, FALSE);
    HWND hMixRamp = GetDlgItem(m_hWnd, IDC_MIX_RAMP);
    if (hMixRamp) { InvalidateRect(hMixRamp, nullptr, FALSE); UpdateWindow(hMixRamp); }

    if (m_hMixerDlg && ::IsWindow(m_hMixerDlg) && ::IsWindowVisible(m_hMixerDlg))
        SendMessage(m_hMixerDlg, CC_BIG_COLORCHANGED, (WPARAM)m_state->GetSrgb(), 0);
    if (m_hHarmonyDlg && ::IsWindow(m_hHarmonyDlg) && ::IsWindowVisible(m_hHarmonyDlg))
    {
        int h255 = (int)((m_state->GetHueNorm() * 255.0f) + 0.5f);
        if (h255 > 255) h255 = 255;
        SendMessage(m_hHarmonyDlg, CC_BIG_COLORCHANGED, (WPARAM)RGB(h255, m_state->GetSat255(), m_state->GetVal255()), 0);
    }
    if (m_hLibraryDlg && ::IsWindow(m_hLibraryDlg) && ::IsWindowVisible(m_hLibraryDlg))
        SendMessage(m_hLibraryDlg, CC_BIG_COLORCHANGED, (WPARAM)m_state->GetSrgb(), 0);

    RalCatalog activeCat = GetActiveRalCatalog();
    HWND hRalLbl = GetDlgItem(m_hWnd, IDC_LBL_RAL);
    if (hRalLbl && ::IsWindow(hRalLbl))
        SetWindowTextW(hRalLbl, (activeCat == COLOR_CAT_PANTONE) ? L"Pantone" : L"RAL");
    HWND hRalEd = GetDlgItem(m_hWnd, IDC_RAL_EDIT);
    if (hRalEd && ::IsWindow(hRalEd))
    {
        int r = m_state->GetR(), g = m_state->GetG(), b = m_state->GetB();
        float dE = 0.0f;
        int nearestIdx = (::GetCapture() != nullptr)
            ? FindNearestRalFast(activeCat, r, g, b)
            : FindNearestRal(activeCat, r, g, b, &dE);
        if (nearestIdx >= 0 && nearestIdx < GetRalCount(activeCat))
        {
            const RalEntry& re = GetRalEntry(activeCat, nearestIdx);
            const wchar_t* digits = GetRalNumberOnly(re.code);
            ICustEdit* ed = GetICustEdit(hRalEd);
            if (ed) { ed->SetText(digits); ReleaseICustEdit(ed); }
            else SetWindowTextW(hRalEd, digits);
        }
    }
}

void CoolPickerWindow::SyncControlsToState(Model::ColorChangeSource source)
{
    if (!m_hWnd || !::IsWindow(m_hWnd) || m_slidersPanel.IsUpdatingUI() || !m_state) return;
    LogPicker(L"[Window] SyncControlsToState: RGB=(%d,%d,%d), H=%.4f (deg=%d), S=%.4f, V=%.4f, src=%d",
        m_state->GetR(), m_state->GetG(), m_state->GetB(), m_state->GetHueNorm(),
        m_state->GetHueDeg(), m_state->GetSatNorm(), m_state->GetValNorm(), (int)source);

    m_slidersPanel.SyncControlsToState(MakeSliderContext(), source);
    SyncChildDialogsAndRal();
}

void CoolPickerWindow::OnCommand(WORD id, WORD notifyCode, HWND /*hCtrl*/)
{
    struct RangeRadioDef { WORD id; Model::ColorRangeMode mode; };
    static const RangeRadioDef s_rangeRadios[3] = {
        { IDC_RAD_R255,    Model::ColorRangeMode::Range255 },
        { IDC_RAD_R100,    Model::ColorRangeMode::Range100 },
        { IDC_RAD_R1FLOAT, Model::ColorRangeMode::RangeFloat }
    };
    for (const RangeRadioDef& rr : s_rangeRadios)
    {
        if (id == rr.id)
        {
            m_slidersPanel.SetRangeMode(MakeSliderContext(), m_settings, rr.mode, false);
            return;
        }
    }

    if (id == IDOK)
    {
        m_isConfirmed = true;
        m_resultColor = m_state ? m_state->GetSrgb() : RGB(255, 255, 255);
        AddToHistory(m_resultColor);
        if (m_pListener) m_pListener->OnColorConfirmed(m_resultColor);
        if (m_isObjColor)
        {
            InvalidateRect(m_hWnd, NULL, FALSE);
            UpdateWindow(m_hWnd);
            return;
        }
        if (m_isModal) EndDialog(m_hWnd, IDOK);
        else PostMessage(m_hWnd, WM_CLOSE, 1, 0);
        return;
    }
    if (id == IDCANCEL || id == IDC_CLOSEBUTTON)
    {
        m_isCancelled = true;
        m_resultColor = m_state ? m_state->GetOriginalRgb() : RGB(255, 255, 255);
        if (m_pListener) m_pListener->OnColorCancelled(m_resultColor);
        if (m_isModal) EndDialog(m_hWnd, IDCANCEL);
        else PostMessage(m_hWnd, WM_CLOSE, 0, 0);
        return;
    }
    if (id == IDC_ABOUT) { OnAbout(); return; }

    struct ModeBtnMap { WORD id; Model::CanvasMode mode; };
    static const ModeBtnMap s_modeMap[5] = {
        { IDC_MODE_PLANE,   Model::CanvasMode::Plane },
        { IDC_MODE_TRI,     Model::CanvasMode::TriCircle },
        { IDC_MODE_MIXER,   Model::CanvasMode::Mixer },
        { IDC_MODE_HARMONY, Model::CanvasMode::Harmony },
        { IDC_MODE_LIBRARY, Model::CanvasMode::Library }
    };
    for (const ModeBtnMap& mm : s_modeMap)
    {
        if (id == mm.id)
        {
            if (m_state) m_state->SetCanvasMode(mm.mode);
            return;
        }
    }

    struct PlaneBtnMap { WORD id; Model::PlaneSubmode sub; };
    static const PlaneBtnMap s_planeMap[3] = {
        { IDC_PLANE_BTN_HS, Model::PlaneSubmode::HS },
        { IDC_PLANE_BTN_HV, Model::PlaneSubmode::HV },
        { IDC_PLANE_BTN_SV, Model::PlaneSubmode::VS }
    };
    for (const PlaneBtnMap& pm : s_planeMap)
    {
        if (id == pm.id)
        {
            if (m_state) m_state->SetPlaneSubmode(pm.sub);
            m_settings.SavePlaneSubmode((int)pm.sub);
            UpdatePlaneControls();
            if (m_hCanvasCtrl) InvalidateRect(m_hCanvasCtrl, NULL, FALSE);
            return;
        }
    }

    if (id == IDC_PLANE_COMBO && (notifyCode == CBN_SELCHANGE || notifyCode == CBN_SELENDOK))
        OnPlaneComboChanged();
    else if (id == IDC_RAL_DROPBTN)
        ToggleRalPopup();
    else if (id == IDC_RAL_COPY)
        OnRalCopy();
    else if (id == IDC_ORIGINAL_SWATCH || id == IDRESET)
    {
        if (m_state) m_state->ResetToOriginal();
    }
    else if (id == IDC_HEX_EDIT)
    {
        EnsureHexEditSubclassed(m_hWnd);
        m_slidersPanel.ApplyHexEditInput(m_hWnd, m_state.get());
    }
    else if (id == IDC_HEX_COPY)
    {
        if (m_state) CopyUnicodeToClipboard(m_hWnd, m_state->GetHex().c_str());
    }
    else if (id == IDC_PICK_BUTTON || id == IDC_PICK_SCREEN)
    {
        if (m_eyedropper.IsPicking())
        {
            COLORREF picked = RGB(255, 255, 255);
            if (m_eyedropper.Stop(m_hWnd, true, &picked) && m_state)
                m_state->SetRgb(picked, Model::ColorChangeSource::ExternalMax);
        }
        else
        {
            m_eyedropper.Start(m_hWnd, m_state ? m_state->GetSrgb() : RGB(255, 255, 255));
        }
    }
    else if (id == IDC_PICK_SAMPLE_COMBO && notifyCode == CBN_SELCHANGE)
    {
        int sz = m_eyedropper.OnSampleComboChanged(m_hWnd, m_settings);
        SetMixerSampleSize(sz);
    }
    else if (id >= IDC_HIST_SWATCH1 && id <= IDC_HIST_SWATCH12)
    {
        if (m_state)
            m_state->SetRgb(m_historyPanel.GetColor(id - IDC_HIST_SWATCH1), Model::ColorChangeSource::SwatchHistory);
    }
    else if (id >= IDC_TITLE_RGB && id <= IDC_TITLE_ADVANCED)
    {
        if (m_accordion.ToggleSection(m_hWnd, id, m_settings))
            UpdateRamps(true);
    }
    else if (id == IDC_COLOR_SPACE_COMBO && (notifyCode == CBN_SELCHANGE || notifyCode == CBN_SELENDOK))
    {
        OnColorSpaceChanged();
    }
}

void CoolPickerWindow::OnColorChanged(const Model::ColorState& /*state*/, Model::ColorChangeSource source)
{
    SyncControlsToState(source);
}

void CoolPickerWindow::OnModeChanged(const Model::ColorState& /*state*/)
{
    if (m_slidersPanel.IsUpdatingUI() || m_inInitDialog) return;
    if (m_hWnd && ::IsWindow(m_hWnd))
    {
        Model::CanvasMode curMode = m_state ? m_state->GetCanvasMode() : Model::CanvasMode::Plane;
        static const int s_btnIds[5] = { IDC_MODE_PLANE, IDC_MODE_TRI, IDC_MODE_MIXER, IDC_MODE_HARMONY, IDC_MODE_LIBRARY };
        static const Model::CanvasMode s_modes[5] = {
            Model::CanvasMode::Plane, Model::CanvasMode::TriCircle, Model::CanvasMode::Mixer,
            Model::CanvasMode::Harmony, Model::CanvasMode::Library
        };
        for (int i = 0; i < 5; ++i)
        {
            ICustButton* b = GetICustButton(GetDlgItem(m_hWnd, s_btnIds[i]));
            if (b)
            {
                BOOL chk = (curMode == s_modes[i]) ? TRUE : FALSE;
                if (b->IsChecked() != chk) b->SetCheck(chk);
                ReleaseICustButton(b);
            }
        }
        UpdateCanvasLayout();
        if (m_state) m_settings.SaveGeneral(m_slidersPanel.GetRangeMode(), (int)m_state->GetCanvasMode());
    }
    if (m_hCanvasCtrl && ::IsWindow(m_hCanvasCtrl))
        InvalidateRect(m_hCanvasCtrl, nullptr, FALSE);
}

void CoolPickerWindow::OnRangeChanged(const Model::ColorState& /*state*/)
{
    if (m_slidersPanel.IsUpdatingUI()) return;
    SyncControlsToState();
}

void CoolPickerWindow::DrawPlaneSubmodeButton(const DRAWITEMSTRUCT* dis) const
{
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    Model::PlaneSubmode sub = m_state ? m_state->GetPlaneSubmode() : Model::PlaneSubmode::HV;
    bool active = false;
    const wchar_t* txt = L"";
    if (dis->CtlID == IDC_PLANE_BTN_HS) { active = (sub == Model::PlaneSubmode::HS); txt = L"HS"; }
    else if (dis->CtlID == IDC_PLANE_BTN_HV) { active = (sub == Model::PlaneSubmode::HV); txt = L"HV"; }
    else if (dis->CtlID == IDC_PLANE_BTN_SV) { active = (sub == Model::PlaneSubmode::VS); txt = L"SV"; }

    HBRUSH hBr = CreateSolidBrush(active ? RGB(95, 138, 193) : RGB(50, 50, 50));
    FillRect(hdc, &rc, hBr);
    DeleteObject(hBr);
    HPEN hPen = CreatePen(PS_SOLID, 1, active ? RGB(115, 155, 205) : RGB(70, 70, 70));
    HPEN hOldP = (HPEN)SelectObject(hdc, hPen);
    HBRUSH hOldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, hOldB);
    SelectObject(hdc, hOldP);
    DeleteObject(hPen);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(240, 240, 240));
    DrawTextW(hdc, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

INT_PTR CALLBACK CoolPickerWindow::DialogProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    INT_PTR ctlBrush = 0;
    if (HandleMainDialogCtlColor(msg, wParam, lParam, ctlBrush)) return ctlBrush;

    if (msg == WM_INITDIALOG)
    {
        SetDwmBoolAttribute(hWnd, 13 /* DWMWA_CLOAK */, TRUE);
        CoolPickerWindow* self = (CoolPickerWindow*)lParam;
        if (self) self->OnInitDialog(hWnd);
        return TRUE;
    }

    CoolPickerWindow* self = (CoolPickerWindow*)GetWindowLongPtr(hWnd, DWLP_USER);
    return self ? self->ProcessMessage(hWnd, msg, wParam, lParam) : FALSE;
}

INT_PTR CoolPickerWindow::ProcessMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case CC_BIG_CHANGE:
        if (m_state)
        {
            if (m_state->GetCanvasMode() == Model::CanvasMode::Harmony)
            {
                m_state->SetHsvNorm(GetRValue(wParam) / 255.0f, GetGValue(wParam) / 255.0f, GetBValue(wParam) / 255.0f,
                    Model::ColorChangeSource::CanvasHarmony);
            }
            else if (m_state->GetCanvasMode() == Model::CanvasMode::Library)
            {
                m_state->SetRgb((COLORREF)wParam, Model::ColorChangeSource::RalSelection);
            }
            else
            {
                m_state->SetRgb((COLORREF)wParam, Model::ColorChangeSource::CanvasMixer);
            }
        }
        return TRUE;

    case CC_SPINNER_CHANGE:
        m_slidersPanel.OnSpinnerChanged(MakeSliderContext(), LOWORD(wParam), (ISpinnerControl*)lParam);
        return TRUE;

    case WM_CUSTEDIT_ENTER:
        m_slidersPanel.OnCustEditEnter(MakeSliderContext(), LOWORD(wParam));
        return TRUE;

    case CC_RAMP_CHANGE:
        m_slidersPanel.OnRampChanged(MakeSliderContext(), (HWND)wParam, (int)lParam);
        return TRUE;

    case CC_RAMP_ENDCHANGE:
        UpdateRamps(true);
        return TRUE;

    case WM_APP + 998:
    {
        if (m_state) SyncControlsToState(Model::ColorChangeSource::ExternalMax);
        HWND hRalEd = GetDlgItem(m_hWnd, IDC_RAL_EDIT);
        if (IsRalPopupVisible() && hRalEd)
            ShowRalPopupForWindow(m_hWnd, hRalEd, m_state ? m_state->GetSrgb() : RGB(255, 255, 255));
        return TRUE;
    }

    case WM_APP + 999:
    {
        RedrawWindow(hWnd, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
        UpdateWindow(hWnd);
        MSG paintMsg;
        while (PeekMessageW(&paintMsg, hWnd, WM_PAINT, WM_PAINT, PM_REMOVE))
        {
            DispatchMessageW(&paintMsg);
        }
        SetDwmBoolAttribute(hWnd, 13 /* DWMWA_CLOAK */, FALSE);
        LogPicker(L"[Window] Modal uncloaked seamlessly!");
        return TRUE;
    }

    case WM_COMMAND:
        OnCommand(LOWORD(wParam), HIWORD(wParam), (HWND)lParam);
        return TRUE;

    case WM_CLOSE:
    {
        LogPicker(L"[Window] WM_CLOSE: hWnd=%p m_isModal=%d wParam=%Iu listener=%p", hWnd, m_isModal ? 1 : 0, wParam, m_pListener);
        UninstallModelessKeyboardHook();
        POINT pt = { 0, 0 };
        if (m_hWnd && ::IsWindow(m_hWnd))
        {
            RECT rc;
            GetWindowRect(m_hWnd, &rc);
            pt.x = rc.left;
            pt.y = rc.top;
            LogPicker(L"[Window] WM_CLOSE: rc=(%d,%d,%d,%d)", rc.left, rc.top, rc.right, rc.bottom);
        }
        if (m_pListener)
        {
            if (!m_isConfirmed && !m_isCancelled)
                m_pListener->OnColorCancelled(m_state ? m_state->GetOriginalRgb() : RGB(255, 255, 255));
            m_pListener->OnWindowClosing(pt);
            m_pListener = nullptr;
        }
        if (m_isModal) EndDialog(hWnd, wParam ? IDOK : IDCANCEL);
        else ShowWindow(hWnd, SW_HIDE);
        return TRUE;
    }

    case WM_SETCURSOR:
        if (m_eyedropper.HandleSetCursor()) return TRUE;
        break;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rcClient;
        GetClientRect(hWnd, &rcClient);
        int w = rcClient.right - rcClient.left;
        int h = rcClient.bottom - rcClient.top;
        if (w > 0 && h > 0)
        {
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);
            FillRect(memDC, &rcClient, GetDlgBgBrush());
            m_accordion.DrawCards(memDC);
            int uw = ps.rcPaint.right - ps.rcPaint.left;
            int uh = ps.rcPaint.bottom - ps.rcPaint.top;
            if (uw > 0 && uh > 0)
                BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top, uw, uh, memDC, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);
        }
        EndPaint(hWnd, &ps);
        return TRUE;
    }

    case WM_TIMER:
        if (wParam == ScreenEyedropper::kTimerId && m_eyedropper.IsPicking())
        {
            m_eyedropper.OnTimer(m_hWnd);
            return 0;
        }
        break;

    case WM_MOUSEMOVE:
        if (m_eyedropper.IsPicking())
        {
            m_eyedropper.OnMouseMove(m_hWnd);
            return 0;
        }
        break;

    case WM_LBUTTONUP:
        if (m_eyedropper.IsPicking())
        {
            if (m_eyedropper.HasDragged())
            {
                COLORREF picked = RGB(255, 255, 255);
                if (m_eyedropper.Stop(m_hWnd, true, &picked) && m_state)
                    m_state->SetRgb(picked, Model::ColorChangeSource::ExternalMax);
            }
            return TRUE;
        }
        break;

    case WM_LBUTTONDOWN:
        if (m_eyedropper.IsPicking())
        {
            COLORREF picked = RGB(255, 255, 255);
            if (m_eyedropper.Stop(m_hWnd, true, &picked) && m_state)
                m_state->SetRgb(picked, Model::ColorChangeSource::ExternalMax);
            return TRUE;
        }
        break;

    case WM_RBUTTONDOWN:
        if (m_eyedropper.IsPicking())
        {
            m_eyedropper.Stop(m_hWnd, false, nullptr);
            return TRUE;
        }
        break;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
        {
            if (m_eyedropper.IsPicking()) m_eyedropper.Stop(m_hWnd, false, nullptr);
            else OnCommand(IDCANCEL, 0, nullptr);
            return TRUE;
        }
        if (wParam == VK_RETURN)
        {
            if (!m_eyedropper.IsPicking()) OnCommand(IDOK, 0, nullptr);
            return TRUE;
        }
        break;

    case WM_CONTEXTMENU:
    {
        int ctlId = GetDlgCtrlID((HWND)wParam);
        if (ctlId >= IDC_HIST_SWATCH1 && ctlId <= IDC_HIST_SWATCH12 && m_state)
        {
            m_historyPanel.SetSlotColor(m_hWnd, ctlId - IDC_HIST_SWATCH1, m_state->GetSrgb(), m_settings);
            return 0;
        }
        break;
    }

    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE)
        {
            HideRalPopup();
        }
        else
        {
            s_pActiveInstance = this;
            InstallModelessKeyboardHook(m_hWnd);
        }
        break;

    case WM_DRAWITEM:
    {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (!dis) break;
        if (dis->CtlID == IDC_CURRENT_SWATCH || dis->CtlID == IDC_ORIGINAL_SWATCH)
        {
            COLORREF c = (dis->CtlID == IDC_CURRENT_SWATCH)
                ? (m_eyedropper.IsPicking() ? m_eyedropper.GetLiveSampledColor() : (m_state ? m_state->GetSrgb() : RGB(255, 255, 255)))
                : (m_state ? m_state->GetOriginalRgb() : RGB(255, 255, 255));
            HBRUSH hBrush = CreateSolidBrush(c);
            FillRect(dis->hDC, &dis->rcItem, hBrush);
            DeleteObject(hBrush);
            FrameRect(dis->hDC, &dis->rcItem, (HBRUSH)GetStockObject(BLACK_BRUSH));
            return TRUE;
        }
        if (dis->CtlID == IDC_PICK_BUTTON) { m_eyedropper.DrawButton(dis); return TRUE; }
        if (dis->CtlID == IDC_RAL_DROPBTN) { DrawRalDropButton(dis); return TRUE; }
        if (dis->CtlID == IDC_PLANE_BTN_HS || dis->CtlID == IDC_PLANE_BTN_HV || dis->CtlID == IDC_PLANE_BTN_SV)
        {
            DrawPlaneSubmodeButton(dis);
            return TRUE;
        }
        if (m_historyPanel.DrawSwatch(dis)) return TRUE;
        break;
    }

    case WM_ERASEBKGND:
        SetWindowLongPtr(hWnd, DWLP_MSGRESULT, TRUE);
        return TRUE;

    case WM_DESTROY:
        LogPicker(L"[Window] WM_DESTROY: hWnd=%p", hWnd);
        OnDestroy();
        break;

    default:
        break;
    }
    return FALSE;
}

static void EnsurePanelClassRegistered()
{
    WNDCLASSEX wc = { sizeof(WNDCLASSEX) };
    if (!GetClassInfoEx(hInstance, L"CoolPickerMainPanel", &wc))
    {
        WNDCLASSEX wcDlg = { sizeof(WNDCLASSEX) };
        wcDlg.cbClsExtra = 0;
        wcDlg.cbWndExtra = DLGWINDOWEXTRA;
        wcDlg.hbrBackground = GetDlgBgBrush();
        wcDlg.hCursor = LoadCursor(NULL, IDC_ARROW);
        wcDlg.hInstance = hInstance;
        wcDlg.lpfnWndProc = DefDlgProc;
        wcDlg.lpszClassName = L"CoolPickerMainPanel";
        wcDlg.style = CS_HREDRAW | CS_VREDRAW | CS_GLOBALCLASS;
        RegisterClassEx(&wcDlg);
    }
}

namespace {
struct ScopedTabModalGuard
{
    ScopedTabModalGuard()  { PushLibraryModalState(); PushHarmonyModalState(); }
    ~ScopedTabModalGuard() { PopHarmonyModalState();  PopLibraryModalState();  }
};
}

INT_PTR CoolPickerWindow::LaunchModal(HWND hParent, COLORREF initColor, const wchar_t* title, COLORREF* outColor)
{
    // Preserve modeless globals when a modal picker opens over an open modeless picker.
    CoolPickerWindow* prevActive = s_pActiveInstance;
    ScopedCustomControlsState controlsGuard;
    ScopedTabModalGuard tabGuard;

    using namespace CoolPicker3::Profiling;
    StartupProfiler profiler(L"LaunchModal");
    GetActiveStartupProfiler() = &profiler;
    EnsurePanelClassRegistered();
    CoolPickerWindow window;
    window.m_isModal = true;
    window.m_hOwner = hParent;
    window.m_initTitle = title ? title : L"";
    window.GetState()->SetOriginalRgb(initColor);
    window.GetState()->SetRgb(initColor, Model::ColorChangeSource::ExternalMax);
    INT_PTR res = 0;
    {
        ScopedTimer tModal(&profiler, L"DialogBoxParamW (Modal Dialog Lifetime)", 0);
        LogPicker(L"[Window] LaunchModal: hParent=%p (IsWin=%d), title=%s", hParent, ::IsWindow(hParent) ? 1 : 0, title ? title : L"null");
        SetLastError(0);
        res = DialogBoxParamW(hInstance, MAKEINTRESOURCEW(IDD_PANEL), hParent, DialogProc, (LPARAM)&window);
        if (res <= 0) LogPicker(L"[Window] LaunchModal: DialogBoxParamW returned %Id, err=%lu", res, GetLastError());
    }
    if (outColor) *outColor = window.GetResultColor();
    profiler.DumpLog(L"Modal");
    GetActiveStartupProfiler() = nullptr;

    s_pActiveInstance = prevActive;
    return res;
}

INT_PTR CoolPickerWindow::LaunchModalAColor(HWND hParent, const AColor& initDispAColor, const wchar_t* title, AColor* outDispAColor, POINT* pInitOutPos)
{
    // Preserve modeless globals when a modal picker opens over an open modeless picker.
    CoolPickerWindow* prevActive = s_pActiveInstance;
    ScopedCustomControlsState controlsGuard;
    ScopedTabModalGuard tabGuard;

    using namespace CoolPicker3::Profiling;
    StartupProfiler profiler(L"LaunchModalAColor");
    GetActiveStartupProfiler() = &profiler;
    EnsurePanelClassRegistered();
    CoolPickerWindow window;
    window.m_isModal = true;
    window.m_hOwner = hParent;
    window.m_initTitle = title ? title : L"";
    if (pInitOutPos && (pInitOutPos->x != 0 || pInitOutPos->y != 0))
    {
        window.m_hasInitPos = true;
        window.m_initPos = *pInitOutPos;
    }
    window.GetState()->SetOriginalAColor(initDispAColor);
    window.GetState()->SetAColorExact(initDispAColor, Model::ColorChangeSource::ExternalMax);
    INT_PTR res = 0;
    {
        ScopedTimer tModal(&profiler, L"DialogBoxParamW (Modal AColor Dialog Lifetime)", 0);
        LogPicker(L"[Window] LaunchModalAColor: hParent=%p (IsWin=%d), title=%s", hParent, ::IsWindow(hParent) ? 1 : 0, title ? title : L"null");
        SetLastError(0);
        res = DialogBoxParamW(hInstance, MAKEINTRESOURCEW(IDD_PANEL), hParent, DialogProc, (LPARAM)&window);
        if (res <= 0) LogPicker(L"[Window] LaunchModalAColor: DialogBoxParamW returned %Id, err=%lu", res, GetLastError());
    }
    if (outDispAColor)
    {
        if (res == IDOK && window.GetState())
        {
            AColor outCol = window.GetState()->GetAColor();
            outCol.a = initDispAColor.a; // Preserve original alpha channel
            *outDispAColor = outCol;
        }
        else
        {
            *outDispAColor = initDispAColor;
        }
    }
    profiler.DumpLog(L"ModalAColor");
    GetActiveStartupProfiler() = nullptr;

    s_pActiveInstance = prevActive;
    return res;
}

CoolPickerWindow* CoolPickerWindow::GetCachedInstance()
{
    if (s_cachedModelessWindow && ::IsWindow(s_cachedModelessWindow->GetHwnd()))
        return s_cachedModelessWindow;
    return nullptr;
}

void CoolPickerWindow::CleanupCachedInstance()
{
    if (s_cachedModelessWindow)
    {
        HWND hWnd = s_cachedModelessWindow->GetHwnd();
        if (hWnd && ::IsWindow(hWnd)) ::DestroyWindow(hWnd);
        delete s_cachedModelessWindow;
        s_cachedModelessWindow = nullptr;
    }
}

void CoolPickerWindow::ApplyWindowPresentation(HWND hDlg, const wchar_t* title, const POINT* pInitPos, bool updateButtons)
{
    if (!hDlg || !::IsWindow(hDlg)) return;
    if (updateButtons)
    {
        SetDlgItemTextW(hDlg, IDOK, m_isObjColor ? L"Add Color" : L"OK");
        SetDlgItemTextW(hDlg, IDCANCEL, m_isObjColor ? L"Close" : L"Cancel");
    }
    std::wstring fullTitle(COOLPICKER_BUILD_NAME);
    if (title && wcslen(title) > 0)
    {
        fullTitle += L" - ";
        fullTitle += title;
    }
    SetWindowTextW(hDlg, fullTitle.c_str());
    if (pInitPos && (pInitPos->x != 0 || pInitPos->y != 0) && pInitPos->x != -1 && pInitPos->y != -1)
    {
        SetWindowPos(hDlg, NULL, pInitPos->x, pInitPos->y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void CoolPickerWindow::PrepareForReuse(HWND hOwner, COLORREF initColor, const wchar_t* title, POINT* pInitPos, bool isObjColor)
{
    LogPicker(L"[Window] PrepareForReuse: m_hWnd=%p (IsWin=%d, Vis=%d), hOwner=%p, pInitPos=%p (%d,%d), title=%s",
        m_hWnd, ::IsWindow(m_hWnd) ? 1 : 0, ::IsWindowVisible(m_hWnd) ? 1 : 0, hOwner,
        pInitPos, pInitPos ? pInitPos->x : 0, pInitPos ? pInitPos->y : 0, title ? title : L"null");
    using namespace CoolPicker3::Profiling;
    StartupProfiler profiler(L"PrepareForReuse");
    {
        ScopedTimer tTitle(&profiler, L"Title & Geometry Repositioning", 0);
        m_hOwner = hOwner;
        m_isObjColor = isObjColor;
        m_isConfirmed = false;
        m_isCancelled = false;
        ApplyWindowPresentation(m_hWnd, title, pInitPos, true);
    }
    {
        ScopedTimer tOwner(&profiler, L"Owner HWND Update", 0);
        HWND hTargetOwner = hOwner;
        if (hTargetOwner && ::IsWindow(hTargetOwner))
        {
            if (GetWindowLongPtr(hTargetOwner, GWL_STYLE) & WS_CHILD)
            {
                HWND hRoot = GetAncestor(hTargetOwner, GA_ROOT);
                if (hRoot) hTargetOwner = hRoot;
            }
        }
        if (!hTargetOwner && GetCOREInterface()) hTargetOwner = GetCOREInterface()->GetMAXHWnd();
        if (hTargetOwner && !IsWindowEnabled(hTargetOwner))
        {
            HWND hActive = GetActiveWindow();
            if (hActive && ::IsWindow(hActive) && IsWindowEnabled(hActive))
                hTargetOwner = hActive;
        }

        if (m_hWnd && ::IsWindow(m_hWnd))
        {
            HWND curOwner = (HWND)GetWindowLongPtr(m_hWnd, GWLP_HWNDPARENT);
            if (curOwner != hTargetOwner)
            {
                SetWindowLongPtr(m_hWnd, GWLP_HWNDPARENT, (LONG_PTR)hTargetOwner);
            }
            ::EnableWindow(m_hWnd, TRUE);
        }
    }
    {
        ScopedTimer tState(&profiler, L"State & Swatches Update", 0);
        if (m_state)
        {
            m_state->SetOriginalRgb(initColor);
            m_state->SetRgb(initColor, Model::ColorChangeSource::ExternalMax);
        }
        HWND hCurSw = GetDlgItem(m_hWnd, IDC_CURRENT_SWATCH);
        if (hCurSw) InvalidateRect(hCurSw, nullptr, FALSE);
        HWND hOrigSw = GetDlgItem(m_hWnd, IDC_ORIGINAL_SWATCH);
        if (hOrigSw) InvalidateRect(hOrigSw, nullptr, FALSE);
        InitColorSpaceCombo();
    }
    {
        ScopedTimer tShow(&profiler, L"ShowWindow & SetForegroundWindow", 0);
        s_pActiveInstance = this;
        EnsureHexEditSubclassed(m_hWnd);
        ::EnableWindow(m_hWnd, TRUE);
        BOOL sw = ShowWindow(m_hWnd, SW_SHOW);
        InstallModelessKeyboardHook(m_hWnd);
        RedrawWindow(m_hWnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        BOOL fg = SetForegroundWindow(m_hWnd);
        SetActiveWindow(m_hWnd);
        RECT rcNow = {};
        GetWindowRect(m_hWnd, &rcNow);
        LogPicker(L"[Window] PrepareForReuse DONE: Show=%d SetFg=%d Vis=%d rc=(%d,%d,%d,%d)",
            sw, fg, ::IsWindowVisible(m_hWnd) ? 1 : 0, rcNow.left, rcNow.top, rcNow.right, rcNow.bottom);
    }
    profiler.DumpLog(L"Modeless (Cache Hit - Instant Reuse)");
}

CoolPickerWindow* CoolPickerWindow::CreateModeless(HWND hParent, COLORREF initColor, const wchar_t* title, POINT* pInitPos, bool isObjColor)
{
    LogPicker(L"[Window] CreateModeless ENTER: s_cached=%p (hwnd=%p, IsWin=%d)",
        s_cachedModelessWindow,
        s_cachedModelessWindow ? s_cachedModelessWindow->GetHwnd() : nullptr,
        (s_cachedModelessWindow && ::IsWindow(s_cachedModelessWindow->GetHwnd())) ? 1 : 0);
    if (s_cachedModelessWindow && ::IsWindow(s_cachedModelessWindow->GetHwnd()))
    {
        s_cachedModelessWindow->PrepareForReuse(hParent, initColor, title, pInitPos, isObjColor);
        return s_cachedModelessWindow;
    }

    using namespace CoolPicker3::Profiling;
    StartupProfiler profiler(L"CreateModeless");
    GetActiveStartupProfiler() = &profiler;
    EnsurePanelClassRegistered();
    LogPicker(L"[Window] CreateModeless: initColor=0x%08X (R=%d,G=%d,B=%d), isObjColor=%d, title=%s",
        initColor, GetRValue(initColor), GetGValue(initColor), GetBValue(initColor), isObjColor ? 1 : 0, title ? title : L"null");

    CoolPickerWindow* pWin = new CoolPickerWindow();
    s_cachedModelessWindow = pWin;
    pWin->m_isModal = false;
    pWin->m_isObjColor = isObjColor;
    pWin->m_hOwner = hParent;
    if (pInitPos && (pInitPos->x != 0 || pInitPos->y != 0) && pInitPos->x != -1 && pInitPos->y != -1)
    {
        pWin->m_initPos = *pInitPos;
        pWin->m_hasInitPos = true;
    }
    pWin->GetState()->SetOriginalRgb(initColor);
    pWin->GetState()->SetRgb(initColor, Model::ColorChangeSource::ExternalMax);

    HWND hRealOwner = hParent;
    if (hRealOwner && ::IsWindow(hRealOwner))
    {
        if (GetWindowLongPtr(hRealOwner, GWL_STYLE) & WS_CHILD)
        {
            HWND hRoot = GetAncestor(hRealOwner, GA_ROOT);
            if (hRoot) hRealOwner = hRoot;
        }
    }
    if (!hRealOwner && GetCOREInterface()) hRealOwner = GetCOREInterface()->GetMAXHWnd();
    if (!hRealOwner && hParent) hRealOwner = GetAncestor(hParent, GA_ROOTOWNER);
    if (!hRealOwner) hRealOwner = hParent;

    if (hRealOwner && !IsWindowEnabled(hRealOwner))
    {
        HWND hActive = GetActiveWindow();
        if (hActive && ::IsWindow(hActive) && IsWindowEnabled(hActive))
            hRealOwner = hActive;
    }

    HWND hDlg = nullptr;
    {
        ScopedTimer tCreate(&profiler, L"CreateDialogParamW (Win32 & 60+ SDK Controls)", 0);
        SetLastError(0);
        hDlg = CreateDialogParamW(hInstance, MAKEINTRESOURCEW(IDD_PANEL), hRealOwner, DialogProc, (LPARAM)pWin);
        if (!hDlg) LogPicker(L"[Window] CreateModeless: CreateDialogParamW FAILED err=%lu hInst=%p hRealOwner=%p", GetLastError(), hInstance, hRealOwner);
    }
    if (!hDlg)
    {
        s_cachedModelessWindow = nullptr;
        delete pWin;
        GetActiveStartupProfiler() = nullptr;
        return nullptr;
    }

    pWin->ApplyWindowPresentation(hDlg, title, pInitPos, false);
    ::EnableWindow(hDlg, TRUE);
    LogPicker(L"[Window] CreateModeless: Pre-show cloaking...");
    {
        ScopedTimer tCloak(&profiler, L"DWM Cloaking & Attributes", 0);
        SetDwmBoolAttribute(hDlg, 13 /* DWMWA_CLOAK */, TRUE);
        ShowWindow(hDlg, SW_SHOW);
    }
    {
        ScopedTimer tPre(&profiler, L"Synchronous Pre-rendering (Redraw & Pump)", 0);
        RedrawWindow(hDlg, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    {
        ScopedTimer tUncloak(&profiler, L"DWM Uncloaking & Final Reveal", 0);
        SetDwmBoolAttribute(hDlg, 13 /* DWMWA_CLOAK */, FALSE);
        ::EnableWindow(hDlg, TRUE);
        SetActiveWindow(hDlg);
        SetForegroundWindow(hDlg);
        LogPicker(L"[Window] CreateModeless: Uncloaked and revealed seamlessly!");
    }
    profiler.DumpLog(L"Modeless (Cold Start)");
    GetActiveStartupProfiler() = nullptr;
    return pWin;
}

void CoolPickerWindow::ToggleRalPopup()
{
    HWND hRalEdit = GetDlgItem(m_hWnd, IDC_RAL_EDIT);
    if (!hRalEdit) return;
    if (IsRalPopupVisible())
        HideRalPopup();
    else
        ShowRalPopupForWindow(m_hWnd, hRalEdit, m_state ? m_state->GetSrgb() : RGB(255, 255, 255));
}

void CoolPickerWindow::OnRalCopy()
{
    if (!m_state) return;
    float dE = 0.0f;
    RalCatalog activeCat = GetActiveRalCatalog();
    int nearest = FindNearestRal(activeCat, m_state->GetR(), m_state->GetG(), m_state->GetB(), &dE);
    if (nearest >= 0 && nearest < GetRalCount(activeCat))
    {
        const RalEntry& e = GetRalEntry(activeCat, nearest);
        wchar_t buf[128];
        const wchar_t* hexDigits = (e.hexColor && e.hexColor[0] == L'#') ? (e.hexColor + 1) : (e.hexColor ? e.hexColor : L"");
        bool hasDistinctName = (e.name && e.name[0] && _wcsicmp(e.code, e.name) != 0);
        if (hasDistinctName)
            swprintf_s(buf, 128, L"%s %s (HEX# %s)", e.code, e.name, hexDigits);
        else
            swprintf_s(buf, 128, L"%s (HEX# %s)", e.code, hexDigits);
        CopyUnicodeToClipboard(m_hWnd, buf);
    }
}

void CoolPickerWindow::OnAbout()
{
    if (m_eyedropper.IsPicking()) m_eyedropper.Stop(m_hWnd, false, nullptr);
    DialogBoxParamW(hInstance, MAKEINTRESOURCEW(IDD_ABOUT_DLG), m_hWnd, AboutDlgProc, 0);
}

} // namespace UI
} // namespace CoolPicker3

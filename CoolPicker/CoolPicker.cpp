#include "CoolPicker.h"
#include "MaxBridge/MaxColPickAdapter.h"
#include "Common/DebugLog.h"

// -----------------------------------------------------------------------------
// Constructor & Destructor
// -----------------------------------------------------------------------------
CoolPicker::CoolPicker() {}
CoolPicker::~CoolPicker() {}

#if MAX_RELEASE >= 29000
// =============================================================================
// Implementation: 3ds Max 2027 SDK
// =============================================================================

ColorPicker* CoolPicker::CreateColorPicker(
    HWND hwndOwner,
    const AColor& initColor,
    ColorPicker::Flags flags,
    IPoint2* rp,
    ColorPickerCallback* pCallback,
    const wchar_t* name,
    ColorContext context,
    BOOL bModal
)
{
    return CoolPicker3::MaxBridge::LaunchModeless2027(hwndOwner, initColor, flags, rp, pCallback, name, context, bModal);
}

ColorPicker* CoolPicker::CreateColorPicker(
    HWND hwndOwner,
    const AColor& initColor,
    ColorPicker::Flags flags,
    IPoint2* rp,
    ColorPickerCallback* pCallback,
    const wchar_t* name,
    BOOL bModal
)
{
    return CoolPicker::CreateColorPicker(hwndOwner, initColor, flags, rp, pCallback, name, static_cast<ColorContext>(0), bModal);
}

INT_PTR CoolPicker::ModalColorPicker(
    HWND hwndOwner,
    AColor& initColor,
    ColorPicker::Flags flags,
    IPoint2* rp,
    ColorPickerCallback* pCallback,
    const wchar_t* name,
    ColorContext context
)
{
    return CoolPicker3::MaxBridge::LaunchModal2027(hwndOwner, initColor, flags, rp, pCallback, name, context);
}

extern "C" {
__declspec(dllexport) INT_PTR Core_ModalColorPicker_2027(
    HWND hwndOwner,
    AColor& initColor,
    ColorPicker::Flags flags,
    IPoint2* rp,
    ColorPickerCallback* pCallback,
    const wchar_t* name,
    ColorContext context
)
{
    CoolPicker picker;
    return picker.ModalColorPicker(hwndOwner, initColor, flags, rp, pCallback, name, context);
}

__declspec(dllexport) ColorPicker* Core_CreateColorPicker_2027(
    HWND hwndOwner,
    const AColor& initColor,
    ColorPicker::Flags flags,
    IPoint2* rp,
    ColorPickerCallback* pCallback,
    const wchar_t* name,
    ColorContext context,
    BOOL bModal
)
{
    CoolPicker picker;
    return picker.CreateColorPicker(hwndOwner, initColor, flags, rp, pCallback, name, context, bModal);
}
}

#elif MAX_RELEASE >= 26000
// =============================================================================
// Implementation: 3ds Max 2024 - 2026 SDK
// =============================================================================

INT_PTR CoolPicker::ModalColorPicker(
    HWND hwndOwner,
    DWORD* lpc,
    IPoint2* spos,
    HSVCallback* callBack,
    const MCHAR* name,
    ColorContext context
)
{
    return CoolPicker3::MaxBridge::LaunchModalDword(hwndOwner, lpc, spos, callBack, name, context);
}

INT_PTR CoolPicker::ModalColorPicker(
    HWND hwndOwner,
    AColor* lpc,
    IPoint2* spos,
    HSVCallback* callBack,
    const MCHAR* name,
    ColorContext context
)
{
    return CoolPicker3::MaxBridge::LaunchModalAColor(hwndOwner, lpc, spos, callBack, name, context);
}

ColorPicker* CoolPicker::CreateColorPicker(
    HWND hwndOwner,
    DWORD initColor,
    IPoint2* spos,
    HSVCallback* pcallback,
    const MCHAR* name,
    BOOL isObjectColor,
    ColorContext context
)
{
    return CoolPicker3::MaxBridge::LaunchModelessDword(hwndOwner, initColor, spos, pcallback, name, isObjectColor, context);
}

ColorPicker* CoolPicker::CreateColorPicker(
    HWND hwndOwner,
    AColor initColor,
    IPoint2* spos,
    HSVCallback* pcallback,
    const MCHAR* name,
    BOOL isObjectColor,
    ColorContext context
)
{
    return CoolPicker3::MaxBridge::LaunchModelessAColor(hwndOwner, initColor, spos, pcallback, name, isObjectColor, context);
}

#else
// =============================================================================
// Implementation: 3ds Max 2021 - 2023 SDK
// =============================================================================

INT_PTR CoolPicker::ModalColorPicker(
    HWND hwndOwner,
    DWORD* lpc,
    IPoint2* spos,
    HSVCallback* callBack,
    const MCHAR* name
)
{
    return CoolPicker3::MaxBridge::LaunchModalDword(hwndOwner, lpc, spos, callBack, name);
}

INT_PTR CoolPicker::ModalColorPicker(
    HWND hwndOwner,
    AColor* lpc,
    IPoint2* spos,
    HSVCallback* callBack,
    const MCHAR* name
)
{
    return CoolPicker3::MaxBridge::LaunchModalAColor(hwndOwner, lpc, spos, callBack, name);
}

ColorPicker* CoolPicker::CreateColorPicker(
    HWND hwndOwner,
    DWORD initColor,
    IPoint2* spos,
    HSVCallback* pcallback,
    const MCHAR* name,
    BOOL isObjectColor
)
{
    return CoolPicker3::MaxBridge::LaunchModelessDword(hwndOwner, initColor, spos, pcallback, name, isObjectColor);
}

ColorPicker* CoolPicker::CreateColorPicker(
    HWND hwndOwner,
    AColor initColor,
    IPoint2* spos,
    HSVCallback* pcallback,
    const MCHAR* name,
    BOOL isObjectColor
)
{
    return CoolPicker3::MaxBridge::LaunchModelessAColor(hwndOwner, initColor, spos, pcallback, name, isObjectColor);
}

#endif

#if MAX_RELEASE < 29000
// =============================================================================
// Universal C Exports for Max 2021 - 2026
// =============================================================================
extern "C" {
__declspec(dllexport) INT_PTR Core_ModalColorPicker_DWORD(
    HWND hwndOwner,
    DWORD* lpc,
    IPoint2* spos,
    HSVCallback* callBack,
    const MCHAR* name,
    ColorContext context
)
{
    (void)context;
    LogPicker(L"[Entry] Core_ModalColorPicker_DWORD owner=%p name=%s", hwndOwner, name ? name : L"null");
    INT_PTR r = CoolPicker3::MaxBridge::LaunchModalDword(hwndOwner, lpc, spos, callBack, name);
    LogPicker(L"[Exit] Core_ModalColorPicker_DWORD res=%Id", r);
    return r;
}

__declspec(dllexport) INT_PTR Core_ModalColorPicker_AColor(
    HWND hwndOwner,
    AColor* lpc,
    IPoint2* spos,
    HSVCallback* callBack,
    const MCHAR* name,
    ColorContext context
)
{
    (void)context;
    LogPicker(L"[Entry] Core_ModalColorPicker_AColor owner=%p name=%s", hwndOwner, name ? name : L"null");
    INT_PTR r = CoolPicker3::MaxBridge::LaunchModalAColor(hwndOwner, lpc, spos, callBack, name);
    LogPicker(L"[Exit] Core_ModalColorPicker_AColor res=%Id", r);
    return r;
}

__declspec(dllexport) ColorPicker* Core_CreateColorPicker_DWORD(
    HWND hwndOwner,
    DWORD initColor,
    IPoint2* spos,
    HSVCallback* pcallback,
    const MCHAR* name,
    BOOL isObjectColor,
    ColorContext context
)
{
    (void)context;
    LogPicker(L"[Entry] Core_CreateColorPicker_DWORD owner=%p isObj=%d name=%s", hwndOwner, isObjectColor, name ? name : L"null");
    ColorPicker* p = CoolPicker3::MaxBridge::LaunchModelessDword(hwndOwner, initColor, spos, pcallback, name, isObjectColor);
    LogPicker(L"[Exit] Core_CreateColorPicker_DWORD ptr=%p", p);
    return p;
}

__declspec(dllexport) ColorPicker* Core_CreateColorPicker_AColor(
    HWND hwndOwner,
    AColor initColor,
    IPoint2* spos,
    HSVCallback* pcallback,
    const MCHAR* name,
    BOOL isObjectColor,
    ColorContext context
)
{
    (void)context;
    LogPicker(L"[Entry] Core_CreateColorPicker_AColor owner=%p isObj=%d name=%s", hwndOwner, isObjectColor, name ? name : L"null");
    ColorPicker* p = CoolPicker3::MaxBridge::LaunchModelessAColor(hwndOwner, initColor, spos, pcallback, name, isObjectColor);
    LogPicker(L"[Exit] Core_CreateColorPicker_AColor ptr=%p", p);
    return p;
}
}
#endif

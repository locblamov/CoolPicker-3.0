#pragma once
#ifndef COOLPICKER_MAX_COL_PICK_ADAPTER_H
#define COOLPICKER_MAX_COL_PICK_ADAPTER_H

#include <windows.h>
#include <maxversion.h>
#include "Max.h"
#include "hsv.h"

#if MAX_RELEASE < 26000
#ifndef COLOR_CONTEXT_DEFINED
#define COLOR_CONTEXT_DEFINED
enum class ColorContext {
    COLOR_SPACE_CONTEXT_NONE = 0
};
#endif
#endif

namespace CoolPicker3 {
namespace MaxBridge {

#if MAX_RELEASE >= 29000
INT_PTR LaunchModal2027(HWND hwndOwner, AColor& initColor, ColorPicker::Flags flags, IPoint2* rp, ColorPickerCallback* pCallback, const wchar_t* name, ColorContext context);
ColorPicker* LaunchModeless2027(HWND hwndOwner, const AColor& initColor, ColorPicker::Flags flags, IPoint2* rp, ColorPickerCallback* pCallback, const wchar_t* name, ColorContext context, BOOL bModal);
#else
INT_PTR LaunchModalDword(HWND hwndOwner, DWORD* lpc, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE);
INT_PTR LaunchModalAColor(HWND hwndOwner, AColor* lpc, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE);

ColorPicker* LaunchModelessDword(HWND hwndOwner, DWORD initColor, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, BOOL isObjColor, ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE);
ColorPicker* LaunchModelessAColor(HWND hwndOwner, AColor initColor, IPoint2* spos, HSVCallback* callBack, const MCHAR* name, BOOL isObjColor, ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE);
#endif
void CleanupAllNotifications();

} // namespace MaxBridge
} // namespace CoolPicker3

#endif // COOLPICKER_MAX_COL_PICK_ADAPTER_H

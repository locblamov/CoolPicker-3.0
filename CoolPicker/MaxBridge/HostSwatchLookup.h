#pragma once
#ifndef COOLPICKER_HOST_SWATCH_LOOKUP_H
#define COOLPICKER_HOST_SWATCH_LOOKUP_H

#include <windows.h>
#include "Max.h"

namespace CoolPicker3 {
namespace MaxBridge {

bool IsValidHostColorSwatch(HWND hWnd);
HWND FindObjectColorDialog(HWND hOwner);
bool IsAutoCadPaletteContext(HWND hOwner);
HWND FindColorSwatchInHierarchy(HWND hOwner, IPoint2* spos);

} // namespace MaxBridge
} // namespace CoolPicker3

#endif // COOLPICKER_HOST_SWATCH_LOOKUP_H

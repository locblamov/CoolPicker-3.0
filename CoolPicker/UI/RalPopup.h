#pragma once
#ifndef COOLPICKER_RAL_POPUP_H
#define COOLPICKER_RAL_POPUP_H

#include <windows.h>

namespace CoolPicker3 {
namespace UI {

void DrawRalDropButton(LPDRAWITEMSTRUCT dis);
void ShowRalPopupForWindow(HWND hParent, HWND hRalEdit, COLORREF curColor);
void HideRalPopup();
void CleanupRalPopup();
bool IsRalPopupVisible();

} // namespace UI
} // namespace CoolPicker3

#endif // COOLPICKER_RAL_POPUP_H

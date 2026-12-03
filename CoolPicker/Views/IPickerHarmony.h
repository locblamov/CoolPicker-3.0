#pragma once
#ifndef _I_PICKER_HARMONY_
#define _I_PICKER_HARMONY_

#include <windows.h>
#include "Math/ColorHarmonyMath.h"

using CoolPicker3::Math::HarmonyScheme;
using CoolPicker3::Math::HARMONY_COMPLEMENTARY;
using CoolPicker3::Math::HARMONY_ANALOGOUS;
using CoolPicker3::Math::HARMONY_TRIADIC;
using CoolPicker3::Math::HARMONY_SPLIT_COMPLEMENTARY;
using CoolPicker3::Math::HARMONY_TETRADIC;
using CoolPicker3::Math::HARMONY_SQUARE;

INT_PTR CALLBACK ColorHarmonyProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT WINAPI PickerHarmonyProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void PushHarmonyModalState();
void PopHarmonyModalState();

#endif // _I_PICKER_HARMONY_

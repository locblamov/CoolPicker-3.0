#pragma once
#ifndef _Initialize_CoolPick_Windows_
#define _Initialize_CoolPick_Windows_

#include <windows.h>

// Implemented in DllEntry.cpp (keeps static GDI brushes out of headers).
void InitCoolPickerControls(HINSTANCE hInst);
void UnregisterCoolPickerControls(HINSTANCE hInst);

#endif // _Initialize_CoolPick_Windows_

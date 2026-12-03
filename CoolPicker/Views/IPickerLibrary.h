#pragma once
#ifndef _I_PICKER_LIBRARY_
#define _I_PICKER_LIBRARY_

#include <windows.h>

INT_PTR CALLBACK ColorLibraryProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void PushLibraryModalState();
void PopLibraryModalState();

#endif // _I_PICKER_LIBRARY_

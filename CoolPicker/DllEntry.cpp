#include "UI/CoolPickerWindow.h"
#include "UI/Win32UiHelpers.h"
#include "UI/RalPopup.h"
#include "UI/PickerCustomControls.h"
#include "MaxBridge/MaxColPickAdapter.h"
/**********************************************************************
 *<
	FILE: DllEntry.cpp

	DESCRIPTION:Contains the Dll Entry stuff

	CREATED BY: 

	MODIFIED BY:

	HISTORY: 

 *>	Copyright (c) 2005, All Rights Reserved.
 **********************************************************************/
//from the 3ds max SDK
#include "Max.h"
#include "resource.h"
#include "istdplug.h"
#include "iparamb2.h"

//Forward declaration
TCHAR* GetString(int id);

//Cool Picker specific header files
#include "initialize_coolpick_windows.h"
#include <tchar.h>

LRESULT WINAPI ColorRampProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT WINAPI PickerMixerProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT WINAPI PickerHarmonyProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void FreeMixerCursors();

static HBRUSH s_hClassBrushDlg = nullptr;
static HBRUSH s_hClassBrushRamp = nullptr;
static HBRUSH s_hClassBrushSwatch = nullptr;
static HBRUSH s_hClassBrushHarmony = nullptr;

void InitCoolPickerControls(HINSTANCE hInst)
{
	if (!s_hClassBrushDlg) s_hClassBrushDlg = CreateSolidBrush(RGB(68, 68, 68));
	if (!s_hClassBrushRamp) s_hClassBrushRamp = CreateSolidBrush(RGB(50, 50, 50));
	if (!s_hClassBrushSwatch) s_hClassBrushSwatch = CreateSolidBrush(RGB(68, 68, 68));
	if (!s_hClassBrushHarmony) s_hClassBrushHarmony = CreateSolidBrush(RGB(0x44, 0x44, 0x44));

	WNDCLASSEX wcDlg = { sizeof(WNDCLASSEX) };
	wcDlg.cbClsExtra = 0;
	wcDlg.cbWndExtra = DLGWINDOWEXTRA;
	wcDlg.hbrBackground = s_hClassBrushDlg;
	wcDlg.hCursor = LoadCursor(NULL, IDC_ARROW);
	wcDlg.hInstance = hInst;
	wcDlg.lpfnWndProc = DefDlgProc;
	wcDlg.lpszClassName = _T("CoolPickerMainPanel");
	wcDlg.style = CS_HREDRAW | CS_VREDRAW | CS_GLOBALCLASS;
	RegisterClassEx(&wcDlg);

	WNDCLASSEX wc = { sizeof(WNDCLASSEX) };
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hInstance = hInst;
	wc.lpfnWndProc = ColorRampProc;
	wc.hbrBackground = s_hClassBrushRamp;
	wc.lpszClassName = _T("CustColorRamp");
	wc.style = CS_HREDRAW | CS_VREDRAW;
	RegisterClassEx(&wc);

	memset(&wc, 0, sizeof(wc));
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hInstance = hInst;
	wc.lpfnWndProc = DefWindowProc;
	wc.hbrBackground = s_hClassBrushSwatch;
	wc.lpszClassName = _T("CustColorSwatch");
	wc.style = CS_HREDRAW | CS_VREDRAW;
	RegisterClassEx(&wc);

	memset(&wc, 0, sizeof(wc));
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hInstance = hInst;
	wc.lpfnWndProc = DefWindowProc;
	wc.hbrBackground = (HBRUSH)GetStockObject(NULL_BRUSH);
	wc.lpszClassName = _T("CustColorBig");
	wc.style = CS_HREDRAW | CS_VREDRAW;
	RegisterClassEx(&wc);

	memset(&wc, 0, sizeof(wc));
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.hInstance = hInst;
	wc.lpfnWndProc = PickerMixerProc;
	wc.lpszClassName = _T("CustPickerMixer");
	wc.style = CS_HREDRAW | CS_VREDRAW;
	RegisterClassEx(&wc);

	memset(&wc, 0, sizeof(wc));
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.hbrBackground = s_hClassBrushHarmony;
	wc.hCursor = LoadCursor(NULL, IDC_CROSS);
	wc.hInstance = hInst;
	wc.lpfnWndProc = PickerHarmonyProc;
	wc.lpszClassName = _T("CustPickerHarmony");
	wc.style = CS_HREDRAW | CS_VREDRAW;
	RegisterClassEx(&wc);
}

void UnregisterCoolPickerControls(HINSTANCE hInst)
{
	FreeMixerCursors();
	UnregisterClass(_T("CoolPickerMainPanel"), hInst);
	UnregisterClass(_T("CustColorRamp"), hInst);
	UnregisterClass(_T("CustColorSwatch"), hInst);
	UnregisterClass(_T("CustColorBig"), hInst);
	UnregisterClass(_T("CustPickerMixer"), hInst);
	UnregisterClass(_T("CustPickerHarmony"), hInst);

	if (s_hClassBrushDlg)     { DeleteObject(s_hClassBrushDlg); s_hClassBrushDlg = nullptr; }
	if (s_hClassBrushRamp)    { DeleteObject(s_hClassBrushRamp); s_hClassBrushRamp = nullptr; }
	if (s_hClassBrushSwatch)  { DeleteObject(s_hClassBrushSwatch); s_hClassBrushSwatch = nullptr; }
	if (s_hClassBrushHarmony) { DeleteObject(s_hClassBrushHarmony); s_hClassBrushHarmony = nullptr; }
}

extern ClassDesc2* GetCoolPickerDesc();

//Variable Declaration
HINSTANCE hInstance;

// This function is called by Windows when the DLL is loaded.  This 
// function may also be called many times during time critical operations
// like rendering.  Therefore developers need to be careful what they
// do inside this function.  In the code below, note how after the DLL is
// loaded the first time only a few statements are executed.

BOOL WINAPI DllMain(HINSTANCE hinstDLL,ULONG fdwReason,LPVOID lpvReserved)
{
	if( fdwReason == DLL_PROCESS_ATTACH )
	{
		hInstance = hinstDLL;
		InitCommonControls();
		InitCoolPickerControls(hInstance);
		DisableThreadLibraryCalls(hInstance);
	}
	else if( fdwReason == DLL_PROCESS_DETACH )
	{
		CoolPicker3::MaxBridge::CleanupAllNotifications();
		CoolPicker3::UI::CoolPickerWindow::CleanupCachedInstance();
		CoolPicker3::UI::CleanupRalPopup();
		CoolPicker3::UI::UninstallModelessKeyboardHook();
		UnregisterCoolPickerControls(hInstance);
		CoolPicker3::UI::CleanupSharedUiBrushes();
	}
	return(TRUE);
}

// This function returns a string that describes the DLL and where the user
// could purchase the DLL if they don't have it.
__declspec( dllexport ) const TCHAR* LibDescription()
{
	return GetString(IDS_LIBDESCRIPTION);
}

// This function returns the number of plug-in classes this DLL
//TODO: Must change this number when adding a new class
__declspec( dllexport ) int LibNumberClasses()
{
	return 1;
}

// This function returns the number of plug-in classes this DLL
__declspec( dllexport ) ClassDesc* LibClassDesc(int i)
{
	switch(i) {
	case 0: return GetCoolPickerDesc();
	default: return 0;
	}
}

// This function returns a pre-defined constant indicating the version of 
// the system under which it was compiled.  It is used to allow the system
// to catch obsolete DLLs.
__declspec( dllexport ) ULONG LibVersion()
{
	return VERSION_3DSMAX;
}

// This function is called once, right after your plugin has been loaded by 3ds Max. 
// Perform one-time plugin initialization in this method.
// Return TRUE if you deem your plugin successfully loaded, or FALSE otherwise. If 
// the function returns FALSE, the system will NOT load the plugin, it will then call FreeLibrary
// on your DLL, and send you a message.
__declspec( dllexport ) int LibInitialize(void)
{
	//	#pragma message(TODO("Perform initialization here."))
	return TRUE;
}

// This function is called once, just before the plugin is unloaded. 
// Perform one-time plugin un-initialization in this method."
// The system doesn't pay attention to a return value.
__declspec( dllexport ) int LibShutdown(void)
{
	//#pragma message(TODO("Perform un-initialization here."))
	return TRUE;
}

TCHAR *GetString(int id)
{
	static TCHAR buf[256];

	if (hInstance)
		return LoadString(hInstance, id, buf, sizeof(buf)) ? buf : NULL;
	return NULL;
}


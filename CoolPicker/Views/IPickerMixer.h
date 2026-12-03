#pragma once
#ifndef _I_Picker_Mixer_
#define _I_Picker_Mixer_

#include <windows.h>

class ISpinnerControl;
class ICustEdit;
class IColRamp;

class IPickerMixer
{
public:
	static constexpr int kExtMin = -20;
	static constexpr int kExtMax = 20;
	static constexpr int kExt    = 40;

private:
	HWND hWnd = nullptr;
	HBITMAP oldBmp = nullptr;

public:
	HDC hdc = nullptr;
	HDC memdc = nullptr;
	HBITMAP membmp = nullptr;

	int width = 0;
	int height = 0;
	int x = 0;
	int y = 0;
	int lx = 0;
	int ly = 0;
	float* plane = nullptr;
	double weights[kExt][kExt] = {};
	double weightl[kExt][kExt] = {};
	float oldone[kExt][kExt][3] = {};

	ISpinnerControl* flowSpin = nullptr;
	ICustEdit* flowEdit = nullptr;
	IColRamp* flowRamp = nullptr;

	int oldr = 0, oldg = 0, oldb = 0;
	int saver = 0, saveg = 0, saveb = 0;
	int flow = 30;
	COLORREF backColor = RGB(100, 100, 100);
	BOOL picking = FALSE;

	// Constructor / Destructor
	IPickerMixer();
	explicit IPickerMixer(HWND hwMixer);
	~IPickerMixer();

	HWND GetHwnd() const { return hWnd; }

	void UpdatePickerMixer();
	void Flipout(HDC hdcTarget = nullptr);
	void Stroke(int, int, int);
	void SetBack();

	void SaveMixerState();
	void LoadMixerState();
};

// Setup Functions
void ReleaseIPickerMixer(IPickerMixer *pickerMixer);
IPickerMixer *GetIPickerMixer(HWND hwMixer);
LRESULT WINAPI PickerMixerProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
INT_PTR CALLBACK ColorMixerProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void FreeMixerCursors();
void SetMixerSampleSize(int size);

#endif // _I_Picker_Mixer_

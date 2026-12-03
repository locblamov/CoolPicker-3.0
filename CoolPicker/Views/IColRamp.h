#pragma once
#ifndef _I_COL_RAMP_
#define _I_COL_RAMP_

#include <windows.h>
#include <vector>
#include "Max.h"

class IColRamp
{
private:
	HWND hWnd = nullptr;
public:
	COLORREF lCol = 0, rCol = 0, mCol = 0xDA000000;
	AColor f_leftCol, f_rightCol, f_middleCol;

	int pPos = 0;
	float f_Pos = 0.0f;

	BOOL isTemp = FALSE;
	std::vector<DWORD> m_pixels;
	void SetPixels(const std::vector<DWORD>& pixels) { m_pixels = pixels; }
	void ClearPixels() { m_pixels.clear(); }

	explicit IColRamp(HWND hwRamp);
	~IColRamp();

	HWND GetHwnd() const { return hWnd; }

	void SetColors(COLORREF, COLORREF, COLORREF = 0xDA000000);
	void SetColors(AColor, AColor, AColor);
	void SetTempMode() { isTemp = TRUE; }
	void SetPos(int);
	void SetPos(float);
	void UpdateRamp();
	void Draw(HDC targetDC);
};

// Declarations
void ReleaseIColRamp(IColRamp *colRamp);
IColRamp *GetIColRamp(HWND hwRamp);

#endif // _I_COL_RAMP_

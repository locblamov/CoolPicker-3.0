#include "IColRamp.h"
#include "Common/global_constants.h"
#include "Render/RampPrimitives.h"
#include "Math/ColorMath.h"

IColRamp::IColRamp(HWND hwRamp)
{
	hWnd = hwRamp;
	pPos = lCol = rCol = 0;
	mCol = 0xDA000000;
	isTemp = FALSE;
	if (hWnd)
	{
		SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)this);
	}
}

IColRamp::~IColRamp()
{
	if (hWnd && IsWindow(hWnd))
	{
		SetWindowLongPtr(hWnd, GWLP_USERDATA, 0);
	}
	hWnd = NULL;
}

// Member Functions:
void IColRamp::SetColors(COLORREF col1, COLORREF col2, COLORREF col3)
{
	ClearPixels();
	lCol = col1;
	rCol = col2;
	mCol = col3;
}
void IColRamp::SetColors(AColor col1, AColor col2, AColor col3)
{
	ClearPixels();
	f_leftCol = col1;
	lCol = (COLORREF)col1.toRGB();
	f_rightCol = col2;
	rCol = (COLORREF)col2.toRGB();
	f_middleCol = col3;
	mCol = (COLORREF)col3.toRGB();
}

void IColRamp::SetPos(int pos)
{
	pPos = pos;
	f_Pos = (float)pos / 255.0f;
}
void IColRamp::SetPos(float pos)
{
	f_Pos = pos;
	pPos = (int)(pos * 255.0f);
}
void IColRamp::UpdateRamp()
{
	SendMessage(hWnd, CC_RAMP_UPDATE, (WPARAM)this, 0);
}

void IColRamp::Draw(HDC targetDC)
{
	if (!hWnd || !targetDC) return;
	RECT rect;
	GetClientRect(hWnd, &rect);
	int w = rect.right - rect.left;
	int h = rect.bottom - rect.top;
	if (w <= 0 || h <= 0) return;

	HDC memDC = CreateCompatibleDC(targetDC);
	if (!memDC) return;
	HBITMAP memBmp = CreateCompatibleBitmap(targetDC, w, h);
	if (!memBmp)
	{
		DeleteDC(memDC);
		return;
	}
	HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);
	SetStretchBltMode(memDC, COLORONCOLOR);

	// 1. Draw Ramp background
	RECT drawRc = { 0, 0, w, h };
	if (isTemp)
	{
		CoolPicker3::Render::FillTempRampDC(memDC, drawRc);
	}
	else if (!m_pixels.empty())
	{
		CoolPicker3::Render::FillRampPixelsDC(memDC, drawRc, m_pixels);
	}
	else
	{
		CoolPicker3::Render::FillGradientDC(memDC, drawRc, lCol, rCol, mCol);
	}

	// 2. Draw Thumb
	int usableW = w - 1;
	if (usableW < 1) usableW = 1;
	float normPos = f_Pos;
	if (normPos < 0.0f) normPos = 0.0f;
	if (normPos > 1.0f) normPos = 1.0f;
	int cx = (int)(normPos * (float)usableW + 0.5f);

	CoolPicker3::Render::DrawRampThumb(memDC, cx, h, 0);

	// 3. Atomically transfer memory buffer to screen
	BitBlt(targetDC, rect.left, rect.top, w, h, memDC, 0, 0, SRCCOPY);

	SelectObject(memDC, oldBmp);
	DeleteObject(memBmp);
	DeleteDC(memDC);
}

// Setup Functions:
IColRamp *GetIColRamp(HWND hwRamp)
{
	return new IColRamp(hwRamp);
}

void ReleaseIColRamp(IColRamp *colRamp)
{
	delete colRamp;
}

LRESULT WINAPI ColorRampProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC hDC = BeginPaint(hWnd, &ps);
			IColRamp* ramp = (IColRamp*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
			if (ramp)
			{
				ramp->Draw(hDC);
			}
			EndPaint(hWnd, &ps);
			return 0;
		}

		case CC_RAMP_UPDATE:
		{
			IColRamp* ramp = (IColRamp*)wParam;
			if (ramp)
			{
				SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)ramp);
			}
			else
			{
				ramp = (IColRamp*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
			}
			if (ramp)
			{
				HDC hDC = GetDC(hWnd);
				if (hDC)
				{
					ramp->Draw(hDC);
					ReleaseDC(hWnd, hDC);
				}
			}
			return 0;
		}

		case WM_ERASEBKGND:
			return 1; // Don't erase background to eliminate flicker and black ticks

		case WM_LBUTTONUP:
			PostMessage(GetParent(hWnd), CC_RAMP_ENDCHANGE, (WPARAM)hWnd, 0);
			ReleaseCapture();
			break;

		case WM_MOUSEMOVE:
		case WM_LBUTTONDOWN:
			if (wParam == MK_LBUTTON)
			{		
				RECT rect;
				double pos;

				SetCapture(hWnd);

				GetClientRect(hWnd, &rect);
				
				int usableW = (rect.right - rect.left) - 1;
				if (usableW < 1) usableW = 1;
				int mx = GET_X_LPARAM(lParam);
				if (mx < 0) mx = 0;
				if (mx > usableW) mx = usableW;
				pos = ((double)mx) / ((double)usableW);
				pos *= 255.0;
				PostMessage(GetParent(hWnd), CC_RAMP_CHANGE, (WPARAM)hWnd, (UINT)CoolPicker3::Math::Clamp((int)(pos + 0.5), 0, 255));	
			}
			break;

		case WM_CREATE:
		default:
			return( DefWindowProc( hWnd, msg, wParam, lParam ));
	}
	return FALSE;
}

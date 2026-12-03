#include "IPickerHarmony.h"
#include "resource.h"
#include "Common/global_constants.h"
#include "UI/CoolPickerWindow.h"
#include "Math/ColorMath.h"
#include "Math/ColorHarmonyMath.h"
#include "Render/VectorPrimitives.h"
#include "UI/PickerSettingsStore.h"
#include "UI/Win32UiHelpers.h"
#include "3dsmaxport.h"
#include <cmath>
#include <vector>

#define HARMONY_PI 3.14159265358979323846f

struct HarmonyState
{
	int h; // 0..255 (Max SDK hue)
	int s; // 0..255
	int v; // 0..255
	HarmonyScheme scheme;
	HBITMAP hCachedWheelBmp;
	int cachedW;
	int cachedH;
	int cachedV;
	COLORREF colors[4];
	float huesDeg[4];
	int numColors;
	HWND hDlg;
	HWND hWheelWnd;
	HWND hSchemeCombo;
	HWND hSwatches[4];

	HarmonyState()
	{
		h = 0; s = 255; v = 255;
		scheme = HARMONY_COMPLEMENTARY;
		hCachedWheelBmp = NULL;
		cachedW = 0; cachedH = 0; cachedV = -1;
		numColors = 2;
		colors[0] = RGB(255, 0, 0);
		colors[1] = RGB(0, 255, 255);
		colors[2] = 0; colors[3] = 0;
		huesDeg[0] = 0.0f; huesDeg[1] = 180.0f; huesDeg[2] = 0.0f; huesDeg[3] = 0.0f;
		hDlg = NULL; hWheelWnd = NULL; hSchemeCombo = NULL;
		for (int i = 0; i < 4; ++i) hSwatches[i] = NULL;
	}

	~HarmonyState()
	{
		if (hCachedWheelBmp)
		{
			DeleteObject(hCachedWheelBmp);
			hCachedWheelBmp = NULL;
		}
	}
};

static HarmonyState s_harmony;
static bool s_bHarmonyDragging = false;
static bool s_bApplyingHarmonySwatch = false;

static void LoadHarmonySettings()
{
	CoolPicker3::UI::PickerSettingsStore settings;
	s_harmony.scheme = (HarmonyScheme)settings.LoadHarmonyScheme();
	s_harmony.numColors = (s_harmony.scheme == HARMONY_COMPLEMENTARY) ? 2
		: ((s_harmony.scheme == HARMONY_TETRADIC || s_harmony.scheme == HARMONY_SQUARE) ? 4 : 3);
}

static void SaveHarmonySettings()
{
	CoolPicker3::UI::PickerSettingsStore settings;
	settings.SaveHarmonyScheme((int)s_harmony.scheme);
}

static void CalculateHarmonies()
{
	float curHueDeg = (s_harmony.h / 255.0f) * 360.0f;
	float sat = s_harmony.s / 255.0f;
	float val = s_harmony.v / 255.0f;

	std::vector<CoolPicker3::Math::HarmonyColorResult> results =
		CoolPicker3::Math::CalculateHarmony(s_harmony.scheme, curHueDeg, sat, val);

	int count = (int)results.size();
	if (count > 4) count = 4;
	s_harmony.numColors = count;
	for (int i = 0; i < count; ++i)
	{
		s_harmony.colors[i] = results[i].color;
		s_harmony.huesDeg[i] = results[i].hueDeg;
	}
}

static void RenderWheelBitmap(HDC hdc, int width, int height, int val)
{
	if (s_harmony.hCachedWheelBmp && s_harmony.cachedW == width && s_harmony.cachedH == height && s_harmony.cachedV == val)
		return;

	if (s_harmony.hCachedWheelBmp)
	{
		DeleteObject(s_harmony.hCachedWheelBmp);
		s_harmony.hCachedWheelBmp = NULL;
	}

	BITMAPINFO bmi = { 0 };
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height; // top-down
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	uint32_t* pixels = NULL;
	s_harmony.hCachedWheelBmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, (void**)&pixels, NULL, 0);
	if (!s_harmony.hCachedWheelBmp || !pixels) return;

	s_harmony.cachedW = width;
	s_harmony.cachedH = height;
	s_harmony.cachedV = val;

	float cx = width / 2.0f;
	float cy = height / 2.0f;
	float maxR = (cx < cy ? cx : cy) - 8.0f;
	if (maxR < 10.0f) maxR = 10.0f;
	float fVal = val / 255.0f;

	uint32_t bgCol = 0x00444444; // Gray 444444 matching Tri mode

	for (int y = 0; y < height; ++y)
	{
		float dy = y - cy;
		for (int x = 0; x < width; ++x)
		{
			float dx = x - cx;
			float dist = sqrtf(dx * dx + dy * dy);
			if (dist <= maxR)
			{
				float angle = atan2f(dy, dx) * (180.0f / HARMONY_PI);
				if (angle < 0.0f) angle += 360.0f;
				float sat = dist / maxR;
				COLORREF c = CoolPicker3::Math::HsvToRgbDirect(angle, sat, fVal);
				if (dist > maxR - 1.0f)
				{
					float alpha = maxR - dist;
					if (alpha < 0.0f) alpha = 0.0f;
					if (alpha > 1.0f) alpha = 1.0f;
					int r = (int)(GetRValue(c) * alpha + 0x44 * (1.0f - alpha) + 0.5f);
					int g = (int)(GetGValue(c) * alpha + 0x44 * (1.0f - alpha) + 0.5f);
					int b = (int)(GetBValue(c) * alpha + 0x44 * (1.0f - alpha) + 0.5f);
					pixels[y * width + x] = (r << 16) | (g << 8) | b;
				}
				else
				{
					pixels[y * width + x] = (GetRValue(c) << 16) | (GetGValue(c) << 8) | GetBValue(c);
				}
			}
			else
			{
				pixels[y * width + x] = bgCol;
			}
		}
	}
}

static void PaintHarmonyWheel(HWND hWnd, HDC hdc)
{
	RECT rc;
	GetClientRect(hWnd, &rc);
	int w = rc.right - rc.left;
	int h = rc.bottom - rc.top;
	if (w <= 0 || h <= 0) return;

	HDC memDC = CreateCompatibleDC(hdc);
	HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
	HBITMAP oldMemBmp = (HBITMAP)SelectObject(memDC, memBmp);

	RenderWheelBitmap(memDC, w, h, s_harmony.v);
	HDC dibDC = CreateCompatibleDC(memDC);
	HBITMAP oldDibBmp = (HBITMAP)SelectObject(dibDC, s_harmony.hCachedWheelBmp);
	BitBlt(memDC, 0, 0, w, h, dibDC, 0, 0, SRCCOPY);
	SelectObject(dibDC, oldDibBmp);
	DeleteDC(dibDC);

	float cx = w / 2.0f;
	float cy = h / 2.0f;
	float maxR = (cx < cy ? cx : cy) - 8.0f;
	if (maxR < 10.0f) maxR = 10.0f;

	float curSat = s_harmony.s / 255.0f;
	float mainR = curSat * maxR;

	std::vector<POINT> pts;
	int count = s_harmony.numColors;
	if (count < 1) count = 1;
	if (count > 4) count = 4;
	pts.reserve(count);
	for (int i = 0; i < count; ++i)
	{
		float a = s_harmony.huesDeg[i] * (HARMONY_PI / 180.0f);
		POINT p;
		p.x = (LONG)(cx + mainR * cosf(a) + 0.5f);
		p.y = (LONG)(cy + mainR * sinf(a) + 0.5f);
		pts.push_back(p);
	}

	HPEN hLinePen = CreatePen(PS_DOT, 1, RGB(180, 180, 180));
	HPEN hOldPen = (HPEN)SelectObject(memDC, hLinePen);
	SetBkMode(memDC, TRANSPARENT);
	if (s_harmony.scheme == HARMONY_TRIADIC || s_harmony.scheme == HARMONY_TETRADIC || s_harmony.scheme == HARMONY_SQUARE)
	{
		for (size_t i = 0; i < pts.size(); ++i)
		{
			size_t nextIdx = (i + 1) % pts.size();
			MoveToEx(memDC, pts[i].x, pts[i].y, NULL);
			LineTo(memDC, pts[nextIdx].x, pts[nextIdx].y);
		}
	}
	else
	{
		for (size_t i = 1; i < pts.size(); ++i)
		{
			MoveToEx(memDC, pts[0].x, pts[0].y, NULL);
			LineTo(memDC, pts[i].x, pts[i].y);
		}
	}
	SelectObject(memDC, hOldPen);
	DeleteObject(hLinePen);

	HPEN hRimPen = CreatePen(PS_SOLID, 1, RGB(45, 45, 45));
	HPEN hOldP = (HPEN)SelectObject(memDC, hRimPen);
	HBRUSH hOldB = (HBRUSH)SelectObject(memDC, GetStockObject(NULL_BRUSH));
	Ellipse(memDC, (int)(cx - maxR + 0.5f), (int)(cy - maxR + 0.5f), (int)(cx + maxR + 1.5f), (int)(cy + maxR + 1.5f));
	SelectObject(memDC, hOldB);
	SelectObject(memDC, hOldP);
	DeleteObject(hRimPen);

	for (size_t i = 1; i < pts.size(); ++i)
	{
		CoolPicker3::Render::DrawCircleMarker(memDC, pts[i].x, pts[i].y, 5);
	}
	CoolPicker3::Render::DrawCircleMarker(memDC, pts[0].x, pts[0].y, 7);

	BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
	SelectObject(memDC, oldMemBmp);
	DeleteObject(memBmp);
	DeleteDC(memDC);
}

static void UpdateSwatchesLayout()
{
	if (!s_harmony.hDlg || !s_harmony.hSwatches[0] || !IsWindow(s_harmony.hSwatches[0])) return;
	RECT rcClient;
	GetClientRect(s_harmony.hDlg, &rcClient);
	int dlgW = rcClient.right - rcClient.left;
	if (dlgW <= 0) return;

	RECT rcSw1;
	GetWindowRect(s_harmony.hSwatches[0], &rcSw1);
	MapWindowPoints(NULL, s_harmony.hDlg, (LPPOINT)&rcSw1, 2);

	int swatchY = rcSw1.top;
	int swatchH = rcSw1.bottom - rcSw1.top;
	if (swatchH <= 0) swatchH = 24;

	int margin = 3;
	int n = s_harmony.numColors;
	if (n < 2) n = 2;
	if (n > 4) n = 4;
	int gap = 3;
	int availW = (dlgW - 2 * margin) - (n - 1) * gap;
	int swatchW = availW / n;

	for (int i = 0; i < 4; ++i)
	{
		HWND hSw = s_harmony.hSwatches[i];
		if (!hSw || !IsWindow(hSw)) continue;

		if (i < n)
		{
			int sx = margin + i * (swatchW + gap);
			int w = (i == n - 1) ? (dlgW - margin - sx) : swatchW;
			SetWindowPos(hSw, NULL, sx, swatchY, w, swatchH, SWP_NOZORDER | SWP_SHOWWINDOW);
			InvalidateRect(hSw, NULL, TRUE);
		}
		else
		{
			ShowWindow(hSw, SW_HIDE);
		}
	}

	HWND hToHist = GetDlgItem(s_harmony.hDlg, IDC_HARMONY_TO_HISTORY);
	if (hToHist && IsWindow(hToHist))
	{
		RECT rcH;
		GetWindowRect(hToHist, &rcH);
		MapWindowPoints(NULL, s_harmony.hDlg, (LPPOINT)&rcH, 2);
		int histH = rcH.bottom - rcH.top;
		if (histH <= 0) histH = 22;
		SetWindowPos(hToHist, NULL, margin, rcH.top, dlgW - 2 * margin, histH, SWP_NOZORDER | SWP_SHOWWINDOW);
	}

	HWND hScheme = s_harmony.hSchemeCombo;
	HWND hSync = GetDlgItem(s_harmony.hDlg, IDC_HARMONY_SYNC);
	if (hScheme && hSync && IsWindow(hScheme) && IsWindow(hSync))
	{
		RECT rcS, rcB;
		GetWindowRect(hScheme, &rcS);
		MapWindowPoints(NULL, s_harmony.hDlg, (LPPOINT)&rcS, 2);
		GetWindowRect(hSync, &rcB);
		MapWindowPoints(NULL, s_harmony.hDlg, (LPPOINT)&rcB, 2);
		int btnW = rcB.right - rcB.left;
		if (btnW < 75) btnW = 75;
		int syncX = dlgW - margin - btnW;
		int btnH = rcB.bottom - rcB.top;
		if (btnH <= 0) btnH = 20;
		int comboH = rcS.bottom - rcS.top;
		if (comboH <= 0) comboH = 20;
		SetWindowPos(hSync, NULL, syncX, rcB.top, btnW, btnH, SWP_NOZORDER | SWP_SHOWWINDOW);
		SetWindowPos(hScheme, NULL, margin, rcS.top, syncX - margin - 4, comboH, SWP_NOZORDER | SWP_SHOWWINDOW);
	}
}

LRESULT WINAPI PickerHarmonyProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hWnd, &ps);
		PaintHarmonyWheel(hWnd, hdc);
		EndPaint(hWnd, &ps);
		return 0;
	}
	case WM_LBUTTONDOWN:
	{
		SetCapture(hWnd);
		s_bHarmonyDragging = true;
	}
	// Fall through to mouse move
	case WM_MOUSEMOVE:
	{
		if (s_bHarmonyDragging || (wParam & MK_LBUTTON))
		{
			RECT rc;
			GetClientRect(hWnd, &rc);
			int w = rc.right - rc.left;
			int h = rc.bottom - rc.top;
			float cx = w / 2.0f;
			float cy = h / 2.0f;
			float maxR = (cx < cy ? cx : cy) - 8.0f;
			if (maxR < 10.0f) maxR = 10.0f;

			float mouseX = (float)(short)LOWORD(lParam);
			float mouseY = (float)(short)HIWORD(lParam);
			float dx = mouseX - cx;
			float dy = mouseY - cy;
			float dist = sqrtf(dx * dx + dy * dy);

			float angle = atan2f(dy, dx) * (180.0f / HARMONY_PI);
			if (angle < 0.0f) angle += 360.0f;

			float sat = dist / maxR;
			if (sat > 1.0f) sat = 1.0f;

			int h255 = (int)((angle / 360.0f) * 255.0f + 0.5f);
			if (h255 > 255) h255 = 255;
			int s255 = (int)(sat * 255.0f + 0.5f);
			if (s255 > 255) s255 = 255;

			s_harmony.h = h255;
			s_harmony.s = s255;

			CalculateHarmonies();

			InvalidateRect(hWnd, NULL, FALSE);
			UpdateWindow(hWnd);

			for (int i = 0; i < s_harmony.numColors; ++i)
			{
				if (s_harmony.hSwatches[i])
				{
					InvalidateRect(s_harmony.hSwatches[i], NULL, FALSE);
					UpdateWindow(s_harmony.hSwatches[i]);
				}
			}

			SendMessage(GetParent(s_harmony.hDlg), CC_BIG_CHANGE, (WPARAM)RGB(s_harmony.h, s_harmony.s, s_harmony.v), 0);
		}
		return 0;
	}
	case WM_LBUTTONUP:
	{
		if (s_bHarmonyDragging)
		{
			ReleaseCapture();
			s_bHarmonyDragging = false;
		}
		return 0;
	}
	case WM_ERASEBKGND:
		return 1;
	}
	return DefWindowProc(hWnd, msg, wParam, lParam);
}

static void SyncHarmonyWithCurrentColor(HWND hWnd)
{
	CoolPicker3::UI::CoolPickerWindow* v3Win = CoolPicker3::UI::CoolPickerWindow::GetActiveInstance();
	if (v3Win && v3Win->GetState())
	{
		auto* st = v3Win->GetState();
		int h255 = (int)((st->GetHueNorm() * 255.0f) + 0.5f);
		if (h255 > 255) h255 = 255;
		s_harmony.h = h255;
		s_harmony.s = st->GetSat255();
		s_harmony.v = st->GetVal255();

		CalculateHarmonies();

		if (s_harmony.hWheelWnd && IsWindow(s_harmony.hWheelWnd))
			InvalidateRect(s_harmony.hWheelWnd, NULL, FALSE);
		UpdateSwatchesLayout();
		for (int i = 0; i < s_harmony.numColors; ++i)
		{
			if (s_harmony.hSwatches[i]) InvalidateRect(s_harmony.hSwatches[i], NULL, TRUE);
		}
	}
	(void)hWnd;
}

INT_PTR CALLBACK ColorHarmonyProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_INITDIALOG:
	{
		s_harmony.hDlg = hWnd;
		LoadHarmonySettings();
		s_harmony.hWheelWnd = GetDlgItem(hWnd, IDC_HARMONY_WHEEL);
		s_harmony.hSchemeCombo = GetDlgItem(hWnd, IDC_HARMONY_SCHEME);
		s_harmony.hSwatches[0] = GetDlgItem(hWnd, IDC_HARMONY_SWATCH1);
		s_harmony.hSwatches[1] = GetDlgItem(hWnd, IDC_HARMONY_SWATCH2);
		s_harmony.hSwatches[2] = GetDlgItem(hWnd, IDC_HARMONY_SWATCH3);
		s_harmony.hSwatches[3] = GetDlgItem(hWnd, IDC_HARMONY_SWATCH4);

		if (s_harmony.hSchemeCombo)
		{
			SendMessage(s_harmony.hSchemeCombo, CB_RESETCONTENT, 0, 0);
			SendMessage(s_harmony.hSchemeCombo, CB_ADDSTRING, 0, (LPARAM)L"Complementary (2 colors)");
			SendMessage(s_harmony.hSchemeCombo, CB_ADDSTRING, 0, (LPARAM)L"Analogous (3 colors)");
			SendMessage(s_harmony.hSchemeCombo, CB_ADDSTRING, 0, (LPARAM)L"Triadic (3 colors)");
			SendMessage(s_harmony.hSchemeCombo, CB_ADDSTRING, 0, (LPARAM)L"Split-Complementary (3 colors)");
			SendMessage(s_harmony.hSchemeCombo, CB_ADDSTRING, 0, (LPARAM)L"Tetradic / Rectangle (4 colors)");
			SendMessage(s_harmony.hSchemeCombo, CB_ADDSTRING, 0, (LPARAM)L"Square (4 colors)");
			SendMessage(s_harmony.hSchemeCombo, CB_SETCURSEL, (WPARAM)s_harmony.scheme, 0);
		}

		UpdateSwatchesLayout();
		SyncHarmonyWithCurrentColor(hWnd);
		return TRUE;
	}

	case WM_SIZE:
	{
		UpdateSwatchesLayout();
		break;
	}

	case WM_ERASEBKGND:
	{
		HDC hdc = (HDC)wParam;
		RECT rc;
		GetClientRect(hWnd, &rc);
		FillRect(hdc, &rc, CoolPicker3::UI::GetDlgBgBrush());
		SetWindowLongPtr(hWnd, DWLP_MSGRESULT, TRUE);
		return TRUE;
	}

	case WM_CTLCOLORDLG:
		return (INT_PTR)CoolPicker3::UI::GetDlgBgBrush();

	case WM_CTLCOLORSTATIC:
	{
		HWND hCtrl = (HWND)lParam;
		if (hCtrl == s_harmony.hSchemeCombo)
		{
			return FALSE; // Let 3ds Max / Windows native theme paint the combobox cleanly
		}
		HDC hdc = (HDC)wParam;
		SetTextColor(hdc, RGB(200, 200, 200));
		SetBkMode(hdc, TRANSPARENT);
		return (INT_PTR)CoolPicker3::UI::GetDlgBgBrush();
	}

	case CC_BIG_COLORCHANGED:
	{
		if (s_bHarmonyDragging)
		{
			break;
		}

		if (s_bApplyingHarmonySwatch)
		{
			s_bApplyingHarmonySwatch = false;
			break;
		}

		int h = GetRValue((COLORREF)wParam);
		int s = GetGValue((COLORREF)wParam);
		int v = GetBValue((COLORREF)wParam);

		if (s_harmony.h == h && s_harmony.s == s && s_harmony.v == v)
		{
			break;
		}

		s_harmony.h = h;
		s_harmony.s = s;
		s_harmony.v = v;

		CalculateHarmonies();
		if (s_harmony.hWheelWnd && IsWindow(s_harmony.hWheelWnd))
		{
			InvalidateRect(s_harmony.hWheelWnd, NULL, FALSE);
		}
		for (int i = 0; i < s_harmony.numColors; ++i)
		{
			if (s_harmony.hSwatches[i]) InvalidateRect(s_harmony.hSwatches[i], NULL, FALSE);
		}
		break;
	}

	case WM_DRAWITEM:
	{
		LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
		if (dis)
		{
			int swatchIdx = -1;
			if (dis->CtlID == IDC_HARMONY_SWATCH1) swatchIdx = 0;
			else if (dis->CtlID == IDC_HARMONY_SWATCH2) swatchIdx = 1;
			else if (dis->CtlID == IDC_HARMONY_SWATCH3) swatchIdx = 2;
			else if (dis->CtlID == IDC_HARMONY_SWATCH4) swatchIdx = 3;

			if (swatchIdx >= 0)
			{
				if (swatchIdx >= s_harmony.numColors)
				{
					ShowWindow(dis->hwndItem, SW_HIDE);
					return TRUE;
				}

				HDC hdc = dis->hDC;
				RECT rc = dis->rcItem;
				COLORREF col = s_harmony.colors[swatchIdx];

				HBRUSH hBrush = CreateSolidBrush(col);
				FillRect(hdc, &rc, hBrush);
				DeleteObject(hBrush);

				// Crisp border
				CoolPicker3::Render::DrawBorder(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, RGB(60, 60, 60));

				// Draw mini text e.g. #Hex
				wchar_t hexStr[16];
				swprintf_s(hexStr, 16, L"#%02X%02X%02X", GetRValue(col), GetGValue(col), GetBValue(col));
				SetBkMode(hdc, TRANSPARENT);
				int lum = (int)(0.299f * GetRValue(col) + 0.587f * GetGValue(col) + 0.114f * GetBValue(col));
				SetTextColor(hdc, lum > 140 ? RGB(20, 20, 20) : RGB(240, 240, 240));
				HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
				HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);
				DrawText(hdc, hexStr, -1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
				SelectObject(hdc, hOldFont);

				return TRUE;
			}
		}
		break;
	}

	case WM_COMMAND:
	{
		if (LOWORD(wParam) == IDC_HARMONY_TO_HISTORY)
		{
			if (s_harmony.numColors > 0)
			{
				CoolPicker3::UI::CoolPickerWindow* v3Win = CoolPicker3::UI::CoolPickerWindow::GetActiveInstance();
				if (v3Win)
				{
					for (int i = s_harmony.numColors - 1; i >= 0; --i)
					{
						v3Win->AddToHistory(s_harmony.colors[i]);
					}
				}

			}
			return 0;
		}

		if (LOWORD(wParam) == IDC_HARMONY_SYNC)
		{
			SyncHarmonyWithCurrentColor(hWnd);
			return 0;
		}

		if (LOWORD(wParam) == IDC_HARMONY_SCHEME)
		{
			if (HIWORD(wParam) == CBN_SELCHANGE)
			{
				int sel = (int)SendMessage(s_harmony.hSchemeCombo, CB_GETCURSEL, 0, 0);
				if (sel >= 0 && sel <= 5)
				{
					s_harmony.scheme = (HarmonyScheme)sel;
					SaveHarmonySettings();
					CalculateHarmonies();
					UpdateSwatchesLayout();
					if (s_harmony.hWheelWnd) InvalidateRect(s_harmony.hWheelWnd, NULL, FALSE);
				}
			}
			return 0;
		}

		int clickedSwatch = -1;
		if (LOWORD(wParam) == IDC_HARMONY_SWATCH1) clickedSwatch = 0;
		else if (LOWORD(wParam) == IDC_HARMONY_SWATCH2) clickedSwatch = 1;
		else if (LOWORD(wParam) == IDC_HARMONY_SWATCH3) clickedSwatch = 2;
		else if (LOWORD(wParam) == IDC_HARMONY_SWATCH4) clickedSwatch = 3;

		if (clickedSwatch >= 0 && clickedSwatch < s_harmony.numColors)
		{
			float targetHueDeg = s_harmony.huesDeg[clickedSwatch];
			int h255 = (int)((targetHueDeg / 360.0f) * 255.0f + 0.5f);
			if (h255 > 255) h255 = 255;

			s_bApplyingHarmonySwatch = true;
			SendMessage(GetParent(s_harmony.hDlg), CC_BIG_CHANGE, (WPARAM)RGB(h255, s_harmony.s, s_harmony.v), 0);
			return 0;
		}
		break;
	}

	case WM_DESTROY:
	{
		if (s_harmony.hCachedWheelBmp)
		{
			DeleteObject(s_harmony.hCachedWheelBmp);
			s_harmony.hCachedWheelBmp = NULL;
		}
		s_harmony.cachedW = 0;
		s_harmony.cachedH = 0;
		s_harmony.cachedV = -1;
		s_harmony.hDlg = NULL;
		s_harmony.hWheelWnd = NULL;
		s_harmony.hSchemeCombo = NULL;
		for (int i = 0; i < 4; ++i) s_harmony.hSwatches[i] = NULL;
		s_bHarmonyDragging = false;
		s_bApplyingHarmonySwatch = false;
		break;
	}
	}
	return FALSE;
}

struct HarmonyModalSnapshot
{
	int h = 0, s = 255, v = 255;
	HarmonyScheme scheme = HARMONY_COMPLEMENTARY;
	HBITMAP savedWheelBmp = NULL;
	int cachedW = 0, cachedH = 0, cachedV = -1;
	COLORREF colors[4] = {};
	float huesDeg[4] = {};
	int numColors = 2;
	HWND hDlg = NULL, hWheelWnd = NULL, hSchemeCombo = NULL;
	HWND hSwatches[4] = {};
	bool dragging = false;
	bool applying = false;
};

static std::vector<HarmonyModalSnapshot> s_harmonyModalStack;

void PushHarmonyModalState()
{
	HarmonyModalSnapshot snap;
	snap.h = s_harmony.h; snap.s = s_harmony.s; snap.v = s_harmony.v;
	snap.scheme = s_harmony.scheme;
	snap.savedWheelBmp = s_harmony.hCachedWheelBmp;
	snap.cachedW = s_harmony.cachedW; snap.cachedH = s_harmony.cachedH; snap.cachedV = s_harmony.cachedV;
	for (int i = 0; i < 4; ++i) { snap.colors[i] = s_harmony.colors[i]; snap.huesDeg[i] = s_harmony.huesDeg[i]; snap.hSwatches[i] = s_harmony.hSwatches[i]; }
	snap.numColors = s_harmony.numColors;
	snap.hDlg = s_harmony.hDlg; snap.hWheelWnd = s_harmony.hWheelWnd; snap.hSchemeCombo = s_harmony.hSchemeCombo;
	snap.dragging = s_bHarmonyDragging;
	snap.applying = s_bApplyingHarmonySwatch;
	s_harmonyModalStack.push_back(snap);

	// Detach HBITMAP before resetting s_harmony so modal WM_DESTROY never touches modeless bitmap.
	s_harmony.hCachedWheelBmp = NULL;
	s_harmony = HarmonyState();
	s_bHarmonyDragging = false;
	s_bApplyingHarmonySwatch = false;
}

void PopHarmonyModalState()
{
	if (s_harmonyModalStack.empty()) return;
	if (s_harmony.hCachedWheelBmp)
	{
		DeleteObject(s_harmony.hCachedWheelBmp);
		s_harmony.hCachedWheelBmp = NULL;
	}
	HarmonyModalSnapshot snap = s_harmonyModalStack.back();
	s_harmonyModalStack.pop_back();
	s_harmony.h = snap.h; s_harmony.s = snap.s; s_harmony.v = snap.v;
	s_harmony.scheme = snap.scheme;
	s_harmony.hCachedWheelBmp = snap.savedWheelBmp;
	s_harmony.cachedW = snap.cachedW; s_harmony.cachedH = snap.cachedH; s_harmony.cachedV = snap.cachedV;
	for (int i = 0; i < 4; ++i) { s_harmony.colors[i] = snap.colors[i]; s_harmony.huesDeg[i] = snap.huesDeg[i]; s_harmony.hSwatches[i] = snap.hSwatches[i]; }
	s_harmony.numColors = snap.numColors;
	s_harmony.hDlg = snap.hDlg; s_harmony.hWheelWnd = snap.hWheelWnd; s_harmony.hSchemeCombo = snap.hSchemeCombo;
	s_bHarmonyDragging = snap.dragging;
	s_bApplyingHarmonySwatch = snap.applying;
}

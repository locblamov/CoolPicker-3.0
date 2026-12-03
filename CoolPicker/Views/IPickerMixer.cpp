/*===================================================================
					MIXER CONTROL
	This is for the Painter color picker. This is
	the one	where the user paints with a brush and
	mixes up colors.
===================================================================*/
#include "IPickerMixer.h"
#include "CoolPick.h"
#include <IPathConfigMgr.h>
#include "IColRamp.h"
#include "Data/PaintBucketIcon.h"
#include "Common/global_constants.h"
#include "resource.h"
#include "UI/PickerSettingsStore.h"
#include "UI/Win32UiHelpers.h"
#include <maxversion.h>
#include <cstdint>
#include <cmath>
#include <tchar.h>
// Макрос для кросс-версийного получения безопасного указателя на строку пути
#if MAX_RELEASE >= 27000
	// Для 3ds Max 2025, 2026 и 2027 (где GetDir возвращает объект-контейнер)
#define GET_DIR_PTR(dirId) TheManager->GetDir(dirId).data()
#else
	// Для 3ds Max 2024 (где GetDir возвращает сырой const wchar_t*)
#define GET_DIR_PTR(dirId) TheManager->GetDir(dirId)
#endif

// Constructor / Destructor
IPickerMixer::IPickerMixer()
{
}

IPickerMixer::IPickerMixer(HWND hwMixer)
{
	RECT clientArea;
	int i, j;
	double curweight;
	hWnd = hwMixer;
	if (hWnd)
	{
		SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)this);
	}
	GetClientRect(hWnd, &clientArea);
	height = clientArea.bottom;
	width = clientArea.right;
	picking = FALSE;
	plane = (float*)malloc((size_t)width * (size_t)height * 3 * sizeof(float));
	if (plane == NULL) {
		MessageBox(NULL, _T("Out of memory allocating mixer surface."), _T("Cool Picker"), MB_OK | MB_ICONSTOP);
	}
	HDC screenDC = GetDC(hWnd);
	memdc = CreateCompatibleDC(screenDC);
	membmp = CreateCompatibleBitmap(screenDC, width, height);
	oldBmp = (HBITMAP)SelectObject(memdc, membmp);
	ReleaseDC(hWnd, screenDC);
	hdc = NULL;
	SetBack();
	// Let's initialise the weights calculation here:
	for (i = kExtMin; i < kExtMax; i++)
	{
		for (j = kExtMin; j < kExtMax; j++)
		{
			curweight = sqrt((float)(i * i + j * j));
			if (curweight >= (double)kExtMax) {
				curweight = (double)kExtMax;
			}
			curweight /= (double)kExtMax;
			weights[i + kExtMax][j + kExtMax] = fabs(1.0 - (curweight) * (curweight));
			weightl[i + kExtMax][j + kExtMax] = fabs((1.0 - (curweight) * (curweight)) / (double)4.0);
		}
	}
	// Finally, grab the dump of the last session from disk
	LoadMixerState();
	PostMessage(hWnd, CC_MIXER_INIT, (WPARAM)this, 0);
}
IPickerMixer::~IPickerMixer()
{
	if (hWnd && IsWindow(hWnd))
	{
		KillTimer(hWnd, 1);
		KillTimer(hWnd, 2);
		SetWindowLongPtr(hWnd, GWLP_USERDATA, 0);
	}
	if (plane != NULL) {
		free(plane);
	}
	plane = NULL;
	flowEdit = NULL;
	flowSpin = NULL;
	flowRamp = NULL;
	if (memdc)
	{
		if (oldBmp)
		{
			SelectObject(memdc, oldBmp);
			oldBmp = NULL;
		}
		DeleteDC(memdc);
		memdc = NULL;
	}
	if (hdc && hWnd)
	{
		ReleaseDC(hWnd, hdc);
		hdc = NULL;
	}
	if (membmp)
	{
		DeleteObject(membmp);
		membmp = NULL;
	}
	hWnd = NULL;
}

void IPickerMixer::SaveMixerState()
{
	if (!plane || width <= 0 || height <= 0) return;
	MCHAR filename[MAX_PATH] = { 0 };
	_tcscpy_s(filename, MAX_PATH, GET_DIR_PTR(APP_PLUGCFG_DIR));
	int len = (int)_tcslen(filename);
	if (len)
	{
		if (_tcscmp(&filename[len - 1], _T("\\")))
			_tcscat_s(filename, MAX_PATH, _T("\\"));
	}
	_tcscat_s(filename, MAX_PATH, _T("CoolPick.raw"));
	FILE* fRaw = NULL;
	if (_tfopen_s(&fRaw, filename, _T("wb")) == 0 && fRaw)
	{
		fwrite(plane, 1, (size_t)height * (size_t)width * 3 * sizeof(float), fRaw);
		fclose(fRaw);
	}
}

void IPickerMixer::LoadMixerState()
{
	if (!plane || width <= 0 || height <= 0) return;
	MCHAR filename[MAX_PATH] = { 0 };
	_tcscpy_s(filename, MAX_PATH, GET_DIR_PTR(APP_PLUGCFG_DIR));
	int len = (int)_tcslen(filename);
	if (len)
	{
		if (_tcscmp(&filename[len - 1], _T("\\")))
			_tcscat_s(filename, MAX_PATH, _T("\\"));
	}
	_tcscat_s(filename, MAX_PATH, _T("CoolPick.raw"));
	FILE* fRaw = NULL;
	if (_tfopen_s(&fRaw, filename, _T("rb")) != 0 || !fRaw)
		return;
	_fseeki64(fRaw, 0, SEEK_END);
	__int64 fileSize = _ftelli64(fRaw);
	_fseeki64(fRaw, 0, SEEK_SET);
	if (fileSize != (__int64)((size_t)height * (size_t)width * 3 * sizeof(float)))
	{
		fclose(fRaw);
		SetBack();
		return;
	}
	fread(plane, 1, (size_t)height * (size_t)width * 3 * sizeof(float), fRaw);
	fclose(fRaw);
	for (int cx = 0; cx < width; cx++)
	{
		for (int cy = 0; cy < height; cy++)
		{
			int curpos = (cx * height + cy) * 3;
			SetPixelV(memdc, cx, cy, RGB((BYTE)plane[curpos], (BYTE)plane[curpos + 1], (BYTE)plane[curpos + 2]));
		}
	}
	Flipout();
}
void IPickerMixer::UpdatePickerMixer()
{
	if (hWnd && IsWindow(hWnd))
	{
		InvalidateRect(hWnd, NULL, FALSE);
	}
}
void IPickerMixer::Flipout(HDC hdcTarget)
{
	if (!memdc) return;
	// Draw border onto memdc first so BitBlt is 100% atomic and flicker-free!
	HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(55, 55, 55));
	HPEN hOldP = (HPEN)SelectObject(memdc, hBorderPen);
	HBRUSH hOldB = (HBRUSH)SelectObject(memdc, GetStockObject(NULL_BRUSH));

	Rectangle(memdc, 0, 0, width, height);

	SelectObject(memdc, hOldB);
	SelectObject(memdc, hOldP);
	DeleteObject(hBorderPen);

	if (hdcTarget)
	{
		BitBlt(hdcTarget, 0, 0, width, height, memdc, 0, 0, SRCCOPY);
	}
	else if (hWnd && IsWindow(hWnd))
	{
		HDC winDC = GetDC(hWnd);
		if (winDC)
		{
			BitBlt(winDC, 0, 0, width, height, memdc, 0, 0, SRCCOPY);
			ReleaseDC(hWnd, winDC);
		}
	}
}
void IPickerMixer::Stroke(int x, int y, int btn)
{
	if (!plane || width <= 0 || height <= 0) return;
	int i = 0;
	int j = 0;
	int curpos = 0;

	if (btn == 1)
	{
		float flowPercent = (float)(100 - flow);
		if (flowPercent < 1.0f) flowPercent = 1.0f;
		if (flowPercent > 100.0f) flowPercent = 100.0f;

		// Perceptual flow curve compensating for overlapping stamps along the stroke.
		// Ensures silky-smooth linear opacity progression from 1% to 100% without saturating early!
		float T = flowPercent / 100.0f;
		double stampAlpha = (T >= 0.999f) ? 1.0 : (double)(1.0f - powf(1.0f - T, 1.0f / 5.5f));

		for (i = kExtMin; i < kExtMax; i++)
		{
			for (j = kExtMin; j < kExtMax; j++)
			{
				if (x + i >= 0 && x + i < width && y + j >= 0 && y + j < height)
				{
					curpos = (x + i) * height * 3 + (y + j) * 3;
					double w = weights[i + kExtMax][j + kExtMax] * stampAlpha;
					if (w > 1.0) w = 1.0;

					if (fabs(plane[curpos] - oldr) < 1.0 || w >= 0.999)
					{
						plane[curpos] = (float)oldr;
					}
					else
					{
						plane[curpos] = (float)(plane[curpos] * (1.0 - w) + oldr * w);
					}

					if (fabs(plane[curpos + 1] - oldg) < 1.0 || w >= 0.999)
					{
						plane[curpos + 1] = (float)oldg;
					}
					else
					{
						plane[curpos + 1] = (float)(plane[curpos + 1] * (1.0 - w) + oldg * w);
					}

					if (fabs(plane[curpos + 2] - oldb) < 1.0 || w >= 0.999)
					{
						plane[curpos + 2] = (float)oldb;
					}
					else
					{
						plane[curpos + 2] = (float)(plane[curpos + 2] * (1.0 - w) + oldb * w);
					}

					SetPixelV(memdc, x + i, y + j, RGB((BYTE)plane[curpos], (BYTE)plane[curpos + 1], (BYTE)plane[curpos + 2]));
				}
			}
		}
	}
	else
	{
		for (i = kExtMin; i < kExtMax; i++)
		{
			for (j = kExtMin; j < kExtMax; j++)
			{
				if (lx + i >= 0 && lx + i < width && ly + j >= 0 && ly + j < height)
				{
					curpos = (lx + i) * height * 3 + (ly + j) * 3;
					oldone[i + kExtMax][j + kExtMax][0] = plane[curpos];
					oldone[i + kExtMax][j + kExtMax][1] = plane[curpos + 1];
					oldone[i + kExtMax][j + kExtMax][2] = plane[curpos + 2];
				}
			}
		}
		for (i = kExtMin; i < kExtMax; i++)
		{
			for (j = kExtMin; j < kExtMax; j++)
			{
				if (x + i >= 0 && x + i < width && y + j >= 0 && y + j < height)
				{
					curpos = (x + i) * height * 3 + (y + j) * 3;
					plane[curpos] = (float)(plane[curpos] * (1.0 - weightl[i + kExtMax][j + kExtMax]) + oldone[i + kExtMax][j + kExtMax][0] * weightl[i + kExtMax][j + kExtMax]);
					plane[curpos + 1] = (float)(plane[curpos + 1] * (1.0 - weightl[i + kExtMax][j + kExtMax]) + oldone[i + kExtMax][j + kExtMax][1] * weightl[i + kExtMax][j + kExtMax]);
					plane[curpos + 2] = (float)(plane[curpos + 2] * (1.0 - weightl[i + kExtMax][j + kExtMax]) + oldone[i + kExtMax][j + kExtMax][2] * weightl[i + kExtMax][j + kExtMax]);
					SetPixelV(memdc, x + i, y + j, RGB((BYTE)plane[curpos], (BYTE)plane[curpos + 1], (BYTE)plane[curpos + 2]));
				}
			}
		}
	}
	Flipout();
}
void IPickerMixer::SetBack()
{
	if (!plane || width <= 0 || height <= 0) return;
	COLORREF bg = backColor;
	if (bg == 0 || bg == 15099980) bg = RGB(100, 100, 100);
	backColor = bg;
	int count = width * height * 3;
	float r = (float)GetRValue(bg);
	float g = (float)GetGValue(bg);
	float b = (float)GetBValue(bg);
	for (int i = 0; i < count; i += 3)
	{
		plane[i] = r;
		plane[i + 1] = g;
		plane[i + 2] = b;
	}
	HBRUSH hBgBrush = CreateSolidBrush(bg);
	RECT rc = { 0, 0, width, height };
	FillRect(memdc, &rc, hBgBrush);
	DeleteObject(hBgBrush);
	Flipout();
}
// Setup Functions
void ReleaseIPickerMixer(IPickerMixer* pickerMixer)
{
	if (pickerMixer != NULL)
	{
		delete pickerMixer;
	}
}
IPickerMixer* GetIPickerMixer(HWND hwMixer)
{
	return new IPickerMixer(hwMixer);
}
static HCURSOR s_hMixerCircleCur = nullptr;
static HCURSOR s_hMixerCrossCur = nullptr;
static int s_mixerSampleSize = 1;

void SetMixerSampleSize(int size)
{
	if (size < 1) size = 1;
	if (s_mixerSampleSize != size)
	{
		s_mixerSampleSize = size;
		if (s_hMixerCrossCur)
		{
			DestroyIcon(s_hMixerCrossCur);
			s_hMixerCrossCur = nullptr;
		}
	}
}

static void SampleMixerColor(IPickerMixer* imp, int cx, int cy, int sampleSize)
{
	if (!imp || !imp->plane) return;
	int half = sampleSize / 2;
	if (half < 1)
	{
		int curpos = (cx * imp->height + cy) * 3;
		if (curpos >= 0 && curpos + 2 < imp->width * imp->height * 3)
		{
			imp->oldr = (int)imp->plane[curpos];
			imp->oldg = (int)imp->plane[curpos + 1];
			imp->oldb = (int)imp->plane[curpos + 2];
		}
	}
	else
	{
		double sumR = 0, sumG = 0, sumB = 0;
		int count = 0;
		for (int dy = -half; dy <= half; ++dy)
		{
			int y = cy + dy;
			if (y < 0 || y >= imp->height) continue;
			for (int dx = -half; dx <= half; ++dx)
			{
				int x = cx + dx;
				if (x < 0 || x >= imp->width) continue;
				int pos = (x * imp->height + y) * 3;
				sumR += imp->plane[pos];
				sumG += imp->plane[pos + 1];
				sumB += imp->plane[pos + 2];
				count++;
			}
		}
		if (count > 0)
		{
			imp->oldr = (int)(sumR / count + 0.5);
			imp->oldg = (int)(sumG / count + 0.5);
			imp->oldb = (int)(sumB / count + 0.5);
		}
	}
}

// 64x64 High-definition smooth vector circle cursor matching 40px brush diameter
static HCURSOR CreateMixerCircleCursor()
{
	const int w = 64, h = 64;
	const float cx = 31.5f, cy = 31.5f;
	const int hotX = 32, hotY = 32;
	uint32_t pixels[64 * 64] = { 0 };

	const float r = 20.0f; // Exact radius matching extmax=20 (diameter 40 px)

	for (int y = 0; y < h; ++y)
	{
		for (int x = 0; x < w; ++x)
		{
			float dx = (float)x - cx;
			float dy = (float)y - cy;
			float d = sqrtf(dx * dx + dy * dy);
			float delta = fabsf(d - r);

			// Thin anti-aliased white ring (~1 px width)
			float aw = 0.0f;
			if (delta <= 0.45f)
				aw = 1.0f;
			else if (delta <= 0.95f)
				aw = (0.95f - delta) / 0.50f;

			// Subtle crisp black border shadow
			float ab = 0.0f;
			if (delta <= 1.75f)
			{
				float shadow = (1.75f - delta) / 0.80f;
				if (shadow > 0.75f) shadow = 0.75f;
				ab = shadow * (1.0f - aw);
			}

			// Precision center dot (1 px white with subtle shadow)
			if (d <= 0.75f)
				aw = 1.0f;
			else if (d <= 1.65f)
			{
				float dotShadow = (1.65f - d) / 0.90f;
				if (dotShadow > 0.75f) dotShadow = 0.75f;
				ab = (ab > dotShadow * (1.0f - aw)) ? ab : (dotShadow * (1.0f - aw));
			}

			float atot = aw + ab * (1.0f - aw);
			if (atot > 0.005f)
			{
				int V = (int)(aw * 255.0f + 0.5f);
				if (V > 255) V = 255;
				int A = (int)(atot * 255.0f + 0.5f);
				if (A > 255) A = 255;

				pixels[y * w + x] = ((uint32_t)A << 24) | ((uint32_t)V << 16) | ((uint32_t)V << 8) | (uint32_t)V;
			}
		}
	}

	return CoolPicker3::UI::CreateArgbCursor(w, h, hotX, hotY, pixels);
}

// 64x64 Crosshair cursor supporting sample averaging box
static HCURSOR CreateMixerCrossCursor(int sampleSize)
{
	const int w = 64, h = 64;
	const int cx = 32, cy = 32;
	uint32_t pixels[64 * 64] = { 0 };
	CoolPicker3::UI::DrawCrosshairBoxPixels(pixels, w, h, cx, cy, sampleSize, 6);
	return CoolPicker3::UI::CreateArgbCursor(w, h, cx, cy, pixels);
}

static HCURSOR GetMixerCircleCursor()
{
	if (!s_hMixerCircleCur) s_hMixerCircleCur = CreateMixerCircleCursor();
	return s_hMixerCircleCur;
}

static HCURSOR GetMixerCrossCursor()
{
	if (!s_hMixerCrossCur) s_hMixerCrossCur = CreateMixerCrossCursor(s_mixerSampleSize);
	return s_hMixerCrossCur;
}

void FreeMixerCursors()
{
	if (s_hMixerCircleCur) { DestroyIcon(s_hMixerCircleCur); s_hMixerCircleCur = nullptr; }
	if (s_hMixerCrossCur) { DestroyIcon(s_hMixerCrossCur); s_hMixerCrossCur = nullptr; }
}

LRESULT WINAPI PickerMixerProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	IPickerMixer* imp = (IPickerMixer*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
	switch (msg)
	{
	case WM_SETCURSOR:
		if (LOWORD(lParam) == HTCLIENT)
		{
			if (imp && imp->picking)
				SetCursor(GetMixerCrossCursor());
			else
				SetCursor(GetMixerCircleCursor());
			return TRUE;
		}
		break;
	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hdcPaint = BeginPaint(hWnd, &ps);
		if (imp) imp->Flipout(hdcPaint);
		EndPaint(hWnd, &ps);
		return 0;
	}
	case WM_LBUTTONDOWN:
		if (!imp) break;
		SetCapture(hWnd);
		SetCursor(GetMixerCircleCursor());
		SetTimer(hWnd, 1, ((imp->flow > 0) ? imp->flow : 20), NULL);
		imp->lx = imp->x = GET_X_LPARAM(lParam);
		imp->ly = imp->y = GET_Y_LPARAM(lParam);
		imp->Stroke(imp->x, imp->y, 1);
		break;
	case WM_RBUTTONDOWN:
		if (!imp) break;
		if (imp->picking)
		{
			imp->picking = FALSE;
			ReleaseCapture();
			SetCursor(GetMixerCircleCursor());
			imp->oldr = (int)imp->saver;
			imp->oldg = (int)imp->saveg;
			imp->oldb = (int)imp->saveb;
			PostMessage(GetParent(hWnd), CC_MIXER_CHANGE, (WPARAM)hWnd, 0);
			break;
		}
		SetCapture(hWnd);
		SetCursor(GetMixerCircleCursor());
		SetTimer(hWnd, 2, 1, NULL);
		imp->lx = imp->x = GET_X_LPARAM(lParam);
		imp->ly = imp->y = GET_Y_LPARAM(lParam);
		break;
	case WM_RBUTTONUP:
		KillTimer(hWnd, 2);
		ReleaseCapture();
		if (imp) imp->SaveMixerState();
		break;
	case WM_LBUTTONUP:
		KillTimer(hWnd, 1);
		ReleaseCapture();
		if (imp) imp->SaveMixerState();
		break;
	case WM_MBUTTONDOWN:
	{
		if (!imp) break;
		SetCapture(hWnd);
		imp->picking = TRUE;
		SetCursor(GetMixerCrossCursor());

		imp->saver = imp->oldr;
		imp->saveg = imp->oldg;
		imp->saveb = imp->oldb;

		int mx = GET_X_LPARAM(lParam);
		int my = GET_Y_LPARAM(lParam);
		if (mx < 0) mx = 0; if (mx >= imp->width) mx = imp->width - 1;
		if (my < 0) my = 0; if (my >= imp->height) my = imp->height - 1;

		imp->lx = imp->x = mx;
		imp->ly = imp->y = my;

		SampleMixerColor(imp, mx, my, s_mixerSampleSize);
		PostMessage(GetParent(hWnd), CC_MIXER_CHANGE, (WPARAM)hWnd, 0);
		break;
	}

	case WM_MBUTTONUP:
		if (imp) imp->picking = FALSE;
		ReleaseCapture();
		SetCursor(GetMixerCircleCursor());
		break;

	case WM_CAPTURECHANGED:
		KillTimer(hWnd, 1);
		KillTimer(hWnd, 2);
		if (imp && imp->picking)
		{
			imp->picking = FALSE;
			SetCursor(GetMixerCircleCursor());
		}
		break;
	case WM_MOUSEMOVE:
	{
		if (!imp) break;
		int newX = GET_X_LPARAM(lParam);
		int newY = GET_Y_LPARAM(lParam);

		if (wParam & MK_LBUTTON)
		{
			float dx = (float)(newX - imp->x);
			float dy = (float)(newY - imp->y);
			float dist = sqrtf(dx * dx + dy * dy);
			float step = 6.0f; // Spacing for a 40px brush matching the perceptual flow curve
			if (dist > step)
			{
				int numSteps = (int)(dist / step);
				for (int s = 1; s <= numSteps; ++s)
				{
					float t = (float)s / (float)numSteps;
					int ix = (int)(imp->x + dx * t + 0.5f);
					int iy = (int)(imp->y + dy * t + 0.5f);
					imp->Stroke(ix, iy, 1);
				}
			}
			else
			{
				imp->Stroke(newX, newY, 1);
			}
		}
		else if (wParam & MK_RBUTTON)
		{
			imp->Stroke(newX, newY, 2);
		}
		else if (wParam & MK_MBUTTON && imp->picking)
		{
			SetCursor(GetMixerCrossCursor());
			int mx = newX;
			int my = newY;
			if (mx < 0) mx = 0; if (mx >= imp->width) mx = imp->width - 1;
			if (my < 0) my = 0; if (my >= imp->height) my = imp->height - 1;

			SampleMixerColor(imp, mx, my, s_mixerSampleSize);
			PostMessage(GetParent(hWnd), CC_MIXER_CHANGE, (WPARAM)hWnd, 0);
		}

		imp->lx = imp->x;
		imp->ly = imp->y;
		imp->x = newX;
		imp->y = newY;
		break;
	}
	case WM_TIMER:
		if (imp) imp->Stroke(imp->x, imp->y, (int)wParam);
		break;
	case WM_ERASEBKGND:
		return 1;
	case CC_MIXER_INIT:
		if (!imp && wParam)
		{
			imp = ((IPickerMixer*)wParam);
			SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)imp);
		}
		if (imp) imp->Flipout();
		break;

	case WM_DESTROY:
		KillTimer(hWnd, 1);
		KillTimer(hWnd, 2);
		SetWindowLongPtr(hWnd, GWLP_USERDATA, 0);
		break;
	case WM_NCDESTROY:
		SetWindowLongPtr(hWnd, GWLP_USERDATA, 0);
		break;
	default:
		return DefWindowProc(hWnd, msg, wParam, lParam);
	}
	return FALSE;
}
static void DrawPaintBucketButton(LPDRAWITEMSTRUCT dis)

{

	if (!dis || !dis->hDC) return;

	HDC hdc = dis->hDC;

	RECT rc = dis->rcItem;

	if (rc.right <= rc.left || rc.bottom <= rc.top) return;
	BOOL bPressed = (dis->itemState & ODS_SELECTED);
	// Background

	COLORREF bgCol = bPressed ? RGB(45, 45, 45) : RGB(68, 68, 68);

	HBRUSH hBgBrush = CreateSolidBrush(bgCol);

	FillRect(hdc, &rc, hBgBrush);

	DeleteObject(hBgBrush);
	// Border

	COLORREF borderCol = bPressed ? RGB(35, 35, 35) : RGB(90, 90, 90);

	HPEN hBorderPen = CreatePen(PS_SOLID, 1, borderCol);

	HPEN hOldPen = (HPEN)SelectObject(hdc, hBorderPen);

	HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

	Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);

	SelectObject(hdc, hOldBrush);

	SelectObject(hdc, hOldPen);

	DeleteObject(hBorderPen);
	// Render the 32x32 premultiplied ARGB paint bucket icon

	BITMAPINFO bmi = { 0 };

	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);

	bmi.bmiHeader.biWidth = s_paintBucketW;

	bmi.bmiHeader.biHeight = -s_paintBucketH; // top-down DIB

	bmi.bmiHeader.biPlanes = 1;

	bmi.bmiHeader.biBitCount = 32;

	bmi.bmiHeader.biCompression = BI_RGB;
	HDC memDC = CreateCompatibleDC(hdc);

	if (memDC)

	{

		void* pBits = NULL;

		HBITMAP hBmp = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);

		if (hBmp && pBits)

		{

			memcpy(pBits, s_paintBucketPix, sizeof(s_paintBucketPix));

			HBITMAP hOldBmp = (HBITMAP)SelectObject(memDC, hBmp);
			int btnW = rc.right - rc.left;

			int btnH = rc.bottom - rc.top;

			int drawW = s_paintBucketW;
			int drawH = s_paintBucketH;
			if (btnH - 2 < drawH || btnW - 2 < drawW)
			{
				drawH = btnH - 2;
				if (drawH < 4) drawH = 4;
				drawW = (s_paintBucketW * drawH) / s_paintBucketH;
			}
			else if (btnH > 24)
			{
				drawH = btnH - 2;
				drawW = (s_paintBucketW * drawH) / s_paintBucketH;
			}

			int dstX = rc.left + (btnW - drawW) / 2 + (bPressed ? 1 : 0);

			int dstY = rc.top + (btnH - drawH) / 2 + (bPressed ? 1 : 0);
			BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };

			SetStretchBltMode(hdc, HALFTONE);

			SetBrushOrgEx(hdc, 0, 0, NULL);

			AlphaBlend(hdc, dstX, dstY, drawW, drawH, memDC, 0, 0, s_paintBucketW, s_paintBucketH, bf);
			SelectObject(memDC, hOldBmp);

			DeleteObject(hBmp);

		}

		DeleteDC(memDC);

	}

}
static HWND s_hMixerTip = NULL;

INT_PTR CALLBACK ColorMixerProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	IPickerMixer* picker = (IPickerMixer*)GetWindowLongPtr(hWnd, DWLP_USER);
	switch (msg)
	{
	case WM_DRAWITEM:
	{
		LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
		if (dis && dis->CtlID == IDC_SETBACK)
		{
			DrawPaintBucketButton(dis);
			return TRUE;
		}
		break;
	}

	case CC_MIXER_CHANGE:
		if (picker)
		{
			picker->UpdatePickerMixer();
			PostMessage(GetParent(hWnd), CC_BIG_CHANGE, (WPARAM)RGB(picker->oldr, picker->oldg, picker->oldb), 0);
		}
		break;

	case CC_RAMP_CHANGE:
		if (picker && (HWND)wParam == GetDlgItem(hWnd, IDC_FLOW_RAMP))
		{
			int pos255 = (int)lParam;
			if (pos255 < 0) pos255 = 0;
			if (pos255 > 255) pos255 = 255;

			int flowVal = (int)((pos255 / 255.0f) * 99.0f + 1.0f + 0.5f);
			if (flowVal < 1) flowVal = 1;
			if (flowVal > 100) flowVal = 100;

			picker->flow = 100 - flowVal;
			CoolPicker3::UI::PickerSettingsStore().SaveMixerFlow(flowVal);

			if (picker->flowSpin) picker->flowSpin->SetValue(flowVal, FALSE);
			if (picker->flowEdit) picker->flowEdit->SetText(flowVal);

			if (picker->flowRamp)
			{
				picker->flowRamp->SetPos(pos255);
				picker->flowRamp->UpdateRamp();
			}
		}
		break;

	case CC_BIG_COLORCHANGED:

		if (picker)

		{

			picker->oldr = GetRValue((COLORREF)wParam);

			picker->oldg = GetGValue((COLORREF)wParam);

			picker->oldb = GetBValue((COLORREF)wParam);

			picker->UpdatePickerMixer();

		}

		break;

	case CC_SPINNER_CHANGE:

	case WM_CUSTEDIT_ENTER:

		if (picker && picker->flowSpin)

		{

			int flowVal = picker->flowSpin->GetIVal();
			if (flowVal < 1) flowVal = 1;
			if (flowVal > 100) flowVal = 100;
			picker->flow = 100 - flowVal;
			CoolPicker3::UI::PickerSettingsStore().SaveMixerFlow(flowVal);

			if (picker->flowRamp)
			{
				int pos255 = (int)(((float)(flowVal - 1) / 99.0f) * 255.0f + 0.5f);
				picker->flowRamp->SetPos(pos255);
				picker->flowRamp->UpdateRamp();
			}

		}

		break;

	case WM_COMMAND:

		switch (LOWORD(wParam))

		{

		case IDC_SETBACK:

			if (picker)

			{

				int res = MessageBox(hWnd,

					_T("Clear the mixer canvas?\n\n[Yes] Fill with currently active color\n[No] Reset to neutral gray\n[Cancel] Cancel"),

					_T("Cool Picker - Mixer"), MB_YESNOCANCEL | MB_ICONQUESTION);

				if (res == IDYES)

				{

					picker->backColor = RGB(picker->oldr, picker->oldg, picker->oldb);

					picker->SetBack();
					picker->SaveMixerState();
				}
				else if (res == IDNO)
				{
					picker->backColor = RGB(100, 100, 100);
					picker->SetBack();
					picker->SaveMixerState();
				}
			}
			break;

		case IDC_PRESETS:
			if (HIWORD(wParam) == CBN_SELCHANGE)
			{
				// Preset selection handler reserved for future mixer presets.
			}
			break;

		case IDC_SAVE:
			if (picker)
			{
				picker->SaveMixerState();
				SendMessage(GetDlgItem(hWnd, IDC_PRESETS), CB_RESETCONTENT, 0, 0);
			}
			break;

		default:

			break;

		}

		break;

	case WM_CTLCOLORDLG:
		return (INT_PTR)CoolPicker3::UI::GetDlgBgBrush();

	case WM_CTLCOLORSTATIC:
	{
		HDC hdcStatic = (HDC)wParam;
		SetTextColor(hdcStatic, RGB(220, 220, 220));
		SetBkMode(hdcStatic, TRANSPARENT);
		return (INT_PTR)CoolPicker3::UI::GetDlgBgBrush();
	}

	case WM_INITDIALOG:
	{
		HWND hwMixer = GetDlgItem(hWnd, IDC_PICKER_MIXER);
		if (hwMixer)
		{
			picker = GetIPickerMixer(hwMixer);
			SetWindowLongPtr(hWnd, DWLP_USER, (LONG_PTR)picker);
		}

		if (picker)
		{
			int initFlow = CoolPicker3::UI::PickerSettingsStore().LoadMixerFlow();
			if (initFlow < 1) initFlow = 1;
			if (initFlow > 100) initFlow = 100;
			picker->flow = 100 - initFlow;

			picker->flowSpin = SetupIntSpinner(hWnd, IDC_FLOW_SPIN, IDC_FLOW_EDIT, 1, 100, initFlow);
			picker->flowEdit = GetICustEdit(GetDlgItem(hWnd, IDC_FLOW_EDIT));

			HWND hwFlowRamp = GetDlgItem(hWnd, IDC_FLOW_RAMP);
			if (hwFlowRamp)
			{
				picker->flowRamp = GetIColRamp(hwFlowRamp);
				if (picker->flowRamp)
				{
					picker->flowRamp->SetColors(RGB(40, 40, 40), RGB(220, 220, 220), RGB(130, 130, 130));
					int pos255 = (int)(((float)(initFlow - 1) / 99.0f) * 255.0f + 0.5f);
					picker->flowRamp->SetPos(pos255);
					picker->flowRamp->UpdateRamp();
				}
			}

			picker->UpdatePickerMixer();
		}

		if (!s_hMixerTip || !IsWindow(s_hMixerTip))

		{

			s_hMixerTip = CreateWindowEx(WS_EX_TOPMOST, TOOLTIPS_CLASS, NULL,

				WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,

				CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,

				hWnd, NULL, hInstance, NULL);

		}

		if (s_hMixerTip && IsWindow(s_hMixerTip))

		{

			TOOLINFO ti = { 0 };

			ti.cbSize = sizeof(TOOLINFO);

			ti.uFlags = TTF_SUBCLASS | TTF_IDISHWND;

			ti.hwnd = hWnd;

			ti.uId = (UINT_PTR)GetDlgItem(hWnd, IDC_SETBACK);

			ti.lpszText = (LPWSTR)L"Clear / Fill mixer with current color";

			SendMessage(s_hMixerTip, TTM_ADDTOOL, 0, (LPARAM)&ti);

			ti.uId = (UINT_PTR)GetDlgItem(hWnd, IDC_FLOW_RAMP);

			ti.lpszText = (LPWSTR)L"Flow: click and drag to adjust brush paint rate";

			SendMessage(s_hMixerTip, TTM_ADDTOOL, 0, (LPARAM)&ti);

			ti.uId = (UINT_PTR)GetDlgItem(hWnd, IDC_PICKER_MIXER);

			ti.lpszText = (LPWSTR)L"LMB: Paint stroke\nRMB: Smudge / Blend colors\nMMB: Sample color";

			SendMessage(s_hMixerTip, TTM_ADDTOOL, 0, (LPARAM)&ti);

		}

		return TRUE;

	}

	case WM_DESTROY:
		if (s_hMixerTip && IsWindow(s_hMixerTip))
		{
			DestroyWindow(s_hMixerTip);
			s_hMixerTip = NULL;
		}

		if (picker)
		{
			SetWindowLongPtr(hWnd, DWLP_USER, 0);
			if (picker->flowRamp) { ReleaseIColRamp(picker->flowRamp); picker->flowRamp = NULL; }
			if (picker->flowSpin) { ReleaseISpinner(picker->flowSpin); picker->flowSpin = NULL; }
			if (picker->flowEdit) { ReleaseICustEdit(picker->flowEdit); picker->flowEdit = NULL; }
			ReleaseIPickerMixer(picker);
			picker = NULL;
		}
		break;

	case WM_CLOSE:
		ShowWindow(hWnd, SW_HIDE);
		return TRUE;

	default:

		return FALSE;

	}

	return FALSE;

}


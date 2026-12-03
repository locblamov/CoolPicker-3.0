#include "IPickerLibrary.h"
#include "Max.h"
#include "Common/global_constants.h"
#include <custcont.h>
#include "Data/RalClassic.h"
#include "resource.h"
#include "UI/CoolPickerWindow.h"
#include "UI/Win32UiHelpers.h"
#include <vector>
#include <cwchar>
#include <algorithm>

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif


struct LibraryState
{
	HWND hDlg;
	HWND hCombo;
	HWND hEdit;
	HWND hList;
	HWND hStatus;
	HWND hNearestBtn;

	RalCatalog activeCat;
	wchar_t filterQuery[64];
	int currentHoverIdx;
	bool bTrackingMouse;
	COLORREF sourceColor; // Original color picked in sliders/plane
	COLORREF lastColor;
	bool bInternalSelection;
	int nearestCatIdx;
	float nearestDeltaE;

	HFONT hFont;

	LibraryState()
	{
		hDlg = NULL;
		hCombo = NULL;
		hEdit = NULL;
		hList = NULL;
		hStatus = NULL;
		hNearestBtn = NULL;
		activeCat = RAL_CAT_CLASSIC;
		filterQuery[0] = 0;
		currentHoverIdx = -1;
		bTrackingMouse = false;
		sourceColor = RGB(255, 255, 255);
		lastColor = RGB(255, 255, 255);
		bInternalSelection = false;
		nearestCatIdx = -1;
		nearestDeltaE = 0.0f;
		hFont = NULL;
	}

	~LibraryState()
	{
		// hFont is borrowed from 3ds Max / parent dialog or stock GUI font; never delete it.
		hFont = NULL;
	}
};

static LibraryState s_lib;
static WNDPROC s_origLibListProc = NULL;
static WNDPROC s_origLibEditProc = NULL;

static void UpdateNearestCalculation()
{
	int r = GetRValue(s_lib.sourceColor);
	int g = GetGValue(s_lib.sourceColor);
	int b = GetBValue(s_lib.sourceColor);

	float dE = 0.0f;
	int bestIdx = (::GetCapture() != nullptr) ?
		FindNearestRalFast(s_lib.activeCat, r, g, b) :
		FindNearestRal(s_lib.activeCat, r, g, b, &dE);
	s_lib.nearestCatIdx = bestIdx;
	s_lib.nearestDeltaE = dE;
}

static void UpdateStatusForSelection(int catIdx)
{
	if (!s_lib.hStatus) return;

	if (catIdx >= 0 && catIdx < GetRalCount(s_lib.activeCat))
	{
		const RalEntry& e = GetRalEntry(s_lib.activeCat, catIdx);
		float srcL, srcA, srcB;
		RGBtoLab(GetRValue(s_lib.sourceColor), GetGValue(s_lib.sourceColor), GetBValue(s_lib.sourceColor), srcL, srcA, srcB);
		float dE = DeltaE2000(srcL, srcA, srcB, e.L, e.a, e.b_val);

		wchar_t statusBuf[128];
		if (catIdx == s_lib.nearestCatIdx)
			swprintf_s(statusBuf, 128, L"Nearest: %s (dE: %.1f)", e.code, dE);
		else
			swprintf_s(statusBuf, 128, L"%s (dE: %.1f)", e.code, dE);
		SetWindowText(s_lib.hStatus, statusBuf);
	}
	else if (s_lib.filterQuery[0])
	{
		int count = (int)SendMessage(s_lib.hList, LB_GETCOUNT, 0, 0);
		wchar_t statusBuf[128];
		swprintf_s(statusBuf, 128, L"%d matches", count);
		SetWindowText(s_lib.hStatus, statusBuf);
	}
	else
	{
		wchar_t statusBuf[128];
		swprintf_s(statusBuf, 128, L"%s: %d colors", GetRalCatalogName(s_lib.activeCat), GetRalCount(s_lib.activeCat));
		SetWindowText(s_lib.hStatus, statusBuf);
	}
}

static void PopulateLibraryList(bool preserveSelection = true)
{
	if (!s_lib.hList) return;

	UpdateNearestCalculation();

	int targetCatIdx = -1;
	if (preserveSelection)
	{
		int curSel = (int)SendMessage(s_lib.hList, LB_GETCURSEL, 0, 0);
		if (curSel != LB_ERR)
		{
			targetCatIdx = (int)SendMessage(s_lib.hList, LB_GETITEMDATA, curSel, 0);
		}
	}
	if (targetCatIdx < 0)
	{
		targetCatIdx = s_lib.nearestCatIdx;
	}

	SendMessage(s_lib.hList, WM_SETREDRAW, FALSE, 0);
	SendMessage(s_lib.hList, LB_RESETCONTENT, 0, 0);

	int total = GetRalCount(s_lib.activeCat);
	int matchedCount = 0;
	int newSelListIdx = -1;

	for (int i = 0; i < total; ++i)
	{
		const RalEntry& e = GetRalEntry(s_lib.activeCat, i);
		if (MatchRal(e, s_lib.filterQuery))
		{
			int listIdx = (int)SendMessage(s_lib.hList, LB_ADDSTRING, 0, (LPARAM)e.code);
			if (listIdx != LB_ERR)
			{
				SendMessage(s_lib.hList, LB_SETITEMDATA, listIdx, (LPARAM)i);
				if (i == targetCatIdx)
				{
					newSelListIdx = listIdx;
				}
				matchedCount++;
			}
		}
	}

	if (newSelListIdx >= 0)
	{
		SendMessage(s_lib.hList, LB_SETCURSEL, newSelListIdx, 0);
		SendMessage(s_lib.hList, LB_SETTOPINDEX, (std::max)(0, newSelListIdx - 4), 0);
		UpdateStatusForSelection(targetCatIdx);
	}
	else
	{
		UpdateStatusForSelection(-1);
	}

	SendMessage(s_lib.hList, WM_SETREDRAW, TRUE, 0);
	InvalidateRect(s_lib.hList, NULL, TRUE);
}

static void ApplySelectedColor(HWND hWnd)
{
	if (!s_lib.hList) return;
	int sel = (int)SendMessage(s_lib.hList, LB_GETCURSEL, 0, 0);
	if (sel == LB_ERR) return;

	int catIdx = (int)SendMessage(s_lib.hList, LB_GETITEMDATA, sel, 0);
	if (catIdx >= 0 && catIdx < GetRalCount(s_lib.activeCat))
	{
		const RalEntry& e = GetRalEntry(s_lib.activeCat, catIdx);
		s_lib.bInternalSelection = true;
		s_lib.sourceColor = RGB(e.r, e.g, e.b);
		s_lib.lastColor = RGB(e.r, e.g, e.b);
		SetActiveRalCatalog(s_lib.activeCat);
		CoolPicker3::UI::CoolPickerWindow* v3Win = CoolPicker3::UI::CoolPickerWindow::GetActiveInstance();
		if (v3Win && v3Win->GetState())
		{
			v3Win->GetState()->SetRgb(RGB(e.r, e.g, e.b), CoolPicker3::Model::ColorChangeSource::RalSelection);
		}
		else
		{
			SendMessage(GetParent(hWnd), CC_BIG_CHANGE, (WPARAM)RGB(e.r, e.g, e.b), 0);
		}

		s_lib.bInternalSelection = false;

		if (s_lib.hStatus)
		{
			wchar_t statusBuf[128];
			swprintf_s(statusBuf, 128, L"Applied: %s (%s)", e.code, e.hexColor);
			SetWindowText(s_lib.hStatus, statusBuf);
		}
	}
}

static void SelectNearestInList()
{
	UpdateNearestCalculation();
	if (s_lib.nearestCatIdx < 0 || s_lib.nearestCatIdx >= GetRalCount(s_lib.activeCat)) return;

	// Clear filter if nearest item is hidden
	if (s_lib.filterQuery[0])
	{
		s_lib.filterQuery[0] = 0;
		if (s_lib.hEdit) SetWindowText(s_lib.hEdit, L"");
		PopulateLibraryList(false);
	}

	int selIdx = CoolPicker3::UI::SelectListBoxItemByData(s_lib.hList, s_lib.nearestCatIdx);
	if (selIdx >= 0)
	{
		SendMessage(s_lib.hList, LB_SETTOPINDEX, (std::max)(0, selIdx - 4), 0);
		UpdateStatusForSelection(s_lib.nearestCatIdx);
	}
}

static LRESULT CALLBACK LibListSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_KEYDOWN:
	{
		if (wParam == VK_RETURN)
		{
			ApplySelectedColor(s_lib.hDlg);
			return 0;
		}
		if (wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000))
		{
			int sel = (int)SendMessage(hWnd, LB_GETCURSEL, 0, 0);
			if (sel != LB_ERR)
			{
				int catIdx = (int)SendMessage(hWnd, LB_GETITEMDATA, sel, 0);
				if (catIdx >= 0 && catIdx < GetRalCount(s_lib.activeCat))
				{
					const RalEntry& e = GetRalEntry(s_lib.activeCat, catIdx);
					wchar_t copyBuf[128];
					bool hasDistinctName = (e.name && e.name[0] && _wcsicmp(e.code, e.name) != 0);
					if (hasDistinctName)
						swprintf_s(copyBuf, 128, L"%s %s (%s)", e.code, e.name, e.hexColor);
					else
						swprintf_s(copyBuf, 128, L"%s (%s)", e.code, e.hexColor);

					CoolPicker3::UI::CopyUnicodeToClipboard(hWnd, copyBuf);
					return 0;
				}
			}
		}
		break;
	}
	case WM_MOUSEMOVE:
	{
		if (!s_lib.bTrackingMouse)
		{
			TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0 };
			TrackMouseEvent(&tme);
			s_lib.bTrackingMouse = true;
		}
		POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
		RECT rcClient;
		GetClientRect(hWnd, &rcClient);
		int newHover = -1;
		if (PtInRect(&rcClient, pt))
		{
			int item = (int)SendMessage(hWnd, LB_ITEMFROMPOINT, 0, lParam);
			if (!HIWORD(item))
			{
				newHover = LOWORD(item);
			}
		}
		if (newHover != s_lib.currentHoverIdx)
		{
			int oldHover = s_lib.currentHoverIdx;
			s_lib.currentHoverIdx = newHover;
			if (oldHover >= 0)
			{
				RECT rcItem;
				if (SendMessage(hWnd, LB_GETITEMRECT, oldHover, (LPARAM)&rcItem) != LB_ERR)
					InvalidateRect(hWnd, &rcItem, FALSE);
			}
			if (newHover >= 0)
			{
				RECT rcItem;
				if (SendMessage(hWnd, LB_GETITEMRECT, newHover, (LPARAM)&rcItem) != LB_ERR)
					InvalidateRect(hWnd, &rcItem, FALSE);
			}
		}
		break;
	}
	case WM_MOUSELEAVE:
	{
		s_lib.bTrackingMouse = false;
		if (s_lib.currentHoverIdx >= 0)
		{
			int oldHover = s_lib.currentHoverIdx;
			s_lib.currentHoverIdx = -1;
			RECT rcItem;
			if (SendMessage(hWnd, LB_GETITEMRECT, oldHover, (LPARAM)&rcItem) != LB_ERR)
				InvalidateRect(hWnd, &rcItem, FALSE);
		}
		break;
	}
	}
	return CallWindowProc(s_origLibListProc, hWnd, msg, wParam, lParam);
}

static LRESULT CALLBACK LibEditSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_GETDLGCODE:
		return DLGC_WANTALLKEYS | DLGC_WANTCHARS;

	case WM_SETFOCUS:
		DisableAccelerators();
		InvalidateRect(hWnd, NULL, TRUE);
		break;

	case WM_KILLFOCUS:
		EnableAccelerators();
		InvalidateRect(hWnd, NULL, TRUE);
		break;

	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE)
		{
			if (GetWindowTextLengthW(hWnd) > 0)
			{
				SetWindowTextW(hWnd, L"");
				HWND hParent = GetParent(hWnd);
				if (hParent) SendMessage(hParent, WM_COMMAND, MAKEWPARAM(IDC_LIB_SEARCH_EDIT, EN_CHANGE), (LPARAM)hWnd);
				return 0;
			}
			HWND hRoot = GetAncestor(hWnd, GA_ROOT);
			if (hRoot)
			{
				SendMessage(hRoot, WM_COMMAND, MAKEWPARAM(IDCANCEL, 0), 0);
			}
			return 0;
		}
		break;

	case WM_PAINT:
	{
		if (GetWindowTextLengthW(hWnd) == 0 && GetFocus() != hWnd)
		{
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hWnd, &ps);
			if (hdc)
			{
				RECT rc;
				GetClientRect(hWnd, &rc);

				// Clean solid background - prevents any ClearType pixel accumulation
				FillRect(hdc, &rc, CoolPicker3::UI::GetLibEditBgBrush());

				// Select explicit regular font
				HFONT hFont = s_lib.hFont;
				if (!hFont) hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
				HFONT hOldFont = hFont ? (HFONT)SelectObject(hdc, hFont) : NULL;

				SetTextColor(hdc, RGB(170, 170, 170));
				SetBkMode(hdc, TRANSPARENT);
				rc.left += 4;
				DrawTextW(hdc, L"Search code or name...", -1, &rc, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

				if (hOldFont) SelectObject(hdc, hOldFont);
				EndPaint(hWnd, &ps);
			}
			return 0;
		}
		break;
	}
	}

	return CallWindowProc(s_origLibEditProc, hWnd, msg, wParam, lParam);
}

INT_PTR CALLBACK ColorLibraryProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_INITDIALOG:
	{
		s_lib.hDlg = hWnd;
		s_lib.hCombo = GetDlgItem(hWnd, IDC_LIB_CATALOG_COMBO);
		s_lib.hEdit = GetDlgItem(hWnd, IDC_LIB_SEARCH_EDIT);
		if (s_lib.hEdit)
		{
			SendMessage(s_lib.hEdit, EM_LIMITTEXT, 63, 0);
		}
		s_lib.hList = GetDlgItem(hWnd, IDC_LIB_COLOR_LIST);
		s_lib.hStatus = GetDlgItem(hWnd, IDC_LIB_STATUS_LABEL);
		s_lib.hNearestBtn = GetDlgItem(hWnd, IDC_LIB_NEAREST_BTN);

		// Native 3ds Max / Script UI Font
		if (!s_lib.hFont)
		{
			if (GetCOREInterface())
			{
				s_lib.hFont = GetCOREInterface()->GetAppHFont();
			}
			if (!s_lib.hFont)
			{
				HWND hParent = GetParent(hWnd);
				if (hParent)
				{
					HWND hSample = GetDlgItem(hParent, IDC_HEX_EDIT);
					if (!hSample) hSample = GetDlgItem(hParent, IDOK);
					if (!hSample) hSample = GetDlgItem(hParent, IDC_RED_EDIT);
					if (hSample) s_lib.hFont = (HFONT)SendMessage(hSample, WM_GETFONT, 0, 0);
				}
			}
			if (!s_lib.hFont)
			{
				s_lib.hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
			}
		}

		if (s_lib.hList)
		{
			SendMessage(s_lib.hList, WM_SETFONT, (WPARAM)s_lib.hFont, TRUE);
			s_origLibListProc = (WNDPROC)SetWindowLongPtr(s_lib.hList, GWLP_WNDPROC, (LONG_PTR)LibListSubclassProc);
		}

		if (s_lib.hEdit)
		{
			SendMessage(s_lib.hEdit, WM_SETFONT, (WPARAM)s_lib.hFont, TRUE);
			s_origLibEditProc = (WNDPROC)SetWindowLongPtr(s_lib.hEdit, GWLP_WNDPROC, (LONG_PTR)LibEditSubclassProc);
		}

		if (s_lib.hStatus)
		{
			SendMessage(s_lib.hStatus, WM_SETFONT, (WPARAM)s_lib.hFont, TRUE);
		}

		if (s_lib.hNearestBtn)
		{
			SendMessage(s_lib.hNearestBtn, WM_SETFONT, (WPARAM)s_lib.hFont, TRUE);
		}

		s_lib.activeCat = GetActiveRalCatalog();

		if (s_lib.hCombo)
		{
			SendMessage(s_lib.hCombo, WM_SETFONT, (WPARAM)s_lib.hFont, TRUE);
			SendMessage(s_lib.hCombo, CB_RESETCONTENT, 0, 0);
			SendMessage(s_lib.hCombo, CB_ADDSTRING, 0, (LPARAM)L"RAL Classic (213)");
			SendMessage(s_lib.hCombo, CB_ADDSTRING, 0, (LPARAM)L"RAL Design Plus (1825)");
			SendMessage(s_lib.hCombo, CB_ADDSTRING, 0, (LPARAM)L"RAL Effect (490)");
			SendMessage(s_lib.hCombo, CB_ADDSTRING, 0, (LPARAM)L"Pantone Uncoated (1341)");
			SendMessage(s_lib.hCombo, CB_SETCURSEL, (WPARAM)s_lib.activeCat, 0);
		}

		CoolPicker3::UI::CoolPickerWindow* v3Win = CoolPicker3::UI::CoolPickerWindow::GetActiveInstance();
		if (v3Win && v3Win->GetState())
		{
			s_lib.sourceColor = v3Win->GetState()->GetSrgb();
			s_lib.lastColor = s_lib.sourceColor;
		}


		// Auto-populate and auto-select nearest color
		PopulateLibraryList(false);
		return TRUE;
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
	case WM_CTLCOLORSTATIC:
	case WM_CTLCOLOREDIT:
	{
		INT_PTR brushRet = 0;
		if (CoolPicker3::UI::HandleTabDarkCtlColor(msg, wParam, lParam, s_lib.hStatus, RGB(240, 180, 40), true, brushRet))
			return brushRet;
		break;
	}

	case WM_MEASUREITEM:
	{
		LPMEASUREITEMSTRUCT mis = (LPMEASUREITEMSTRUCT)lParam;
		if (mis && mis->CtlID == IDC_LIB_COLOR_LIST)
		{
			mis->itemHeight = 20;
			return TRUE;
		}
		break;
	}

	case WM_DRAWITEM:
	{
		LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
		if (dis && dis->CtlID == IDC_LIB_COLOR_LIST)
		{
			if (dis->itemID == (UINT)-1) return TRUE;
			int catIdx = (int)dis->itemData;
			if (catIdx < 0 || catIdx >= GetRalCount(s_lib.activeCat)) return TRUE;

			const RalEntry& e = GetRalEntry(s_lib.activeCat, catIdx);
			BOOL bSelected = (dis->itemState & ODS_SELECTED);
			BOOL bHover = ((int)dis->itemID == s_lib.currentHoverIdx);
			COLORREF bgCol = bSelected ? RGB(30, 95, 160)
				: (bHover ? RGB(58, 68, 78) : ((dis->itemID % 2 == 1) ? RGB(45, 45, 45) : RGB(36, 36, 36)));

			bool showNameColumn = (s_lib.activeCat != COLOR_CAT_PANTONE &&
				e.name && e.name[0] && _wcsicmp(e.name, e.code) != 0);
			int codeW = (s_lib.activeCat == RAL_CAT_DESIGN) ? 74 : ((s_lib.activeCat == RAL_CAT_EFFECT) ? 62 : 56);

			CoolPicker3::UI::RalRowDrawParams p = {};
			p.rcItem = dis->rcItem;
			p.swatchColor = RGB(e.r, e.g, e.b);
			p.bgColor = bgCol;
			p.selected = (bSelected != FALSE);
			p.code = e.code;
			p.name = showNameColumn ? e.name : nullptr;
			p.hex = e.hexColor;
			p.hFont = s_lib.hFont;
			p.swatchWidth = 20;
			p.codeWidth = codeW;
			CoolPicker3::UI::DrawRalCatalogRow(dis->hDC, p);
			return TRUE;
		}
		break;
	}

	case WM_COMMAND:
	{
		WORD ctlId = LOWORD(wParam);
		WORD code = HIWORD(wParam);

		if (ctlId == IDC_LIB_CATALOG_COMBO && code == CBN_SELCHANGE)
		{
			int sel = (int)SendMessage(s_lib.hCombo, CB_GETCURSEL, 0, 0);
			if (sel >= 0 && sel < RAL_CAT_TOTAL)
			{
				s_lib.activeCat = (RalCatalog)sel;
				SetActiveRalCatalog(s_lib.activeCat);
				PopulateLibraryList(false);


				HWND hMain = GetParent(hWnd);
				if (hMain && IsWindow(hMain))
				{
					PostMessage(hMain, WM_APP + 998, 0, 0);
				}
			}
			return 0;
		}

		if (ctlId == IDC_LIB_SEARCH_EDIT && code == EN_CHANGE)
		{
			GetWindowText(s_lib.hEdit, s_lib.filterQuery, 64);
			PopulateLibraryList(false);
			return 0;
		}

		if (ctlId == IDC_LIB_COLOR_LIST)
		{
			if (code == LBN_SELCHANGE)
			{
				// Single click: update status line with dE, do NOT overwrite picker color!
				int sel = (int)SendMessage(s_lib.hList, LB_GETCURSEL, 0, 0);
				if (sel != LB_ERR)
				{
					int catIdx = (int)SendMessage(s_lib.hList, LB_GETITEMDATA, sel, 0);
					UpdateStatusForSelection(catIdx);
				}
				return 0;
			}
			else if (code == LBN_DBLCLK)
			{
				// Double click: apply color to picker!
				ApplySelectedColor(hWnd);
				return 0;
			}
		}

		if (ctlId == IDC_LIB_NEAREST_BTN && code == BN_CLICKED)
		{
			SelectNearestInList();
			return 0;
		}
		break;
	}

	case CC_BIG_COLORCHANGED:
	{
		if (s_lib.bInternalSelection) break;
		s_lib.sourceColor = (COLORREF)wParam;
		s_lib.lastColor = (COLORREF)wParam;
		UpdateNearestCalculation();
		// If user has not typed a query, select the nearest item
		if (!s_lib.filterQuery[0] && s_lib.nearestCatIdx >= 0 && s_lib.hList)
		{
			int selIdx = CoolPicker3::UI::SelectListBoxItemByData(s_lib.hList, s_lib.nearestCatIdx);
			if (selIdx >= 0)
			{
				SendMessage(s_lib.hList, LB_SETTOPINDEX, (std::max)(0, selIdx - 4), 0);
				UpdateStatusForSelection(s_lib.nearestCatIdx);
			}
		}
		break;
	}

	case WM_DESTROY:
	{
		EnableAccelerators();
		if (s_lib.hList && s_origLibListProc)
		{
			SetWindowLongPtr(s_lib.hList, GWLP_WNDPROC, (LONG_PTR)s_origLibListProc);
			s_origLibListProc = NULL;
		}
		if (s_lib.hEdit && s_origLibEditProc)
		{
			SetWindowLongPtr(s_lib.hEdit, GWLP_WNDPROC, (LONG_PTR)s_origLibEditProc);
			s_origLibEditProc = NULL;
		}
		s_lib.hFont = NULL;
		s_lib.hDlg = NULL;
		s_lib.hList = NULL;
		s_lib.hCombo = NULL;
		s_lib.hEdit = NULL;
		s_lib.hStatus = NULL;
		s_lib.hNearestBtn = NULL;
		break;
	}
	}
	return FALSE;
}

struct LibraryModalSnapshot
{
	LibraryState state;
	WNDPROC origListProc = nullptr;
	WNDPROC origEditProc = nullptr;
};

static std::vector<LibraryModalSnapshot> s_libModalStack;

void PushLibraryModalState()
{
	s_libModalStack.push_back({ s_lib, s_origLibListProc, s_origLibEditProc });
	s_lib = LibraryState();
	s_origLibListProc = nullptr;
	s_origLibEditProc = nullptr;
}

void PopLibraryModalState()
{
	if (s_libModalStack.empty()) return;
	LibraryModalSnapshot snap = s_libModalStack.back();
	s_libModalStack.pop_back();
	s_lib = snap.state;
	s_origLibListProc = snap.origListProc;
	s_origLibEditProc = snap.origEditProc;
}

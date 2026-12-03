#include "HostSwatchLookup.h"
#include "Common/DebugLog.h"
#include <cwchar>

namespace CoolPicker3 {
namespace MaxBridge {

bool IsValidHostColorSwatch(HWND hWnd)
{
    if (!hWnd || !::IsWindow(hWnd)) return false;

    // Check if the window or any ancestor belongs to CoolPicker
    HWND hRoot = ::GetAncestor(hWnd, GA_ROOT);
    if (hRoot)
    {
        wchar_t rootCls[64] = { 0 };
        ::GetClassNameW(hRoot, rootCls, 64);
        if (_wcsicmp(rootCls, L"CoolPickerMainPanel") == 0) return false;
    }

    wchar_t cls[64] = { 0 };
    ::GetClassNameW(hWnd, cls, 64);
    if (_wcsicmp(cls, L"ColorSwatch") != 0) return false;

    // Double check: ensure swatch belongs to this 3ds Max process
    DWORD pid = 0;
    ::GetWindowThreadProcessId(hWnd, &pid);
    if (pid != ::GetCurrentProcessId()) return false;

    IColorSwatch* sw = GetIColorSwatch(hWnd);
    if (sw)
    {
        ReleaseIColorSwatch(sw);
        return true;
    }
    return false;
}

HWND FindObjectColorDialog(HWND hOwner)
{
    if (hOwner && ::IsWindow(hOwner))
    {
        HWND cur = hOwner;
        while (cur && ::IsWindow(cur))
        {
            if (::GetDlgItem(cur, 1000) != nullptr && ::GetDlgItem(cur, 1001) != nullptr)
            {
                return cur;
            }
            HWND parent = ::GetParent(cur);
            if (!parent || parent == cur) break;
            cur = parent;
        }
    }
    struct SearchData {
        HWND found;
    } data = { nullptr };
    ::EnumThreadWindows(::GetCurrentThreadId(), [](HWND hWnd, LPARAM lParam) -> BOOL {
        if (::IsWindowVisible(hWnd) && ::GetDlgItem(hWnd, 1000) != nullptr && ::GetDlgItem(hWnd, 1001) != nullptr)
        {
            SearchData* pData = reinterpret_cast<SearchData*>(lParam);
            pData->found = hWnd;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&data));
    return data.found;
}

bool IsAutoCadPaletteContext(HWND hOwner)
{
    HWND hDlg = FindObjectColorDialog(hOwner);
    if (hDlg)
    {
        HWND hAutoCadBtn = ::GetDlgItem(hDlg, 1001);
        if (hAutoCadBtn && ::SendMessage(hAutoCadBtn, BM_GETCHECK, 0, 0) == BST_CHECKED)
        {
            return true;
        }
    }
    return false;
}

HWND FindColorSwatchInHierarchy(HWND hOwner, IPoint2* spos)
{
    // 1. Check actual mouse cursor position FIRST (spos is the saved picker dialog position, not the swatch click point!).
    POINT ptCursor = { 0, 0 };
    if (::GetCursorPos(&ptCursor))
    {
        HWND hHit = ::WindowFromPoint(ptCursor);
        if (hHit && IsValidHostColorSwatch(hHit))
        {
            return hHit;
        }
    }
    // 2. Fallback: check spos if provided
    if (spos && (spos->x != 0 || spos->y != 0))
    {
        POINT pt = { spos->x, spos->y };
        HWND hHit = ::WindowFromPoint(pt);
        if (hHit && IsValidHostColorSwatch(hHit))
        {
            return hHit;
        }
    }
    HWND hFocus = ::GetFocus();
    if (hFocus && IsValidHostColorSwatch(hFocus))
    {
        return hFocus;
    }
    if (hOwner && ::IsWindow(hOwner))
    {
        if (IsValidHostColorSwatch(hOwner)) return hOwner;

        struct SearchData {
            HWND hFound = nullptr;
            int count = 0;
        } data;

        ::EnumChildWindows(hOwner, [](HWND hWnd, LPARAM lParam) -> BOOL {
            if (IsValidHostColorSwatch(hWnd))
            {
                auto* d = reinterpret_cast<SearchData*>(lParam);
                d->hFound = hWnd;
                d->count++;
                if (d->count > 1) return FALSE; // Ambiguous: multiple swatches in owner, do not guess!
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&data));

        if (data.count == 1 && data.hFound) return data.hFound;
    }
    return nullptr;
}

} // namespace MaxBridge
} // namespace CoolPicker3

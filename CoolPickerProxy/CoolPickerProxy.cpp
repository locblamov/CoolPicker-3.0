#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>
#include <maxversion.h>
#include "Max.h"
#include "istdplug.h"
#include "iparamb2.h"
#include "hsv.h"

HINSTANCE g_hProxyInstance = NULL;

// Class ID matching CoolPicker
#define COOLPICKER_CLASS_ID Class_ID(0x6a213e8a, 0x1d4766bb)

// Year calculated from MAX_RELEASE
#define MAX_YEAR (1998 + (MAX_RELEASE / 1000))

#if MAX_RELEASE < 26000
#ifndef COLOR_CONTEXT_DEFINED
#define COLOR_CONTEXT_DEFINED
enum class ColorContext {
    COLOR_SPACE_CONTEXT_NONE = 0
};
#endif
#endif

// Function pointer signatures matching Core
#if MAX_RELEASE >= 29000
typedef ColorPicker* (*Fn_Core_Create_2027)(HWND, const AColor&, ColorPicker::Flags, IPoint2*, ColorPickerCallback*, const wchar_t*, ColorContext, BOOL);
#else
typedef INT_PTR (*Fn_Core_Modal_DWORD)(HWND, DWORD*, IPoint2*, HSVCallback*, const MCHAR*, ColorContext);
typedef INT_PTR (*Fn_Core_Modal_AColor)(HWND, AColor*, IPoint2*, HSVCallback*, const MCHAR*, ColorContext);
typedef ColorPicker* (*Fn_Core_Create_DWORD)(HWND, DWORD, IPoint2*, HSVCallback*, const MCHAR*, BOOL, ColorContext);
typedef ColorPicker* (*Fn_Core_Create_AColor)(HWND, AColor, IPoint2*, HSVCallback*, const MCHAR*, BOOL, ColorContext);
#endif

// Helper to determine path to CoolPick_Core_<year>.dll
static std::wstring FindCoreDll()
{
    wchar_t proxyDir[MAX_PATH] = { 0 };
    if (GetModuleFileNameW(g_hProxyInstance, proxyDir, MAX_PATH)) {
        wchar_t* lastSlash = wcsrchr(proxyDir, L'\\');
        if (lastSlash) *lastSlash = L'\0';
    }

    wchar_t coreDllName[64];
    swprintf_s(coreDllName, L"CoolPick_Core_%d.dll", MAX_YEAR);

    // 1. Check CoolPick_Proxy_<year>.ini or CoolPick_Proxy.ini next to proxy
    wchar_t iniPath[MAX_PATH];
    swprintf_s(iniPath, L"%s\\CoolPick_Proxy_%d.ini", proxyDir, MAX_YEAR);
    if (GetFileAttributesW(iniPath) == INVALID_FILE_ATTRIBUTES) {
        swprintf_s(iniPath, L"%s\\CoolPick_Proxy.ini", proxyDir);
    }
    if (GetFileAttributesW(iniPath) != INVALID_FILE_ATTRIBUTES) {
        wchar_t customPath[MAX_PATH] = { 0 };
        MaxSDK::Util::GetPrivateProfileStringW(L"HotReload", L"CoreDllPath", L"", customPath, (DWORD)MAX_PATH, iniPath);
        if (wcslen(customPath) > 0 && GetFileAttributesW(customPath) != INVALID_FILE_ATTRIBUTES) {
            return customPath;
        }
    }

    // 2. Check next to proxy (standard release installation)
    wchar_t nextToProxy[MAX_PATH];
    swprintf_s(nextToProxy, L"%s\\%s", proxyDir, coreDllName);
    if (GetFileAttributesW(nextToProxy) != INVALID_FILE_ATTRIBUTES) {
        return nextToProxy;
    }

    // Fallback: check unversioned CoolPick_Core.dll next to proxy
    wchar_t unversionedNextToProxy[MAX_PATH];
    swprintf_s(unversionedNextToProxy, L"%s\\CoolPick_Core.dll", proxyDir);
    if (GetFileAttributesW(unversionedNextToProxy) != INVALID_FILE_ATTRIBUTES) {
        return unversionedNextToProxy;
    }

    // 3. Check relative dev build path in Build/CoolPickerProxy (relative to proxy)
    wchar_t devPath[MAX_PATH];
    swprintf_s(devPath, L"%s\\..\\CoolPickerProxy\\%s", proxyDir, coreDllName);
    if (GetFileAttributesW(devPath) != INVALID_FILE_ATTRIBUTES) {
        return devPath;
    }

    // 5. Check relative dev build path in Build/3DSMAX_<year> (relative to proxy)
    wchar_t devYearPath[MAX_PATH];
    swprintf_s(devYearPath, L"%s\\..\\3DSMAX_%d\\%s", proxyDir, MAX_YEAR, coreDllName);
    if (GetFileAttributesW(devYearPath) != INVALID_FILE_ATTRIBUTES) {
        return devYearPath;
    }

    // Fallback
    return nextToProxy;
}

struct CachedCoreModule {
    HMODULE hModule = NULL;
    std::wstring livePath;
    FILETIME lastWriteTime = { 0, 0 };
    std::wstring sourcePath;
};

static CachedCoreModule s_cachedCore;

static FILETIME GetFileLastWriteTime(const std::wstring& path)
{
    FILETIME ft = { 0, 0 };
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        ft = data.ftLastWriteTime;
    }
    return ft;
}

static bool IsSameFileTime(const FILETIME& a, const FILETIME& b)
{
    return a.dwLowDateTime == b.dwLowDateTime && a.dwHighDateTime == b.dwHighDateTime;
}

class ProxyModelessWrapper;
static std::vector<ProxyModelessWrapper*> s_liveProxyWrappers;
static void DetachAllLiveWrappers();

static void UnloadCachedCore()
{
    // Destroy ALL live Core ColorPicker objects across ALL ProxyModelessWrapper instances
    // BEFORE calling FreeLibrary so no wrapper can ever retain a dangling pointer to unloaded code!
    DetachAllLiveWrappers();

    if (s_cachedCore.hModule) {
        FreeLibrary(s_cachedCore.hModule);
        s_cachedCore.hModule = NULL;
    }
    if (!s_cachedCore.livePath.empty()) {
        DeleteFileW(s_cachedCore.livePath.c_str());
        s_cachedCore.livePath.clear();
    }
    s_cachedCore.lastWriteTime = { 0, 0 };
    s_cachedCore.sourcePath.clear();
}

static HMODULE GetOrLoadLiveCore(HWND hwndOwner)
{
    std::wstring corePath = FindCoreDll();
    if (GetFileAttributesW(corePath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return NULL;
    }

    FILETIME curTime = GetFileLastWriteTime(corePath);

    if (s_cachedCore.hModule) {
        if (IsSameFileTime(curTime, s_cachedCore.lastWriteTime)) {
            return s_cachedCore.hModule;
        }
        // Timestamp changed! Source DLL was recompiled!
        UnloadCachedCore();
    }

    wchar_t tempDir[MAX_PATH];
    GetTempPathW(MAX_PATH, tempDir);

    static unsigned long s_counter = 0;
    wchar_t livePath[MAX_PATH];
    swprintf_s(livePath, L"%sCoolPick_Live_%d_%lu_%lu.dll", tempDir, MAX_YEAR, GetCurrentProcessId(), ++s_counter);

    if (CopyFileW(corePath.c_str(), livePath, FALSE)) {
        HMODULE hMod = LoadLibraryW(livePath);
        if (hMod) {
            s_cachedCore.hModule = hMod;
            s_cachedCore.livePath = livePath;
            s_cachedCore.lastWriteTime = curTime;
            s_cachedCore.sourcePath = corePath;
            return hMod;
        } else {
            DeleteFileW(livePath);
        }
    }

    // Direct fallback if temp copy fails
    HMODULE hMod = LoadLibraryW(corePath.c_str());
    if (hMod) {
        s_cachedCore.hModule = hMod;
        s_cachedCore.livePath.clear();
        s_cachedCore.lastWriteTime = curTime;
        s_cachedCore.sourcePath = corePath;
    }
    return hMod;
}

// Wrapper for modeless picker to keep library loaded until picker is destroyed
class ProxyModelessWrapper : public ColorPicker {
    ColorPicker* m_pReal = nullptr;
    HWND m_hOwner = nullptr;
    BOOL m_isObjColor = FALSE;
public:
    ProxyModelessWrapper(ColorPicker* real, HWND hOwner = nullptr, BOOL isObjColor = FALSE)
        : m_pReal(real), m_hOwner(hOwner), m_isObjColor(isObjColor)
    {
        s_liveProxyWrappers.push_back(this);
    }

    void DetachRealBeforeUnload()
    {
        if (m_pReal) {
            m_pReal->Destroy();
            m_pReal = nullptr;
        }
    }

    virtual ~ProxyModelessWrapper() {
        s_liveProxyWrappers.erase(
            std::remove(s_liveProxyWrappers.begin(), s_liveProxyWrappers.end(), this),
            s_liveProxyWrappers.end());
        DetachRealBeforeUnload();
    }

    void EnsureUpToDateCore() {
        std::wstring corePath = FindCoreDll();
        if (GetFileAttributesW(corePath.c_str()) != INVALID_FILE_ATTRIBUTES) {
            FILETIME curTime = GetFileLastWriteTime(corePath);
            if (s_cachedCore.hModule && !IsSameFileTime(curTime, s_cachedCore.lastWriteTime)) {
                // GetOrLoadLiveCore -> UnloadCachedCore -> DetachAllLiveWrappers() safely destroys
                // m_pReal on ALL live wrappers before FreeLibrary!
                GetOrLoadLiveCore(m_hOwner);
            }
        }
    }

    void ModifyColor(DWORD color) override { if (m_pReal) m_pReal->ModifyColor(color); }
    void SetNewColor(DWORD color, const MCHAR* name) override { if (m_pReal) m_pReal->SetNewColor(color, name); }
    void SetNewColor(AColor color, const MCHAR* name) override { if (m_pReal) m_pReal->SetNewColor(color, name); }
    void ModifyColor(AColor color) override { if (m_pReal) m_pReal->ModifyColor(color); }
    bool IsColorSamplerMode() const override { return m_pReal ? m_pReal->IsColorSamplerMode() : false; }
    IPoint2 GetPosition() override { return m_pReal ? m_pReal->GetPosition() : IPoint2(0, 0); }

#if MAX_RELEASE >= 26000
    void InstallNewCB(DWORD col, HSVCallback* pcb, const MCHAR* name, ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE) override {
        EnsureUpToDateCore();
        if (!m_pReal) {
            HMODULE hMod = GetOrLoadLiveCore(m_hOwner);
            if (hMod) {
                Fn_Core_Create_DWORD fn = (Fn_Core_Create_DWORD)GetProcAddress(hMod, "Core_CreateColorPicker_DWORD");
                if (fn) m_pReal = fn(m_hOwner, col, nullptr, pcb, name, m_isObjColor, context);
            }
            return;
        }
        m_pReal->InstallNewCB(col, pcb, name, context);
    }
    void InstallNewCB(AColor col, HSVCallback* pcb, const MCHAR* name, ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE) override {
        EnsureUpToDateCore();
        if (!m_pReal) {
            HMODULE hMod = GetOrLoadLiveCore(m_hOwner);
            if (hMod) {
                Fn_Core_Create_AColor fn = (Fn_Core_Create_AColor)GetProcAddress(hMod, "Core_CreateColorPicker_AColor");
                if (fn) m_pReal = fn(m_hOwner, col, nullptr, pcb, name, m_isObjColor, context);
            }
            return;
        }
        m_pReal->InstallNewCB(col, pcb, name, context);
    }
#else
    void InstallNewCB(DWORD col, HSVCallback* pcb, const MCHAR* name) override {
        EnsureUpToDateCore();
        if (!m_pReal) {
            HMODULE hMod = GetOrLoadLiveCore(m_hOwner);
            if (hMod) {
                Fn_Core_Create_DWORD fn = (Fn_Core_Create_DWORD)GetProcAddress(hMod, "Core_CreateColorPicker_DWORD");
                if (fn) m_pReal = fn(m_hOwner, col, nullptr, pcb, name, m_isObjColor, ColorContext::COLOR_SPACE_CONTEXT_NONE);
            }
            return;
        }
        m_pReal->InstallNewCB(col, pcb, name);
    }
    void InstallNewCB(AColor col, HSVCallback* pcb, const MCHAR* name) override {
        EnsureUpToDateCore();
        if (!m_pReal) {
            HMODULE hMod = GetOrLoadLiveCore(m_hOwner);
            if (hMod) {
                Fn_Core_Create_AColor fn = (Fn_Core_Create_AColor)GetProcAddress(hMod, "Core_CreateColorPicker_AColor");
                if (fn) m_pReal = fn(m_hOwner, col, nullptr, pcb, name, m_isObjColor, ColorContext::COLOR_SPACE_CONTEXT_NONE);
            }
            return;
        }
        m_pReal->InstallNewCB(col, pcb, name);
    }
#endif

    DWORD GetColor() override { return m_pReal ? m_pReal->GetColor() : 0; }
    AColor GetAColor() override { return m_pReal ? m_pReal->GetAColor() : AColor(0, 0, 0, 1); }
    void Destroy() override {
        if (m_pReal) {
            m_pReal->Destroy();
            m_pReal = nullptr;
        }
        delete this;
    }
    RECT GetRect() const override { return m_pReal ? m_pReal->GetRect() : RECT{0, 0, 0, 0}; }
    void RefreshUI() override { if (m_pReal) m_pReal->RefreshUI(); }
    BaseInterface* GetInterface(Interface_ID id) override { return m_pReal ? m_pReal->GetInterface(id) : nullptr; }
};

static void DetachAllLiveWrappers()
{
    for (ProxyModelessWrapper* w : s_liveProxyWrappers) {
        if (w) {
            w->DetachRealBeforeUnload();
        }
    }
}

class CoolPickerProxy : public ColPick {
public:
    CoolPickerProxy() {}
    virtual ~CoolPickerProxy() {}

    const wchar_t* ClassName() override { return L"CoolPicker 3.0"; }
    Class_ID ClassID() override { return COOLPICKER_CLASS_ID; }
    void DeleteThis() override { delete this; }
    INT_PTR Execute(int, ULONG_PTR, ULONG_PTR, ULONG_PTR) override { return 0; }

#if MAX_RELEASE >= 29000
    // Max 2027
    ColorPicker* CreateColorPicker(
        HWND hwndOwner,
        const AColor& initColor,
        ColorPicker::Flags flags,
        IPoint2* rp,
        ColorPickerCallback* pCallback,
        const wchar_t* name,
        ColorContext context,
        BOOL bModal = FALSE
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return nullptr;

        Fn_Core_Create_2027 fn = (Fn_Core_Create_2027)GetProcAddress(hMod, "Core_CreateColorPicker_2027");
        if (fn) {
            ColorPicker* real = fn(hwndOwner, initColor, flags, rp, pCallback, name, context, bModal);
            if (real) {
                return new ProxyModelessWrapper(real);
            }
        }
        return nullptr;
    }
#elif MAX_RELEASE >= 26000
    // Max 2024 - 2026
    INT_PTR ModalColorPicker(
        HWND hwndOwner,
        DWORD* lpc,
        IPoint2* spos,
        HSVCallback* callBack,
        const MCHAR* name,
        ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return 0;

        Fn_Core_Modal_DWORD fn = (Fn_Core_Modal_DWORD)GetProcAddress(hMod, "Core_ModalColorPicker_DWORD");
        INT_PTR result = 0;
        if (fn) {
            result = fn(hwndOwner, lpc, spos, callBack, name, context);
        } else {
            MessageBoxW(hwndOwner, L"CoolPicker Proxy: Core_ModalColorPicker_DWORD not found in Core DLL", L"CoolPicker Proxy", MB_OK | MB_ICONERROR);
        }
        return result;
    }

    INT_PTR ModalColorPicker(
        HWND hwndOwner,
        AColor* lpc,
        IPoint2* spos,
        HSVCallback* callBack,
        const MCHAR* name,
        ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return 0;

        Fn_Core_Modal_AColor fn = (Fn_Core_Modal_AColor)GetProcAddress(hMod, "Core_ModalColorPicker_AColor");
        INT_PTR result = 0;
        if (fn) {
            result = fn(hwndOwner, lpc, spos, callBack, name, context);
        } else {
            MessageBoxW(hwndOwner, L"CoolPicker Proxy: Core_ModalColorPicker_AColor not found in Core DLL", L"CoolPicker Proxy", MB_OK | MB_ICONERROR);
        }
        return result;
    }

    ColorPicker* CreateColorPicker(
        HWND hwndOwner,
        DWORD initColor,
        IPoint2* spos,
        HSVCallback* pcallback,
        const MCHAR* name,
        BOOL isObjectColor = FALSE,
        ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return nullptr;

        Fn_Core_Create_DWORD fn = (Fn_Core_Create_DWORD)GetProcAddress(hMod, "Core_CreateColorPicker_DWORD");
        if (fn) {
            ColorPicker* real = fn(hwndOwner, initColor, spos, pcallback, name, isObjectColor, context);
            if (real) {
                return new ProxyModelessWrapper(real, hwndOwner, isObjectColor);
            }
        }
        return nullptr;
    }

    ColorPicker* CreateColorPicker(
        HWND hwndOwner,
        AColor initColor,
        IPoint2* spos,
        HSVCallback* pcallback,
        const MCHAR* name,
        BOOL isObjectColor = FALSE,
        ColorContext context = ColorContext::COLOR_SPACE_CONTEXT_NONE
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return nullptr;

        Fn_Core_Create_AColor fn = (Fn_Core_Create_AColor)GetProcAddress(hMod, "Core_CreateColorPicker_AColor");
        if (fn) {
            ColorPicker* real = fn(hwndOwner, initColor, spos, pcallback, name, isObjectColor, context);
            if (real) {
                return new ProxyModelessWrapper(real, hwndOwner, isObjectColor);
            }
        }
        return nullptr;
    }
#else
    // Max 2021 - 2023
    INT_PTR ModalColorPicker(
        HWND hwndOwner,
        DWORD* lpc,
        IPoint2* spos,
        HSVCallback* callBack,
        const MCHAR* name
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return 0;

        Fn_Core_Modal_DWORD fn = (Fn_Core_Modal_DWORD)GetProcAddress(hMod, "Core_ModalColorPicker_DWORD");
        INT_PTR result = 0;
        if (fn) {
            result = fn(hwndOwner, lpc, spos, callBack, name, ColorContext::COLOR_SPACE_CONTEXT_NONE);
        } else {
            MessageBoxW(hwndOwner, L"CoolPicker Proxy: Core_ModalColorPicker_DWORD not found in Core DLL", L"CoolPicker Proxy", MB_OK | MB_ICONERROR);
        }
        return result;
    }

    INT_PTR ModalColorPicker(
        HWND hwndOwner,
        AColor* lpc,
        IPoint2* spos,
        HSVCallback* callBack,
        const MCHAR* name
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return 0;

        Fn_Core_Modal_AColor fn = (Fn_Core_Modal_AColor)GetProcAddress(hMod, "Core_ModalColorPicker_AColor");
        INT_PTR result = 0;
        if (fn) {
            result = fn(hwndOwner, lpc, spos, callBack, name, ColorContext::COLOR_SPACE_CONTEXT_NONE);
        } else {
            MessageBoxW(hwndOwner, L"CoolPicker Proxy: Core_ModalColorPicker_AColor not found in Core DLL", L"CoolPicker Proxy", MB_OK | MB_ICONERROR);
        }
        return result;
    }

    ColorPicker* CreateColorPicker(
        HWND hwndOwner,
        DWORD initColor,
        IPoint2* spos,
        HSVCallback* pcallback,
        const MCHAR* name,
        BOOL isObjectColor = FALSE
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return nullptr;

        Fn_Core_Create_DWORD fn = (Fn_Core_Create_DWORD)GetProcAddress(hMod, "Core_CreateColorPicker_DWORD");
        if (fn) {
            ColorPicker* real = fn(hwndOwner, initColor, spos, pcallback, name, isObjectColor, ColorContext::COLOR_SPACE_CONTEXT_NONE);
            if (real) {
                return new ProxyModelessWrapper(real, hwndOwner, isObjectColor);
            }
        }
        return nullptr;
    }

    ColorPicker* CreateColorPicker(
        HWND hwndOwner,
        AColor initColor,
        IPoint2* spos,
        HSVCallback* pcallback,
        const MCHAR* name,
        BOOL isObjectColor = FALSE
    ) override
    {
        HMODULE hMod = GetOrLoadLiveCore(hwndOwner);
        if (!hMod) return nullptr;

        Fn_Core_Create_AColor fn = (Fn_Core_Create_AColor)GetProcAddress(hMod, "Core_CreateColorPicker_AColor");
        if (fn) {
            ColorPicker* real = fn(hwndOwner, initColor, spos, pcallback, name, isObjectColor, ColorContext::COLOR_SPACE_CONTEXT_NONE);
            if (real) {
                return new ProxyModelessWrapper(real, hwndOwner, isObjectColor);
            }
        }
        return nullptr;
    }
#endif
};

class CoolPickerProxyClassDesc : public ClassDesc2 {
public:
    int IsPublic() override { return TRUE; }
    void* Create(BOOL /*loading = FALSE*/) override { return new CoolPickerProxy(); }
    const TCHAR* ClassName() override { return _T("CoolPicker 3.0"); }
    SClass_ID SuperClassID() override { return COLPICK_CLASS_ID; }
    Class_ID ClassID() override { return COOLPICKER_CLASS_ID; }
    const TCHAR* Category() override { return _T("Color Pickers"); }
    const TCHAR* InternalName() override { return _T("CoolPicker"); }
    HINSTANCE HInstance() override { return g_hProxyInstance; }
#if MAX_RELEASE >= 24000
    const wchar_t* NonLocalizedClassName() override { return _T("CoolPicker 3.0"); }
#endif
};

static CoolPickerProxyClassDesc s_proxyClassDesc;

BOOL WINAPI DllMain(HINSTANCE hinstDLL, ULONG fdwReason, LPVOID)
{
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hProxyInstance = hinstDLL;
        DisableThreadLibraryCalls(g_hProxyInstance);
    }
    else if (fdwReason == DLL_PROCESS_DETACH) {
        UnloadCachedCore();
    }
    return TRUE;
}

__declspec(dllexport) const TCHAR* LibDescription() {
#if MAX_RELEASE >= 27000
    return _T("CoolPicker Hot-Reload Proxy 2025");
#elif MAX_RELEASE >= 23000 && MAX_RELEASE < 24000
    return _T("CoolPicker Hot-Reload Proxy 2021");
#else
    return _T("CoolPicker Hot-Reload Proxy");
#endif
}
__declspec(dllexport) int LibNumberClasses() { return 1; }
__declspec(dllexport) ClassDesc* LibClassDesc(int i) { return (i == 0) ? &s_proxyClassDesc : nullptr; }
__declspec(dllexport) ULONG LibVersion() { return VERSION_3DSMAX; }
__declspec(dllexport) int LibInitialize(void) { return TRUE; }
__declspec(dllexport) int LibShutdown(void) {
    UnloadCachedCore();
    return TRUE;
}

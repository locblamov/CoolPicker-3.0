#pragma once
#include <windows.h>

struct RalEntry
{
    const wchar_t* code;      // e.g. L"RAL 1000", L"RAL 090 80 70", L"RAL 110-1"
    const wchar_t* name;      // e.g. L"Green beige"
    int r;
    int g;
    int b;
    const wchar_t* hexColor;  // e.g. L"#CDBA88"
    float L;
    float a;
    float b_val;
};

enum RalCatalog
{
    RAL_CAT_CLASSIC = 0,
    RAL_CAT_DESIGN  = 1,
    RAL_CAT_EFFECT  = 2,
    COLOR_CAT_PANTONE = 3,
    RAL_CAT_TOTAL   = 4
};

RalCatalog GetActiveRalCatalog();
void SetActiveRalCatalog(RalCatalog cat);
const wchar_t* GetRalCatalogName(RalCatalog cat);

int GetRalCount(RalCatalog cat);
const RalEntry& GetRalEntry(RalCatalog cat, int index);
int FindNearestRal(RalCatalog cat, int r, int g, int b, float* outDeltaE = nullptr);
int FindNearestRalFast(RalCatalog cat, int r, int g, int b);

float DeltaE2000(float L1, float a1, float b1, float L2, float a2, float b2);
void RGBtoLab(int r, int g, int b, float& outL, float& outA, float& outB);
bool MatchRal(const RalEntry& e, const wchar_t* query);

inline const wchar_t* GetRalNumberOnly(const wchar_t* code)
{
    if (!code) return L"";
    if (_wcsnicmp(code, L"PANTONE ", 8) == 0)
    {
        return code + 8;
    }
    if (_wcsnicmp(code, L"RAL ", 4) == 0)
    {
        return code + 4;
    }
    const wchar_t* p = code;
    while (*p && !iswdigit(*p)) p++;
    if (*p != L'\0') return p;
    return code;
}

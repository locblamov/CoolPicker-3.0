/**********************************************************************
 *<
	FILE: CoolPick.cpp

	DESCRIPTION: Class description and plugin class descriptor
				 registration for 3ds Max SDK.

	CREATED BY: Daniel Rind

	MODIFIED BY: Chris Johnson, CoolPicker 3.0 Modern Architecture
 *>	Copyright (c) 2005-2026, All Rights Reserved.
 **********************************************************************/

#include "CoolPick.h"
#include "CoolPicker.h"

//#pragma warning (disable : 4100 4238 4239 4244 )


//==============================================================================

class CoolPickerClassDesc : public ClassDesc2 
{
public:
	int IsPublic() override							{ return TRUE; }
	void* Create(BOOL /*loading = FALSE*/) override { return new CoolPicker(); }
	const TCHAR *	ClassName() override			{ return GetString(IDS_CLASS_NAME); }
	SClass_ID SuperClassID() override				{ return COLPICK_CLASS_ID; }
	Class_ID ClassID() override						{ return COOLPICKER_CLASS_ID; }
	const TCHAR* Category() override				{ return GetString(IDS_CATEGORY); }

	const TCHAR* InternalName() override			{ return _T("CoolPicker"); }	// returns fixed parsable name (scripter-visible name)
	HINSTANCE HInstance() override					{ return hInstance; }					// returns owning module handle
	#if MAX_RELEASE >= 24000
	const wchar_t* NonLocalizedClassName() override { return _T("CoolPicker 3.0"); }
#endif

};

//==============================================================================
static CoolPickerClassDesc CoolPickerDesc;
ClassDesc2* GetCoolPickerDesc() {return &CoolPickerDesc;}

//==============================================================================

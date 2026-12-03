#pragma once
/**********************************************************************
 *<
	FILE: CoolPick.h

	DESCRIPTION: Template Utility

	CREATED BY: Daniel Rind

	MODIFIED BY: Chris Johnson

	HISTORY: Version 2.0 updates include floating point conversions...

 *>	Copyright (c) 2005, All Rights Reserved.
 **********************************************************************/

#ifndef __COOLPICK__H
#define __COOLPICK__H

#ifndef NOMINMAX
#define NOMINMAX
#endif

// From the Windows API
#define LEAN_AND_MEAN

// From the 3ds Max SDK
#include "Max.h"
#include "resource.h"
#include "istdplug.h"
#include "iparamb2.h"
#include "iparamm2.h"
#include <maxscript/maxscript.h>
#include "hsv.h"

#define COOLPICKER_CLASS_ID Class_ID(0x434f96fc, 0x78aad528)

#if MAX_RELEASE < 26000
#ifndef COLOR_CONTEXT_DEFINED
#define COLOR_CONTEXT_DEFINED
enum class ColorContext {
	COLOR_SPACE_CONTEXT_NONE = 0
};
#endif
#endif

// From DllEntry.cpp
extern MCHAR* GetString(int id); 
extern HINSTANCE hInstance; 

#endif // __COOLPICK__H

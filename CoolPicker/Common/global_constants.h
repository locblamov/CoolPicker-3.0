#pragma once
#ifndef _Global_Constants_
#define _Global_Constants_

#include <windows.h>

// Used in class IPickerMixer
const unsigned int CC_MIXER_INIT   = WM_USER;
const unsigned int CC_MIXER_CHANGE = WM_USER + 3;

// Constants used by class IColRamp
const unsigned int CC_RAMP_UPDATE    = WM_USER;
const unsigned int CC_RAMP_CHANGE    = WM_USER + 2;
const unsigned int CC_RAMP_ENDCHANGE = WM_USER + 3;

// Shared child tab -> parent dialog color sync messages
const unsigned int CC_BIG_COLORCHANGED = WM_USER + 23;
const unsigned int CC_BIG_CHANGE       = WM_USER + 25;

#endif

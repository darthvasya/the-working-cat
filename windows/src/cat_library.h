#pragma once

#include <windows.h>
#include "cat_core.h"

// Starts with the current appearance. Returns true only on an explicit Apply.
bool ShowCatLibrary(HWND owner, bool russian, bool saveOnly, CatLook *look);

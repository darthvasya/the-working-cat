#pragma once

#include <windows.h>
#include "cat_core.h"

constexpr UINT_PTR kStatsTimer = 2;
void StartStatistics(CatState *cat);
void SaveStatistics();
void ShowStatistics(HINSTANCE instance, HICON icon, bool russian);
bool HandleStatisticsMessage(MSG *message);

#pragma once

#include <M5Unified.h>

#include "stage.h"

void wifiUiBegin();
void wifiUiSetOpen(bool open);
void wifiUiService();
void wifiUiDraw(M5Canvas& canvas, CenterPhase phase, int width, int height);
void wifiUiPress(int y);
void wifiUiDrag(int y);
void wifiUiTap(int x, int y, int width, int height);
bool wifiUiBackContains(int x, int y);
bool wifiUiLocksSwipe();

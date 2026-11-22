#pragma once

#include <M5Unified.h>

#include "stage.h"

// The top strip stays on every screen after the splash. Status on the left,
// battery on the right. A square sits beside the status while a turn is active.
void chromeDraw(M5Canvas& canvas, CenterPhase phase, int width);
bool chromeStopContains(int x, int y, CenterPhase phase, int originX);

#pragma once

#include "stage.h"

// Rings is page one. A sideways swipe opens the icon page. Settings opens
// from that page and does not take swipes. Voice keeps running underneath.
void shellBegin();
void shellTick(CenterPhase phase);

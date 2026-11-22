#pragma once

#include <Arduino.h>

// Stamp monitor lines with the build clock, then the time since boot.
// The Core S3 has no network time yet, so a fresh boot starts at the
// clock from when this firmware was compiled and runs forward from there.
void logStamp();
void logLine(const char* line);
void logf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

#include "log.h"

#include <cstdarg>
#include <cstdio>
#include <ctime>

namespace {

bool ready = false;
time_t base = 0;
uint32_t baseMs = 0;

int monthOf(const char* name) {
  const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  for (int i = 0; i < 12; ++i) {
    if (name[0] == months[i * 3] && name[1] == months[i * 3 + 1] && name[2] == months[i * 3 + 2]) {
      return i;
    }
  }
  return 0;
}

void ensureClock() {
  if (ready) return;
  // __DATE__ is "Mmm dd yyyy". A single-digit day is padded with a space.
  const char* date = __DATE__;
  const char* clock = __TIME__;
  struct tm built = {};
  built.tm_year = atoi(date + 7) - 1900;
  built.tm_mon = monthOf(date);
  built.tm_mday = atoi(date + 4);
  built.tm_hour = atoi(clock);
  built.tm_min = atoi(clock + 3);
  built.tm_sec = atoi(clock + 6);
  built.tm_isdst = -1;
  base = mktime(&built);
  baseMs = millis();
  ready = true;
}

}  // namespace

void logStamp() {
  ensureClock();
  const time_t now = base + (time_t)((millis() - baseMs) / 1000);
  struct tm parts = {};
  localtime_r(&now, &parts);
  char buf[24];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &parts);
  Serial.printf("[%s] ", buf);
}

void logLine(const char* line) {
  logStamp();
  Serial.println(line);
}

void logf(const char* fmt, ...) {
  char buf[384];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  logStamp();
  Serial.print(buf);
}

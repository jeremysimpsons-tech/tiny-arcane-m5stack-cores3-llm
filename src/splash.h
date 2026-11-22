#pragma once

#include <stdint.h>

// Boot splash. Draws until the mark, name, and bar are settled, then holds.
class Splash {
 public:
  void begin();
  void tick();
  bool done() const { return _held; }
  void release();

 private:
  bool runStep(int step);
  void advance(uint32_t elapsed);
  void draw(uint32_t elapsed);
  void drawTracked(const char* text, int cx, int cy, uint16_t color);

  bool _ready = false;
  bool _held = false;
  int _stepsDone = 0;
  int _w = 320;
  int _h = 240;
  uint8_t _bootSeen = 0xFF;
  uint32_t _t0 = 0;
  uint32_t _bootAt = 0;
};

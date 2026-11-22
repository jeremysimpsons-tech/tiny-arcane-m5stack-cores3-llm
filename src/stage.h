#pragma once

#include <stdint.h>

// Home stage. Rings is the default center look from Arcane.
// Arcane (the Akita portrait) is the other look; settings will switch them later.
enum class CenterLook : uint8_t { Rings, Arcane };

// Same four phases as Arcane's center stage.
enum class CenterPhase : uint8_t { Rest, Listen, Think, Speak };

class Stage {
 public:
  void begin();
  void tick();
  void setPhase(CenterPhase phase);

 private:
  void draw(uint32_t now);
  void drawRings(int cx, int cy, int diameter, CenterPhase phase, uint32_t now);
  void drawArcane(int cx, int cy, int diameter, CenterPhase phase);

  bool _ready = false;
  CenterPhase _phase = CenterPhase::Rest;
  CenterLook _look = CenterLook::Rings;
  int _w = 320;
  int _h = 240;
  int _battery = -1;
  bool _charging = false;
  uint32_t _batteryAt = 0;
};

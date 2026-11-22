#include <M5Unified.h>

#include "splash.h"

Splash g_splash;

void setup() {
  auto cfg = M5.config();
  cfg.clear_display = true;
  cfg.fallback_board = m5::board_t::board_M5StackCoreS3;
  M5.begin(cfg);
  // M5GFX 0.3 keeps the backlight off until a level is set.
  M5.Display.setBrightness(200);
  M5.Speaker.setVolume(0);
  Serial.begin(115200);
  // Startup orientation on M5GFX 0.3 is already landscape. Do not call setRotation(1).
  g_splash.begin();
}

void loop() { g_splash.tick(); }

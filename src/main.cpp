#include <M5Unified.h>
#include <esp_system.h>

#include "link.h"
#include "log.h"
#include "settings.h"
#include "shell.h"
#include "splash.h"
#include "voice.h"

Splash g_splash;

enum class Screen : uint8_t { Splash, Hold, Shell };

Screen g_screen = Screen::Splash;

// The AXP2101 stays alive on the cell after it drops the ESP rails, so the
// reason for the last power-off is still in register 0x21 on the next boot.
const char* powerOffCause(uint8_t status) {
  if (status & 0x80) return "die-temp";
  if (status & 0x40) return "dcdc-over";
  if (status & 0x20) return "dcdc-under";
  if (status & 0x10) return "vbus-over";
  if (status & 0x08) return "battery-sag";
  if (status & 0x04) return "enable-pin";
  if (status & 0x02) return "software";
  if (status & 0x01) return "power-key";
  return "none";
}

const char* resetCause(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int-watchdog";
    case ESP_RST_TASK_WDT: return "task-watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep-sleep";
    case ESP_RST_SW: return "software";
    default: return "other";
  }
}

// The Module LLM takes 5 V from the M-Bus. Turning that rail off leaves its
// light dark and the UART silent. Keep the rail on. Do not source 5 V out of
// the Core S3 USB plug. Cap what the charger pulls from the laptop so the port
// is not tripped. A four-second side-button hold still powers off.
void applyPowerSource(bool force) {
  auto& pmu = M5.Power.Axp2101;
  static bool railOn = false;
  if (force || !railOn) {
    if (M5.Power.setExtOutput(true)) M5.Power.setUsbOutput(false);
    railOn = true;
  }
  if (pmu.isVBUS() && pmu.getBatState()) {
    uint8_t limit = 0;
    if (pmu.readRegister(0x16, &limit, 1)) {
      pmu.writeRegister8(0x16, (limit & ~0x07) | 0x01);  // 500 mA from the laptop
    }
    uint8_t dpm = 0;
    if (pmu.readRegister(0x15, &dpm, 1)) {
      pmu.writeRegister8(0x15, dpm & ~0x0F);  // accept a soft USB port down to 3.88 V
    }
  }
}

// Keep the Core S3 from latching off while it sits on battery. A dip on the
// system rail used to trip the PMIC's cutoff. The rails then stayed off until
// the side button, which is a cold boot, so the splash played again.
void holdRails(bool logCause) {
  auto& pmu = M5.Power.Axp2101;
  uint8_t off = 0;
  pmu.readRegister(0x21, &off, 1);

  uint8_t charger = 0;
  if (pmu.readRegister(0x18, &charger, 1)) {
    pmu.writeRegister8(0x18, charger & ~0x01);  // PMIC watchdog off
  }

  uint8_t wdt = 0;
  if (pmu.readRegister(0x19, &wdt, 1)) {
    // Bits 5:4 = IRQ only (not "turn the rails off"). Bit 3 clears the timer.
    pmu.writeRegister8(0x19, (wdt & 0x07) | 0x08);
  }

  pmu.writeRegister8(0x24, 0x00);  // battery cutoff 2.6 V, was the fused 3.0–3.3 V
  pmu.bitOff(0x23, 0x1F);          // a DCDC dip browns the ESP out; it must not latch off
  pmu.bitOff(0x26, 0x01);          // PMIC sleep off
  pmu.bitOff(0x10, 0x04);          // a 16 s press must not shut the rails
  applyPowerSource(false);

  if (logCause) {
    logf("power hold: last off %s (0x%02x), esp %s\n",
         powerOffCause(off), off, resetCause(esp_reset_reason()));
  }
}

void setup() {
  auto cfg = M5.config();
  cfg.clear_display = true;
  cfg.fallback_board = m5::board_t::board_M5StackCoreS3;
  M5.begin(cfg);
  holdRails(false);
  // M5GFX 0.3 keeps the backlight off until a level is set.
  M5.Display.setBrightness(200);
  M5.Speaker.setVolume(0);
  Serial.begin(115200);
  settingsBegin();
  // Speaker init can change the 5 V rail. Put the module rail back.
  applyPowerSource(true);
  holdRails(true);
  // Startup orientation on M5GFX 0.3 is already landscape. Do not call setRotation(1).
  g_splash.begin();
  voiceStart();
}

void loop() {
  static uint32_t heldAt = 0;
  const uint32_t now = millis();
  // The camera borrows the internal I2C. Leave the power chip and the touch
  // chip alone until the lens is released.
  if (!linkCameraBusy()) {
    if (static_cast<int32_t>(now - heldAt) >= 1000) {
      holdRails(false);
      heldAt = now;
    }
    M5.update();
  }
  if (g_screen == Screen::Splash) {
    g_splash.tick();
    if (g_splash.done()) g_screen = Screen::Hold;
    return;
  }
  if (g_screen == Screen::Hold) {
    const bool tapped = M5.Touch.getCount() > 0 && M5.Touch.getDetail().wasPressed();
    if (tapped || M5.BtnA.wasPressed()) {
      g_splash.release();
      shellBegin();
      g_screen = Screen::Shell;
    } else {
      delay(16);
    }
    return;
  }
  shellTick(voicePhase());
}

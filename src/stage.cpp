#include "stage.h"

#include <M5Unified.h>

#include <cmath>
#include <cstdio>

#include "akita_mark.h"

namespace {

constexpr uint32_t kFrameMs = 33;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

constexpr uint16_t kBg = rgb565(5, 5, 5);
constexpr uint16_t kFg = rgb565(0xF2, 0xEF, 0xE8);
constexpr uint16_t kGrey = rgb565(0x9A, 0x96, 0x8C);
constexpr uint16_t kCyan = rgb565(0x2E, 0xE6, 0xFF);
constexpr uint16_t kViolet = rgb565(0xC0, 0x84, 0xFC);
constexpr uint16_t kRose = rgb565(0xFF, 0x5D, 0x8F);

// Periods in seconds. Rest, listen, think, and speak match Arcane's ring CSS.
struct RingClock {
  float a;
  float b;
  float c;
  float d;
  float e;
  float arc;
  float arcB;
};

constexpr RingClock kRest{32.f, 26.f, 9.f, 7.f, 15.f, 16.f, 16.f};
constexpr RingClock kListen{18.f, 12.f, 9.f, 7.f, 15.f, 7.f, 11.f};
constexpr RingClock kThink{8.f, 5.5f, 9.f, 7.f, 15.f, 2.4f, 2.4f};
constexpr RingClock kSpeak{12.f, 8.5f, 9.f, 7.f, 15.f, 3.6f, 3.6f};

M5Canvas canvas(&M5.Display);

uint16_t scaleColor(uint16_t color, float gain) {
  const int r = (int)((((color >> 11) & 0x1F) << 3) * gain);
  const int g = (int)((((color >> 5) & 0x3F) << 2) * gain);
  const int b = (int)(((color & 0x1F) << 3) * gain);
  return rgb565((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

float wrap360(float deg) {
  deg = fmodf(deg, 360.f);
  if (deg < 0.f) deg += 360.f;
  return deg;
}

float spin(uint32_t now, float seconds, bool reverse) {
  if (seconds < 0.05f) seconds = 0.05f;
  const float turns = (now / 1000.f) / seconds;
  const float deg = (turns - floorf(turns)) * 360.f;
  return reverse ? -deg : deg;
}

void band(int cx, int cy, int radius, int thick, float rotation, float start, float sweep, uint16_t color) {
  if (radius <= thick + 1 || sweep <= 1.f) return;
  float a0 = wrap360(start + rotation);
  float end = a0 + sweep;
  const int outer = radius;
  const int inner = radius - thick;
  if (end <= 360.f) {
    canvas.fillArc(cx, cy, outer, inner, a0, end, color);
    return;
  }
  canvas.fillArc(cx, cy, outer, inner, a0, 360.f, color);
  canvas.fillArc(cx, cy, outer, inner, 0.f, end - 360.f, color);
}

const RingClock& clockFor(CenterPhase phase) {
  if (phase == CenterPhase::Listen) return kListen;
  if (phase == CenterPhase::Think) return kThink;
  if (phase == CenterPhase::Speak) return kSpeak;
  return kRest;
}

float scaleFor(CenterPhase phase) {
  if (phase == CenterPhase::Rest) return 0.94f;
  if (phase == CenterPhase::Listen) return 1.f;
  return 1.05f;
}

const char* phaseName(CenterPhase phase) {
  if (phase == CenterPhase::Listen) return "Listen";
  if (phase == CenterPhase::Think) return "Think";
  if (phase == CenterPhase::Speak) return "Speak";
  return "Idle";
}

}  // namespace

void Stage::begin() {
  _w = M5.Display.width();
  _h = M5.Display.height();
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  _ready = canvas.createSprite(_w, _h);
  if (!_ready) {
    M5.Display.fillScreen(kBg);
    M5.Display.setTextColor(kFg, kBg);
    M5.Display.setTextDatum(middle_center);
    M5.Display.drawString("Rings", _w / 2, _h / 2);
    return;
  }
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_center);
  _batteryAt = 0;
}

bool Stage::voiceHit(int x, int y) const {
  return x >= _w - 86 && y >= 0 && y <= 32;
}

void Stage::drawArcane(int cx, int cy, int diameter, CenterPhase phase) {
  const float fit = (diameter * 0.62f) / (float)kAkitaH * scaleFor(phase);
  canvas.setSwapBytes(true);
  canvas.pushImageRotateZoomWithAA((float)cx, (float)cy, kAkitaW * 0.5f, kAkitaH * 0.5f, 0.f, fit, fit,
                                   kAkitaW, kAkitaH, kAkitaMark, kAkitaKey);
  canvas.setSwapBytes(false);
}

void Stage::drawRings(int cx, int cy, int diameter, CenterPhase phase, uint32_t now) {
  const float scale = scaleFor(phase);
  const float gain = phase == CenterPhase::Rest ? 0.78f : 1.f;
  const uint16_t cyan = scaleColor(kCyan, gain);
  const uint16_t violet = scaleColor(kViolet, gain);
  const uint16_t rose = scaleColor(kRose, gain);
  const uint16_t violetSoft = scaleColor(kViolet, gain * 0.7f);
  const RingClock& clock = clockFor(phase);
  const float half = diameter * 0.5f * scale;

  auto radius = [&](float inset) { return (int)(half * (1.f - inset * 2.f)); };

  // Partial borders, same sides as Arcane's .center-ring-* rules.
  // Angles: 0 is the right side, clockwise, so 270 is the top.
  band(cx, cy, radius(0.06f), 2, spin(now, clock.a, false), 225.f, 90.f, cyan);
  band(cx, cy, radius(0.06f), 2, spin(now, clock.a, false), 315.f, 90.f, violetSoft);
  band(cx, cy, radius(0.18f), 2, spin(now, clock.b, true), 135.f, 90.f, cyan);
  band(cx, cy, radius(0.18f), 2, spin(now, clock.b, true), 45.f, 90.f, violet);
  band(cx, cy, radius(0.30f), 1, spin(now, clock.c, false), 225.f, 90.f, rose);
  band(cx, cy, radius(0.30f), 1, spin(now, clock.c, false), 315.f, 90.f, cyan);
  band(cx, cy, radius(0.40f), 1, spin(now, clock.d, true), 135.f, 90.f, cyan);
  band(cx, cy, radius(0.40f), 1, spin(now, clock.d, true), 45.f, 90.f, violet);
  band(cx, cy, radius(0.12f), 1, spin(now, clock.e, false), 225.f, 90.f, violet);

  const int arcOuter = (int)(half * 0.56f * 0.78f);
  const int arcInner = (int)(half * 0.56f * 0.63f);
  band(cx, cy, arcOuter, arcOuter - arcInner, spin(now, clock.arc, false), 245.f, 115.f, cyan);
  const int arcBOuter = (int)(half * 0.80f * 0.78f);
  const int arcBInner = (int)(half * 0.80f * 0.63f);
  band(cx, cy, arcBOuter, arcBOuter - arcBInner, spin(now, clock.arcB, true), 300.f, 100.f,
       scaleColor(kRose, gain * 0.75f));

  const int core = (int)(half * 0.28f);
  if (core > 2) {
    canvas.fillCircle(cx, cy, core, scaleColor(kCyan, gain * 0.35f));
    canvas.fillCircle(cx, cy, (int)(core * 0.55f), scaleColor(kCyan, gain * 0.8f));
    canvas.fillCircle(cx, cy, (int)(core * 0.28f), scaleColor(kFg, gain));
  }
}

void Stage::draw(uint32_t now) {
  if (now - _batteryAt > 2000) {
    _battery = (int)M5.Power.getBatteryLevel();
    _charging = M5.Power.isCharging();
    _batteryAt = now;
  }

  const CenterPhase phase = _voice ? CenterPhase::Listen : CenterPhase::Rest;
  canvas.fillScreen(kBg);

  const int top = 30;
  const int cx = _w / 2;
  const int cy = top + (_h - top) / 2;
  int diameter = _w - 12;
  if (diameter > _h - top - 8) diameter = _h - top - 8;

  if (_look == CenterLook::Arcane) {
    drawArcane(cx, cy, diameter, phase);
  } else {
    drawRings(cx, cy, diameter, phase, now);
  }

  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(kFg);
  canvas.drawString("ARCANE", 8, 15);
  canvas.setTextColor(kGrey);
  canvas.drawString(phaseName(phase), 78, 15);

  char battery[16];
  if (_battery < 0) {
    snprintf(battery, sizeof(battery), "--");
  } else if (_charging) {
    snprintf(battery, sizeof(battery), "%d%% +", _battery);
  } else {
    snprintf(battery, sizeof(battery), "%d%%", _battery);
  }
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(kGrey);
  canvas.drawString(battery, _w - 92, 15);

  canvas.setTextColor(_voice ? kCyan : kGrey);
  canvas.drawString("Voice", _w - 8, 15);
  canvas.setTextDatum(middle_center);
}

void Stage::tick() {
  if (M5.Touch.getCount() > 0 && M5.Touch.getDetail().wasPressed()) {
    const int x = M5.Touch.getDetail().x;
    const int y = M5.Touch.getDetail().y;
    if (voiceHit(x, y)) _voice = !_voice;
  }

  if (!_ready) {
    delay(40);
    return;
  }

  const uint32_t start = millis();
  draw(start);
  canvas.pushSprite(0, 0);
  const uint32_t spent = millis() - start;
  if (spent < kFrameMs) delay(kFrameMs - spent);
}

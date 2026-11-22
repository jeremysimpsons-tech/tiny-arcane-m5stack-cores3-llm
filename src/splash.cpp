#include "splash.h"

#include <M5Unified.h>

#include "log.h"
#include "voice.h"

#include <cmath>
#include <cstdio>
#include <esp_memory_utils.h>

#include "akita_mark.h"

namespace {

constexpr uint32_t kFrameMs = 33;
constexpr uint32_t kIntroMs = 1700;
constexpr uint32_t kStepAt[4] = {0, 420, 840, 1260};

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

constexpr uint16_t kBg = rgb565(5, 5, 5);
constexpr uint16_t kFg = rgb565(0xF2, 0xEF, 0xE8);
constexpr uint16_t kGrey = rgb565(0x9A, 0x96, 0x8C);
constexpr uint16_t kTrack = rgb565(0x2C, 0x2A, 0x26);

float clamp01(float t) {
  if (t < 0.f) return 0.f;
  if (t > 1.f) return 1.f;
  return t;
}

float easeOutCubic(float t) {
  t = clamp01(t);
  const float u = 1.f - t;
  return 1.f - u * u * u;
}

uint16_t lerp565(uint16_t a, uint16_t b, float t) {
  t = clamp01(t);
  const int ar = ((a >> 11) & 0x1F) << 3;
  const int ag = ((a >> 5) & 0x3F) << 2;
  const int ab = (a & 0x1F) << 3;
  const int br = ((b >> 11) & 0x1F) << 3;
  const int bg = ((b >> 5) & 0x3F) << 2;
  const int bb = (b & 0x1F) << 3;
  const int r = ar + (int)((br - ar) * t);
  const int g = ag + (int)((bg - ag) * t);
  const int bl = ab + (int)((bb - ab) * t);
  return rgb565((uint8_t)r, (uint8_t)g, (uint8_t)bl);
}

uint16_t scale565(uint16_t c, float s) {
  const int r = (int)((((c >> 11) & 0x1F) << 3) * s);
  const int g = (int)((((c >> 5) & 0x3F) << 2) * s);
  const int b = (int)(((c & 0x1F) << 3) * s);
  return rgb565((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

M5Canvas canvas(&M5.Display);

void neonRing(int cx, int cy, int radius, uint16_t color) {
  if (radius < 2) return;
  canvas.drawCircle(cx, cy, radius, color);
  canvas.drawCircle(cx, cy, radius + 1, scale565(color, 0.45f));
  canvas.drawCircle(cx, cy, radius + 2, scale565(color, 0.18f));
}

}  // namespace

void Splash::begin() {
  _w = M5.Display.width();
  _h = M5.Display.height();
  // A missing Core S3 card is ignored. This splash does not mount SD.
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  _ready = canvas.createSprite(_w, _h);
  if (!_ready) {
    M5.Display.fillScreen(kBg);
    M5.Display.setFont(&fonts::FreeSansBold12pt7b);
    M5.Display.setTextColor(kFg, kBg);
    M5.Display.setTextDatum(middle_center);
    M5.Display.drawString("Tiny Arcane", _w / 2, _h / 2);
    logLine("splash: sprite alloc failed");
    _held = true;
    return;
  }
  canvas.setFont(&fonts::FreeSansBold18pt7b);
  if (canvas.textWidth("Tiny Arcane") + 12 > _w - 24) {
    canvas.setFont(&fonts::FreeSansBold12pt7b);
  }
  canvas.setTextDatum(top_left);
  _t0 = millis();
  logf("splash: %dx%d psram=%u\n", _w, _h, (unsigned)ESP.getPsramSize());
}

bool Splash::runStep(int step) {
  switch (step) {
    case 0:
      if (M5.Display.getBrightness() == 0) M5.Display.setBrightness(200);
      return M5.Display.width() > 0 && M5.Display.height() > 0;
    case 1:
      return psramFound() && ESP.getPsramSize() >= (4u * 1024u * 1024u) &&
             canvas.getBuffer() != nullptr && esp_ptr_external_ram(canvas.getBuffer());
    case 2:
      return M5.Touch.isEnabled();
    case 3:
      M5.Speaker.setVolume(0);
      return M5.Speaker.isEnabled();
    default:
      return false;
  }
}

void Splash::advance(uint32_t elapsed) {
  while (_stepsDone < 4 && elapsed >= kStepAt[_stepsDone]) {
    const bool ok = runStep(_stepsDone);
    logf("splash step %d %s\n", _stepsDone, ok ? "ok" : "fail");
    _stepsDone++;
  }
}

void Splash::drawTracked(const char* text, int cx, int cy, uint16_t color) {
  constexpr int kGap = 1;
  int total = 0;
  for (const char* p = text; *p; ++p) {
    char buf[2] = {*p, 0};
    total += canvas.textWidth(buf);
    if (p[1]) total += kGap;
  }
  int x = cx - total / 2;
  const int y = cy - canvas.fontHeight() / 2;
  canvas.setTextColor(color);
  for (const char* p = text; *p; ++p) {
    char buf[2] = {*p, 0};
    canvas.drawString(buf, x, y);
    x += canvas.textWidth(buf) + kGap;
  }
}

void Splash::draw(uint32_t elapsed) {
  const VoiceBootInfo boot = voiceBoot();
  if (static_cast<uint8_t>(boot.step) != _bootSeen) {
    _bootSeen = static_cast<uint8_t>(boot.step);
    _bootAt = millis();
  }
  int voiceDone = static_cast<int>(boot.step);
  if (voiceDone > 6) voiceDone = 6;
  if (boot.settled) voiceDone = 7;
  float creep = 0.f;
  if (!boot.settled) {
    creep = (millis() - _bootAt) / 25000.f;
    if (creep > 0.8f) creep = 0.8f;
  }
  float bar = (_stepsDone + voiceDone + creep) / 11.f;
  if (bar > 1.f) bar = 1.f;
  if (boot.settled && boot.ok) bar = 1.f;

  const uint32_t t = elapsed > kIntroMs ? kIntroMs : elapsed;
  const float scale = 0.86f + 0.14f * easeOutCubic(t / 700.f);
  const float nameT = easeOutCubic((t - 380.f) / 670.f);
  const float pulse = boot.settled ? 0.4f : (0.5f + 0.5f * sinf(elapsed * 0.0075f));

  const int cx = _w / 2;
  const int cy = (int)(_h * 0.36f);
  const float halfH = kAkitaH * 0.5f;
  const int nameY = cy + (int)(halfH * scale) + 34;
  const int pct = (int)(bar * 100.f + 0.5f);
  char pctText[8];
  snprintf(pctText, sizeof(pctText), "%d%%", pct);
  const int barX = 12;
  const int barW = _w - 78;
  const int barY = _h - 20;
  const int barH = 4;

  canvas.fillScreen(kBg);
  neonRing(cx, cy, (int)((halfH + 6.f) * scale + pulse * 3.f), kFg);
  neonRing(cx, cy, (int)((halfH + 16.f) * scale + (1.f - pulse) * 3.f), kGrey);

  // The mark is native RGB565. With swap off, this blit reads those words
  // backwards, which turns grey into the green/magenta mess on the panel.
  canvas.setSwapBytes(true);
  canvas.pushImageRotateZoomWithAA(
      (float)cx, (float)cy, kAkitaW * 0.5f, kAkitaH * 0.5f, 0.f, scale, scale, kAkitaW, kAkitaH,
      kAkitaMark, kAkitaKey);
  canvas.setSwapBytes(false);

  if (nameT > 0.02f) {
    drawTracked("Tiny Arcane", cx, nameY, lerp565(kBg, kFg, nameT));
  }
  if (boot.settled) {
    canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.setTextColor(kGrey);
    canvas.setTextDatum(middle_center);
    canvas.drawString(boot.ok ? "Tap" : "Voice failed", cx, barY - 16);
    canvas.setTextDatum(top_left);
    canvas.setFont(&fonts::FreeSansBold12pt7b);
  }

  canvas.fillRoundRect(barX, barY, barW, barH, 2, kTrack);
  const int fillW = (int)(barW * bar);
  if (fillW > 0) {
    canvas.fillRoundRect(barX, barY, fillW, barH, 2, kFg);
  }
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextColor(boot.settled && boot.ok ? kFg : kGrey);
  canvas.setTextDatum(middle_right);
  canvas.drawString(pctText, _w - 8, barY + barH / 2);
  canvas.setTextDatum(top_left);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
}

void Splash::release() {
  if (_ready) canvas.deleteSprite();
  _ready = false;
}

void Splash::tick() {
  if (_held) {
    delay(40);
    return;
  }
  if (!_ready) {
    delay(40);
    return;
  }

  const uint32_t now = millis();
  const uint32_t elapsed = now - _t0;
  advance(elapsed);
  const uint32_t frameStart = millis();
  draw(elapsed);
  canvas.pushSprite(0, 0);

  const VoiceBootInfo boot = voiceBoot();
  if (boot.settled && _stepsDone >= 4) {
    // The frame just pushed can still be the one from before setup finished.
    draw(elapsed);
    canvas.pushSprite(0, 0);
    _held = true;
    logLine(boot.ok ? "splash hold" : "splash voice failed");
    return;
  }

  const uint32_t spent = millis() - frameStart;
  if (spent < kFrameMs) delay(kFrameMs - spent);
}

#include "shell.h"

#include <M5Unified.h>

#include <cmath>
#include <cstdio>

#include "chrome.h"
#include "log.h"
#include "settings.h"
#include "theme.h"
#include "voice.h"
#include "wifi_ui.h"

namespace {

enum class Place : uint8_t { Rings, Apps, Settings, Wifi };
enum class Axis : uint8_t { None, Horizontal, Vertical };

constexpr int kChrome = 30;
constexpr int kRail = 58;
constexpr int kBack = 36;
constexpr int kDock = 44;
constexpr int kIcon = 56;
constexpr int kRow = 42;
constexpr int kTabs = 4;
constexpr int kAppCols = 3;
constexpr int kAppRows = 2;
constexpr int kGearRadius = 22;

M5Canvas canvas(&M5.Display);
Stage stage;
Place place = Place::Rings;
bool ready = false;
int width = 320;
int height = 240;
CenterPhase heldPhase = CenterPhase::Rest;

float page = 0.f;
float pageTarget = 0.f;
float tabPos = 0.f;
float tabTarget = 0.f;
float railScroll = 0.f;
float railTarget = 0.f;
float detailScroll[kTabs] = {};
float detailTarget[kTabs] = {};
float panelX = 0.f;
float panelTarget = 0.f;

bool tracking = false;
bool gestureUsed = false;
bool stopArm = false;
Axis axis = Axis::None;
int originX = 0;
int originY = 0;
float grabPage = 0.f;
float grabTab = 0.f;
float grabRail = 0.f;
float grabDetail = 0.f;
int lastX = 0;
int lastY = 0;
uint32_t stillMs = 0;

float clampf(float value, float low, float high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

float approach(float value, float target) {
  const float next = value + (target - value) * 0.38f;
  if (fabsf(next - target) < 0.004f) return target;
  return next;
}

int detailW() { return width - kRail; }
int loadReserve();
int detailH() { return height - kChrome; }
int railView() { return height - kChrome - kBack; }

int rowCount(int index) {
  if (index == 0) return 3;
  if (index == 1) return 7;
  if (index == 2) return 2;
  return 5;
}

SpeechVoice voiceRow(int row) {
  if (row == 1) return SpeechVoice::British;
  if (row == 2) return SpeechVoice::Neutral;
  if (row == 3) return SpeechVoice::Australian;
  return SpeechVoice::American;
}

int pillRight() { return detailW() - 18; }

int stepHit(int localX) {
  const int right = pillRight();
  if (localX >= right - 36 && localX < right) return 1;
  if (localX >= right - 88 && localX < right - 52) return -1;
  return 0;
}

bool valueHit(int localX) {
  const int right = pillRight();
  return localX >= right - 86 && localX < right;
}

float scrollMax(int pixels, int view) {
  const int extra = pixels - view;
  return extra > 0 ? (float)extra : 0.f;
}

float railMax() { return scrollMax(kTabs * kIcon, railView()); }
float detailMax(int index) {
  return scrollMax(rowCount(index) * kRow + 16 + loadReserve(), detailH());
}

void settleScrolls() {
  railTarget = clampf(railTarget, 0.f, railMax());
  for (int i = 0; i < kTabs; ++i) detailTarget[i] = clampf(detailTarget[i], 0.f, detailMax(i));
}

void drawGlyph(int index, int cx, int cy, uint16_t color) {
  if (index == 0) {
    canvas.fillCircle(cx, cy, 5, color);
    canvas.drawCircle(cx, cy, 9, color);
  } else if (index == 1) {
    canvas.fillRoundRect(cx - 8, cy + 2, 4, 8, 1, color);
    canvas.fillRoundRect(cx - 2, cy - 6, 4, 16, 1, color);
    canvas.fillRoundRect(cx + 4, cy - 2, 4, 12, 1, color);
  } else if (index == 2) {
    canvas.drawRoundRect(cx - 8, cy - 8, 16, 16, 4, color);
    canvas.fillCircle(cx, cy, 3, color);
  } else {
    canvas.drawRoundRect(cx - 9, cy - 6, 12, 12, 2, color);
    canvas.drawRoundRect(cx - 3, cy - 2, 12, 12, 2, color);
  }
}

struct AppSpot {
  int left;
  int top;
  int w;
  int h;
  int cx;
  int cy;
  int labelY;
};

// Six places: three across, two down. Settings is the first.
AppSpot appSpot(int index) {
  const int cellW = width / kAppCols;
  const int cellH = (height - kChrome - kDock) / kAppRows;
  const int col = index % kAppCols;
  const int row = index / kAppCols;
  AppSpot spot;
  spot.left = col * cellW;
  spot.top = kChrome + row * cellH;
  spot.w = cellW;
  spot.h = cellH;
  spot.cx = spot.left + cellW / 2;
  constexpr int label = 16;
  constexpr int gap = 10;
  const int block = kGearRadius * 2 + gap + label;
  const int blockTop = spot.top + (cellH - block) / 2;
  spot.cy = blockTop + kGearRadius;
  spot.labelY = spot.cy + kGearRadius + gap + label / 2;
  return spot;
}

void drawGear(int cx, int cy, int radius, uint16_t color) {
  constexpr int teeth = 8;
  constexpr float pi = 3.1415926f;
  const float inner = radius * 0.58f;
  const float body = radius * 0.66f;
  const float spread = pi / teeth * 0.70f;
  for (int i = 0; i < teeth; ++i) {
    const float a = (i * 2.f * pi) / teeth - pi / 2.f;
    const float l = a - spread;
    const float r = a + spread;
    const int x1 = cx + (int)lroundf(cosf(l) * inner);
    const int y1 = cy + (int)lroundf(sinf(l) * inner);
    const int x2 = cx + (int)lroundf(cosf(r) * inner);
    const int y2 = cy + (int)lroundf(sinf(r) * inner);
    const int x3 = cx + (int)lroundf(cosf(a - spread * 0.42f) * radius);
    const int y3 = cy + (int)lroundf(sinf(a - spread * 0.42f) * radius);
    const int x4 = cx + (int)lroundf(cosf(a + spread * 0.42f) * radius);
    const int y4 = cy + (int)lroundf(sinf(a + spread * 0.42f) * radius);
    canvas.fillTriangle(x1, y1, x3, y3, x4, y4, color);
    canvas.fillTriangle(x1, y1, x2, y2, x4, y4, color);
  }
  canvas.fillCircle(cx, cy, (int)body, color);
  canvas.fillCircle(cx, cy, radius / 4, uiBg());
}

void drawWifiMark(int cx, int cy, uint16_t color) {
  canvas.fillCircle(cx, cy + 8, 3, color);
  canvas.drawArc(cx, cy + 8, 8, 11, 225, 315, color);
  canvas.drawArc(cx, cy + 8, 13, 16, 225, 315, color);
  canvas.drawArc(cx, cy + 8, 18, 21, 225, 315, color);
}

void drawApps() {
  canvas.fillScreen(uiBg());
  chromeDraw(canvas, heldPhase, width);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(uiFg(), uiBg());
  const char* names[] = {"Settings", "Wi-Fi"};
  for (int i = 0; i < 2; ++i) {
    const AppSpot spot = appSpot(i);
    if (i == 0) drawGear(spot.cx, spot.cy, kGearRadius, uiFg());
    else drawWifiMark(spot.cx, spot.cy, uiFg());
    canvas.drawString(names[i], spot.cx, spot.labelY);
  }
  const int bw = 96;
  const int bh = 32;
  const int bx = (width - bw) / 2;
  const int by = height - kDock + (kDock - bh) / 2;
  canvas.fillRoundRect(bx, by, bw, bh, 10, uiElevated());
  canvas.drawRoundRect(bx, by, bw, bh, 10, uiAccent());
  canvas.setTextColor(uiAccent(), uiElevated());
  canvas.drawString("Home", width / 2, by + bh / 2);
}

bool homeContains(int x, int y) {
  const int bw = 96;
  const int bh = 32;
  const int bx = (width - bw) / 2;
  const int by = height - kDock + (kDock - bh) / 2;
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

bool iconContains(const AppSpot& spot, int x, int y) {
  if (x < spot.cx - 46 || x >= spot.cx + 46) return false;
  return y >= spot.cy - kGearRadius - 4 && y < spot.labelY + 12;
}

void drawPhoneCard();

void presentHome() {
  const int ox = (int)(-page * (float)width);
  if (ox > -width) {
    stage.render();
    stage.present(ox, 0);
  }
  if (ox < 0) {
    drawApps();
    canvas.pushSprite(ox + width, 0);
  }
  if (page < 0.2f && voicePhoneTurn().active) drawPhoneCard();
}

void drawPhoneCard() {
  const PhoneTurn turn = voicePhoneTurn();
  if (!turn.active) return;
  const int x = 12;
  const int y = 148;
  const int w = width - 24;
  const int h = 78;
  M5.Display.fillRoundRect(x, y, w, h, 12, uiElevated());
  M5.Display.drawRoundRect(x, y, w, h, 12, uiLine());
  M5.Display.setFont(&fonts::FreeSansBold9pt7b);
  M5.Display.setTextDatum(top_left);
  M5.Display.setTextColor(uiGrey(), uiElevated());
  const char* title = "Phone";
  if (turn.phase[0] == 't') title = "Thinking";
  else if (turn.phase[0] == 's') title = "Speaking";
  else if (turn.phase[0] == 'w') title = "Waiting";
  M5.Display.drawString(title, x + 12, y + 8);
  M5.Display.setClipRect(x + 12, y + 28, w - 24, 44);
  M5.Display.setTextColor(uiFg(), uiElevated());
  const char* line = turn.answer[0] ? turn.answer : turn.user;
  M5.Display.drawString(line, x + 12, y + 30);
  M5.Display.clearClipRect();
}

void drawDetail(int index, int x0, int scroll) {
  const char* name = "";
  const char* value = "";
  bool accent = false;
  bool stepper = false;
  const int rows = rowCount(index);
  const int cardX = x0 + 8;
  const int cardW = detailW() - 16;
  const int cardY = kChrome + 8 - scroll;
  canvas.fillRoundRect(cardX, cardY, cardW, rows * kRow, 14, uiElevated());
  canvas.drawRoundRect(cardX, cardY, cardW, rows * kRow, 14, uiLine());

  for (int row = 0; row < rows; ++row) {
    const int y = cardY + row * kRow + kRow / 2;
    accent = false;
    stepper = false;
    if (index == 0) {
      if (row == 0) {
        name = "Brightness";
        static char bright[8];
        snprintf(bright, sizeof(bright), "%d", settingsBrightness());
        value = bright;
        accent = true;
        stepper = true;
      } else if (row == 1) {
        name = "Appearance";
        value = uiLight() ? "Light" : "Dark";
        accent = true;
      } else {
        name = "Center";
        value = settingsRings() ? "Rings" : "Akita";
        accent = true;
      }
    } else if (index == 1) {
      const SpeechVoice chosen = settingsVoice();
      if (row == 4) {
        name = "Volume";
        static char volume[8];
        snprintf(volume, sizeof(volume), "%d", settingsVolume());
        value = volume;
        accent = true;
        stepper = true;
      } else if (row == 5) {
        name = "Listen";
        static char listen[8];
        snprintf(listen, sizeof(listen), "%d s", settingsListenSeconds());
        value = listen;
        accent = true;
        stepper = true;
      } else if (row == 6) {
        name = "Test";
        value = "Play";
        accent = true;
      } else {
        const SpeechVoice voice = voiceRow(row);
        name = settingsVoiceName(voice);
        value = chosen == voice ? "On" : settingsVoiceKind(voice);
        accent = chosen == voice;
      }
    } else if (index == 2) {
      if (row == 0) {
        name = "Speed";
        static char cpu[8];
        snprintf(cpu, sizeof(cpu), "%d", settingsCpuMhz());
        value = cpu;
        accent = true;
      } else {
        name = "Stealth";
        value = settingsStealth() ? "On" : "Off";
        accent = settingsStealth();
      }
    } else if (row < 2) {
      const SpeechModel chosen = settingsModel();
      name = settingsModelName(static_cast<SpeechModel>(row));
      value = chosen == static_cast<SpeechModel>(row) ? "On" : "";
      accent = chosen == static_cast<SpeechModel>(row);
    } else {
      const SpeechHear chosen = settingsHear();
      const SpeechHear hear = static_cast<SpeechHear>(row - 2);
      name = settingsHearName(hear);
      value = chosen == hear ? "On" : "";
      accent = chosen == hear;
    }

    if (row > 0) {
      canvas.drawFastHLine(cardX + 12, cardY + row * kRow, cardW - 24, uiLine());
    }
    canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.setTextDatum(middle_left);
    canvas.setTextColor(uiFg(), uiElevated());
    canvas.drawString(name, cardX + 12, y);
    canvas.setTextColor(accent ? uiAccent() : uiGrey(), uiElevated());
    const int right = cardX + cardW - 10;
    const int pillH = 28;
    const int py = y - pillH / 2;
    canvas.setTextDatum(middle_center);
    if (stepper) {
      canvas.fillRoundRect(right - 88, py, 36, pillH, 8, uiTrack());
      canvas.drawRoundRect(right - 88, py, 36, pillH, 8, uiLine());
      canvas.setTextColor(uiFg(), uiTrack());
      canvas.drawString("-", right - 70, y);
      canvas.setTextColor(uiFg(), uiElevated());
      canvas.drawString(value, right - 44, y);
      canvas.fillRoundRect(right - 36, py, 36, pillH, 8, uiAccent());
      canvas.setTextColor(uiOnAccent(), uiAccent());
      canvas.drawString("+", right - 18, y);
    } else {
      if (!value[0]) value = "Use";
      const int pw = 86;
      const uint16_t fill = accent ? uiAccent() : uiTrack();
      const uint16_t ink = accent ? uiOnAccent() : uiFg();
      canvas.fillRoundRect(right - pw, py, pw, pillH, 8, fill);
      canvas.drawRoundRect(right - pw, py, pw, pillH, 8, accent ? uiAccent() : uiLine());
      canvas.setTextColor(ink, fill);
      canvas.drawString(value, right - pw / 2, y);
    }
  }
}

int loadReserve() {
  const VoiceLoadInfo load = voiceLoad();
  if (load.kind != VoiceLoad::None || load.ready) return 40;
  return 0;
}

void drawLoadBar() {
  const VoiceLoadInfo load = voiceLoad();
  if (load.kind == VoiceLoad::None && !load.ready) return;
  const char* label = "Ready";
  float portion = 1.f;
  if (!load.ready) {
    uint32_t expect = 16000;
    if (load.kind == VoiceLoad::Model) {
      label = settingsModelName(settingsModel());
      expect = 20000;
    } else if (load.kind == VoiceLoad::Hear) {
      label = settingsHearName(settingsHear());
      expect = 15000;
    } else {
      label = settingsVoiceName(settingsVoice());
    }
    portion = (millis() - load.sinceMs) / (float)expect;
    if (portion < 0.05f) portion = 0.05f;
    if (portion > 0.92f) portion = 0.92f;
  }
  const int x = kRail + 12;
  const int w = detailW() - 24;
  const int y = height - 28;
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(top_left);
  canvas.setTextColor(uiFg(), uiBg());
  canvas.drawString(load.ready ? "Ready" : label, x, y - 16);
  canvas.fillRoundRect(x, y, w, 8, 3, uiLine());
  canvas.fillRoundRect(x, y, (int)(w * portion), 8, 3, uiAccent());
}

void drawRail() {
  canvas.setClipRect(0, kChrome, kRail, railView());
  canvas.fillRect(0, kChrome, kRail, railView(), uiBg());
  const int selected = (int)(tabPos + 0.5f);
  for (int i = 0; i < kTabs; ++i) {
    const int y = kChrome + i * kIcon - (int)railScroll;
    if (y > height || y + kIcon < kChrome) continue;
    const int cx = kRail / 2;
    const int cy = y + kIcon / 2;
    const bool on = i == selected;
    if (on) canvas.fillRoundRect(8, cy - 18, kRail - 16, 36, 12, uiAccent());
    drawGlyph(i, cx, cy, on ? uiOnAccent() : uiAccent());
  }
  canvas.clearClipRect();
  canvas.fillRect(0, height - kBack, kRail, kBack, uiBg());
  canvas.fillRoundRect(8, height - kBack + 4, kRail - 16, kBack - 8, 8, uiElevated());
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(uiAccent(), uiElevated());
  canvas.drawString("Back", kRail / 2, height - kBack / 2);
  canvas.drawFastVLine(kRail - 1, kChrome, height - kChrome, uiLine());
}

void drawSettings() {
  canvas.fillScreen(uiBg());
  chromeDraw(canvas, heldPhase, width);
  drawRail();
  const int reserve = loadReserve();
  canvas.setClipRect(kRail, kChrome, detailW(), detailH() - reserve);
  const int base = (int)floorf(tabPos);
  for (int i = base; i <= base + 1; ++i) {
    if (i < 0 || i >= kTabs) continue;
    const int x0 = kRail + (int)((i - tabPos) * detailW());
    drawDetail(i, x0, (int)detailScroll[i]);
  }
  canvas.clearClipRect();
  drawLoadBar();
}

// Home and settings are each a full-screen sprite. Painting the home page
// across the whole panel, then the settings page on top, flashes the home
// page through the settings area on every tick of the slide. Each sprite is
// clipped to the pixels it actually owns.
void presentSettings() {
  int slide = (int)panelX;
  if (slide < 0) slide = 0;
  else if (slide > width) slide = width;

  const bool split = slide > 0 && slide < width;
  if (slide > 0) {
    if (split) M5.Display.setClipRect(0, 0, slide, height);
    presentHome();
    if (split) M5.Display.clearClipRect();
  }
  if (slide < width) {
    if (split) M5.Display.setClipRect(slide, 0, width - slide, height);
    drawSettings();
    canvas.pushSprite(slide, 0);
    if (split) M5.Display.clearClipRect();
  }
}

void presentWifi() {
  int slide = (int)panelX;
  if (slide < 0) slide = 0;
  else if (slide > width) slide = width;

  const bool split = slide > 0 && slide < width;
  if (slide > 0) {
    if (split) M5.Display.setClipRect(0, 0, slide, height);
    presentHome();
    if (split) M5.Display.clearClipRect();
  }
  if (slide < width) {
    if (split) M5.Display.setClipRect(slide, 0, width - slide, height);
    wifiUiDraw(canvas, heldPhase, width, height);
    canvas.pushSprite(slide, 0);
    if (split) M5.Display.clearClipRect();
  }
}

void activateRow(int index, int row, int localX) {
  const bool stepper = (index == 0 && row == 0) || (index == 1 && (row == 4 || row == 5));
  if (stepper) {
    if (!stepHit(localX)) return;
  } else if (!valueHit(localX)) return;
  const int step = stepHit(localX);
  if (index == 0) {
    if (row == 0 && step) settingsSetBrightness(settingsBrightness() + (step > 0 ? 20 : -20));
    else if (row == 1) settingsSetTheme(uiLight() ? Theme::Dark : Theme::Light);
    else if (row == 2) settingsSetRings(!settingsRings());
  } else if (index == 1) {
    if (row == 4 && step) settingsSetVolume(settingsVolume() + (step > 0 ? 10 : -10));
    else if (row == 5 && step) settingsSetListenSeconds(settingsListenSeconds() + step);
    else if (row == 6) voicePreview();
    else if (row >= 0 && row <= 3) settingsSetVoice(voiceRow(row));
  } else if (index == 2) {
    if (row == 0) settingsSetCpuMhz(settingsCpuMhz() >= 200 ? 160 : 240);
    else if (row == 1) settingsSetStealth(!settingsStealth());
  } else if (row == 0) {
    settingsSetModel(SpeechModel::Qwen3);
  } else if (row == 1) {
    settingsSetModel(SpeechModel::Qwen25);
  } else if (row == 2) {
    settingsSetHear(SpeechHear::Small);
  } else if (row == 3) {
    settingsSetHear(SpeechHear::Base);
  } else if (row == 4) {
    settingsSetHear(SpeechHear::Tiny);
  }
}

bool pressedStop(int x, int y) {
  if (heldPhase == CenterPhase::Rest) return false;
  if (place == Place::Settings || place == Place::Wifi) {
    return chromeStopContains(x, y, heldPhase, (int)panelX);
  }
  const int ox = (int)(-page * (float)width);
  if (chromeStopContains(x, y, heldPhase, ox)) return true;
  return chromeStopContains(x, y, heldPhase, ox + width);
}

void tapAt(int x, int y) {
  if (place == Place::Settings) {
    if (x < kRail && y >= height - kBack) {
      panelTarget = (float)width;
      logLine("shell: apps");
      return;
    }
    if (x < kRail && y >= kChrome && y < height - kBack) {
      const int index = (int)((y - kChrome + railScroll) / kIcon);
      if (index >= 0 && index < kTabs) tabTarget = (float)index;
      return;
    }
    if (x >= kRail && y >= kChrome) {
      const int index = (int)(tabPos + 0.5f);
      if (index < 0 || index >= kTabs) return;
      const int localY = y - kChrome + (int)detailScroll[index];
      const int row = (localY - 8) / kRow;
      if (row < 0 || row >= rowCount(index)) return;
      const int mid = 8 + row * kRow + kRow / 2;
      if (localY < mid - 16 || localY >= mid + 16) return;
      activateRow(index, row, x - kRail);
    }
    return;
  }
  if (place == Place::Wifi) {
    if (wifiUiBackContains(x, y)) {
      panelTarget = (float)width;
      logLine("shell: apps");
      return;
    }
    wifiUiTap(x, y, width, height);
    return;
  }
  if (page < 0.5f) return;
  if (homeContains(x, y)) {
    pageTarget = 0.f;
    logLine("shell: home");
    return;
  }
  for (int i = 0; i < 2; ++i) {
    const AppSpot spot = appSpot(i);
    if (!iconContains(spot, x, y)) continue;
    place = i == 0 ? Place::Settings : Place::Wifi;
    panelX = (float)width;
    panelTarget = 0.f;
    if (i == 0) tabPos = tabTarget;
    logLine(i == 0 ? "shell: settings" : "shell: wifi");
    return;
  }
}

void onPress(int x, int y) {
  if (pressedStop(x, y)) {
    stopArm = true;
    tracking = false;
    return;
  }
  stopArm = false;
  gestureUsed = false;
  tracking = true;
  axis = Axis::None;
  originX = x;
  originY = y;
  grabPage = page;
  grabTab = tabPos;
  grabRail = railScroll;
  grabDetail = detailScroll[(int)clampf(floorf(tabPos + 0.5f), 0.f, (float)(kTabs - 1))];
  if (place == Place::Wifi) wifiUiPress(y);
}

void onMove(int x, int y) {
  const int dx = x - originX;
  const int dy = y - originY;
  if (axis == Axis::None && (abs(dx) > 6 || abs(dy) > 6)) {
    axis = abs(dx) > abs(dy) ? Axis::Horizontal : Axis::Vertical;
  }
  if (axis == Axis::None) return;
  if (place == Place::Wifi) {
    if (axis == Axis::Vertical) wifiUiDrag(y);
    return;
  }
  if (place != Place::Settings) {
    if (axis == Axis::Horizontal) page = clampf(grabPage - dx / (float)width, 0.f, 1.f);
    return;
  }
  if (axis == Axis::Horizontal) {
    tabPos = clampf(grabTab - dx / (float)detailW(), 0.f, (float)(kTabs - 1));
    return;
  }
  if (originX < kRail) {
    railScroll = clampf(grabRail - dy, 0.f, railMax());
    railTarget = railScroll;
  } else {
    const int index = (int)clampf(floorf(grabTab + 0.5f), 0.f, (float)(kTabs - 1));
    detailScroll[index] = clampf(grabDetail - dy, 0.f, detailMax(index));
    detailTarget[index] = detailScroll[index];
  }
}

void onRelease(int x, int y) {
  const int dx = x - originX;
  const int dy = y - originY;
  tracking = false;
  // A stuck report and the real finger-up can both end the same gesture.
  if (gestureUsed) return;
  gestureUsed = true;
  // A drag scrolls. It does not also press the control under the finger.
  if (axis == Axis::None && abs(dx) < 8 && abs(dy) < 8) {
    tapAt(x, y);
    return;
  }
  if (place == Place::Wifi && axis == Axis::Horizontal && !wifiUiLocksSwipe()) {
    if (dx >= 28) panelTarget = (float)width;
    return;
  }
  if (place != Place::Settings && axis == Axis::Horizontal) {
    if (dx <= -28) pageTarget = 1.f;
    else if (dx >= 28) pageTarget = 0.f;
    else pageTarget = page >= 0.5f ? 1.f : 0.f;
    return;
  }
  if (place == Place::Settings && axis == Axis::Horizontal) {
    if (dx <= -28) tabTarget = clampf(floorf(grabTab) + 1.f, 0.f, (float)(kTabs - 1));
    else if (dx >= 28) tabTarget = clampf(ceilf(grabTab) - 1.f, 0.f, (float)(kTabs - 1));
    else tabTarget = clampf(floorf(tabPos + 0.5f), 0.f, (float)(kTabs - 1));
  }
}

void animate() {
  if (!tracking || axis != Axis::Horizontal) {
    page = approach(page, pageTarget);
    tabPos = approach(tabPos, tabTarget);
  }
  if (!tracking || axis != Axis::Vertical) {
    railScroll = approach(railScroll, railTarget);
    for (int i = 0; i < kTabs; ++i) detailScroll[i] = approach(detailScroll[i], detailTarget[i]);
  }
  panelX = approach(panelX, panelTarget);
  if ((place == Place::Settings || place == Place::Wifi) && panelTarget >= width && panelX >= width - 0.5f) {
    place = Place::Apps;
    panelX = 0.f;
    panelTarget = 0.f;
  }
  if (page < 0.02f && pageTarget == 0.f && place == Place::Rings) {
    // stay
  } else if (page > 0.98f && pageTarget == 1.f && place != Place::Settings && place != Place::Wifi) {
    place = Place::Apps;
  } else if (page < 0.02f && pageTarget == 0.f && place == Place::Apps) {
    place = Place::Rings;
  }
}

bool homeMoving() {
  return fabsf(page - pageTarget) > 0.004f ||
         (tracking && place != Place::Settings && place != Place::Wifi);
}

}  // namespace

void shellBegin() {
  width = M5.Display.width();
  height = M5.Display.height();
  stage.begin();
  wifiUiBegin();
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  ready = canvas.createSprite(width, height);
  if (!ready) logLine("shell: sprite alloc failed");
  place = Place::Rings;
  settleScrolls();
}

void shellTick(CenterPhase phase) {
  heldPhase = phase;
  stage.setPhase(phase);
  const auto touch = M5.Touch.getDetail();
  const bool down = touch.isPressed();
  const bool pressed = touch.wasPressed();
  const bool released = touch.wasReleased();
  // A press and a release can land in one sample while a frame is drawing.
  // Handle both, or the gesture stays open and later taps do nothing.
  if (pressed) {
    lastX = touch.x;
    lastY = touch.y;
    stillMs = millis();
    onPress(touch.x, touch.y);
  }
  if (released) {
    if (stopArm) {
      stopArm = false;
      voiceStop();
      logLine("shell: stop");
    } else if (tracking) {
      onRelease(touch.x, touch.y);
    }
  } else if (tracking && down) {
    if (touch.x != lastX || touch.y != lastY) {
      lastX = touch.x;
      lastY = touch.y;
      stillMs = millis();
    }
    onMove(touch.x, touch.y);
    // A finger that rests is not a tap. End the gesture so the next one can start.
    if (static_cast<int32_t>(millis() - stillMs) > 600) {
      tracking = false;
      gestureUsed = true;
    }
  } else if (tracking && !pressed) {
    onRelease(lastX, lastY);
  }
  settleScrolls();
  animate();
  wifiUiSetOpen(place == Place::Wifi);
  wifiUiService();

  const uint32_t start = millis();
  const bool settingsVisible = place == Place::Settings;
  const bool wifiVisible = place == Place::Wifi;
  if (!settingsVisible && !wifiVisible && !homeMoving() && pageTarget == 0.f) {
    stage.tick();
    if (voicePhoneTurn().active) drawPhoneCard();
    return;
  }

  if (!ready) {
    delay(40);
    return;
  }
  if (settingsVisible) presentSettings();
  else if (wifiVisible) presentWifi();
  else presentHome();
  const uint32_t spent = millis() - start;
  if (spent < 33) delay(33 - spent);
}

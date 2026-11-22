#include "chrome.h"

#include <cstdio>

#include "theme.h"

namespace {

int battery = -1;
bool charging = false;
uint32_t readAt = 0;
int statusWidth = 0;

constexpr int kStrip = 30;

const char* statusText(CenterPhase phase) {
  if (phase == CenterPhase::Listen) return "Listening...";
  if (phase == CenterPhase::Think) return "Thinking...";
  if (phase == CenterPhase::Speak) return "Speaking...";
  return "";
}

}  // namespace

void chromeDraw(M5Canvas& canvas, CenterPhase phase, int width) {
  const uint32_t now = millis();
  if (now - readAt > 2000) {
    battery = (int)M5.Power.getBatteryLevel();
    charging = M5.Power.isCharging();
    readAt = now;
  }

  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(uiFg(), uiBg());
  const char* status = statusText(phase);
  if (status[0] == '\0') {
    statusWidth = 0;
  } else {
    canvas.drawString(status, 8, 16);
    statusWidth = canvas.textWidth(status);
    const int mark = 8 + statusWidth + 8;
    canvas.fillRoundRect(mark, 10, 12, 12, 2, uiFg());
  }

  char label[16];
  if (battery < 0) {
    snprintf(label, sizeof(label), "--");
  } else if (charging) {
    snprintf(label, sizeof(label), "%d%% +", battery);
  } else {
    snprintf(label, sizeof(label), "%d%%", battery);
  }
  canvas.setTextColor(uiGrey(), uiBg());
  canvas.setTextDatum(middle_right);
  canvas.drawString(label, width - 8, 15);
  canvas.setTextDatum(middle_center);
}

bool chromeStopContains(int x, int y, CenterPhase phase, int originX) {
  if (phase == CenterPhase::Rest || statusWidth <= 0) return false;
  if (y < 0 || y >= kStrip) return false;
  const int left = originX + 8 + statusWidth;
  return x >= left && x < left + 28;
}

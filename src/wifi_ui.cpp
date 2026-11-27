#include "wifi_ui.h"

#include <esp_camera.h>
#include <qrcode.h>

#include "quirc.h"

#include <cstdio>
#include <cstring>

#include "chrome.h"
#include "link.h"
#include "log.h"
#include "settings.h"
#include "theme.h"

namespace {

constexpr int kChrome = 30;
constexpr int kBar = 36;
constexpr int kRow = 52;
constexpr int kBackX = 8;
constexpr int kBackY = kChrome + 5;
constexpr int kBackW = 72;
constexpr int kBackH = 26;
constexpr int kScanMs = 20000;

enum class Kind : uint8_t {
  Code,
  Net,
  Scan,
  Ap,
  Name,
  Pass,
  Hidden,
  Max,
  ForgetHouse,
  Phone,
  Head,
  House,
  Pair
};

struct Item {
  int y;
  int h;
  Kind kind;
  uint8_t index;
};

struct Btn {
  int x;
  int y;
  int w;
  int h;
};

Btn controlButton(const Item& item, int width) {
  Btn button{0, 0, 0, 0};
  if (item.kind == Kind::Head) return button;
  if (item.kind == Kind::Code) {
    button.x = 14;
    button.y = item.y + 42;
    button.w = 108;
    button.h = 28;
    return button;
  }
  if (item.kind == Kind::Scan || item.kind == Kind::ForgetHouse) {
    button.x = 12;
    button.y = item.y + 6;
    button.w = width - 24;
    button.h = item.h - 12;
    return button;
  }
  button.w = 84;
  button.h = 30;
  button.x = width - 12 - button.w;
  button.y = item.y + (item.h - button.h) / 2;
  return button;
}

enum class Edit : uint8_t { None, ApName, ApPass, StaPass };
enum class Keys : uint8_t { Letters, Digits };

Item items[40];
int itemCount = 0;
int contentH = 0;
float scroll = 0.f;
int grabScroll = 0;
int pressY = 0;

Edit edit = Edit::None;
Keys keys = Keys::Letters;
bool shift = false;
char editing[65] = "";
char pendingSsid[33] = "";
char note[48] = "";
uint32_t noteUntil = 0;

bool cameraOn = false;
uint32_t cameraUntil = 0;
struct quirc* finder = nullptr;
int finderW = 0;
int finderH = 0;

int contentTop() { return kChrome + kBar; }

void addItem(Kind kind, uint8_t index, int h) {
  if (itemCount >= 40) return;
  items[itemCount].y = contentH;
  items[itemCount].h = h;
  items[itemCount].kind = kind;
  items[itemCount].index = index;
  contentH += h;
  itemCount++;
}

void buildItems() {
  itemCount = 0;
  contentH = 0;
  addItem(Kind::Code, 0, 118);
  addItem(Kind::Ap, 0, kRow);
  addItem(Kind::House, 0, kRow);
  addItem(Kind::Pair, 0, kRow);
  addItem(Kind::Head, 0, 28);
  if (linkScanCount() == 0) addItem(Kind::Head, 1, 36);
  for (int i = 0; i < linkScanCount(); ++i) addItem(Kind::Net, (uint8_t)i, kRow);
  addItem(Kind::Scan, 0, kRow);
  addItem(Kind::Head, 2, 28);
  addItem(Kind::Name, 0, kRow);
  addItem(Kind::Pass, 0, kRow);
  addItem(Kind::Hidden, 0, kRow);
  addItem(Kind::Max, 0, kRow);
  if (linkStaSaved()) addItem(Kind::ForgetHouse, 0, kRow);
  addItem(Kind::Head, 3, 28);
  if (linkPhoneCount() == 0) addItem(Kind::Head, 4, 36);
  for (int i = 0; i < linkPhoneCount(); ++i) addItem(Kind::Phone, (uint8_t)i, kRow);
  contentH += 12;
}

void clampScroll(int view) {
  const int maxScroll = contentH > view ? contentH - view : 0;
  if (scroll < 0) scroll = 0;
  if (scroll > maxScroll) scroll = (float)maxScroll;
}

const char* houseLine() {
  static char line[48];
  if (settingsStealth()) return "Stealth is on";
  if (!linkStaOn()) return "House off";
  if (!linkStaSaved()) return "Not joined";
  if (linkStaConnected()) {
    snprintf(line, sizeof(line), "Joined %.14s", linkStaSsid());
    return line;
  }
  snprintf(line, sizeof(line), "Joining %.14s", linkStaSsid());
  return line;
}

void drawBars(M5Canvas& canvas, int x, int y, int rssi) {
  const int level = rssi > -55 ? 3 : rssi > -67 ? 2 : rssi > -78 ? 1 : 0;
  for (int i = 0; i < 3; ++i) {
    const int h = 4 + i * 4;
    const uint16_t color = i < level ? uiFg() : uiLine();
    canvas.fillRoundRect(x + i * 6, y - h, 4, h, 1, color);
  }
}

void drawCode(M5Canvas& canvas, int y, int width) {
  canvas.fillRoundRect(8, y + 4, width - 16, 110, 12, uiElevated());
  canvas.drawRoundRect(8, y + 4, width - 16, 110, 12, uiLine());
  char shown[8];
  const char* raw = linkCode();
  snprintf(shown, sizeof(shown), "%c%c%c %c%c%c", raw[0], raw[1], raw[2], raw[3], raw[4], raw[5]);
  canvas.setFont(&fonts::FreeSansBold18pt7b);
  canvas.setTextDatum(top_left);
  canvas.setTextColor(uiFg(), uiElevated());
  canvas.drawString(shown, 18, y + 10);
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.setTextColor(uiGrey(), uiElevated());
  const char* hot = linkHotspotUrl();
  const char* house = linkHouseUrl();
  if (hot[0]) canvas.drawString("Hotspot QR", 18, y + 78);
  else if (house[0]) canvas.drawString("House QR", 18, y + 78);
  else canvas.drawString("Join a house network", 18, y + 78);
  if (linkStaAddress()[0]) {
    char line[32];
    snprintf(line, sizeof(line), "House %s", linkStaAddress());
    canvas.drawString(line, 18, y + 96);
  }

  const char* url = linkQrUrl();
  if (url[0] == '\0') return;
  uint8_t modules[qrcode_getBufferSize(4)];
  QRCode qr;
  qrcode_initText(&qr, modules, 4, ECC_LOW, url);
  const int cell = 2;
  const int size = qr.size * cell;
  const int x0 = width - size - 12;
  const int y0 = y + 10;
  canvas.fillRect(x0 - 4, y0 - 4, size + 8, size + 8, uiFg());
  for (uint8_t row = 0; row < qr.size; ++row) {
    for (uint8_t col = 0; col < qr.size; ++col) {
      if (qrcode_getModule(&qr, col, row)) {
        canvas.fillRect(x0 + col * cell, y0 + row * cell, cell, cell, uiBg());
      }
    }
  }
}

void drawButton(M5Canvas& canvas, const Btn& button, const char* label, bool on) {
  if (button.w <= 0 || !label || !label[0]) return;
  const uint16_t fill = on ? uiAccent() : uiTrack();
  const uint16_t ink = on ? uiOnAccent() : uiFg();
  canvas.fillRoundRect(button.x, button.y, button.w, button.h, 8, fill);
  canvas.drawRoundRect(button.x, button.y, button.w, button.h, 8, on ? uiAccent() : uiLine());
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(ink, fill);
  canvas.drawString(label, button.x + button.w / 2, button.y + button.h / 2);
}

const char* buttonLabel(const Item& item) {
  if (item.kind == Kind::Code) return "New";
  if (item.kind == Kind::Scan) return "Scan a code";
  if (item.kind == Kind::Ap) return linkApOn() ? "On" : "Off";
  if (item.kind == Kind::House) return linkStaOn() ? "On" : "Off";
  if (item.kind == Kind::Pair) return linkPairOn() ? "On" : "Off";
  if (item.kind == Kind::Name || item.kind == Kind::Pass) return "Edit";
  if (item.kind == Kind::Hidden) return linkApHidden() ? "Yes" : "No";
  if (item.kind == Kind::Max) {
    static char maxText[4];
    snprintf(maxText, sizeof(maxText), "%d", linkApMax());
    return maxText;
  }
  if (item.kind == Kind::ForgetHouse) return "Forget network";
  if (item.kind == Kind::Phone) return "Forget";
  if (item.kind == Kind::Net) return "Join";
  return "";
}

bool buttonOn(const Item& item) {
  if (item.kind == Kind::Ap) return linkApOn();
  if (item.kind == Kind::House) return linkStaOn();
  if (item.kind == Kind::Pair) return linkPairOn();
  if (item.kind == Kind::Hidden) return linkApHidden();
  if (item.kind == Kind::Scan || item.kind == Kind::Code || item.kind == Kind::Net) return true;
  return false;
}

void drawRow(M5Canvas& canvas, const Item& item, int width) {
  const int y = item.y;
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(uiFg(), uiBg());
  const int mid = y + item.h / 2;
  if (item.kind == Kind::Head) {
    canvas.setTextColor(uiGrey(), uiBg());
    const char* title = "Nearby";
    if (item.index == 1) title = "Looking for networks";
    if (item.index == 2) title = "Hotspot";
    if (item.index == 3) title = "Paired phones";
    if (item.index == 4) title = "None yet";
    canvas.drawString(title, 14, mid);
    return;
  }
  canvas.fillRoundRect(8, y + 3, width - 16, item.h - 6, 12, uiElevated());
  canvas.drawRoundRect(8, y + 3, width - 16, item.h - 6, 12, uiLine());
  canvas.setTextColor(uiFg(), uiElevated());
  if (item.kind == Kind::Net) {
    canvas.drawString(linkScanSsid(item.index), 18, mid);
    drawBars(canvas, width - 112, mid + 6, linkScanRssi(item.index));
    return;
  }
  const char* label = "";
  const char* value = "";
  if (item.kind == Kind::Scan) label = "";
  else if (item.kind == Kind::Ap) {
    label = "Hotspot";
    value = linkApOn() ? "On" : "Off";
  } else if (item.kind == Kind::House) {
    label = "House";
    value = linkStaOn() ? "On" : "Off";
  } else if (item.kind == Kind::Pair) {
    label = "Pairing";
    value = linkPairOn() ? "On" : "Off";
  } else if (item.kind == Kind::Name) {
    label = "Name";
    value = linkApSsid();
  } else if (item.kind == Kind::Pass) {
    label = "Password";
    value = linkApPass();
  } else if (item.kind == Kind::Hidden) {
    label = "Hidden";
    value = linkApHidden() ? "Yes" : "No";
  } else if (item.kind == Kind::Max) {
    label = "Phones";
  } else if (item.kind == Kind::ForgetHouse) {
    label = "";
  } else if (item.kind == Kind::Phone) {
    label = linkPhoneName(item.index);
  }
  if (label[0]) canvas.drawString(label, 18, mid);
  if ((item.kind == Kind::Name || item.kind == Kind::Pass) && value[0]) {
    char shown[12];
    size_t n = 0;
    while (value[n] && n < 9) {
      shown[n] = value[n];
      n++;
    }
    if (value[n]) {
      shown[n++] = '.';
      shown[n++] = '.';
    }
    shown[n] = '\0';
    canvas.setTextColor(uiGrey(), uiElevated());
    canvas.drawString(shown, 92, mid);
  }
}

struct Key {
  int x, y, w, h;
  char out;
  uint8_t action;
  char label[8];
};

constexpr uint8_t kBackspace = 1;
constexpr uint8_t kShift = 2;
constexpr uint8_t kMode = 3;
constexpr uint8_t kSpace = 4;
constexpr uint8_t kDone = 5;

int placeKeys(Key* pad, int width, int top) {
  int count = 0;
  auto put = [&](int x, int y, int w, char out, uint8_t action, const char* label) {
    if (count >= 40) return;
    pad[count].x = x;
    pad[count].y = y;
    pad[count].w = w;
    pad[count].h = 32;
    pad[count].out = out;
    pad[count].action = action;
    snprintf(pad[count].label, sizeof(pad[count].label), "%s", label);
    count++;
  };
  const int rowH = 36;
  if (keys == Keys::Digits) {
    const char* rows[] = {"1234567890", "-_@#.!?", "+*=:/"};
    for (int r = 0; r < 3; ++r) {
      const int n = (int)strlen(rows[r]);
      const int w = (width - 8) / n;
      for (int i = 0; i < n; ++i) {
        char label[2] = {rows[r][i], 0};
        put(4 + i * w, top + r * rowH, w - 3, rows[r][i], 0, label);
      }
    }
  } else {
    const char* rows[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    for (int r = 0; r < 3; ++r) {
      const int n = (int)strlen(rows[r]);
      const int w = r == 2 ? 30 : (width - 8) / n;
      const int origin = r == 2 ? 78 : 4 + ((width - 8) - n * ((width - 8) / n)) / 2;
      for (int i = 0; i < n; ++i) {
        char ch = rows[r][i];
        if (shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        char label[2] = {ch, 0};
        put(origin + i * w, top + r * rowH, w - 3, ch, 0, label);
      }
    }
    put(4, top + 2 * rowH, 70, 0, kShift, shift ? "AB" : "ab");
  }
  const int base = top + 3 * rowH;
  put(4, base, 54, 0, kMode, keys == Keys::Letters ? "123" : "abc");
  put(62, base, width - 176, ' ', kSpace, "space");
  put(width - 110, base, 48, 0, kBackspace, "<");
  put(width - 58, base, 54, 0, kDone, "OK");
  return count;
}

void applyEdit() {
  bool ok = true;
  if (edit == Edit::ApName) ok = linkSetApSsid(editing);
  else if (edit == Edit::ApPass) ok = linkSetApPass(editing);
  else if (edit == Edit::StaPass) linkJoin(pendingSsid, editing);
  if (!ok) {
    snprintf(note, sizeof(note), "%s", edit == Edit::ApPass ? "At least 8 characters" : "Keep a name");
    noteUntil = millis() + 1600;
    return;
  }
  edit = Edit::None;
  editing[0] = '\0';
}

void typeChar(char ch) {
  const int max = edit == Edit::ApName ? 32 : 63;
  const int n = (int)strlen(editing);
  if (n >= max) return;
  editing[n] = ch;
  editing[n + 1] = '\0';
}

void drawKeyboard(M5Canvas& canvas, int width, int height) {
  const int top = height - 176;
  canvas.fillRect(0, top - 36, width, height - (top - 36), uiElevated());
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(uiFg(), uiElevated());
  const char* shown = editing;
  if (note[0] && static_cast<int32_t>(noteUntil - millis()) > 0) shown = note;
  canvas.drawString(shown[0] ? shown : "Type", 12, top - 18);
  Key pad[40];
  const int count = placeKeys(pad, width, top);
  for (int i = 0; i < count; ++i) {
    canvas.fillRoundRect(pad[i].x, pad[i].y, pad[i].w, pad[i].h, 6, uiBg());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(pad[i].action == kDone ? uiAccent() : uiFg(), uiBg());
    canvas.drawString(pad[i].label, pad[i].x + pad[i].w / 2, pad[i].y + pad[i].h / 2);
  }
}

bool hitKey(int x, int y, int width, int height) {
  const int top = height - 176;
  if (y < top) return false;
  Key pad[40];
  const int count = placeKeys(pad, width, top);
  for (int i = 0; i < count; ++i) {
    if (x < pad[i].x || y < pad[i].y || x >= pad[i].x + pad[i].w || y >= pad[i].y + pad[i].h) continue;
    if (pad[i].action == kBackspace) {
      const int n = (int)strlen(editing);
      if (n > 0) editing[n - 1] = '\0';
    } else if (pad[i].action == kShift) {
      shift = !shift;
    } else if (pad[i].action == kMode) {
      keys = keys == Keys::Letters ? Keys::Digits : Keys::Letters;
    } else if (pad[i].action == kDone) {
      applyEdit();
    } else if (pad[i].out) {
      typeChar(pad[i].out);
      if (shift && keys == Keys::Letters) shift = false;
    }
    return true;
  }
  return true;
}

camera_config_t cameraConfig() {
  camera_config_t config = {};
  config.pin_pwdn = -1;
  config.pin_reset = -1;
  config.pin_xclk = -1;
  config.pin_sccb_sda = 12;
  config.pin_sccb_scl = 11;
  config.pin_d7 = 47;
  config.pin_d6 = 48;
  config.pin_d5 = 16;
  config.pin_d4 = 15;
  config.pin_d3 = 42;
  config.pin_d2 = 41;
  config.pin_d1 = 40;
  config.pin_d0 = 39;
  config.pin_vsync = 46;
  config.pin_href = 38;
  config.pin_pclk = 45;
  config.xclk_freq_hz = 20000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;
  config.sccb_i2c_port = -1;
  return config;
}

void stopCamera() {
  if (!cameraOn) return;
  esp_camera_deinit();
  M5.In_I2C.begin();
  cameraOn = false;
  linkSetCameraBusy(false);
  logLine("wifi: camera off");
}

void startCamera() {
  if (settingsStealth()) return;
  linkSetCameraBusy(true);
  M5.In_I2C.release();
  camera_config_t config = cameraConfig();
  if (esp_camera_init(&config) != ESP_OK) {
    M5.In_I2C.begin();
    linkSetCameraBusy(false);
    snprintf(note, sizeof(note), "Camera did not start");
    noteUntil = millis() + 2000;
    logLine("wifi: camera failed");
    return;
  }
  if (!finder) finder = quirc_new();
  cameraOn = true;
  cameraUntil = millis() + kScanMs;
  logLine("wifi: camera on");
}

void readCamera(M5Canvas& canvas, int width, int height) {
  camera_fb_t* frame = esp_camera_fb_get();
  canvas.fillScreen(uiBg());
  if (frame) {
    if (frame->format == PIXFORMAT_RGB565 && frame->width <= width && frame->height <= height) {
      canvas.pushImage(0, 0, frame->width, frame->height, (uint16_t*)frame->buf);
    }
    if (finder && frame->format == PIXFORMAT_RGB565 &&
        ((finderW == frame->width && finderH == frame->height) ||
         quirc_resize(finder, frame->width, frame->height) == 0)) {
      finderW = frame->width;
      finderH = frame->height;
      uint8_t* gray = quirc_begin(finder, nullptr, nullptr);
      const uint16_t* src = (const uint16_t*)frame->buf;
      const int pixels = frame->width * frame->height;
      if (!gray) {
        esp_camera_fb_return(frame);
        return;
      }
      for (int i = 0; i < pixels; ++i) {
        const uint16_t clr = __builtin_bswap16(src[i]);
        const uint8_t r = (uint8_t)((clr & 0xF800) >> 8 | (clr & 0xF800) >> 13);
        const uint8_t g = (uint8_t)((clr & 0x07E0) >> 3 | (clr & 0x07E0) >> 9);
        const uint8_t b = (uint8_t)((clr & 0x001F) << 3 | (clr & 0x001F) >> 2);
        gray[i] = (uint8_t)(((r << 1) + (g << 2) + g + b) >> 3);
      }
      quirc_end(finder);
    }
    if (finder && quirc_count(finder) > 0) {
      static struct quirc_code code;
      static struct quirc_data data;
      const int found = quirc_count(finder);
      for (int i = 0; i < found; ++i) {
        quirc_extract(finder, i, &code);
        if (quirc_decode(&code, &data) != 0) continue;
        char text[400];
        int n = data.payload_len;
        if (n > 399) n = 399;
        memcpy(text, data.payload, (size_t)n);
        text[n] = '\0';
        char ssid[33];
        char pass[65];
        if (linkParseWifiQr(text, ssid, sizeof(ssid), pass, sizeof(pass))) {
          linkJoin(ssid, pass);
          logf("wifi: camera read %s\n", ssid);
          esp_camera_fb_return(frame);
          stopCamera();
          return;
        }
      }
    }
    esp_camera_fb_return(frame);
  }
  canvas.fillRect(0, height - 28, width, 28, uiBg());
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(uiFg(), uiBg());
  canvas.drawString("Hold the Wi-Fi code steady", width / 2, height - 14);
  if (static_cast<int32_t>(millis() - cameraUntil) > 0) stopCamera();
}

void openEdit(Edit which, const char* current, const char* ssid) {
  edit = which;
  keys = which == Edit::ApName ? Keys::Letters : Keys::Letters;
  shift = false;
  snprintf(editing, sizeof(editing), "%s", current ? current : "");
  if (ssid) snprintf(pendingSsid, sizeof(pendingSsid), "%s", ssid);
  note[0] = '\0';
}

// The touch chip often reports the same row again a few seconds after a tap.
uint32_t toggledAt = 0;
Kind toggled = Kind::Head;

bool acceptToggle(Kind kind) {
  const uint32_t now = millis();
  if (kind == toggled && static_cast<int32_t>(now - toggledAt) < 3500) return false;
  toggled = kind;
  toggledAt = now;
  return true;
}

}  // namespace

void wifiUiBegin() { linkBegin(); }

void wifiUiSetOpen(bool open) { linkSetUiOpen(open); }

void wifiUiService() {
  if (!cameraOn) linkService();
}

void wifiUiDraw(M5Canvas& canvas, CenterPhase phase, int width, int height) {
  if (cameraOn) {
    readCamera(canvas, width, height);
    return;
  }
  buildItems();
  clampScroll(height - contentTop());
  canvas.fillScreen(uiBg());
  chromeDraw(canvas, phase, width);
  canvas.fillRect(0, kChrome, width, kBar, uiElevated());
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(middle_center);
  canvas.fillRoundRect(kBackX, kBackY, kBackW, kBackH, 8, uiElevated());
  canvas.drawRoundRect(kBackX, kBackY, kBackW, kBackH, 8, uiAccent());
  canvas.setTextColor(uiAccent(), uiElevated());
  canvas.drawString("Back", kBackX + kBackW / 2, kBackY + kBackH / 2);
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(uiGrey(), uiElevated());
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.drawString(houseLine(), width - 12, kChrome + kBar / 2);

  const int top = contentTop();
  const int view = height - top;
  canvas.setClipRect(0, top, width, view);
  for (int i = 0; i < itemCount; ++i) {
    const int y = top + items[i].y - (int)scroll;
    if (y + items[i].h < top || y > height) continue;
    Item drawn = items[i];
    drawn.y = y;
    if (drawn.kind == Kind::Code) drawCode(canvas, y, width);
    else drawRow(canvas, drawn, width);
    Btn button = controlButton(items[i], width);
    button.y += y - items[i].y;
    drawButton(canvas, button, buttonLabel(items[i]), buttonOn(items[i]));
  }
  canvas.clearClipRect();
  if (edit != Edit::None) drawKeyboard(canvas, width, height);
}

void wifiUiPress(int y) {
  pressY = y;
  grabScroll = (int)scroll;
}

void wifiUiDrag(int y) {
  if (edit != Edit::None || cameraOn) return;
  scroll = (float)(grabScroll - (y - pressY));
}

void wifiUiTap(int x, int y, int width, int height) {
  if (cameraOn) return;
  if (edit != Edit::None) {
    hitKey(x, y, width, height);
    return;
  }
  if (settingsStealth()) {
    settingsSetStealth(false);
    return;
  }
  const int local = y - contentTop() + (int)scroll;
  for (int i = 0; i < itemCount; ++i) {
    const Item& item = items[i];
    const Btn button = controlButton(item, width);
    if (button.w <= 0) continue;
    if (local < button.y || local >= button.y + button.h || x < button.x || x >= button.x + button.w) continue;
    if (item.kind == Kind::Code) linkNewCode();
    else if (item.kind == Kind::Net) {
      if (linkScanLocked(item.index)) openEdit(Edit::StaPass, "", linkScanSsid(item.index));
      else linkJoin(linkScanSsid(item.index), "");
    } else if (item.kind == Kind::Scan) {
      startCamera();
    } else if (item.kind == Kind::Ap) {
      if (acceptToggle(item.kind)) linkSetApOn(!linkApOn());
    } else if (item.kind == Kind::House) {
      if (acceptToggle(item.kind)) linkSetStaOn(!linkStaOn());
    } else if (item.kind == Kind::Pair) {
      if (acceptToggle(item.kind)) linkSetPairOn(!linkPairOn());
    } else if (item.kind == Kind::Name) {
      openEdit(Edit::ApName, linkApSsid(), "");
    } else if (item.kind == Kind::Pass) {
      openEdit(Edit::ApPass, linkApPass(), "");
    } else if (item.kind == Kind::Hidden) {
      if (acceptToggle(item.kind)) linkSetApHidden(!linkApHidden());
    } else if (item.kind == Kind::Max) {
      linkSetApMax(linkApMax() >= 4 ? 1 : linkApMax() + 1);
    } else if (item.kind == Kind::ForgetHouse) {
      linkForgetSta();
    } else if (item.kind == Kind::Phone) {
      linkForgetPhone(item.index);
    }
    return;
  }
}

bool wifiUiBackContains(int x, int y) {
  return x >= kBackX && x < kBackX + kBackW && y >= kBackY && y < kBackY + kBackH;
}

bool wifiUiLocksSwipe() { return edit != Edit::None || cameraOn; }

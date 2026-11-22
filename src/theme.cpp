#include "theme.h"

#include "settings.h"

namespace {

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Jason / editor.
constexpr uint16_t kBg = rgb565(0x1B, 0x1D, 0x22);
constexpr uint16_t kElevated = rgb565(0x25, 0x28, 0x30);
constexpr uint16_t kFg = rgb565(0xE7, 0xE9, 0xEE);
constexpr uint16_t kGrey = rgb565(0x9A, 0xA0, 0xAB);
constexpr uint16_t kTrack = rgb565(0x12, 0x14, 0x1A);
constexpr uint16_t kLine = rgb565(0x3A, 0x3E, 0x48);
constexpr uint16_t kAccent = rgb565(0x6C, 0xB6, 0xFF);
constexpr uint16_t kOnAccent = rgb565(0x0E, 0x12, 0x18);

// Paper / light.
constexpr uint16_t kBgL = rgb565(0xF6, 0xF1, 0xE8);
constexpr uint16_t kElevatedL = rgb565(0xFF, 0xFA, 0xF3);
constexpr uint16_t kFgL = rgb565(0x1C, 0x19, 0x15);
constexpr uint16_t kGreyL = rgb565(0x5E, 0x58, 0x4E);
constexpr uint16_t kTrackL = rgb565(0xE7, 0xE0, 0xD4);
constexpr uint16_t kLineL = rgb565(0xD9, 0xD0, 0xC2);
constexpr uint16_t kAccentL = rgb565(0x8D, 0x5E, 0x2A);
constexpr uint16_t kOnAccentL = rgb565(0xFF, 0xFA, 0xF3);

}  // namespace

bool uiLight() { return settingsTheme() == Theme::Light; }

uint16_t uiBg() { return uiLight() ? kBgL : kBg; }
uint16_t uiElevated() { return uiLight() ? kElevatedL : kElevated; }
uint16_t uiFg() { return uiLight() ? kFgL : kFg; }
uint16_t uiGrey() { return uiLight() ? kGreyL : kGrey; }
uint16_t uiTrack() { return uiLight() ? kTrackL : kTrack; }
uint16_t uiLine() { return uiLight() ? kLineL : kLine; }
uint16_t uiAccent() { return uiLight() ? kAccentL : kAccent; }
uint16_t uiOnAccent() { return uiLight() ? kOnAccentL : kOnAccent; }
uint16_t uiInk() { return kFgL; }

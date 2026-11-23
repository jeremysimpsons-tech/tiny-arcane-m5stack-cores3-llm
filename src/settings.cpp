#include "settings.h"

#include <M5Unified.h>
#include <Preferences.h>
#include <WiFi.h>
#include <atomic>
#include <esp_bt.h>

#include "log.h"

namespace {

Preferences prefs;
bool open = false;
bool uartUp = false;
std::atomic<uint8_t> publishedVoice{0};
std::atomic<uint8_t> publishedVolume{40};
std::atomic<uint8_t> publishedListen{5};
std::atomic<uint8_t> publishedModel{0};
std::atomic<uint8_t> publishedHear{0};
std::atomic<uint8_t> voiceEpoch{0};
std::atomic<uint8_t> modelEpoch{0};
std::atomic<uint8_t> hearEpoch{0};

int clampInt(int value, int low, int high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

void ensure() {
  if (open) return;
  prefs.begin("arcane", false);
  open = true;
  const uint8_t voice = prefs.getUChar("voice", 0);
  publishedVoice.store(voice > 3 ? 0 : voice);
  publishedVolume.store((uint8_t)clampInt((int)prefs.getUChar("volume", 40), 0, 100));
  publishedListen.store((uint8_t)clampInt((int)prefs.getUChar("wait", 5), 3, 15));
  publishedModel.store(prefs.getUChar("model", 0) == 0 ? 0 : 1);
  const uint8_t hear = prefs.getUChar("hear", 0);
  publishedHear.store(hear > 2 ? 0 : hear);
}

void radiosOff() {
  WiFi.mode(WIFI_OFF);
  if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_ENABLED) {
    esp_bt_controller_disable();
  }
}

void applyCpu(int mhz) {
  setCpuFrequencyMhz((uint32_t)mhz);
  Serial.updateBaudRate(115200);
  if (uartUp) Serial2.updateBaudRate(115200);
}

}  // namespace

void settingsUartReady() { uartUp = true; }

void settingsBegin() {
  ensure();
  const int brightness = settingsBrightness();
  M5.Display.setBrightness((uint8_t)brightness);
  // Leave the boot clock and the radios alone. Changing the CPU clock before
  // the module UART is up is the boot difference from the firmware that heard
  // the wake phrases. A later tap on Speed or Stealth still applies that choice.
  logf("settings: theme %s brightness %d cpu saved %d (boot clock left alone) stealth %s voice %s model %s hear %s listen %d\n",
       settingsTheme() == Theme::Light ? "light" : "dark", brightness, settingsCpuMhz(),
       settingsStealth() ? "saved on, radios left on" : "off", settingsVoiceName(settingsVoice()),
       settingsModelName(settingsModel()), settingsHearName(settingsHear()), settingsListenSeconds());
}

Theme settingsTheme() {
  ensure();
  return prefs.getUChar("theme", 0) == 0 ? Theme::Dark : Theme::Light;
}

void settingsSetTheme(Theme theme) {
  ensure();
  prefs.putUChar("theme", theme == Theme::Light ? 1 : 0);
  logf("settings: theme %s\n", theme == Theme::Light ? "light" : "dark");
}

int settingsBrightness() {
  ensure();
  return clampInt((int)prefs.getUChar("bright", 200), 40, 255);
}

void settingsSetBrightness(int brightness) {
  ensure();
  brightness = clampInt(brightness, 40, 255);
  prefs.putUChar("bright", (uint8_t)brightness);
  M5.Display.setBrightness((uint8_t)brightness);
  logf("settings: brightness %d\n", brightness);
}

bool settingsRings() {
  ensure();
  return prefs.getUChar("rings", 1) != 0;
}

void settingsSetRings(bool rings) {
  ensure();
  prefs.putUChar("rings", rings ? 1 : 0);
  logLine(rings ? "settings: center rings" : "settings: center akita");
}

int settingsCpuMhz() {
  ensure();
  return prefs.getUShort("cpu", 240) >= 200 ? 240 : 160;
}

void settingsSetCpuMhz(int mhz) {
  ensure();
  mhz = mhz >= 200 ? 240 : 160;
  prefs.putUShort("cpu", (uint16_t)mhz);
  applyCpu(mhz);
  logf("settings: cpu %d\n", mhz);
}

bool settingsStealth() {
  ensure();
  return prefs.getUChar("stealth", 0) != 0;
}

void settingsSetStealth(bool on) {
  ensure();
  prefs.putUChar("stealth", on ? 1 : 0);
  if (on) radiosOff();
  logLine(on ? "settings: stealth on" : "settings: stealth off");
}

int settingsVolume() {
  ensure();
  return publishedVolume.load();
}

void settingsSetVolume(int volume) {
  ensure();
  volume = clampInt(volume, 0, 100);
  prefs.putUChar("volume", (uint8_t)volume);
  publishedVolume.store((uint8_t)volume);
  logf("settings: volume %d\n", volume);
}

int settingsListenSeconds() {
  ensure();
  return publishedListen.load();
}

void settingsSetListenSeconds(int seconds) {
  ensure();
  seconds = clampInt(seconds, 3, 15);
  prefs.putUChar("wait", (uint8_t)seconds);
  publishedListen.store((uint8_t)seconds);
  logf("settings: listen %d\n", seconds);
}

SpeechVoice settingsVoice() {
  ensure();
  return static_cast<SpeechVoice>(publishedVoice.load());
}

void settingsSetVoice(SpeechVoice voice) {
  ensure();
  prefs.putUChar("voice", static_cast<uint8_t>(voice));
  publishedVoice.store(static_cast<uint8_t>(voice));
  voiceEpoch.fetch_add(1);
  logf("settings: voice %s\n", settingsVoiceName(voice));
}

uint8_t settingsVoiceEpoch() {
  ensure();
  return voiceEpoch.load();
}

SpeechModel settingsModel() {
  ensure();
  return publishedModel.load() == 0 ? SpeechModel::Qwen3 : SpeechModel::Qwen25;
}

void settingsSetModel(SpeechModel model) {
  ensure();
  prefs.putUChar("model", model == SpeechModel::Qwen3 ? 0 : 1);
  publishedModel.store(model == SpeechModel::Qwen3 ? 0 : 1);
  modelEpoch.fetch_add(1);
  logf("settings: model %s\n", settingsModelName(model));
}

uint8_t settingsModelEpoch() {
  ensure();
  return modelEpoch.load();
}

const char* settingsVoiceName(SpeechVoice voice) {
  if (voice == SpeechVoice::Neutral) return "Neutral";
  if (voice == SpeechVoice::British) return "British";
  if (voice == SpeechVoice::Australian) return "Australian";
  return "American";
}

const char* settingsVoiceKind(SpeechVoice voice) {
  if (voice == SpeechVoice::Australian) return "Male";
  return "Female";
}

const char* settingsModelName(SpeechModel model) {
  if (model == SpeechModel::Qwen25) return "Qwen2.5 0.5B";
  return "Qwen3 0.6B";
}

SpeechHear settingsHear() {
  ensure();
  const uint8_t hear = publishedHear.load();
  if (hear == static_cast<uint8_t>(SpeechHear::Base)) return SpeechHear::Base;
  if (hear == static_cast<uint8_t>(SpeechHear::Tiny)) return SpeechHear::Tiny;
  return SpeechHear::Small;
}

void settingsSetHear(SpeechHear hear) {
  ensure();
  const uint8_t stored = static_cast<uint8_t>(hear);
  prefs.putUChar("hear", stored > 2 ? 0 : stored);
  publishedHear.store(stored > 2 ? 0 : stored);
  hearEpoch.fetch_add(1);
  logf("settings: hear %s\n", settingsHearName(hear));
}

uint8_t settingsHearEpoch() {
  ensure();
  return hearEpoch.load();
}

const char* settingsHearName(SpeechHear hear) {
  if (hear == SpeechHear::Base) return "Whisper base";
  if (hear == SpeechHear::Tiny) return "Whisper tiny";
  return "Whisper small";
}

#pragma once

#include <stdint.h>

// Saved in the Core S3's own flash. A missing microSD card does not matter.
enum class Theme : uint8_t { Dark = 0, Light = 1 };
enum class SpeechVoice : uint8_t { American = 0, Neutral = 1, British = 2, Australian = 3 };
enum class SpeechModel : uint8_t { Qwen3 = 0, Qwen25 = 1 };

void settingsBegin();
void settingsUartReady();

Theme settingsTheme();
void settingsSetTheme(Theme theme);

int settingsBrightness();
void settingsSetBrightness(int brightness);

bool settingsRings();
void settingsSetRings(bool rings);

int settingsCpuMhz();
void settingsSetCpuMhz(int mhz);

bool settingsStealth();
void settingsSetStealth(bool on);

int settingsVolume();
void settingsSetVolume(int volume);

SpeechVoice settingsVoice();
void settingsSetVoice(SpeechVoice voice);

SpeechModel settingsModel();
void settingsSetModel(SpeechModel model);

const char* settingsVoiceName(SpeechVoice voice);
const char* settingsModelName(SpeechModel model);

#pragma once

#include <stdint.h>

// Saved in the Core S3's own flash. A missing microSD card does not matter.
enum class Theme : uint8_t { Dark = 0, Light = 1 };
// American, Neutral, and British are the female English speakers.
// Australian is the male English speaker.
enum class SpeechVoice : uint8_t {
  American = 0,
  Neutral = 1,
  British = 2,
  Australian = 3
};
enum class SpeechModel : uint8_t { Qwen3 = 0, Qwen25 = 1 };
// Whisper small is the default recognizer. Base and tiny are the lighter ones.
enum class SpeechHear : uint8_t { Small = 0, Base = 1, Tiny = 2 };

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

int settingsListenSeconds();
void settingsSetListenSeconds(int seconds);

SpeechVoice settingsVoice();
void settingsSetVoice(SpeechVoice voice);
uint8_t settingsVoiceEpoch();

SpeechModel settingsModel();
void settingsSetModel(SpeechModel model);
uint8_t settingsModelEpoch();

SpeechHear settingsHear();
void settingsSetHear(SpeechHear hear);
uint8_t settingsHearEpoch();

const char* settingsVoiceName(SpeechVoice voice);
const char* settingsVoiceKind(SpeechVoice voice);
const char* settingsModelName(SpeechModel model);
const char* settingsHearName(SpeechHear hear);

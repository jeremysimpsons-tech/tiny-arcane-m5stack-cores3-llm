#pragma once

#include "stage.h"

// Bring up the Module LLM voice chain on a side task so the splash keeps drawing.
enum class VoiceBoot : uint8_t {
  Wait = 0,
  Reset,
  Audio,
  Wake,
  Speech,
  Model,
  Speak,
  Ready,
  Failed
};

struct VoiceBootInfo {
  VoiceBoot step;
  bool settled;
  bool ok;
};

void voiceStart();
void voiceStop();
// Speak a short sample of the voice chosen in Settings.
void voicePreview();
CenterPhase voicePhase();
VoiceBootInfo voiceBoot();

// A pack load started from Settings. The bar fills until the module finishes.
enum class VoiceLoad : uint8_t { None = 0, Voice, Model, Hear };

struct VoiceLoadInfo {
  VoiceLoad kind;
  uint32_t sinceMs;
  bool ready;
};

VoiceLoadInfo voiceLoad();

// A message typed on a paired phone. The module stays quiet for that turn.
// The phone speaks the answer.
struct PhoneTurn {
  bool active;
  bool busy;
  uint16_t gen;
  char phase[12];
  char user[121];
  char thought[160];
  char answer[200];
};

bool voicePhoneAsk(const char* text);
PhoneTurn voicePhoneTurn();

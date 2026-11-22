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
CenterPhase voicePhase();
VoiceBootInfo voiceBoot();

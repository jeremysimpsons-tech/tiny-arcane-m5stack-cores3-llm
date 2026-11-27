#include "voice.h"

#include "log.h"
#include "settings.h"

#include <M5ModuleLLM.h>
#include <M5Unified.h>
#include <ArduinoJson.h>

#include <atomic>

#include <freertos/portmacro.h>

namespace {

M5ModuleLLM g_module;
std::atomic<uint8_t> g_phase{static_cast<uint8_t>(CenterPhase::Rest)};
std::atomic<uint8_t> g_boot{static_cast<uint8_t>(VoiceBoot::Wait)};
std::atomic<uint8_t> g_bootSettled{0};
std::atomic<uint8_t> g_bootOk{0};

void markBoot(VoiceBoot step, const char* line) {
  g_boot.store(static_cast<uint8_t>(step));
  logLine(line);
}

void finishBoot(bool ok) {
  g_boot.store(static_cast<uint8_t>(ok ? VoiceBoot::Ready : VoiceBoot::Failed));
  g_bootOk.store(ok ? 1 : 0);
  g_bootSettled.store(1);
  logLine(ok ? "voice: ready. Say Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, or Hi Arcane"
             : "voice: setup stopped");
}

String g_kws;
String g_vad;
String g_asr;
String g_llm;
String g_audio;
String g_tts;
std::atomic<uint8_t> g_stop{0};
std::atomic<uint8_t> g_preview{0};
bool g_quiet = false;
uint32_t g_speakUntil = 0;
uint32_t g_holdUntil = 0;
String g_raw;
String g_thought;
String g_answer;
bool g_phoneTurn = false;
char g_phoneIn[121] = "";
std::atomic<uint8_t> g_phoneReq{0};
uint32_t g_phoneSince = 0;
portMUX_TYPE g_phoneMux = portMUX_INITIALIZER_UNLOCKED;
char g_pubUser[121] = "";
char g_pubThought[160] = "";
char g_pubAnswer[200] = "";
char g_pubPhase[12] = "ready";
uint16_t g_pubGen = 0;
bool g_haveAnswer = false;
SpeechVoice g_loadedVoice = SpeechVoice::American;
bool g_voiceFailed = false;
SpeechVoice g_failedVoice = SpeechVoice::American;
uint8_t g_voiceEpoch = 0;
SpeechModel g_loadedModel = SpeechModel::Qwen3;
bool g_modelFailed = false;
SpeechModel g_failedModel = SpeechModel::Qwen3;
uint8_t g_modelEpoch = 0;
int g_appliedVolume = -1;
String g_heard;
bool g_ask = false;
bool g_greet = false;
// After Hi, and again after each answer, stay on Listening for the saved wait.
bool g_holdListen = false;
bool g_follow = false;
uint32_t g_listenUntil = 0;
uint32_t g_decodeUntil = 0;
bool g_heardSpeech = false;
uint8_t g_relisten = 0;
constexpr uint32_t kDecodeWaitMs = 8000;
// Both text packs on this module attend to 128 tokens. 80% is the point
// where the conversation is compressed before the next question.
constexpr int kContextTokens = 128;
constexpr int kCompressAt = (kContextTokens * 80) / 100;
constexpr int kSystemTokens = 16;
constexpr int kSummaryWords = 10;
// 0 idle, 1 answering the user, 2 compressing the conversation.
uint8_t g_modelJob = 0;
bool g_resumeQuestion = false;
String g_history;
String g_pendingQuestion;
String g_lastUser;

uint32_t listenMs() { return (uint32_t)settingsListenSeconds() * 1000u; }
SpeechHear g_loadedHear = SpeechHear::Small;
bool g_hearWhisper = false;
bool g_hearFailed = false;
SpeechHear g_failedHear = SpeechHear::Small;
uint8_t g_hearEpoch = 0;
std::atomic<uint8_t> g_load{0};
std::atomic<uint32_t> g_loadSince{0};
std::atomic<uint32_t> g_loadDone{0};

struct LoadBar {
  explicit LoadBar(VoiceLoad kind) {
    g_loadSince.store(millis());
    g_load.store(static_cast<uint8_t>(kind));
  }
  ~LoadBar() {
    g_load.store(0);
    g_loadDone.store(millis());
  }
};

const char* phaseName(CenterPhase phase) {
  if (phase == CenterPhase::Listen) return "listening";
  if (phase == CenterPhase::Think) return "thinking";
  if (phase == CenterPhase::Speak) return "speaking";
  return "idle";
}

void setPhase(CenterPhase phase) {
  if (phase == CenterPhase::Rest && static_cast<int32_t>(g_holdUntil - millis()) > 0) return;
  const CenterPhase previous = static_cast<CenterPhase>(g_phase.load());
  if (previous != phase) logf("voice: %s\n", phaseName(phase));
  g_phase.store(static_cast<uint8_t>(phase));
  if (phase != CenterPhase::Rest) g_holdUntil = millis() + 900;
}

bool sameUnit(const String& messageId, const String& setupId) {
  if (messageId.isEmpty() || setupId.isEmpty()) return false;
  if (messageId == setupId) return true;
  const int messageDot = messageId.indexOf('.');
  const int setupDot = setupId.indexOf('.');
  const String messageUnit = messageDot < 0 ? messageId : messageId.substring(0, messageDot);
  const String setupUnit = setupDot < 0 ? setupId : setupId.substring(0, setupDot);
  return messageUnit == setupUnit;
}

bool waitForModule() {
  const uint32_t deadline = millis() + 60000;
  while (static_cast<int32_t>(deadline - millis()) > 0) {
    if (g_module.checkConnection()) return true;
    delay(200);
  }
  return false;
}

struct UnitReply {
  bool got = false;
  int code = 0;
  String workId;
  String message;
};

UnitReply askUnit(const String& cmd, const char* requestId, uint32_t timeoutMs, bool complain = true) {
  UnitReply reply;
  reply.got = g_module.msg.sendCmdAndWaitToTakeMsg(
      cmd.c_str(), requestId,
      [&](m5_module_llm::ResponseMsg_t& msg) {
        reply.code = msg.error.code;
        reply.message = msg.error.message;
        reply.workId = msg.work_id;
      },
      timeoutMs);
  if (!reply.got) {
    logf("voice: %s timed out\n", requestId);
    return reply;
  }
  if (reply.code != 0) {
    if (complain) logf("voice: %s error %d %s\n", requestId, reply.code, reply.message.c_str());
    reply.workId = "";
  }
  return reply;
}

String setupSpeechUnit(const char* unit, const char* object, const char* model, uint32_t timeoutMs) {
  JsonDocument doc;
  String requestId = String(unit) + "_" + model;
  requestId.replace("-", "_");
  doc["request_id"] = requestId;
  doc["work_id"] = unit;
  doc["action"] = "setup";
  doc["object"] = object;
  doc["data"]["model"] = model;
  doc["data"]["response_format"] = "sys.pcm";
  doc["data"]["enoutput"] = false;
  doc["data"]["enaudio"] = true;
  // Text in, sound out. The model stream is not wired here, so a thinking
  // block can be kept back and only the answer is spoken.
  JsonArray input = doc["data"]["input"].to<JsonArray>();
  input.add("tts.utf-8.stream");
  String cmd;
  serializeJson(doc, cmd);
  const UnitReply reply = askUnit(cmd, requestId.c_str(), timeoutMs);
  if (!reply.workId.isEmpty()) logf("voice: speech %s\n", model);
  return reply.workId;
}

String setupLlm(const String& model) {
  m5_module_llm::ApiLlmSetupConfig_t config;
  config.model = model;
  config.prompt = "You are Arcane. Answer in one short spoken sentence.";
  config.max_token_len = 64;
  // The question is sent from here, with /no_think, so a thinking block does
  // not use up the whole reply.
  config.input = {"llm.utf-8.stream"};
  config.enkws = false;
  config.setParam("enable_thinking", false);
  return g_module.llm.setup(config);
}

const char* voicePack(SpeechVoice voice) {
  if (voice == SpeechVoice::Neutral) return "melotts-en-default";
  if (voice == SpeechVoice::British) return "melotts-en-br";
  if (voice == SpeechVoice::Australian) return "melotts-en-au";
  return "melotts-en-us";
}

uint32_t voiceWait(SpeechVoice voice) {
  return voice == SpeechVoice::American ? 45000 : 30000;
}

const char* modelPack(SpeechModel model) {
  if (model == SpeechModel::Qwen25) return "qwen2.5-0.5B-prefill-20e";
  return "qwen3-0.6B-ax630c";
}

const char* hearPack(SpeechHear hear) {
  if (hear == SpeechHear::Base) return "whisper-base";
  if (hear == SpeechHear::Tiny) return "whisper-tiny";
  return "whisper-small";
}

bool exitUnit(const String& workId, const char* requestId) {
  if (workId.isEmpty()) return true;
  JsonDocument doc;
  doc["request_id"] = requestId;
  doc["work_id"] = workId;
  doc["action"] = "exit";
  String cmd;
  serializeJson(doc, cmd);
  const UnitReply reply = askUnit(cmd, requestId, 3000);
  return reply.got && reply.code == 0;
}

bool openVoice(SpeechVoice voice) {
  logf("voice: loading %s\n", settingsVoiceName(voice));
  String id = setupSpeechUnit("melotts", "melotts.setup", voicePack(voice), voiceWait(voice));
  // The module keeps a single speech voice. The first setup can miss if the
  // previous one has not released that slot yet.
  if (id.isEmpty()) {
    delay(800);
    id = setupSpeechUnit("melotts", "melotts.setup", voicePack(voice), voiceWait(voice));
  }
  if (id.isEmpty()) {
    logf("voice: %s is not on the module\n", settingsVoiceName(voice));
    return false;
  }
  g_tts = id;
  g_loadedVoice = voice;
  return true;
}

// exact: a test must come out in the voice that was tapped.
// A reply still speaks if that pack is missing, using the voice already loaded.
bool ensureVoice(SpeechVoice want, bool exact) {
  if (!g_tts.isEmpty() && want == g_loadedVoice) return true;
  const uint8_t epoch = settingsVoiceEpoch();
  if (!exact && g_voiceFailed && want == g_failedVoice && epoch == g_voiceEpoch && !g_tts.isEmpty()) {
    return true;
  }
  const SpeechVoice previous = g_loadedVoice;
  const bool hadVoice = !g_tts.isEmpty();
  LoadBar loading(VoiceLoad::Voice);
  if (hadVoice && !exitUnit(g_tts, "tts_exit")) {
    // Leaving the id blank while the module still holds the voice makes every
    // later choice silent. Keep the voice that is actually loaded.
    logLine("voice: the current voice stayed loaded");
    g_voiceFailed = true;
    g_failedVoice = want;
    g_voiceEpoch = epoch;
    return !exact;
  }
  g_tts = "";
  if (openVoice(want)) {
    g_voiceFailed = false;
    return true;
  }
  const bool restored = hadVoice && openVoice(previous);
  const bool fallback = !restored && openVoice(SpeechVoice::American);
  g_voiceFailed = true;
  g_failedVoice = want;
  g_voiceEpoch = epoch;
  if (!restored && !fallback) logLine("voice: speech voice did not restart");
  return (restored || fallback) && !exact;
}

bool openModel(SpeechModel model) {
  logf("voice: loading %s\n", settingsModelName(model));
  const String id = setupLlm(modelPack(model));
  if (id.isEmpty()) {
    logf("voice: %s is not on the module\n", settingsModelName(model));
    return false;
  }
  g_llm = id;
  g_loadedModel = model;
  logf("voice: model ready %s\n", g_llm.c_str());
  return true;
}

bool ensureModel(SpeechModel want) {
  if (!g_llm.isEmpty() && want == g_loadedModel) return true;
  const uint8_t epoch = settingsModelEpoch();
  if (g_modelFailed && want == g_failedModel && epoch == g_modelEpoch && !g_llm.isEmpty()) return true;
  const SpeechModel previous = g_loadedModel;
  const bool hadModel = !g_llm.isEmpty();
  LoadBar loading(VoiceLoad::Model);
  exitUnit(g_llm, "llm_exit");
  g_llm = "";
  if (openModel(want)) {
    g_modelFailed = false;
    return true;
  }
  if (hadModel) openModel(previous);
  g_modelFailed = true;
  g_failedModel = want;
  g_modelEpoch = epoch;
  return !g_llm.isEmpty();
}

void applyVolume(int volume) {
  if (g_audio.isEmpty()) return;
  // This module's audio unit has no "work" action. Playback setup reads
  // "volume" on a 0.0 to 1.0 scale. 100 on the slider is 1.0.
  JsonDocument doc;
  doc["request_id"] = "audio_volume";
  doc["work_id"] = g_audio;
  doc["action"] = "setup";
  doc["object"] = "audio.play";
  doc["data"]["volume"] = volume / 100.0f;
  String cmd;
  serializeJson(doc, cmd);
  const UnitReply reply = askUnit(cmd, "audio_volume", 1500, false);
  // setup applies the level and then returns -1. An empty failure is that return.
  const bool applied = reply.got && (reply.code == 0 || reply.code == -1);
  g_appliedVolume = volume;
  if (!applied) {
    logf("voice: volume %d was not applied (%d %s)\n", volume, reply.code, reply.message.c_str());
  } else {
    logf("voice: volume %d\n", volume);
  }
}

bool spokenChar(char c) {
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
  switch (c) {
    case ' ':
    case '.':
    case ',':
    case '?':
    case '!':
    case '\'':
    case '-':
    case ':':
    case ';':
      return true;
    default:
      return false;
  }
}

// Keep the thinking block. Speak the words after it, without markdown marks
// the speaker would read aloud. A reply with no thinking block is the answer.
String spokenAnswer(const String& raw) {
  String shown = raw;
  shown.trim();
  if (shown.length() > 160) shown = shown.substring(0, 160);
  logf("voice: model %s\n", shown.length() ? shown.c_str() : "(empty)");
  String lower = raw;
  lower.toLowerCase();
  const int open = lower.indexOf("<think>");
  const int close = lower.lastIndexOf("</think>");
  String answer = raw;
  if (open >= 0 && close >= open) {
    g_thought = raw.substring(open + 7, close);
    g_thought.trim();
    answer = raw.substring(close + 8);
    logf("voice: thought kept %u\n", (unsigned)g_thought.length());
  } else if (open >= 0) {
    g_thought = raw.substring(open + 7);
    g_thought.trim();
    logf("voice: thought kept %u\n", (unsigned)g_thought.length());
    return "";
  } else {
    g_thought = "";
  }
  answer.replace("+", " plus ");
  answer.replace("=", " equals ");
  String out;
  out.reserve(answer.length());
  bool spaced = true;
  for (unsigned i = 0; i < answer.length(); ++i) {
    char c = answer[i];
    if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    if (!spokenChar(c)) c = ' ';
    if (c == ' ') {
      if (spaced) continue;
      spaced = true;
      out += ' ';
      continue;
    }
    spaced = false;
    out += c;
  }
  out.trim();
  return out;
}

void finishQuiet() {
  if (static_cast<int32_t>(g_holdUntil - millis()) > 0) {
    g_speakUntil = g_holdUntil;
    return;
  }
  setPhase(CenterPhase::Rest);
}

void say(const String& text, bool exactVoice) {
  if (text.isEmpty()) {
    logLine("voice: nothing to say");
    finishQuiet();
    return;
  }
  const int volume = settingsVolume();
  if (volume != g_appliedVolume) applyVolume(volume);
  if (!ensureVoice(settingsVoice(), exactVoice)) {
    logLine(exactVoice ? "voice: test voice is not on the module" : "voice: no speech voice");
    finishQuiet();
    return;
  }
  g_module.melotts.inference(g_tts, text, 0);
  const uint32_t ms = text.length() * 90u;
  g_speakUntil = millis() + (ms < 1200u ? 1200u : ms);
  setPhase(CenterPhase::Speak);
  String shown = text;
  if (shown.length() > 120) shown = shown.substring(0, 120);
  logf("voice: saying %s\n", shown.c_str());
}

void dropReply() {
  g_raw = "";
  g_answer = "";
  g_haveAnswer = false;
}

bool idle() {
  if (g_haveAnswer || g_raw.length() || g_speakUntil) return false;
  return static_cast<CenterPhase>(g_phase.load()) == CenterPhase::Rest;
}

String setupWhisper(SpeechHear hear) {
  JsonDocument doc;
  const char* pack = hearPack(hear);
  String requestId = String("whisper_") + pack;
  requestId.replace("-", "_");
  doc["request_id"] = requestId;
  doc["work_id"] = "whisper";
  doc["action"] = "setup";
  doc["object"] = "whisper.setup";
  doc["data"]["model"] = pack;
  doc["data"]["response_format"] = "asr.utf-8";
  doc["data"]["language"] = "en";
  doc["data"]["enoutput"] = true;
  JsonArray input = doc["data"]["input"].to<JsonArray>();
  input.add("sys.pcm");
  input.add(g_kws);
  if (!g_vad.isEmpty()) input.add(g_vad);
  String cmd;
  serializeJson(doc, cmd);
  // Small takes longer than the library's 10 second setup wait.
  const UnitReply reply = askUnit(cmd, requestId.c_str(), 25000);
  if (!reply.workId.isEmpty()) logf("voice: recognizer %s\n", pack);
  return reply.workId;
}

bool openZipformer() {
  logLine("voice: loading the streaming recognizer");
  exitUnit(g_asr, "hear_exit");
  g_asr = "";
  m5_module_llm::ApiAsrSetupConfig_t asr;
  asr.input = {"sys.pcm", g_kws};
  const String id = g_module.asr.setup(asr, "asr_setup", "en_US");
  if (id.isEmpty()) return false;
  g_asr = id;
  g_hearWhisper = false;
  logf("voice: speech to text ready %s\n", g_asr.c_str());
  return true;
}

bool openHear(SpeechHear hear) {
  logf("voice: loading %s\n", settingsHearName(hear));
  exitUnit(g_asr, "hear_exit");
  g_asr = "";
  const String id = setupWhisper(hear);
  if (id.isEmpty()) {
    logf("voice: %s is not on the module\n", settingsHearName(hear));
    return false;
  }
  g_asr = id;
  g_loadedHear = hear;
  g_hearWhisper = true;
  logf("voice: speech to text ready %s\n", g_asr.c_str());
  return true;
}

bool ensureHear(SpeechHear want) {
  if (g_hearWhisper && !g_asr.isEmpty() && want == g_loadedHear) return true;
  const uint8_t epoch = settingsHearEpoch();
  if (g_hearFailed && want == g_failedHear && epoch == g_hearEpoch && !g_asr.isEmpty()) return true;
  LoadBar loading(VoiceLoad::Hear);
  if (openHear(want)) {
    g_hearFailed = false;
    return true;
  }
  const SpeechHear order[3] = {SpeechHear::Small, SpeechHear::Base, SpeechHear::Tiny};
  for (SpeechHear other : order) {
    if (other == want) continue;
    if (openHear(other)) {
      g_hearFailed = true;
      g_failedHear = want;
      g_hearEpoch = epoch;
      return true;
    }
  }
  if (openZipformer()) {
    g_hearFailed = true;
    g_failedHear = want;
    g_hearEpoch = epoch;
    return true;
  }
  g_hearFailed = true;
  g_failedHear = want;
  g_hearEpoch = epoch;
  return false;
}

bool setupChain() {
  markBoot(VoiceBoot::Reset, "voice: resetting the module");
  g_module.sys.reset(true);
  logLine("voice: reset done");

  markBoot(VoiceBoot::Audio, "voice: setting up audio");
  m5_module_llm::ApiAudioSetupConfig_t audio;
  audio.playVolume = settingsVolume() / 100.0f;
  g_audio = g_module.audio.setup(audio);
  if (g_audio.isEmpty()) {
    logLine("voice: audio setup failed");
    return false;
  }
  // The library setup uses a command this audio unit ignores. The loop sends
  // the saved level with the playback setup below.
  g_appliedVolume = -1;
  logLine("voice: audio ready");

  markBoot(VoiceBoot::Wake, "voice: setting up wake words");
  // Same call as the firmware that heard these phrases. The module splits this
  // list on newlines. A later JSON array with boost and threshold marks did not.
  m5_module_llm::ApiKwsSetupConfig_t kws;
  kws.kws = "TINY ARCANE\nHEY TINY\nHI TINY\nHEY ARCANE\nHI ARCANE";
  // The module's own wake sound is a fixed male "Hi". The selected voice says it instead.
  kws.setParam("enwake_audio", false);
  g_kws = g_module.kws.setup(kws, "kws_setup", "en_US");
  if (g_kws.isEmpty()) {
    logLine("voice: wake-word setup failed");
    return false;
  }
  logf("voice: wake words ready %s\n", g_kws.c_str());
  logLine("voice: wake words are Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, Hi Arcane");

  markBoot(VoiceBoot::Speech, "voice: setting up speech to text");
  m5_module_llm::ApiVadSetupConfig_t vad;
  vad.enoutput = true;
  // The detector stays asleep until the wake word, then marks the question.
  // Left on the open microphone, it was closing on silence and Whisper
  // returned a blank clip before the question was spoken.
  vad.input = {"sys.pcm", g_kws};
  g_vad = g_module.vad.setup(vad, "vad_setup");
  if (g_vad.isEmpty()) logLine("voice: speech activity setup failed");
  else logf("voice: speech activity ready %s\n", g_vad.c_str());
  if (!ensureHear(settingsHear())) {
    logLine("voice: speech setup failed");
    return false;
  }

  markBoot(VoiceBoot::Model, "voice: setting up the model");
  const SpeechModel savedModel = settingsModel();
  const SpeechModel otherModel =
      savedModel == SpeechModel::Qwen3 ? SpeechModel::Qwen25 : SpeechModel::Qwen3;
  if (!openModel(savedModel)) {
    if (!openModel(otherModel)) {
      logLine("voice: model setup failed");
      return false;
    }
    g_modelFailed = true;
    g_failedModel = savedModel;
    g_modelEpoch = settingsModelEpoch();
  }

  markBoot(VoiceBoot::Speak, "voice: setting up speech");
  const SpeechVoice savedVoice = settingsVoice();
  if (openVoice(savedVoice)) return true;
  const bool american = savedVoice != SpeechVoice::American && openVoice(SpeechVoice::American);
  const bool neutral = !american && savedVoice != SpeechVoice::Neutral && openVoice(SpeechVoice::Neutral);
  if (american || neutral) {
    g_voiceFailed = true;
    g_failedVoice = savedVoice;
    g_voiceEpoch = settingsVoiceEpoch();
    return true;
  }
  logLine("voice: speech output setup failed");
  return false;
}

// The module sends the whole phrase so far on every update, not just the new words.
void rememberHeard(const String& delta) {
  String piece = delta;
  piece.trim();
  if (!piece.length()) return;
  g_heard = piece;
}

void sendBare(const String& workId, const char* action, const char* requestId);

bool fillerPhrase(const String& text) {
  String words = text;
  words.trim();
  words.toLowerCase();
  while (words.length() && (words.endsWith(".") || words.endsWith("!") || words.endsWith("?") ||
                            words.endsWith(","))) {
    words.remove(words.length() - 1);
    words.trim();
  }
  String flat = words;
  flat.replace("[", "");
  flat.replace("]", "");
  flat.replace("_", "");
  flat.replace(" ", "");
  if (flat == "blankaudio" || flat == "nospeech") return true;
  return words == "ah" || words == "oh" || words == "uh" || words == "um" || words == "hmm" ||
         words == "hi" || words == "hey" || words == "hello";
}

int estimateTokens(const String& text) {
  int words = 0;
  bool inWord = false;
  for (unsigned i = 0; i < text.length(); ++i) {
    const char c = text[i];
    const bool word = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (word && !inWord) words++;
    inWord = word;
  }
  return words + words / 4 + 1;
}

String firstWords(const String& text, int maxWords) {
  String out;
  int words = 0;
  bool inWord = false;
  for (unsigned i = 0; i < text.length(); ++i) {
    const char c = text[i];
    const bool gap = c == ' ' || c == '\n' || c == '\r' || c == '\t';
    if (!gap) {
      if (!inWord) {
        words++;
        if (words > maxWords) break;
        if (out.length()) out += ' ';
      }
      inWord = true;
      out += c;
    } else {
      inWord = false;
    }
  }
  return out;
}

void forgetConversation() {
  g_modelJob = 0;
  g_resumeQuestion = false;
  g_pendingQuestion = "";
  g_lastUser = "";
  if (g_history.isEmpty()) return;
  g_history = "";
  logLine("voice: conversation cleared");
}

void rememberTurn(const String& user, const String& answer) {
  if (user.isEmpty() || answer.isEmpty()) return;
  g_history += "User: ";
  g_history += user;
  g_history += "\nArcane: ";
  g_history += answer;
  g_history += "\n";
  if (g_history.length() > 600) g_history = g_history.substring(g_history.length() - 600);
}

int promptTokens(const String& question) {
  return kSystemTokens + estimateTokens(g_history) + estimateTokens(question) + 8;
}

void trimHistoryForSummary() {
  while (estimateTokens(g_history) > 60 && g_history.length() > 40) {
    const int nl = g_history.indexOf('\n');
    if (nl < 0) {
      g_history = g_history.substring(g_history.length() / 2);
      break;
    }
    g_history = g_history.substring(nl + 1);
  }
}

void clipCopy(char* dest, size_t max, const String& src) {
  size_t n = 0;
  while (n + 1 < max && n < src.length()) {
    char c = src[n];
    if (c == '\r') c = ' ';
    dest[n] = c;
    n++;
  }
  dest[n] = '\0';
}

void splitStream(const String& raw, String& thought, String& answer) {
  String lower = raw;
  lower.toLowerCase();
  const int open = lower.indexOf("<think>");
  const int close = lower.lastIndexOf("</think>");
  if (open >= 0 && close >= open) {
    thought = raw.substring(open + 7, close);
    answer = raw.substring(close + 8);
  } else if (open >= 0) {
    thought = raw.substring(open + 7);
    answer = "";
  } else {
    thought = "";
    answer = raw;
  }
  thought.trim();
  answer.trim();
}

void publishPhone(const char* phase, const String& user, const String& thought, const String& answer,
                   bool nextGen) {
  char thoughtBuf[160];
  char answerBuf[200];
  char userBuf[121];
  clipCopy(userBuf, sizeof(userBuf), user);
  clipCopy(thoughtBuf, sizeof(thoughtBuf), thought);
  clipCopy(answerBuf, sizeof(answerBuf), answer);
  portENTER_CRITICAL(&g_phoneMux);
  memcpy(g_pubUser, userBuf, sizeof(g_pubUser));
  memcpy(g_pubThought, thoughtBuf, sizeof(g_pubThought));
  memcpy(g_pubAnswer, answerBuf, sizeof(g_pubAnswer));
  snprintf(g_pubPhase, sizeof(g_pubPhase), "%s", phase);
  if (nextGen) g_pubGen++;
  portEXIT_CRITICAL(&g_phoneMux);
}

void sendQuestion(const String& question) {
  g_lastUser = question;
  String prompt;
  if (!g_history.isEmpty()) {
    prompt = g_history;
    if (!prompt.endsWith("\n")) prompt += "\n";
  }
  prompt += "User: ";
  prompt += question;
  prompt += "\n /no_think";
  logf("voice: heard %s\n", question.c_str());
  g_raw = "";
  g_modelJob = 1;
  g_module.llm.inference(g_llm, prompt);
  setPhase(CenterPhase::Think);
}

void askQuestion(const String& question) {
  if (question.isEmpty()) return;
  if (!g_history.isEmpty() && promptTokens(question) >= kCompressAt) {
    trimHistoryForSummary();
    g_pendingQuestion = question;
    g_resumeQuestion = false;
    g_modelJob = 2;
    String job = "Summarize the conversation in 5 to 10 words:\n";
    job += g_history;
    job += "\n /no_think";
    logLine("voice: compressing the conversation");
    g_raw = "";
    g_module.llm.inference(g_llm, job);
    setPhase(CenterPhase::Think);
    return;
  }
  sendQuestion(question);
}

void armFollow() {
  g_follow = true;
  g_holdListen = true;
  g_relisten = 0;
  g_heardSpeech = false;
  g_decodeUntil = 0;
  g_listenUntil = (g_speakUntil ? g_speakUntil : millis()) + listenMs();
}

void listenAgain() {
  g_heard = "";
  g_ask = false;
  g_heardSpeech = false;
  g_decodeUntil = 0;
  sendBare(g_vad, "work", "vad_again");
  sendBare(g_asr, "work", "asr_again");
  setPhase(CenterPhase::Listen);
}

void onAsr(const String& raw) {
  JsonDocument doc;
  if (deserializeJson(doc, raw)) return;
  String delta;
  bool finish = false;
  if (doc["data"].is<JsonObject>()) {
    delta = doc["data"]["delta"].as<String>();
    finish = doc["data"]["finish"].as<bool>();
  } else {
    delta = doc["data"].as<String>();
    finish = true;
  }
  rememberHeard(delta);
  if (!finish) {
    setPhase(CenterPhase::Listen);
    return;
  }
  g_heard.trim();
  if (!g_heard.length() || fillerPhrase(g_heard)) {
    if (g_heard.length()) logf("voice: ignored %s\n", g_heard.c_str());
    if (g_holdListen && g_relisten < 2) {
      g_relisten++;
      g_listenUntil = millis() + listenMs();
      listenAgain();
      logLine(g_follow ? "voice: listening to continue" : "voice: listening for the question");
      return;
    }
    // The main loop closes this window, pauses recognition, and forgets the topic.
    g_heard = "";
    g_heardSpeech = false;
    g_decodeUntil = 0;
    g_listenUntil = millis() - 1;
    return;
  }
  if (g_heard.length() > 160) g_heard = g_heard.substring(0, 160);
  g_holdListen = false;
  g_listenUntil = 0;
  g_ask = true;
  setPhase(CenterPhase::Think);
}

void onLlm(const String& raw) {
  JsonDocument doc;
  if (deserializeJson(doc, raw)) return;
  String delta;
  bool finish = false;
  if (doc["data"].is<JsonObject>()) {
    delta = doc["data"]["delta"].as<String>();
    finish = doc["data"]["finish"].as<bool>();
  } else {
    delta = doc["data"].as<String>();
    finish = true;
  }
  if (delta.length() && g_raw.length() < 600) {
    g_raw += delta;
    setPhase(CenterPhase::Think);
  }
  if (!finish) return;
  if (g_modelJob == 2) {
    const String summary = firstWords(spokenAnswer(g_raw), kSummaryWords);
    g_raw = "";
    g_modelJob = 0;
    if (summary.isEmpty()) g_history = "";
    else g_history = "Earlier: " + summary + "\n";
    logf("voice: conversation is now %s\n", summary.length() ? summary.c_str() : "(cleared)");
    g_resumeQuestion = !g_pendingQuestion.isEmpty();
    return;
  }
  if (g_modelJob != 1) {
    g_raw = "";
    return;
  }
  g_modelJob = 0;
  g_answer = spokenAnswer(g_raw);
  g_raw = "";
  g_haveAnswer = true;
}

void sendBare(const String& workId, const char* action, const char* requestId) {
  if (workId.isEmpty()) return;
  JsonDocument doc;
  doc["request_id"] = requestId;
  doc["work_id"] = workId;
  doc["action"] = action;
  String cmd;
  serializeJson(doc, cmd);
  askUnit(cmd, requestId, 1200);
}

void cutTurn() {
  g_quiet = true;
  g_holdUntil = 0;
  g_speakUntil = 0;
  g_holdListen = false;
  g_listenUntil = 0;
  g_decodeUntil = 0;
  g_heardSpeech = false;
  g_relisten = 0;
  g_follow = false;
  g_preview.store(0);
  dropReply();
  g_heard = "";
  g_ask = false;
  g_phoneTurn = false;
  g_phoneReq.store(0);
  forgetConversation();
  setPhase(CenterPhase::Rest);
  logLine("voice: stop");
  // Drop the speaker buffer. Pause speech-to-text so a noise is not taken as the
  // question. The next wake opens it. This module's model and speech voice have
  // no pause or resume action.
  sendBare(g_audio, "queue_play_stop", "audio_queue_stop");
  sendBare(g_audio, "play_stop", "audio_play_stop");
  sendBare(g_asr, "pause", "asr_pause");
  sendBare(g_llm, "pause", "llm_pause");
}

bool isSpeech(const String& id, const String& object) {
  return sameUnit(id, g_asr) || object.startsWith("asr") || object.startsWith("whisper");
}

bool isModel(const String& id, const String& object) {
  return sameUnit(id, g_llm) || object.startsWith("llm");
}

void handle(const m5_module_llm::ResponseMsg_t& msg) {
  static int logged = 0;
  const bool wake = sameUnit(msg.work_id, g_kws) || msg.object.startsWith("kws");
  const bool speech = isSpeech(msg.work_id, msg.object);
  const bool model = isModel(msg.work_id, msg.object);
  const bool activity = sameUnit(msg.work_id, g_vad) || msg.object.startsWith("vad");
  if (!activity && logged < 24) {
    logf("voice: msg %s %s\n", msg.work_id.c_str(), msg.object.c_str());
    logged++;
  }
  if (activity) {
    if (!g_holdListen || g_quiet) return;
    if (g_phase.load() == static_cast<uint8_t>(CenterPhase::Speak)) return;
    JsonDocument doc;
    bool active = true;
    if (!deserializeJson(doc, msg.raw_msg) && doc["data"].is<bool>()) active = doc["data"].as<bool>();
    if (active) {
      if (!g_heardSpeech) logLine("voice: question started");
      g_heardSpeech = true;
      g_decodeUntil = 0;
    } else if (g_heardSpeech) {
      g_decodeUntil = millis() + kDecodeWaitMs;
    }
    return;
  }
  if (wake) {
    JsonDocument doc;
    if (!deserializeJson(doc, msg.raw_msg) && doc["data"].is<bool>() && !doc["data"].as<bool>()) return;
    forgetConversation();
    g_quiet = false;
    g_speakUntil = 0;
    dropReply();
    g_heard = "";
    g_ask = false;
    g_follow = false;
    g_greet = true;
    g_holdListen = true;
    g_listenUntil = 0;
    g_decodeUntil = 0;
    g_heardSpeech = false;
    g_relisten = 0;
    setPhase(CenterPhase::Listen);
    return;
  }
  if (g_quiet) return;
  // Speech updates belong to the wake that just opened the listen window.
  if (speech) {
    if (!g_holdListen) return;
    onAsr(msg.raw_msg);
    return;
  }
  if (model) onLlm(msg.raw_msg);
}

void voiceTask(void*) {
  const int rxd = M5.getPin(m5::pin_name_t::port_c_rxd);
  const int txd = M5.getPin(m5::pin_name_t::port_c_txd);
  logf("voice: uart rx %d tx %d\n", rxd, txd);
  Serial2.begin(115200, SERIAL_8N1, rxd, txd);
  settingsUartReady();
  g_module.begin(&Serial2);

  markBoot(VoiceBoot::Wait, "voice: waiting for the module");
  if (!waitForModule()) {
    logLine("voice: module not found");
    finishBoot(false);
    vTaskDelete(nullptr);
    return;
  }
  logf("voice: module connected %s\n", g_module.sys.version().c_str());
  if (!setupChain()) {
    finishBoot(false);
    vTaskDelete(nullptr);
    return;
  }
  finishBoot(true);
  logLine("voice: hear loop");

  uint32_t nextBeat = millis() + 20000;
  for (;;) {
    if (g_stop.exchange(0)) cutTurn();
    if (g_phoneReq.load() == 1 && idle()) {
      g_phoneReq.store(2);
      g_phoneSince = millis();
      g_phoneTurn = true;
      g_thought = "";
      publishPhone("think", g_phoneIn, "", "", false);
      askQuestion(g_phoneIn);
    } else if (g_phoneReq.load() == 2) {
      String thought;
      String answer;
      splitStream(g_raw, thought, answer);
      if (thought.isEmpty()) thought = g_thought;
      publishPhone("think", g_phoneIn, thought, answer, false);
      if (g_phoneSince && static_cast<int32_t>(millis() - g_phoneSince) > 45000) {
        g_phoneTurn = false;
        g_phoneReq.store(0);
        publishPhone("ready", g_phoneIn, "", "Tiny Arcane did not answer.", true);
        setPhase(CenterPhase::Rest);
        logLine("voice: phone question timed out");
      }
    } else if (g_phoneReq.load() == 3 && g_phoneSince &&
               static_cast<int32_t>(millis() - g_phoneSince) > 8000) {
      g_phoneReq.store(0);
    }
    const int volume = settingsVolume();
    if (volume != g_appliedVolume) applyVolume(volume);
    if (g_resumeQuestion) {
      g_resumeQuestion = false;
      const String question = g_pendingQuestion;
      g_pendingQuestion = "";
      sendQuestion(question);
    } else if (g_haveAnswer) {
      g_haveAnswer = false;
      const String text = g_answer;
      g_answer = "";
      if (g_phoneTurn) {
        g_phoneTurn = false;
        publishPhone("speak", g_lastUser, g_thought, text, true);
        g_phoneReq.store(3);
        g_phoneSince = millis();
        setPhase(CenterPhase::Speak);
        g_speakUntil = millis() + 2500;
        if (!text.isEmpty()) rememberTurn(g_lastUser, text);
        logLine("voice: phone will speak");
      } else if (!g_quiet) {
        say(text, false);
        if (!text.isEmpty() && g_phase.load() == static_cast<uint8_t>(CenterPhase::Speak)) {
          rememberTurn(g_lastUser, text);
          armFollow();
        }
      } else {
        finishQuiet();
      }
    } else if (g_greet) {
      g_greet = false;
      g_follow = false;
      say("Hi.", false);
      g_listenUntil = (g_speakUntil ? g_speakUntil : millis()) + listenMs();
    } else if (g_ask) {
      g_ask = false;
      const String question = g_heard;
      g_heard = "";
      askQuestion(question);
    } else if (g_preview.load() && idle()) {
      g_preview.store(0);
      say("Hi. This is Tiny Arcane.", true);
    } else if (idle()) {
      ensureHear(settingsHear());
      const SpeechModel want = settingsModel();
      if (want != g_loadedModel || g_llm.isEmpty()) ensureModel(want);
      // Load a new voice while idle. Doing it on the wake greeting holds
      // Listening for the whole pack load, and the question is missed.
      ensureVoice(settingsVoice(), false);
    }
    g_module.update();
    for (auto& msg : g_module.msg.responseMsgList) handle(msg);
    g_module.msg.responseMsgList.clear();
    if (g_speakUntil && static_cast<int32_t>(millis() - g_speakUntil) >= 0) {
      g_speakUntil = 0;
      if (g_phase.load() == static_cast<uint8_t>(CenterPhase::Speak)) {
        if (g_holdListen) {
          if (!g_listenUntil) g_listenUntil = millis() + listenMs();
          if (g_vad.isEmpty() && g_hearWhisper) {
            g_heardSpeech = true;
            g_decodeUntil = g_listenUntil + kDecodeWaitMs;
          }
          setPhase(CenterPhase::Listen);
          logLine(g_follow ? "voice: listening to continue" : "voice: listening for the question");
        } else {
          setPhase(CenterPhase::Rest);
        }
      }
    }
    if (g_holdListen && g_heard.isEmpty() && !g_ask) {
      const bool startMissed = g_listenUntil && !g_heardSpeech &&
                               static_cast<int32_t>(millis() - g_listenUntil) >= 0;
      const bool decodeMissed = g_heardSpeech && g_decodeUntil &&
                                static_cast<int32_t>(millis() - g_decodeUntil) >= 0;
      if (startMissed || decodeMissed) {
        const bool continuing = g_follow;
        g_holdListen = false;
        g_follow = false;
        g_listenUntil = 0;
        g_decodeUntil = 0;
        g_heardSpeech = false;
        forgetConversation();
        sendBare(g_asr, "pause", "asr_pause");
        setPhase(CenterPhase::Rest);
        logLine(continuing ? "voice: follow-up ended" : "voice: no question");
      }
    }
    if (g_phase.load() == static_cast<uint8_t>(CenterPhase::Rest) &&
        static_cast<int32_t>(millis() - nextBeat) >= 0) {
      logLine("voice: still waiting for a wake word");
      nextBeat = millis() + 20000;
    }
    delay(10);
  }
}

}  // namespace

void voiceStart() {
  xTaskCreatePinnedToCore(voiceTask, "voice", 32768, nullptr, 1, nullptr, 0);
}

void voiceStop() { g_stop.store(1); }

void voicePreview() {
  logLine("voice: test");
  g_preview.store(1);
}

VoiceLoadInfo voiceLoad() {
  VoiceLoadInfo info;
  info.kind = static_cast<VoiceLoad>(g_load.load());
  info.sinceMs = g_loadSince.load();
  info.ready = false;
  if (info.kind != VoiceLoad::None) return info;
  const uint32_t done = g_loadDone.load();
  if (done && static_cast<int32_t>(millis() - done) < 700) {
    info.ready = true;
    info.sinceMs = done;
  }
  return info;
}

CenterPhase voicePhase() {
  return static_cast<CenterPhase>(g_phase.load());
}

bool voicePhoneAsk(const char* text) {
  if (!text || text[0] == '\0') return false;
  const uint8_t state = g_phoneReq.load();
  if (state == 1 || state == 2) return false;
  size_t n = 0;
  while (text[n] && n + 1 < sizeof(g_phoneIn)) {
    g_phoneIn[n] = text[n];
    n++;
  }
  g_phoneIn[n] = '\0';
  while (n && (g_phoneIn[n - 1] == ' ' || g_phoneIn[n - 1] == '\n')) {
    g_phoneIn[--n] = '\0';
  }
  if (!g_phoneIn[0]) return false;
  g_phoneReq.store(1);
  logf("voice: phone asked %s\n", g_phoneIn);
  return true;
}

PhoneTurn voicePhoneTurn() {
  PhoneTurn turn;
  portENTER_CRITICAL(&g_phoneMux);
  memcpy(turn.phase, g_pubPhase, sizeof(turn.phase));
  memcpy(turn.user, g_pubUser, sizeof(turn.user));
  memcpy(turn.thought, g_pubThought, sizeof(turn.thought));
  memcpy(turn.answer, g_pubAnswer, sizeof(turn.answer));
  turn.gen = g_pubGen;
  portEXIT_CRITICAL(&g_phoneMux);
  const uint8_t state = g_phoneReq.load();
  turn.busy = state == 1 || state == 2;
  turn.active = state != 0;
  return turn;
}

VoiceBootInfo voiceBoot() {
  VoiceBootInfo info;
  info.step = static_cast<VoiceBoot>(g_boot.load());
  info.settled = g_bootSettled.load() != 0;
  info.ok = g_bootOk.load() != 0;
  return info;
}

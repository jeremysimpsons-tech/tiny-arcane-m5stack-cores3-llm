#include "voice.h"

#include "log.h"
#include "settings.h"

#include <M5ModuleLLM.h>
#include <M5Unified.h>
#include <ArduinoJson.h>

#include <atomic>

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
String g_asr;
String g_llm;
String g_audio;
String g_tts;
std::atomic<uint8_t> g_stop{0};
bool g_quiet = false;
uint32_t g_speakUntil = 0;
uint32_t g_holdUntil = 0;
int g_spoken = 0;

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

UnitReply askUnit(const String& cmd, const char* requestId, uint32_t timeoutMs) {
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
    logf("voice: %s error %d %s\n", requestId, reply.code, reply.message.c_str());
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
  JsonArray input = doc["data"]["input"].to<JsonArray>();
  input.add(g_llm);
  input.add(g_kws);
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
  config.max_token_len = 48;
  config.input = {g_asr, g_kws};
  config.enkws = true;
  config.setParam("enable_thinking", false);
  return g_module.llm.setup(config);
}

bool setupChain() {
  markBoot(VoiceBoot::Reset, "voice: resetting the module");
  g_module.sys.reset(true);
  logLine("voice: reset done");

  markBoot(VoiceBoot::Audio, "voice: setting up audio");
  g_audio = g_module.audio.setup();
  if (g_audio.isEmpty()) {
    logLine("voice: audio setup failed");
    return false;
  }
  logLine("voice: audio ready");

  markBoot(VoiceBoot::Wake, "voice: setting up wake words");
  // Same call as the firmware that heard these phrases. The module splits this
  // list on newlines. A later JSON array with boost and threshold marks did not.
  m5_module_llm::ApiKwsSetupConfig_t kws;
  kws.kws = "TINY ARCANE\nHEY TINY\nHI TINY\nHEY ARCANE\nHI ARCANE";
  g_kws = g_module.kws.setup(kws, "kws_setup", "en_US");
  if (g_kws.isEmpty()) {
    logLine("voice: wake-word setup failed");
    return false;
  }
  logf("voice: wake words ready %s\n", g_kws.c_str());
  logLine("voice: wake words are Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, Hi Arcane");

  markBoot(VoiceBoot::Speech, "voice: setting up speech to text");
  m5_module_llm::ApiAsrSetupConfig_t asr;
  asr.input = {"sys.pcm", g_kws};
  g_asr = g_module.asr.setup(asr, "asr_setup", "en_US");
  if (g_asr.isEmpty()) {
    logLine("voice: speech unit unavailable, trying whisper");
    m5_module_llm::ApiWhisperSetupConfig_t whisper;
    whisper.language = "en";
    whisper.input = {"sys.pcm", g_kws};
    g_asr = g_module.whisper.setup(whisper, "whisper_setup", "en_US");
  }
  if (g_asr.isEmpty()) {
    logLine("voice: speech setup failed");
    return false;
  }
  logf("voice: speech to text ready %s\n", g_asr.c_str());

  markBoot(VoiceBoot::Model, "voice: loading qwen3-0.6B");
  g_llm = setupLlm("qwen3-0.6B-ax630c");
  if (g_llm.isEmpty()) {
    logLine("voice: qwen3-0.6B unavailable, trying the factory model");
    g_llm = setupLlm("qwen2.5-0.5B-prefill-20e");
  }
  if (g_llm.isEmpty()) {
    logLine("voice: model setup failed");
    return false;
  }
  logf("voice: model ready %s\n", g_llm.c_str());

  markBoot(VoiceBoot::Speak, "voice: setting up American English speech");
  const char* voices[] = {"melotts-en-us", "melotts-en-default"};
  const uint32_t waits[] = {45000, 30000};
  for (int i = 0; i < 2; ++i) {
    logf("voice: trying speech %s\n", voices[i]);
    g_tts = setupSpeechUnit("melotts", "melotts.setup", voices[i], waits[i]);
    if (!g_tts.isEmpty()) return true;
  }
  logLine("voice: speech output setup failed");
  return false;
}

void onAsr(const String& raw) {
  JsonDocument doc;
  if (deserializeJson(doc, raw)) return;
  if (doc["data"].is<JsonObject>()) {
    const String delta = doc["data"]["delta"].as<String>();
    const bool finish = doc["data"]["finish"].as<bool>();
    if (!finish) {
      setPhase(CenterPhase::Listen);
      return;
    }
    setPhase(delta.length() ? CenterPhase::Think : CenterPhase::Rest);
    return;
  }
  const String text = doc["data"].as<String>();
  setPhase(text.length() ? CenterPhase::Think : CenterPhase::Rest);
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
  if (delta.length()) {
    g_spoken += delta.length();
    setPhase(CenterPhase::Speak);
  }
  if (finish) {
    const uint32_t ms = g_spoken * 90u;
    g_speakUntil = millis() + (ms < 1200u ? 1200u : ms);
    g_spoken = 0;
    setPhase(CenterPhase::Speak);
  }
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
  g_spoken = 0;
  setPhase(CenterPhase::Rest);
  logLine("voice: stop");
  // Drop the speaker buffer first. This closes playback only. The microphone stays up.
  sendBare(g_audio, "queue_play_stop", "audio_queue_stop");
  sendBare(g_audio, "play_stop", "audio_play_stop");
  sendBare(g_asr, "pause", "asr_pause");
  sendBare(g_llm, "pause", "llm_pause");
  sendBare(g_tts, "pause", "tts_pause");
  sendBare(g_asr, "work", "asr_work");
  sendBare(g_llm, "work", "llm_work");
  sendBare(g_tts, "work", "tts_work");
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
  if (logged < 24) {
    logf("voice: msg %s %s\n", msg.work_id.c_str(), msg.object.c_str());
    logged++;
  }
  if (wake) {
    JsonDocument doc;
    if (!deserializeJson(doc, msg.raw_msg) && doc["data"].is<bool>() && !doc["data"].as<bool>()) return;
    g_quiet = false;
    g_speakUntil = 0;
    g_spoken = 0;
    setPhase(CenterPhase::Listen);
    return;
  }
  if (g_quiet) return;
  if (speech) {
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
    g_module.update();
    for (auto& msg : g_module.msg.responseMsgList) handle(msg);
    g_module.msg.responseMsgList.clear();
    if (g_speakUntil && static_cast<int32_t>(millis() - g_speakUntil) >= 0) {
      g_speakUntil = 0;
      setPhase(CenterPhase::Rest);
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
  xTaskCreatePinnedToCore(voiceTask, "voice", 24576, nullptr, 1, nullptr, 0);
}

void voiceStop() { g_stop.store(1); }

CenterPhase voicePhase() {
  return static_cast<CenterPhase>(g_phase.load());
}

VoiceBootInfo voiceBoot() {
  VoiceBootInfo info;
  info.step = static_cast<VoiceBoot>(g_boot.load());
  info.settled = g_bootSettled.load() != 0;
  info.ok = g_bootOk.load() != 0;
  return info;
}

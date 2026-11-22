#include "voice.h"

#include <M5ModuleLLM.h>
#include <M5Unified.h>
#include <ArduinoJson.h>

#include <atomic>

namespace {

M5ModuleLLM g_module;
std::atomic<uint8_t> g_phase{static_cast<uint8_t>(CenterPhase::Rest)};

String g_kws;
String g_asr;
String g_llm;
uint32_t g_speakUntil = 0;
int g_spoken = 0;

void setPhase(CenterPhase phase) {
  g_phase.store(static_cast<uint8_t>(phase));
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
    Serial.printf("voice: %s timed out\n", requestId);
    return reply;
  }
  if (reply.code != 0) {
    Serial.printf("voice: %s error %d %s\n", requestId, reply.code, reply.message.c_str());
    reply.workId = "";
  }
  return reply;
}

String setupSpeechUnit(const char* unit, const char* object, const char* model) {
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
  const UnitReply reply = askUnit(cmd, requestId.c_str(), 20000);
  if (!reply.workId.isEmpty()) Serial.printf("voice: speech %s\n", model);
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
  g_module.sys.reset(true);

  if (g_module.audio.setup().isEmpty()) {
    Serial.println("voice: audio setup failed");
    return false;
  }

  m5_module_llm::ApiKwsSetupConfig_t kws;
  kws.kws = "HELLO";
  g_kws = g_module.kws.setup(kws, "kws_setup", "en_US");
  if (g_kws.isEmpty()) {
    Serial.println("voice: wake-word setup failed");
    return false;
  }

  m5_module_llm::ApiAsrSetupConfig_t asr;
  asr.input = {"sys.pcm", g_kws};
  g_asr = g_module.asr.setup(asr, "asr_setup", "en_US");
  if (g_asr.isEmpty()) {
    m5_module_llm::ApiWhisperSetupConfig_t whisper;
    whisper.language = "en";
    whisper.input = {"sys.pcm", g_kws};
    g_asr = g_module.whisper.setup(whisper, "whisper_setup", "en_US");
  }
  if (g_asr.isEmpty()) {
    Serial.println("voice: speech setup failed");
    return false;
  }

  g_llm = setupLlm("qwen3-0.6B-ax630c");
  if (g_llm.isEmpty()) {
    Serial.println("voice: qwen3-0.6B unavailable, trying the factory model");
    g_llm = setupLlm("qwen2.5-0.5B-prefill-20e");
  }
  if (g_llm.isEmpty()) {
    Serial.println("voice: model setup failed");
    return false;
  }

  const char* voices[] = {"melotts-en-us", "melotts-en-default", "single-speaker-english-fast",
                          "single_speaker_english_fast"};
  const char* units[] = {"melotts", "melotts", "tts", "tts"};
  const char* objects[] = {"melotts.setup", "melotts.setup", "tts.setup", "tts.setup"};
  for (int i = 0; i < 4; ++i) {
    if (!setupSpeechUnit(units[i], objects[i], voices[i]).isEmpty()) return true;
  }
  Serial.println("voice: speech output setup failed");
  return false;
}

void onAsr(const String& raw, const String& object) {
  JsonDocument doc;
  if (deserializeJson(doc, raw)) return;
  if (object == "asr.utf-8.stream") {
    const String delta = doc["data"]["delta"].as<String>();
    const bool finish = doc["data"]["finish"].as<bool>();
    if (!finish) {
      setPhase(CenterPhase::Listen);
      return;
    }
    setPhase(delta.length() ? CenterPhase::Think : CenterPhase::Rest);
    return;
  }
  if (object == "asr.utf-8") {
    const String text = doc["data"].as<String>();
    setPhase(text.length() ? CenterPhase::Think : CenterPhase::Rest);
  }
}

void onLlm(const String& raw) {
  JsonDocument doc;
  if (deserializeJson(doc, raw)) return;
  const String delta = doc["data"]["delta"].as<String>();
  const bool finish = doc["data"]["finish"].as<bool>();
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

void handle(const m5_module_llm::ResponseMsg_t& msg) {
  if (msg.work_id == g_kws) {
    g_speakUntil = 0;
    g_spoken = 0;
    setPhase(CenterPhase::Listen);
    return;
  }
  if (msg.work_id == g_asr) {
    onAsr(msg.raw_msg, msg.object);
    return;
  }
  if (msg.work_id == g_llm && msg.object == "llm.utf-8.stream") onLlm(msg.raw_msg);
}

void voiceTask(void*) {
  const int rxd = M5.getPin(m5::pin_name_t::port_c_rxd);
  const int txd = M5.getPin(m5::pin_name_t::port_c_txd);
  Serial.printf("voice: uart rx %d tx %d\n", rxd, txd);
  Serial2.begin(115200, SERIAL_8N1, rxd, txd);
  g_module.begin(&Serial2);

  if (!waitForModule()) {
    Serial.println("voice: module not found");
    vTaskDelete(nullptr);
    return;
  }
  Serial.printf("voice: module %s\n", g_module.sys.version().c_str());
  if (!setupChain()) {
    vTaskDelete(nullptr);
    return;
  }
  Serial.println("voice: ready, say HELLO");

  for (;;) {
    g_module.update();
    for (auto& msg : g_module.msg.responseMsgList) handle(msg);
    g_module.msg.responseMsgList.clear();
    if (g_speakUntil && static_cast<int32_t>(millis() - g_speakUntil) >= 0) {
      g_speakUntil = 0;
      setPhase(CenterPhase::Rest);
    }
    delay(10);
  }
}

}  // namespace

void voiceStart() {
  xTaskCreatePinnedToCore(voiceTask, "voice", 24576, nullptr, 1, nullptr, 0);
}

CenterPhase voicePhase() {
  return static_cast<CenterPhase>(g_phase.load());
}

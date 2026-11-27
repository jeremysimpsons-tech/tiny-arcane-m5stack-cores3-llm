#include "link.h"

#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>
#include <Preferences.h>

#include <cstdio>
#include <cstring>

#include "log.h"
#include "settings.h"
#include "voice.h"

namespace {

constexpr int kPhones = 6;
constexpr int kScanMax = 12;
constexpr uint32_t kCodeLifeMs = 10 * 60 * 1000;

Preferences prefs;
WebServer server(80);
bool ready = false;
bool radioOn = false;
bool uiOpen = false;
bool cameraBusy = false;
int apChannel = 6;

char apSsid[33] = "Tiny Arcane";
char apPass[65] = "arcane-hi";
bool apOn = false;
bool staOn = true;
bool pairOn = true;
bool apHidden = false;
int apMax = 4;

char staSsid[33] = "";
char staPass[65] = "";

char code[8] = "000000";
uint32_t codeAt = 0;
char qrUrl[80] = "";
char houseUrl[80] = "";
char hotspotUrl[80] = "";

struct Phone {
  char token[17];
  char name[16];
};
Phone phones[kPhones];
int phoneCount = 0;

struct Net {
  char ssid[33];
  int rssi;
  bool locked;
};
Net nets[kScanMax];
int netCount = 0;
bool scanAsked = false;
uint32_t scanAt = 0;

void copyText(char* dest, size_t max, const char* src) {
  if (!src) src = "";
  size_t n = 0;
  while (src[n] && n + 1 < max) {
    dest[n] = src[n];
    n++;
  }
  dest[n] = '\0';
}

void makeCode() {
  snprintf(code, sizeof(code), "%06lu", (unsigned long)(esp_random() % 1000000));
  codeAt = millis();
  logf("wifi: code %s\n", code);
}

void loadPhones() {
  phoneCount = prefs.getUChar("pcount", 0);
  if (phoneCount > kPhones) phoneCount = 0;
  for (int i = 0; i < phoneCount; ++i) {
    char key[4] = {'t', (char)('0' + i), 0, 0};
    copyText(phones[i].token, sizeof(phones[i].token), prefs.getString(key, "").c_str());
    key[0] = 'n';
    copyText(phones[i].name, sizeof(phones[i].name), prefs.getString(key, "").c_str());
    if (phones[i].name[0] == '\0') {
      memcpy(phones[i].name, "Phone ", 6);
      phones[i].name[6] = (char)('1' + i);
      phones[i].name[7] = '\0';
    }
  }
}

void savePhones() {
  prefs.putUChar("pcount", (uint8_t)phoneCount);
  for (int i = 0; i < phoneCount; ++i) {
    char key[4] = {'t', (char)('0' + i), 0, 0};
    prefs.putString(key, phones[i].token);
    key[0] = 'n';
    prefs.putString(key, phones[i].name);
  }
}

int findPhone(const char* token) {
  if (!token || token[0] == '\0') return -1;
  for (int i = 0; i < phoneCount; ++i) {
    if (strcmp(phones[i].token, token) == 0) return i;
  }
  return -1;
}

const char* cookieToken() {
  if (!server.hasHeader("Cookie")) return "";
  const String cookie = server.header("Cookie");
  const int at = cookie.indexOf("Pair=");
  if (at < 0) return "";
  static char token[17];
  int n = 0;
  for (int i = at + 5; i < cookie.length() && n < 16; ++i) {
    const char c = cookie.charAt(i);
    if (c == ';' || c == ' ') break;
    token[n++] = c;
  }
  token[n] = '\0';
  return token;
}

void fillUrl(char* dest, size_t max, const IPAddress& ip) {
  if (ip[0] == 0) {
    dest[0] = '\0';
    return;
  }
  snprintf(dest, max, "http://%u.%u.%u.%u/pair?code=%s", ip[0], ip[1], ip[2], ip[3], code);
}

void refreshUrls() {
  houseUrl[0] = '\0';
  hotspotUrl[0] = '\0';
  if (radioOn && linkStaConnected()) fillUrl(houseUrl, sizeof(houseUrl), WiFi.localIP());
  if (radioOn && apOn) fillUrl(hotspotUrl, sizeof(hotspotUrl), WiFi.softAPIP());
  if (hotspotUrl[0]) copyText(qrUrl, sizeof(qrUrl), hotspotUrl);
  else copyText(qrUrl, sizeof(qrUrl), houseUrl);
}

bool startAp() {
  if (!apOn) {
    WiFi.softAPdisconnect(true);
    return true;
  }
  const int channel = apChannel >= 1 && apChannel <= 13 ? apChannel : 6;
  const bool ok = WiFi.softAP(apSsid, apPass, channel, apHidden, apMax);
  logf("wifi: hotspot %s (%s)\n", ok ? "on" : "failed", apSsid);
  return ok;
}

void applyMode() {
  const bool join = staOn && staSsid[0];
  if (apOn && join) WiFi.mode(WIFI_AP_STA);
  else if (apOn) WiFi.mode(WIFI_AP);
  else WiFi.mode(WIFI_STA);
  if (apOn) startAp();
  else WiFi.softAPdisconnect(true);
  if (join) WiFi.begin(staSsid, staPass);
  else WiFi.disconnect(false);
  if (radioOn) server.begin();
  refreshUrls();
}

void startRadio() {
  WiFi.persistent(false);
  WiFi.setHostname("tiny-arcane");
  WiFi.setSleep(false);
  radioOn = true;
  applyMode();
  logf("wifi: radio on, hotspot %s, house %s\n", apOn ? "on" : "off", staOn ? "on" : "off");
}

void stopRadio() {
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  radioOn = false;
  qrUrl[0] = '\0';
  houseUrl[0] = '\0';
  hotspotUrl[0] = '\0';
  logLine("wifi: radio off");
}

void noteScan() {
  const int found = WiFi.scanComplete();
  if (found == WIFI_SCAN_RUNNING) return;
  scanAsked = false;
  if (found < 0) {
    netCount = 0;
    return;
  }
  netCount = 0;
  for (int i = 0; i < found && netCount < kScanMax; ++i) {
    const String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;
    int have = -1;
    for (int j = 0; j < netCount; ++j) {
      if (ssid == nets[j].ssid) have = j;
    }
    const int rssi = WiFi.RSSI(i);
    const bool locked = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    if (have >= 0) {
      if (rssi > nets[have].rssi) nets[have].rssi = rssi;
      continue;
    }
    copyText(nets[netCount].ssid, sizeof(nets[netCount].ssid), ssid.c_str());
    nets[netCount].rssi = rssi;
    nets[netCount].locked = locked;
    netCount++;
  }
  for (int i = 1; i < netCount; ++i) {
    const Net key = nets[i];
    int j = i;
    while (j > 0 && nets[j - 1].rssi < key.rssi) {
      nets[j] = nets[j - 1];
      j--;
    }
    nets[j] = key;
  }
  WiFi.scanDelete();
  logf("wifi: %d networks\n", netCount);
}

const char kStyle[] =
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1,viewport-fit=cover\">"
    "<meta name=\"theme-color\" content=\"#1b1d22\">"
    "<style>"
    "body{margin:0;background:#1b1d22;color:#e7e9ee;font:17px -apple-system,BlinkMacSystemFont,Segoe UI,sans-serif}"
    "main{max-width:520px;margin:0 auto;padding:28px 18px 40px}"
    "p.eyebrow{margin:0;color:#9aa0ab;letter-spacing:.14em;text-transform:uppercase;font-size:12px}"
    "h1{font-size:36px;font-weight:650;margin:8px 0 12px}"
    "p{color:#9aa0ab;line-height:1.4}"
    ".err{color:#e7b3a2}"
    "input.code{width:100%;box-sizing:border-box;margin:18px 0;padding:16px;border-radius:16px;"
    "border:1px solid #3a3e48;background:#252830;color:#e7e9ee;font-size:36px;letter-spacing:.28em;text-align:center}"
    "button.go{width:100%;height:52px;border:0;border-radius:16px;background:#6cb6ff;color:#0e1218;"
    "font:700 18px -apple-system,BlinkMacSystemFont,Segoe UI,sans-serif}"
    "#hello{position:fixed;inset:0;display:flex;align-items:center;justify-content:center;background:#1b1d22;z-index:3}"
    "#hello[hidden],#set[hidden]{display:none}"
    "#app{display:flex;flex-direction:column;height:100dvh}"
    "#app[hidden]{display:none}"
    "header{padding:18px 18px 8px}"
    "#log{flex:1;overflow:auto;padding:8px 18px 12px}"
    ".me,.ar{max-width:85%;margin:8px 0;padding:12px 14px;border-radius:16px;line-height:1.35}"
    ".me{margin-left:auto;background:#6cb6ff;color:#0e1218}"
    ".ar{background:#252830}"
    "details{color:#9aa0ab;margin-bottom:6px}"
    "summary{cursor:pointer}"
    "form{display:flex;gap:8px;padding:8px 18px calc(12px + env(safe-area-inset-bottom))}"
    "form input{flex:1;border:1px solid #3a3e48;background:#252830;color:#e7e9ee;border-radius:14px;padding:12px 14px;font:17px -apple-system,sans-serif}"
    "form button,nav button,.choice{border:0;border-radius:14px;background:#6cb6ff;color:#0e1218;font:700 16px -apple-system,sans-serif}"
    "form button{padding:0 16px}"
    "nav{display:flex;gap:8px;padding:0 18px 8px}"
    "nav button{flex:1;height:40px;background:#252830;color:#e7e9ee}"
    "nav button.on{background:#6cb6ff;color:#0e1218}"
    "#set{padding:8px 18px 24px}"
    ".choice{margin:6px 6px 0 0;padding:10px 14px;background:#252830;color:#e7e9ee}"
    ".choice.on{background:#6cb6ff;color:#0e1218}"
    "</style>";

void sendPage(bool paired, const char* name, const char* error, bool ready = false) {
  String html;
  html.reserve(paired ? 7000 : 1600);
  html += "<!DOCTYPE html><html><head><title>Tiny Arcane</title>";
  html += kStyle;
  html += "</head><body>";
  if (!paired) {
    html += "<main><p class=\"eyebrow\">Tiny Arcane</p><h1>Pair</h1>"
            "<p>Enter the code on the Tiny Arcane screen.</p>";
    if (error && error[0]) {
      html += "<p class=\"err\">";
      html += error;
      html += "</p>";
    }
    html += "<form method=\"post\" action=\"/pair\"><input class=\"code\" name=\"code\" inputmode=\"numeric\" "
            "autocomplete=\"one-time-code\" maxlength=\"6\" required autofocus>"
            "<button class=\"go\" type=\"submit\">Pair</button></form></main>";
  } else {
    html += ready ? "<div id=\"hello\">" : "<div id=\"hello\" hidden>";
    html += "<main><p class=\"eyebrow\">Tiny Arcane</p><h1>Paired</h1><p>";
    html += name;
    html += " can talk to this device.</p></main></div>";
    html += ready ? "<div id=\"app\" hidden>" : "<div id=\"app\">";
    html += "<header><p class=\"eyebrow\">Tiny Arcane</p><h1>Chat</h1></header>"
            "<div id=\"log\"></div>"
            "<form id=\"say\"><input id=\"text\" placeholder=\"Message\" autocomplete=\"off\">"
            "<button type=\"submit\">Send</button></form>"
            "<nav><button type=\"button\" id=\"tabChat\" class=\"on\">Chat</button>"
            "<button type=\"button\" id=\"tabSet\">Settings</button></nav>"
            "<section id=\"set\" hidden></section></div>";
    html += "<script>"
            "const hello=document.getElementById('hello'),app=document.getElementById('app');"
            "const log=document.getElementById('log'),set=document.getElementById('set');"
            "let spoken=0,shown=0,live=null;"
            "function bubble(kind,thought,text){const d=document.createElement('div');d.className=kind;"
            "if(thought){const det=document.createElement('details');const s=document.createElement('summary');"
            "s.textContent='Thinking';det.appendChild(s);det.appendChild(document.createTextNode(thought));"
            "d.appendChild(det);}d.appendChild(document.createTextNode(text));log.appendChild(d);"
            "log.scrollTop=log.scrollHeight;}"
            "function speak(text){if(!text||!window.speechSynthesis)return;speechSynthesis.cancel();"
            "const u=new SpeechSynthesisUtterance(text);u.lang='en-US';speechSynthesis.speak(u);}"
            "if(location.search.indexOf('ready=1')>=0){hello.hidden=false;app.hidden=true;"
            "setTimeout(()=>{hello.hidden=true;app.hidden=false;history.replaceState({},'','/');},1600);}"
            "document.getElementById('say').onsubmit=async(e)=>{e.preventDefault();"
            "const box=document.getElementById('text');const text=box.value.trim();if(!text)return;box.value='';"
            "bubble('me','',text);await fetch('/chat',{method:'POST',"
            "headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'text='+encodeURIComponent(text)});};"
            "function chip(label,on,body){const b=document.createElement('button');b.type='button';b.className='choice'+(on?' on':'');"
            "b.textContent=label;b.onclick=()=>fetch('/setting',{method:'POST',"
            "headers:{'Content-Type':'application/x-www-form-urlencoded'},body});return b;}"
            "function paint(t){set.textContent='';"
            "set.appendChild(chip('Dark',t.theme!=='light','theme=dark'));"
            "set.appendChild(chip('Light',t.theme==='light','theme=light'));"
            "['American','Neutral','British','Australian'].forEach((n,i)=>set.appendChild(chip(n,t.voice===i,'voice='+i)));"
            "set.appendChild(chip('Quieter',false,'volume='+Math.max(0,(t.volume||0)-10)));"
            "set.appendChild(chip('Louder',false,'volume='+Math.min(100,(t.volume||0)+10)));"
            "set.appendChild(chip(t.stealth?'Stealth on':'Stealth off',t.stealth,'stealth='+(t.stealth?0:1)));"
            "set.appendChild(chip(t.rings?'Rings':'Akita',false,'rings='+(t.rings?0:1)));}"
            "document.getElementById('tabChat').onclick=()=>{set.hidden=true;log.hidden=false;"
            "document.getElementById('say').hidden=false;document.getElementById('tabChat').className='on';"
            "document.getElementById('tabSet').className='';};"
            "document.getElementById('tabSet').onclick=()=>{set.hidden=false;log.hidden=true;"
            "document.getElementById('say').hidden=true;document.getElementById('tabSet').className='on';"
            "document.getElementById('tabChat').className='';};"
            "async function poll(){try{const t=await (await fetch('/turn',{cache:'no-store'})).json();"
            "paint(t);if(t.busy){if(!live){live=document.createElement('div');live.className='ar';log.appendChild(live);}"
            "live.textContent='';if(t.thought){const det=document.createElement('details');"
            "const s=document.createElement('summary');s.textContent='Thinking';det.appendChild(s);"
            "det.appendChild(document.createTextNode(t.thought));live.appendChild(det);}"
            "live.appendChild(document.createTextNode(t.answer||'…'));log.scrollTop=log.scrollHeight;}"
            "if(t.gen&&t.gen!==spoken&&t.answer&&(t.phase==='speak'||t.phase==='ready')){"
            "spoken=t.gen;if(live){live.remove();live=null;}if(t.gen!==shown){shown=t.gen;bubble('ar',t.thought||'',t.answer);}"
            "speak(t.answer);}}catch(e){}}setInterval(poll,700);poll();"
            "</script>";
  }
  html += "</body></html>";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", html);
}

void appendEsc(String& out, const char* text) {
  out += '"';
  if (!text) text = "";
  for (const char* p = text; *p; ++p) {
    if (*p == '"' || *p == '\\') {
      out += '\\';
      out += *p;
    } else if (*p == '\n') {
      out += "\\n";
    } else if ((uint8_t)*p >= 32) {
      out += *p;
    }
  }
  out += '"';
}

void handleTurn() {
  if (findPhone(cookieToken()) < 0) {
    server.send(401, "application/json", "{\"err\":\"pair\"}");
    return;
  }
  const PhoneTurn turn = voicePhoneTurn();
  String json;
  json.reserve(800);
  json += "{\"phase\":";
  appendEsc(json, turn.phase);
  json += ",\"gen\":";
  json += String(turn.gen);
  json += ",\"busy\":";
  json += turn.busy ? "true" : "false";
  json += ",\"user\":";
  appendEsc(json, turn.user);
  json += ",\"thought\":";
  appendEsc(json, turn.thought);
  json += ",\"answer\":";
  appendEsc(json, turn.answer);
  json += ",\"voice\":";
  json += String((int)settingsVoice());
  json += ",\"volume\":";
  json += String(settingsVolume());
  json += ",\"theme\":";
  appendEsc(json, settingsTheme() == Theme::Light ? "light" : "dark");
  json += ",\"stealth\":";
  json += settingsStealth() ? "true" : "false";
  json += ",\"rings\":";
  json += settingsRings() ? "true" : "false";
  json += ",\"bright\":";
  json += String(settingsBrightness());
  json += "}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void handleChat() {
  if (findPhone(cookieToken()) < 0) {
    server.send(401, "text/plain", "Pair first");
    return;
  }
  String text = server.hasArg("text") ? server.arg("text") : "";
  text.trim();
  if (text.length() > 120) text.remove(120);
  if (!voicePhoneAsk(text.c_str())) {
    server.send(409, "application/json", "{\"ok\":false}");
    return;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleSetting() {
  if (findPhone(cookieToken()) < 0) {
    server.send(401, "text/plain", "Pair first");
    return;
  }
  if (server.hasArg("theme")) {
    settingsSetTheme(server.arg("theme") == "light" ? Theme::Light : Theme::Dark);
  }
  if (server.hasArg("voice")) {
    int which = server.arg("voice").toInt();
    if (which < 0) which = 0;
    if (which > 3) which = 3;
    settingsSetVoice(static_cast<SpeechVoice>(which));
  }
  if (server.hasArg("volume")) settingsSetVolume(server.arg("volume").toInt());
  if (server.hasArg("stealth")) settingsSetStealth(server.arg("stealth") == "1");
  if (server.hasArg("rings")) settingsSetRings(server.arg("rings") == "1");
  server.send(204, "text/plain", "");
}

bool digitsOnly(const String& raw, char* out) {
  int n = 0;
  for (int i = 0; i < raw.length() && n < 6; ++i) {
    const char c = raw.charAt(i);
    if (c >= '0' && c <= '9') out[n++] = c;
  }
  out[n] = '\0';
  return n == 6;
}

void pairWith(const char* entered) {
  if (strcmp(entered, code) != 0) {
    logLine("wifi: wrong code");
    sendPage(false, "", "That code is not the one on the screen.");
    return;
  }
  if (phoneCount >= kPhones) {
    sendPage(false, "", "Forget a phone on Tiny Arcane first.");
    return;
  }
  Phone& phone = phones[phoneCount];
  snprintf(phone.token, sizeof(phone.token), "%08lx%08lx", (unsigned long)esp_random(),
           (unsigned long)esp_random());
  phone.name[0] = 'P';
  phone.name[1] = 'h';
  phone.name[2] = 'o';
  phone.name[3] = 'n';
  phone.name[4] = 'e';
  phone.name[5] = ' ';
  phone.name[6] = (char)('1' + phoneCount);
  phone.name[7] = '\0';
  phoneCount++;
  savePhones();
  logf("wifi: %s paired\n", phone.name);
  char cookie[80];
  snprintf(cookie, sizeof(cookie), "Pair=%s; Path=/; Max-Age=31536000; SameSite=Lax", phone.token);
  server.sendHeader("Set-Cookie", cookie);
  server.sendHeader("Location", "/?ready=1");
  server.sendHeader("Cache-Control", "no-store");
  server.send(302, "text/plain", "Paired");
}

void handleRoot() {
  const int index = findPhone(cookieToken());
  if (index >= 0) sendPage(true, phones[index].name, "", server.hasArg("ready"));
  else sendPage(false, "", "");
}

void handlePair() {
  if (!pairOn) {
    sendPage(false, "", "Pairing is off on Tiny Arcane.");
    return;
  }
  char entered[8];
  const String raw = server.hasArg("code") ? server.arg("code") : "";
  if (!digitsOnly(raw, entered)) {
    sendPage(false, "", "Enter the 6-digit code.");
    return;
  }
  pairWith(entered);
}

void takeField(const char* text, char key, char* dest, size_t max) {
  dest[0] = '\0';
  const char* p = text;
  char scratch[65];
  while (*p) {
    const char which = *p++;
    if (*p != ':') return;
    p++;
    size_t n = 0;
    while (*p && n + 1 < sizeof(scratch)) {
      if (*p == '\\' && p[1]) {
        scratch[n++] = p[1];
        p += 2;
        continue;
      }
      if (*p == ';') break;
      scratch[n++] = *p++;
    }
    scratch[n] = '\0';
    if (*p == ';') p++;
    if (which == key) {
      copyText(dest, max, scratch);
      return;
    }
  }
}

}  // namespace

void linkBegin() {
  if (ready) return;
  prefs.begin("wifi", false);
  copyText(apSsid, sizeof(apSsid), prefs.getString("apSsid", "Tiny Arcane").c_str());
  copyText(apPass, sizeof(apPass), prefs.getString("apPass", "arcane-hi").c_str());
  if (strlen(apPass) < 8) copyText(apPass, sizeof(apPass), "arcane-hi");
  apOn = prefs.getUChar("apOn", 0) != 0;
  staOn = prefs.getUChar("staOn", 1) != 0;
  pairOn = prefs.getUChar("pairOn", 1) != 0;
  apHidden = prefs.getUChar("apHide", 0) != 0;
  apMax = prefs.getUChar("apMax", 4);
  if (apMax < 1) apMax = 1;
  if (apMax > 4) apMax = 4;
  copyText(staSsid, sizeof(staSsid), prefs.getString("staSsid", "").c_str());
  copyText(staPass, sizeof(staPass), prefs.getString("staPass", "").c_str());
  loadPhones();
  makeCode();
  const char* keys[] = {"Cookie"};
  server.collectHeaders(keys, 1);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/pair", HTTP_GET, handlePair);
  server.on("/pair", HTTP_POST, handlePair);
  server.on("/turn", HTTP_GET, handleTurn);
  server.on("/chat", HTTP_POST, handleChat);
  server.on("/setting", HTTP_POST, handleSetting);
  ready = true;
  logf("wifi: saved hotspot %s, house %s, %d phones\n", apOn ? "on" : "off",
       staSsid[0] ? staSsid : "none", phoneCount);
}

void linkService() {
  if (!ready || cameraBusy) return;
  if (settingsStealth()) {
    if (radioOn) stopRadio();
    return;
  }
  if (!radioOn) startRadio();
  server.handleClient();
  if (radioOn && WiFi.status() == WL_CONNECTED) {
    const int channel = WiFi.channel();
    if (apOn && channel >= 1 && channel != apChannel) {
      apChannel = channel;
      startAp();
    }
  }
  refreshUrls();
  if (scanAsked) noteScan();
  else if (uiOpen && radioOn && static_cast<int32_t>(millis() - scanAt) > 8000) {
    WiFi.scanNetworks(true);
    scanAsked = true;
    scanAt = millis();
  }
  if (static_cast<int32_t>(millis() - codeAt) > (int32_t)kCodeLifeMs) {
    makeCode();
    refreshUrls();
  }
}

void linkSetUiOpen(bool open) {
  uiOpen = open;
  if (open) scanAt = millis() - 8000;
}

void linkSetCameraBusy(bool busy) { cameraBusy = busy; }
bool linkCameraBusy() { return cameraBusy; }

const char* linkCode() { return code; }

void linkNewCode() {
  makeCode();
  refreshUrls();
}

const char* linkQrUrl() { return qrUrl; }
const char* linkHouseUrl() { return houseUrl; }
const char* linkHotspotUrl() { return hotspotUrl; }

const char* linkStaAddress() {
  static char buf[16];
  if (!linkStaConnected()) {
    buf[0] = '\0';
    return buf;
  }
  const IPAddress ip = WiFi.localIP();
  snprintf(buf, sizeof(buf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  return buf;
}

bool linkApOn() { return apOn; }

void linkSetApOn(bool on) {
  apOn = on;
  prefs.putUChar("apOn", on ? 1 : 0);
  if (radioOn && !settingsStealth()) applyMode();
  logLine(on ? "wifi: hotspot on" : "wifi: hotspot off");
}

bool linkStaOn() { return staOn; }

void linkSetStaOn(bool on) {
  staOn = on;
  prefs.putUChar("staOn", on ? 1 : 0);
  if (radioOn && !settingsStealth()) applyMode();
  logLine(on ? "wifi: house on" : "wifi: house off");
}

bool linkPairOn() { return pairOn; }

void linkSetPairOn(bool on) {
  pairOn = on;
  prefs.putUChar("pairOn", on ? 1 : 0);
  logLine(on ? "wifi: pairing on" : "wifi: pairing off");
}

const char* linkApSsid() { return apSsid; }
const char* linkApPass() { return apPass; }

bool linkSetApSsid(const char* ssid) {
  if (!ssid || ssid[0] == '\0' || strlen(ssid) > 32) return false;
  copyText(apSsid, sizeof(apSsid), ssid);
  prefs.putString("apSsid", apSsid);
  if (radioOn && apOn) startAp();
  return true;
}

bool linkSetApPass(const char* pass) {
  if (!pass || strlen(pass) < 8 || strlen(pass) > 63) return false;
  copyText(apPass, sizeof(apPass), pass);
  prefs.putString("apPass", apPass);
  if (radioOn && apOn) startAp();
  return true;
}

bool linkApHidden() { return apHidden; }

void linkSetApHidden(bool hidden) {
  apHidden = hidden;
  prefs.putUChar("apHide", hidden ? 1 : 0);
  if (radioOn && apOn) startAp();
}

int linkApMax() { return apMax; }

void linkSetApMax(int maxPhones) {
  if (maxPhones < 1) maxPhones = 1;
  if (maxPhones > 4) maxPhones = 4;
  apMax = maxPhones;
  prefs.putUChar("apMax", (uint8_t)apMax);
  if (radioOn && apOn) startAp();
}

const char* linkStaSsid() { return staSsid; }
bool linkStaSaved() { return staSsid[0] != '\0'; }

bool linkStaConnected() {
  return radioOn && staSsid[0] && WiFi.status() == WL_CONNECTED && WiFi.SSID() == staSsid;
}

void linkForgetSta() {
  staSsid[0] = '\0';
  staPass[0] = '\0';
  prefs.putString("staSsid", "");
  prefs.putString("staPass", "");
  if (radioOn) WiFi.disconnect(false);
  logLine("wifi: house network forgotten");
}

void linkJoin(const char* ssid, const char* pass) {
  if (!ssid || ssid[0] == '\0') return;
  staOn = true;
  prefs.putUChar("staOn", 1);
  copyText(staSsid, sizeof(staSsid), ssid);
  copyText(staPass, sizeof(staPass), pass ? pass : "");
  prefs.putString("staSsid", staSsid);
  prefs.putString("staPass", staPass);
  if (!radioOn || settingsStealth()) return;
  applyMode();
  logf("wifi: joining %s\n", staSsid);
}

int linkScanCount() { return netCount; }
const char* linkScanSsid(int index) { return nets[index].ssid; }
int linkScanRssi(int index) { return nets[index].rssi; }
bool linkScanLocked(int index) { return nets[index].locked; }

int linkPhoneCount() { return phoneCount; }
const char* linkPhoneName(int index) { return phones[index].name; }

void linkForgetPhone(int index) {
  if (index < 0 || index >= phoneCount) return;
  logf("wifi: %s forgotten\n", phones[index].name);
  for (int i = index; i + 1 < phoneCount; ++i) phones[i] = phones[i + 1];
  phoneCount--;
  for (int i = 0; i < kPhones; ++i) {
    char key[4] = {'t', (char)('0' + i), 0, 0};
    prefs.remove(key);
    key[0] = 'n';
    prefs.remove(key);
  }
  savePhones();
}

bool linkParseWifiQr(const char* text, char* ssid, size_t ssidMax, char* pass, size_t passMax) {
  if (!text || strncmp(text, "WIFI:", 5) != 0) return false;
  char scratch[65];
  takeField(text + 5, 'S', ssid, ssidMax);
  takeField(text + 5, 'P', pass, passMax);
  takeField(text + 5, 'T', scratch, sizeof(scratch));
  if (ssid[0] == '\0') return false;
  if (strcmp(scratch, "nopass") == 0) pass[0] = '\0';
  return true;
}

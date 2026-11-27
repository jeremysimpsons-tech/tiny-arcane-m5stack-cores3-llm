#pragma once

#include <stddef.h>

// House Wi-Fi and Tiny Arcane's own hotspot. Pairing is a separate step:
// joining either network does not pair a phone. The Core S3 shows a short
// code and a QR. The phone opens that page and enters the code.

void linkBegin();
void linkService();
void linkSetUiOpen(bool open);
void linkSetCameraBusy(bool busy);
bool linkCameraBusy();

const char* linkCode();
void linkNewCode();
// URL encoded in the QR. Empty when neither path is up.
const char* linkQrUrl();
// House address, empty until the house network is joined.
const char* linkHouseUrl();
const char* linkStaAddress();
const char* linkHotspotUrl();

bool linkApOn();
void linkSetApOn(bool on);
bool linkStaOn();
void linkSetStaOn(bool on);
bool linkPairOn();
void linkSetPairOn(bool on);
const char* linkApSsid();
const char* linkApPass();
bool linkSetApSsid(const char* ssid);
bool linkSetApPass(const char* pass);
bool linkApHidden();
void linkSetApHidden(bool hidden);
int linkApMax();
void linkSetApMax(int maxPhones);

const char* linkStaSsid();
bool linkStaSaved();
bool linkStaConnected();
void linkForgetSta();
void linkJoin(const char* ssid, const char* pass);

int linkScanCount();
const char* linkScanSsid(int index);
int linkScanRssi(int index);
bool linkScanLocked(int index);

int linkPhoneCount();
const char* linkPhoneName(int index);
void linkForgetPhone(int index);

// WIFI:T:WPA;S:name;P:secret;;  Returns false when the text is not that form.
bool linkParseWifiQr(const char* text, char* ssid, size_t ssidMax, char* pass, size_t passMax);

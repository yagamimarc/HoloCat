#pragma once
#include "config.h"
struct Calibration {
  uint8_t mirror=PRISM_MIRROR_MODE,ldrMode=0;
  float tempOff=-2,imuZeroR=0,imuZeroP=0,tapTh=.45f;
  bool imuSwap=false,imuInvX=false,imuInvY=false;
};
extern Calibration cal;
bool loadCalibration();
bool saveCalibration(const Calibration &next);

struct WifiProfile {
  char ssid[33]={},pass[65]={};
};
bool nvsReady();
const char *wifiSource();
const WifiProfile &wifiProfile();
bool saveWifi(const char *ssid,const char *pass);

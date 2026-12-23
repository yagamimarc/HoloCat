#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include "hal_prefs.h"
Calibration cal;
static Preferences nv;
static bool opened=false;
static WifiProfile profile;
static const char *source="offline";
bool nvsReady(){return opened;}
const char *wifiSource(){return source;}
const WifiProfile &wifiProfile(){return profile;}
static void loadWifi(){
  profile={};source="offline";
  if(opened && nv.isKey("wifi") && nv.getBytes("wifi",&profile,sizeof profile)==sizeof profile
     && !profile.ssid[32] && !profile.pass[64]){
    // An explicitly cleared profile must not revive compiled credentials.
    if(profile.ssid[0] && profile.pass[0])source="NVS";
    return;
  }
  profile={};
  if(WIFI_SSID[0] && WIFI_PASS[0] && strlen(WIFI_SSID)<=32 && strlen(WIFI_PASS)<=64){
    strcpy(profile.ssid,WIFI_SSID);strcpy(profile.pass,WIFI_PASS);source="config";
  }
}
bool saveWifi(const char *ssid,const char *pass){
  if(!opened || strlen(ssid)>32 || strlen(pass)>64 || bool(*ssid)!=bool(*pass))return false;
  WifiProfile next;
  strcpy(next.ssid,ssid);strcpy(next.pass,pass);
  if(nv.putBytes("wifi",&next,sizeof next)!=sizeof next)return false;
  profile=next;source=*ssid?"NVS":"offline";
  return true;
}
static bool valid(const Calibration &v){
  return v.mirror<8 && v.ldrMode<3 && fabsf(v.tempOff)<=30 &&
    fabsf(v.imuZeroR)<=90 && fabsf(v.imuZeroP)<=90 && v.tapTh>=.05f && v.tapTh<1.8f;
}
bool loadCalibration(){
  opened=nv.begin("holocat",false);
  loadWifi();
  if(!opened)return false;
  Calibration v;
  v.mirror=nv.getUChar("mirror",v.mirror);
  v.ldrMode=nv.getUChar("ldrMode",v.ldrMode);
  v.tempOff=nv.getFloat("tempOff",v.tempOff);
  v.imuZeroR=nv.getFloat("imuZeroR",0);
  v.imuZeroP=nv.getFloat("imuZeroP",0);
  v.tapTh=nv.getFloat("tapTh",v.tapTh);
  v.imuSwap=nv.getBool("imuSwap",false);
  v.imuInvX=nv.getBool("imuInvX",false);
  v.imuInvY=nv.getBool("imuInvY",false);
  if(!valid(v))return false;
  cal=v;return true;
}
bool saveCalibration(const Calibration &next){
  if(!opened||!valid(next))return false;
#define STORE(field,type) if(cal.field!=next.field){ if(!nv.put##type(#field,next.field))return false;cal.field=next.field; }
  STORE(mirror,UChar)
  STORE(ldrMode,UChar)
  STORE(tempOff,Float)
  STORE(imuZeroR,Float)
  STORE(imuZeroP,Float)
  STORE(imuSwap,Bool)
  STORE(imuInvX,Bool)
  STORE(imuInvY,Bool)
  STORE(tapTh,Float)
#undef STORE
  return true;
}

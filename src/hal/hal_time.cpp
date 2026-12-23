#include <Arduino.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>
#include "config.h"
#include "hal_time.h"
#include "hal_prefs.h"
void PetClock::begin(uint32_t now){
  last=now;start(now);
}
void PetClock::sync(uint32_t now){
  if(connecting)stop();
  start(now);
}
void PetClock::start(uint32_t now){
  attempt=now;
  const auto &cfgWifi=wifiProfile();
  if(!cfgWifi.ssid[0] || !cfgWifi.pass[0]){result="offline";return;}
  result="pending";
  connecting=true;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.begin(cfgWifi.ssid,cfgWifi.pass);
}
void PetClock::stop(){
  if(waiting)esp_sntp_stop();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  connecting=waiting=false;
}
uint32_t PetClock::tick(uint32_t now){
  uint32_t delta=now-last;last=now;
  uint64_t step=uint64_t(delta)*speed;
  wall=(uint64_t(wall)+delta)%86400000;
  sim=(sim+step)%86400000;
  if(connecting){
    if(now-attempt>=cfg::ntpTimeoutMs){result="timeout";stop();}
    else if(!waiting && WiFi.status()==WL_CONNECTED){
      configTime(8*3600,0,"ntp.aliyun.com","pool.ntp.org");
      waiting=true;
    }else if(waiting && esp_sntp_get_sync_status()==SNTP_SYNC_STATUS_COMPLETED){
      time_t utc=time(nullptr);
      result="invalid";
      if(utc>1609459200){
        result="synced";
        wall=((utc+28800)%86400)*1000;
        valid=true;
      }
      stop();
    }
  }else if(now-attempt>=cfg::ntpPeriodMs)start(now);
  if(!manual)sim=wall;
  return uint32_t(step);
}

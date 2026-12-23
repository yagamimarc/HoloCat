#pragma once
// Production drivers run against deterministic bus and clock fixtures.
#include <map>
#include <ctime>
struct Preferences {
  unsigned char blob[128]={};
  size_t bytes=0;
  bool isKey(const char*){return bytes!=0;}
  size_t putBytes(const char*,const void *p,size_t n){assert(n<=128);memcpy(blob,p,n);return bytes=n;}
  size_t getBytes(const char*,void *p,size_t n){if(n!=bytes)return 0;memcpy(p,blob,n);return n;}
  std::map<std::string,float> values;
  bool begin(const char*,bool){return true;}
#define MOCK_PREF(T,N) T get##N(const char *k,T v){return values.count(k)?T(values.at(k)):v;} \
  size_t put##N(const char*k,T v){values[k]=float(v);return sizeof(T);}
  MOCK_PREF(uint8_t,UChar)
  MOCK_PREF(float,Float)
  MOCK_PREF(bool,Bool)
#undef MOCK_PREF
};
struct FakeBus {
  bool connected[128]={},fail[128]={};
  int addr=0,pos=0,reg[128]={},timeout=0,reads[128]={};
  uint8_t bytes[128][256]={};
  // SHT commands return separate frames, not contiguous register ranges.
  uint8_t shtTemp[3]={},shtHum[3]={};
  bool begin(int sda,int scl,int hz){assert(sda==27&&scl==22&&hz==100000);return true;}
  void setTimeOut(int v){timeout=v;}
  void beginTransmission(int a){addr=a;pos=0;}
  void write(uint8_t v){if(pos++==0)reg[addr]=v;}
  int endTransmission(bool=true){return connected[addr]?0:2;}
  size_t requestFrom(uint8_t a,size_t n){
    addr=a;pos=0;reads[a]++;
    return connected[a]&&!fail[a]?n:0;
  }
  int read(){
    if(addr==0x40 && reg[addr]==0xf3)return shtTemp[pos++];
    if(addr==0x40 && reg[addr]==0xf5)return shtHum[pos++];
    return bytes[addr][reg[addr]+pos++];
  }
} Wire;
enum {WIFI_STA=1,WIFI_OFF=0,WL_CONNECTED=3,SNTP_SYNC_STATUS_COMPLETED=1};
static int ntpResult=0;
static bool ntpStarted=false;
void configTime(int offset,int,const char*,const char*){assert(offset==28800);ntpStarted=true;}
void esp_sntp_stop(){ntpStarted=false;}
int esp_sntp_get_sync_status(){return ntpResult;}
struct FakeRadio {
  bool on=false,connected=false;
  void persistent(bool){}
  void setAutoReconnect(bool){}
  void mode(int n){on=n==WIFI_STA;}
  void begin(const char*,const char*){}
  int status(){return connected?WL_CONNECTED:0;}
  void disconnect(bool off){assert(off);on=false;}
} WiFi;

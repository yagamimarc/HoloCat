#pragma once
#include "types.h"
#include "hal_prefs.h"

struct PressureTrend {
  float bins[36]={},sum=0;
  unsigned count=0,next=0,used=0;
  uint32_t since=0;
  float push(uint32_t now,float hpa);
};
struct MotionFilter {
  float peakHp=0;
  float gx=0,gy=0,gz=0,roll=0,pitch=0,shake=0;
  bool ready=false,high=false,hasTap=false;
  uint32_t start=0,lastTap=0,lastPeak=0;
  uint32_t peaks[12]={};
  int peakIndex=0,filled=0;
  void feed(float x,float y,float z,uint32_t now,const Calibration &settings);
};
class I2CSensors {
  struct Device {
    uint8_t addr=0,errors=0;
    bool result(bool ok,uint32_t &total){
      if(!ok)++total;
      if(ok)errors=0;
      else if(++errors>=5)addr=0;
      return ok;
    }
  } aht,bmp,mpu,bh,sht;
  enum class ShtPhase : uint8_t { Idle, Temperature, Humidity };
  ShtPhase shtPhase=ShtPhase::Idle;
  uint32_t shtSince=0;
  uint16_t shtTemp=0;
  void pollSht(uint32_t now,bool start);
  bool pendingRescan=false,bus=false,found[128]={},pending=false;
  uint8_t scanAt=0,bmpId=0;
  uint32_t lastEnv=0,trigger=0,lastBh=0,imuStart=0;
  PressureTrend trend;
  int32_t coef[12]={};
  bool setupBmp(uint8_t addr);
  void detect(uint32_t now);
  bool readBmp(uint32_t now);
  bool readAht();
  bool readImu(uint32_t now);
public:
  uint32_t errorCount=0;
  SensorSnapshot real;
  bool usingSht()const{return sht.addr && real.hasTempHum;}
  MotionFilter motion;
  void begin(uint32_t now);
  void tick(uint32_t now);
  void scan(bool reprobe,uint32_t now);
  bool scanning()const{return scanAt!=0;}
  void report(char *buf,unsigned len)const;
  static float pressure(const int32_t *c,int32_t rawT,int32_t rawP);
};

#include "hal_sensors.h"
#include "hal_ldr.h"
#include <math.h>
void HybridSensorProvider::begin(uint32_t now){
  lastLight=now;
  if(HOLO_LDR_ENABLED)ldr::begin();
  hw.begin(now);
  clock.begin(now);
}
SensorSnapshot HybridSensorProvider::sample(uint32_t now){
  SensorSnapshot s=hw.real;
  s.hour=clock.minutes()/60;s.minute=clock.minutes()%60;
  s.hasValidTime=clock.synced() || clock.overridden();
  if(HOLO_LDR_ENABLED)ldr::sample();
  if(ldr::raw()>6 && ldr::raw()<4089 && (!dead || ldr::eyeLux()<.8f))lastLight=now;
  dead=!HOLO_LDR_ENABLED || now-lastLight>=30000;
  bool useBh=cal.ldrMode==0 && s.hasBh;
  curve=cal.ldrMode==1 || (!useBh && (cal.ldrMode==0?dead:!HOLO_LDR_ENABLED));
  float natural=.48f+.43f*cosf((float(clock.minutes())-780)*.00436332313f);
  blend+=(curve?.12f:.7f)*((curve?1.f:0.f)-blend);
  if(fabsf(blend-(curve?1.f:0.f))<.002f)blend=curve?1:0;
  s.hasLdr=useBh || (!curve && HOLO_LDR_ENABLED);
  source=useBh?"BH1750":curve?"clock":"R21";
  float hwLux=useBh?s.luxNorm:ldr::lux();
  s.luxNorm=hwLux+(natural-hwLux)*blend;
  s.eyeLux=useBh?hwLux:ldr::eyeLux();
  s.eyeLux+=(natural-s.eyeLux)*blend;
  s.validTemp=s.validHum=s.hasTempHum;
  if(mask&Lux){s.hasLdr=true;s.eyeLux=s.luxNorm=mock.luxNorm;source="mock";}
  if(mask&Temp){s.validTemp=s.hasTempHum=true;s.tempC=mock.tempC;}
  if(mask&Hum){s.validHum=s.hasTempHum=true;s.humidityPct=mock.humidityPct;}
  if(mask&Drop){s.hasPressure=true;s.pressDelta3h=mock.pressDelta3h;}
  if(mask&Tilt){s.hasImu=true;s.rollDeg=mock.rollDeg;s.pitchDeg=mock.pitchDeg;}
  if(mask&Shake){
    if(now-shakeAt<800){s.hasImu=true;s.shakeLevel=mock.shakeLevel;}
    else mask&=~Shake;
  }
  if(mask&Tap){s.hasImu=true;s.lastTapMs=mock.lastTapMs;mask&=~Tap;}
  return s;
}

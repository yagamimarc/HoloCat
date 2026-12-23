#include "demo_scripts.h"
#include "../core/controller.h"
#include <string.h>
#include <math.h>

static const char *const names[]={"off","storm_night","full_day","poke_cat"};
const char *DemoScripts::name()const{return names[id];}
void DemoScripts::stop(Controller &a){
  if(running()){
    a.mood=savedMood;
    a.fsm=savedFsm;
    a.controls.scene++;
  }
  id=None;
  a.sensors.reset();
  a.controls.tiltSet=false;
  a.simElapsed=0;
}
bool DemoScripts::run(Controller &a,const char *which,uint32_t now){
  unsigned i=1;
  while(i<4 && strcmp(names[i],which))++i;
  if(i==4)return false;
  stop(a);
  savedMood=a.mood;savedFsm=a.fsm;
  a.mood={};a.fsm={};
  auto &q=a.controls;
  q.preview=q.theme=-1;q.rgbManual=false;q.scene++;
  id=Id(i);start=now;stage=0;
  auto &s=a.sensors;
  s.mask=Lux|Temp|Hum|Drop|Tilt|Clock;
  s.mock.luxNorm=.6f;
  s.clock.set(id==Storm?1140:id==Day?0:720);
  s.clock.setScale(id==Day?960:1);
  return true;
}
void DemoScripts::tick(Controller &a,uint32_t now){
  if(!running())return;
  const uint32_t t=now-start;
  if(t>=(id==Storm?60000u:id==Day?90000u:30000u)){stop(a);return;}
  auto &s=a.sensors;
  auto &m=s.mock;
  auto tap=[&](){m.lastTapMs=now;s.mask|=Tap;};
  // Suppress real motion during playback without interrupting IMU acquisition.
  s.mask|=Shake;s.shakeAt=now;m.shakeLevel=0;
  if(id==Storm){
    float u=fminf(1,fmaxf(0,(float(t)-10000)/10000));
    m.luxNorm=.6f-.52f*u*u*(3-2*u);
    m.pressDelta3h=t>=20000 && t<32000?-4.5f:0;
    // Advance two simulated minutes in one second through the normal sleep gate.
    if(!stage && t>=32000){s.clock.set(1410);s.clock.setScale(120);stage=1;}
    if(stage==1 && t>=33000 && a.fsm.sleep){s.clock.setScale(1);stage=2;}
    if(stage<3 && t>=44000){tap();stage=3;}
    if(t>=50000 && t<50800)m.shakeLevel=2.4f;
  }else if(id==Day){
    unsigned minute=s.clock.minutes();
    m.luxNorm=.48f-.43f*cosf(minute*.00436332313f);
    m.tempC=minute>=810 && minute<930?31.5f:24.f;
    // Regular meals keep accelerated needs from masking the weather segment.
    if(!stage && t>=22000){a.mood.care(true,false);stage=1;}
    if(stage==1 && t>=35000){a.mood.care(false,false);stage=2;}
    if(stage==2 && t>=44000){a.mood.care(true,false);stage=3;}
    if(stage==3 && t>=65000){a.mood.care(false,false);stage=4;}
    if(stage==4 && t>=67500){a.mood.care(true,true);stage=5;}
    // The normal 45-minute self-care timer clears hunger before night.
  }else{
    if(!stage){tap();stage=1;}
    m.rollDeg=t<6000?0:t<11000?-32:t<16000?32:0;
    if(stage==1 && t>=16000){a.mood.care(false,true);stage=2;}
    if(stage==2 && t>=24000){a.mood.care(false,false);stage=3;}
  }
}

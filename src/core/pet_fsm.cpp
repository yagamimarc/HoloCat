#include "pet_fsm.h"
#include "config.h"
#include <math.h>
namespace {
void decay(uint32_t &v,uint32_t dt){v=v>dt?v-dt:0;}
uint32_t advance(uint32_t v,uint32_t dt){return v>=86400000?86400000:v+dt;}
}
const char *PetFSM::name()const{
  static const char *const names[]={"IDLE_CALM","SLEEP_LIGHT","SLEEP_DEEP","ENV_HOT","ENV_COLD",
    "ENV_STORM","CARE_HUNGRY","CARE_POOP","REACT_TAP","REACT_TILT","REACT_SHAKE"};
  return names[int(state)];
}
void PetFSM::tick(const SensorSnapshot &s,const PetMoodVector &m,uint32_t sim,
                  uint32_t dt,bool tapped,uint32_t rnd){
  using P=PetState;
  decay(grumpy,dt);decay(ear,dt);decay(tap,dt);decay(shake,dt);
  age=advance(age,dt);
  hot=s.validTemp && (hot?s.tempC>cfg::hotOut:s.tempC>=cfg::hotIn);
  cold=s.validTemp && (cold?s.tempC<cfg::coldOut:s.tempC<=cfg::coldIn);
  storm=s.hasPressure && (storm?s.pressDelta3h<cfg::stormOut:s.pressDelta3h<=cfg::stormIn);
  bool tilt=fabsf(s.rollDeg)>=cfg::tiltDeg;
  if(s.shakeLevel>=cfg::shakeG)shake=600;
  int minute=s.hour*60+s.minute;
  bool night=minute>=1380 || minute<390;
  if(shake||tilt){
    if(sleep)grumpy=30000;
    sleep=false;dark=asleep=light=ear=tap=0;
  }else if(tapped){
    if(sleep){ear=1200;if(state==P::SLEEP_LIGHT)asleep=0;}
    else{tap=3500;age=dark=0;interaction++;hud++;}
  }
  if(sleep){
    asleep=advance(asleep,sim);
    bool morning=minute>=450 && minute<1380;
    light=(s.luxNorm>=cfg::wakeLux||morning)?advance(light,sim):0;
    if(light>=cfg::wakeMs){sleep=false;dark=asleep=light=ear=0;}
  }else{
    dark=night&&s.luxNorm<=cfg::sleepLux&&!shake&&!tilt&&!tap&&!grumpy?
      advance(dark,sim):0;
    if(dark>=cfg::sleepMs){sleep=true;asleep=0;}
  }
  P next=P::IDLE_CALM;
  if(shake)next=P::REACT_SHAKE;
  else if(tilt)next=P::REACT_TILT;
  else if(tap)next=P::REACT_TAP;
  else if(sleep && (state==P::SLEEP_LIGHT||state==P::SLEEP_DEEP))
    next=asleep>=600000?P::SLEEP_DEEP:P::SLEEP_LIGHT;
  else if(hot)next=P::ENV_HOT;
  else if(cold)next=P::ENV_COLD;
  else if(storm)next=P::ENV_STORM;
  else if(m.dirt>=.8f)next=P::CARE_POOP;
  else if(m.hunger>=.8f)next=P::CARE_HUNGRY;
  else if(sleep)next=asleep>=600000?P::SLEEP_DEEP:P::SLEEP_LIGHT;
  if(next!=P::SLEEP_LIGHT && next!=P::SLEEP_DEEP)sleep=false;
  if(next!=state){
    if(next==P::REACT_TILT)hud++;
    state=next;age=0;
  }
  if(state!=P::IDLE_CALM||grumpy){
    idle=microAge=delayMs=0;micro=IdleMicroAction::NONE;return;
  }
  if(!delayMs)delayMs=8000+rnd%14001;
  idle+=dt;
  if(micro!=IdleMicroAction::NONE){
    microAge+=dt;
    if(microAge>=3000)micro=IdleMicroAction::NONE;
  }
  if(idle>=delayMs){
    unsigned action=1+((rnd>>8)%7);
    if(action==unsigned(previous))action=action%7+1;
    previous=micro=IdleMicroAction(action);
    if(micro==IdleMicroAction::DOUBLE_BLINK)blink++;
    microAge=idle=0;delayMs=8000+rnd%14001;
  }
}

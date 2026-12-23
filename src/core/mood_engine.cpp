#include "mood_engine.h"
#include <math.h>
namespace {
float unit(float x){return fmaxf(0,fminf(1,x));}
void need(float &level,uint32_t &wait,bool &recover,float step){
  if(!recover){
    level=unit(level+step);
    if(level>=.8f && ++wait>=2700)recover=true;
  }else{
    level=unit(level-.001f);
    if(level<=.3f){recover=false;wait=0;}
  }
}
}
void MoodEngine::care(bool hunger,bool cause){
  (hunger?v.hunger:v.dirt)=cause?.91f:.08f;
  (hunger?hungrySec:dirtySec)=0;
  (hunger?eating:washing)=false;
  v.arousal=.85f;
}
void MoodEngine::tick(const SensorSnapshot &s,uint32_t elapsed,bool contact){
  if(contact){v.arousal=1;hungrySec=dirtySec=0;}
  remainder+=elapsed;
  bool night=s.hour>=23||s.hour<7;
  float temp=s.validTemp?s.tempC:24,hum=s.validHum?s.humidityPct:50;
  float apparent=temp+fmaxf(0,temp-24)*(hum-50)*.01f;
  float target=unit(.97f-fabsf(apparent-23)*.035f-fabsf(hum-50)*.003f
                    -(s.hasPressure && s.pressDelta3h<=-3?.21f:0));
  while(remainder>=1000){
    remainder-=1000;
    need(v.hunger,hungrySec,eating,1.f/32400);
    need(v.dirt,dirtySec,washing,1.f/46800);
    v.energy+=((night&&s.luxNorm<.35f?1.f:.42f+.35f*s.luxNorm)-v.energy)/3600;
    v.comfort+=(target-v.comfort)/90;
    v.arousal=.10f+(v.arousal-.10f)*.86f;
  }
}

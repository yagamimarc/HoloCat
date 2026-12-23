#include <Arduino.h>
#include "config.h"
#include "hal_ldr.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

namespace ldr {
namespace {
constexpr int window=10, minSpan=64;
int adc=0, history[window]={}, count=0, cursor=0;
int lo=4095,hi=0,bright=-1,dark=-1,learnedLo=4095,learnedHi=0;
float filtered=.5f, eye=1.f;
enum class Shadow { Clear, Partial, Deep };
Shadow shadow=Shadow::Clear;
int clearTicks=0;
bool first=true, learn=false;
int median3(int a,int b,int c){
  if(a>b){int t=a;a=b;b=t;}
  return b<c?b:(a<c?c:a);
}
int readTrimmed(){
  int sum=0,low=4095,high=0;
  for(int i=0;i<10;i++){
    int v=analogRead(cfg::ldr);
    if(v<low)low=v;
    if(v>high)high=v;
    sum+=v;
  }
  return (sum-low-high+4)/8;
}
bool calibrated(){return bright>=0 && dark>=0 && abs(bright-dark)>=minSpan;}
void range(int &b,int &d){
  if(calibrated()){b=bright;d=dark;return;}
  int low=cfg::ldrLow,high=cfg::ldrHigh;
  if(learn && learnedHi-learnedLo>=minSpan){
    int margin=(learnedHi-learnedLo)/20;
    low=learnedLo+margin;high=learnedHi-margin;
  }
  b=LDR_INVERTED?low:high;
  d=LDR_INVERTED?high:low;
}
}
int raw(){return adc;}
float lux(){return filtered;}
float eyeLux(){return eye;}
void sample(){
  adc=readTrimmed();
  history[cursor]=adc;
  cursor=(cursor+1)%window;
  if(count<window)count++;
  lo=4095;hi=0;
  for(int i=0;i<count;i++){
    if(history[i]<lo)lo=history[i];
    if(history[i]>hi)hi=history[i];
  }
  int v=adc;
  if(count>=3){
    int b=history[(cursor+window-2)%window],c=history[(cursor+window-3)%window];
    v=median3(adc,b,c);
    // Require three sustained samples before extending the automatic range.
    int floor3=adc<b?adc:b,ceil3=adc>b?adc:b;
    if(c<floor3)floor3=c;
    if(c>ceil3)ceil3=c;
    if(floor3>learnedHi) learnedHi=floor3;
    if(ceil3<learnedLo) learnedLo=ceil3;
  }
  int b,d;range(b,d);
  float normalized=float(v-d)/(b-d);
  normalized=normalized<0?0:normalized>1?1:normalized;
  filtered+=(normalized-filtered)*(first?1.f:.76f);
  // At 10 Hz require two of three raw readings to enter a shadow.
  // Keep the strongest confirmed level until sustained release. A weaker
  // reading while the hand is still present must not restart contraction.
  if(!learn && !calibrated() && LDR_INVERTED){
    if(count>=3 && v>=24) shadow=Shadow::Deep;
    else if(count>=3 && v>=10 && shadow==Shadow::Clear) shadow=Shadow::Partial;
    if(v>4) clearTicks=0;
    else if(clearTicks<12) ++clearTicks;
    if(clearTicks>=12) shadow=Shadow::Clear;
    float target=shadow==Shadow::Deep?0.f:shadow==Shadow::Partial?.25f:1.f;
    eye+=(target-eye)*(target<eye?.72f:.60f);
    if(eye-target<.001f && target-eye<.001f) eye=target;
  }else eye=filtered;
  first=false;
}
void begin(){
  pinMode(cfg::ldr,INPUT);
  analogReadResolution(12);
  analogRead(cfg::ldr); // register the channel before pin-specific attenuation
  analogSetPinAttenuation(cfg::ldr,ADC_0db);
  analogRead(cfg::ldr);
  sample();
}
void report(char *buf,int size){
  int b,d;range(b,d);
  int values[4];
  const adc_attenuation_t modes[]={ADC_0db,ADC_2_5db,ADC_6db,ADC_11db};
  // Diagnostic only. Never switch attenuation in the rendering path.
  for(int i=3;i>=0;i--){
    analogSetPinAttenuation(cfg::ldr,modes[i]);
    analogRead(cfg::ldr);
    values[i]=readTrimmed();
  }
  snprintf(buf,size,"dB[0,2.5,6,11]=%d,%d,%d,%d recent=%d..%d learned=%d..%d bright=%d dark=%d mode=%s",
    values[0],values[1],values[2],values[3],lo,hi,learnedLo,learnedHi,b,d,
    calibrated()?"manual":!learn?"board":learnedHi-learnedLo>=minSpan?"auto":"learning");
}
bool command(const char *cmd){
  if(!strcmp(cmd,"reset") || !strcmp(cmd,"auto")){
    learn=!strcmp(cmd,"auto");
    bright=dark=-1;learnedLo=4095;learnedHi=0;count=cursor=0;shadow=Shadow::Clear;clearTicks=0;eye=1;return true;
  }
  bool light=!strcmp(cmd,"bright");
  if(!light && strcmp(cmd,"dark"))return false;
  if(count<window || hi-lo>32)return false;
  int other=light?dark:bright;
  int sum=0;
  for(int v:history)sum+=v;
  int midpoint=sum/window;
  if(other>=0 && abs(midpoint-other)<minSpan)return false;
  (light?bright:dark)=midpoint;
  return true;
}
}

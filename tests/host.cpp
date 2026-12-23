// Build with tests/host.py. Includes production sources against peripheral fakes.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <cmath>
#include <algorithm>
#ifdef _MSC_VER
#define strtok_r strtok_s
#endif
#define DRAM_ATTR
#define DMA_ATTR alignas(4)
#define RTC_NOINIT_ATTR
enum {ESP_RST_POWERON,ESP_RST_PANIC,ESP_RST_INT_WDT,ESP_RST_TASK_WDT,ESP_RST_WDT,
 ESP_RST_BROWNOUT,ESP_RST_SW,ESP_OK=0,TFT_MAD_COLOR_ORDER=8,TFT_MADCTL=54,TFT_BLACK=0,
 OUTPUT,INPUT,LOW,MALLOC_CAP_INTERNAL,MALLOC_CAP_8BIT};
int reason=0,adcIn=4095,transfers=0,rotation=0,mad=0;
uint32_t clockMs=500;
bool allow=false,reset=false;
int esp_reset_reason(){return reason;}
void esp_restart(){reset=true;}
uint32_t millis(){return clockMs;}
using esp_timer_handle_t=void*;
struct esp_timer_create_args_t {void (*callback)(void*); const char *name;};
int esp_timer_create(void*,void*){return 0;}
int esp_timer_start_periodic(void*,int){return 0;}
bool esp_ptr_internal(void*){return true;}
bool esp_ptr_dma_capable(void*){return true;}
void pinMode(int,int){}
void digitalWrite(int,int){}
void analogReadResolution(int){}
enum adc_attenuation_t {ADC_0db,ADC_2_5db,ADC_6db,ADC_11db};
adc_attenuation_t attenuation=ADC_11db;
void analogSetPinAttenuation(int,adc_attenuation_t a){attenuation=a;}
int analogRead(int){return adcIn;}
int heap_caps_get_largest_free_block(int){return 10;}
struct {int getFreeHeap(){return 100;} int getMinFreeHeap(){return 90;}} ESP;
struct {
 std::string in,out;
 void printf(const char*,...){}
 int available(){return int(in.size());}
 int read(){int v=in.front();in.erase(0,1);return v;}
 int availableForWrite(){return 16;}
 int write(const uint8_t *p,size_t n){out.append((const char*)p,n);return int(n);}
} Serial;
uint16_t wire[40000];
struct TFT_eSPI {
 void init(){}
 void setSwapBytes(bool swap){assert(!swap);}
 void setRotation(int r){rotation=r;}
 void writecommand(int cmd){assert(cmd==54);}
 void writedata(int d){mad=d;}
 void fillScreen(int c){assert(!c);}
 int width(){return rotation?320:240;}
 int height(){return rotation?240:320;}
 void dmaWait(){}
 bool initDMA(bool){return allow;}
 void startWrite(){transfers=0;}
 void endWrite(){assert(transfers==25);}
 void pushImage(int x,int y,int w,int h,uint16_t *p){
   assert(x==(width()-200)/2 && y==(height()-200)/2+transfers*8 && w==200 && h==8);
   memcpy(wire+1600*transfers++,p,3200);
 }
 void pushImageDMA(int x,int y,int w,int h,uint16_t *p){assert(allow);pushImage(x,y,w,h,p);}
};
#include "../src/hal/hal_pwm.h"
uint8_t duty[4];
bool pwm::attach(pwm::Output){return true;}
bool pwm::writeRaw(pwm::Output o,uint8_t d){duty[int(o)]=d;return true;}
#include "../src/render/indexed_canvas.cpp"
#include "../src/hal/hal_display.cpp"
#include "../src/hal/hal_ldr.cpp"
#include "../src/hal/hal_rgb.cpp"
#include "../src/render/palette_mgr.cpp"
#include "../src/render/fx_particles.cpp"
#include "../src/render/cat_renderer.cpp"
#include "fakes.h"
#include "../src/hal/hal_prefs.cpp"
#include "../src/hal/hal_time.cpp"
#include "../src/hal/hal_i2c_sensors.cpp"
#include "../src/hal/hal_sensors.cpp"
#include "../src/core/mood_engine.cpp"
#include "../src/core/pet_fsm.cpp"
#include "../src/core/pose_mapper.cpp"
#include "../src/debug/demo_scripts.cpp"
#include "../src/debug/serial_cli.cpp"
#include "../src/render/output_controls.h"
Controller testApp;

void command(std::string s,const char *expected="OK"){
 Serial.in=s+"\r\n";Serial.out.clear();
 for(int i=0;i<100;i++) cli::poll(testApp,clockMs);
 CatPose target;
 target.control=testApp.controls;
 applyControls(target,testApp.sample);
 assert(Serial.in.empty() && Serial.out.find(expected)!=std::string::npos);
}
#include "m3.h"
#include "m4.h"
int main(){
 assert(loadCalibration());
 assert(display::begin() && !display::dma());
 allow=true;
 for(int d=0;d<2;d++){
   command("disp dma "+std::to_string(d)); assert(display::dma()==bool(d));
   for(int m=0;m<8;m++){
     command("disp mirror "+std::to_string(m));display::present();
     assert(mad==8+64*(m%4)+32*(m/4));
     assert(wire[0]==65535 && wire[39999]==65535 && wire[2010]==0xff07);
     assert(wire[20100]==0xffff && wire[20098]==0xff07 && wire[201]==0);
     assert(wire[30050]==0xf8 && wire[30096]==0xe007 && wire[30142]==0x1f00);
   }
 }
 ldr::begin();assert(ldr::lux()==0);
 for(int i=0;i<200;i++) display::updateLight(ldr::lux());
 assert(display::brightness()>=12 && display::brightness()<=25);
 adcIn=0;
 for(int i=0;i<200;i++){ldr::sample();display::updateLight(ldr::lux());}
 assert(display::brightness()>=75 && display::brightness()<=90);
 command("ldr reset");
 for(int i=0;i<12;i++){adcIn=i%10;ldr::sample();}
 command("ldr bright");command("ldr dark","ERR");
 assert(ldr::lux()>.99f);
 adcIn=200;for(int i=0;i<12;i++)ldr::sample();
 assert(fabsf(ldr::lux()-.10f)<.001f);command("ldr dark");command("ldr scan","mode=manual");
 assert(attenuation==ADC_0db);
 adcIn=0;for(int i=0;i<5;i++)ldr::sample();
 assert(ldr::lux()>.99f);command("ldr reset");
 command("ldr scan","mode=board");
 adcIn=220;for(int i=0;i<5;i++)ldr::sample();
 assert(ldr::lux()<.01f);
 adcIn=20;for(int i=0;i<5;i++)ldr::sample();
 assert(ldr::lux()>.99f);
 command("ldr auto");command("ldr scan","mode=learning");
 for(int i=0;i<5;i++)ldr::sample();
 adcIn=130;for(int i=0;i<5;i++)ldr::sample();
 command("ldr scan","mode=auto");assert(ldr::lux()<.05f);
 command("ldr reset");
 command("disp bl 84");clockMs=0xffffff00;
 command("ldr blackout");
 display::updateLight(1);assert(!duty[0] && display::brightness()==0);
 clockMs+=5999;display::updateLight(1);assert(!duty[0]);
 clockMs++;display::updateLight(1);assert(duty[0]>0 && !display::automatic());
 adcIn=0;for(int i=0;i<10;i++)ldr::sample();
 adcIn=70;ldr::sample();adcIn=0;ldr::sample();assert(ldr::eyeLux()>.99f);
 adcIn=20;for(int i=0;i<5;i++)ldr::sample();
 assert(ldr::eyeLux()<.34f && ldr::lux()>.99f);
 adcIn=40;for(int i=0;i<5;i++)ldr::sample();
 assert(ldr::eyeLux()<.01f && ldr::lux()>.89f);
 adcIn=0;for(int i=0;i<4;i++)ldr::sample();
 assert(ldr::eyeLux()<.01f);
 // Partial shadows and up to one second of lost signal cannot pump the pupil.
 for(int cycle=0;cycle<6;cycle++){
   for(int v:{12,15,9,8,5,0,0,0,0,0,0,0,0,0,0}){
     adcIn=v;ldr::sample();assert(ldr::eyeLux()<.01f);
   }
 }
 for(int i=0;i<20;i++)ldr::sample();
 assert(ldr::eyeLux()>.99f);
 for(int i=0;i<8;i++){adcIn=13;ldr::sample();}
 for(int i=0;i<60;i++){
   adcIn=i%2?7:21;ldr::sample();
   assert(fabsf(ldr::eyeLux()-.25f)<.01f);
 }
 adcIn=0;for(int i=0;i<20;i++)ldr::sample();
 assert(ldr::eyeLux()>.99f);
 command("disp bl 5");assert(!display::automatic());command("disp bl 100");command("disp bl auto");
 assert(display::automatic());
 command("rgb 255 0 0");assert(!duty[1] && duty[2]==255 && duty[3]==255);
 command("rgb breath");rgb::tick(evalBreath(1.7f),{50,174,225});int peak=duty[3];rgb::tick(evalBreath(2.1f),{50,174,225});assert(duty[3]==peak);
 rgb::tick(evalBreath(4.4f),{50,174,225});assert(duty[3]>peak);
 command("pet status","LargestInternal");
 for(auto s:{"disp mirror 8","disp bl 4","disp bl 101","rgb 0 -1 0","disp dma 2","pet status x","rgb 1 2 256"})
   command(s,"ERR");
 command(std::string(80,'x'),"ERR");
 display::arm();clockMs+=2200;display::checkTimeout(nullptr);assert(reset);
 reason=ESP_RST_SW;display::active=display::initialized=false;
 assert(loadCalibration());
 assert(display::begin() && !display::dma());
 reason=ESP_RST_PANIC;assert(display::begin() && !display::dma());
 uint8_t mem[40002]={};IndexedCanvas clip(mem+1);
 clip.rect(-5,-5,20,20,255,true);clip.circle(199,199,12,255);clip.line(-10,0,210,0,1);
 assert(!mem[0] && !mem[40001]);
 assert(PRISM_MIRROR_MODE==4);
 command("cat theme 7","ERR");command("cat tilt -41","ERR");command("cat preview bogus","ERR");
 for(int k=0;k<=6;k++) command("cat theme "+std::to_string(k));
 clip.drawThickLine(-30,-30,205,205,4,2);clip.drawRoundRect(-2,-2,207,205,6,3,2);
 clip.fillTriangle(-50,-5,250,201,-20,230,9);clip.fillTriangle(3,3,4,3,5,3,4);
 assert(!mem[0]&&!mem[40001]);
 uint16_t lut[256]={};
 auto step=[&](float t,float lux){
   cat.frame(clip,lut,1.f/30,t,evalBreath(t),lux);
   assert(lut[0]==0 && mem[0]==0 && mem[40001]==0);
 };
 command("cat preview calm");
 for(int i=0;i<15;i++)step(i/30.f,0);
 assert(cat.current().pupilW>.76f);
 for(int i=0;i<15;i++)step(i/30.f,1);
 assert(cat.current().pupilW<.18f);
 command("cat hud"); command("cat blink");
 for(int i=0;i<125;i++){step(i/30.f,1);if(i==45) assert(lut[63]==65535);}
 assert(!lut[63]);
 FILE *out=fopen("frames.rgb","wb");assert(out);
 for(auto state:states){
   command(std::string("cat preview ")+state);
   for(int i=0;i<270;i++)step(i/30.f,.45f);
   command(std::string("cat preview ")+state);
   for(int i=0;i<(strcmp(state,"shake")==0?8:32);i++)step(i/30.f,.45f);
   for(int i=1;i<=40000;i++){
     assert(mem[i]<64);uint16_t v=cfg::spi565(lut[mem[i]]);
     fputc((v>>11)*255/31,out);fputc(((v>>5)&63)*255/63,out);fputc((v&31)*255/31,out);
   }
   for(int r:{-40,40,0}){
     command("cat tilt "+std::to_string(r));
     for(int i=0;i<50;i++)step(i/30.f,1);
   }
 }
 fclose(out);
 m3tests();
 m4tests();
 puts("PASS M2: previews, themes, pupil, HUD, extreme tilts, guards");
 puts("PASS: 8 modes x 2 paths, RGB565, clipping, CLI, LDR, PWM, DMA fail/timeout/panic");
}

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <esp_timer.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <atomic>
#include "config.h"
#include "hal_display.h"
#include "hal_pwm.h"
#include "../render/indexed_canvas.h"

static_assert(TFT_MAD_COLOR_ORDER==0x08,"Keep BGR");
namespace display {
namespace {
TFT_eSPI panel;
DRAM_ATTR uint8_t canvas[cfg::side*cfg::side];
DMA_ATTR uint16_t strips[2][cfg::side*cfg::rows];
DRAM_ATTR uint16_t wireLut[cfg::colors];
static_assert(sizeof(canvas)==40000 && sizeof(strips)==6400 && sizeof(wireLut)==512,"Graphics budget");
IndexedCanvas screen(canvas);
unsigned mode=PRISM_MIRROR_MODE;
bool active=false, initialized=false, capable=false;
int manual=-1;
float level=0, target=18;
constexpr uint32_t armed=0xCA7D4A11, tripped=0xCA7D4A12, safe=0xCA7D4A13;
RTC_NOINIT_ATTR volatile uint32_t guard;
esp_timer_handle_t watchdog=nullptr;
std::atomic<uint32_t> started{0};

// Library calls can block on portMAX_DELAY or abort via ESP_ERROR_CHECK.
// The timer runs on the ESP timer task, never touching SPI.
void checkTimeout(void*){
  uint32_t t=started.load();
  if(t && uint32_t(millis()+1U-t)>2000 && started.load()==t){
    guard=tripped;
    esp_restart();
  }
}
void arm(){guard=armed; started.store(millis()+1U);}
void disarm(){started.store(0);}
bool initGuard(){
  esp_timer_create_args_t args={};
  args.callback=checkTimeout;
  args.name="dma-guard";
  return esp_timer_create(&args,&watchdog)==ESP_OK &&
         esp_timer_start_periodic(watchdog,200000)==ESP_OK;
}
}
IndexedCanvas &surface(){return screen;}
uint16_t *palette(){return wireLut;}
bool dma(){return active;}
unsigned mirror(){return mode;}
bool setMirror(unsigned m){
  if(m>=8) return false;
  if(active){arm();panel.dmaWait();disarm();}
  const auto &v=cfg::modes[m];
  panel.setRotation(m<4?0:1); // updates TFT_eSPI viewport before MADCTL override
  panel.writecommand(TFT_MADCTL);
  panel.writedata(v.madctl);
  panel.fillScreen(TFT_BLACK);
  mode=m;
  return panel.width()==cfg::side+2*v.x && panel.height()==cfg::side+2*v.y;
}
bool setDMA(bool enable){
  if(!enable){
    if(active){arm();panel.dmaWait();disarm();}
    active=false;
    guard=safe;
    return true;
  }
  if(!capable) return false;
  arm();
  if(!initialized) initialized=panel.initDMA(false);
  active=initialized;
  disarm();
  if(!active) guard=safe;
  return active;
}
bool begin(){
  auto reason=esp_reset_reason();
  bool abnormal=reason==ESP_RST_PANIC || reason==ESP_RST_INT_WDT ||
    reason==ESP_RST_TASK_WDT || reason==ESP_RST_WDT || reason==ESP_RST_BROWNOUT;
  bool recover=reason!=ESP_RST_POWERON &&
    (guard==tripped || guard==safe || (guard==armed && (abnormal || reason==ESP_RST_SW)) || abnormal);
  guard=recover?safe:0;
  pinMode(cfg::backlight,OUTPUT);
  digitalWrite(cfg::backlight,LOW);
  panel.init();
  panel.setSwapBytes(false);
  bool geo=setMirror(mode);
  bool buffers=esp_ptr_internal(canvas) && esp_ptr_internal(wireLut);
  for(auto &s:strips) buffers &= !(uintptr_t(s)&3u) && esp_ptr_internal(s) &&
      esp_ptr_dma_capable(s) && esp_ptr_dma_capable(&s[cfg::side*cfg::rows-1]);
  bool bl=pwm::attach(pwm::Output::Backlight);
  Serial.printf("[M0] geometry=%d internal_dma_layout=%d pwm_bl_off=%d bytes=46912 reset=%d\n",
    geo,buffers,bl,int(reason));
  Serial.printf("[pre-DMA] FreeHeap=%u MinFreeHeap=%u LargestInternal=%u\n",
    unsigned(ESP.getFreeHeap()),unsigned(ESP.getMinFreeHeap()),
    unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
  if(!geo || !bl) return false;
  static constexpr uint16_t palette[]={0,0xffff,0x07ff,0xf800,0x07e0,0x001f,0x31ad};
  for(unsigned i=0;i<sizeof(palette)/2;i++) wireLut[i]=cfg::spi565(palette[i]);
  calibration(screen);
  capable=HOLO_USE_DMA && buffers && initGuard();
  if(recover || !setDMA(true))
    Serial.printf("[DMA] sync fallback recovery=%d capable=%d\n",recover,capable);
  return true;
}
void present(){
  const auto &v=cfg::modes[mode];
  if(active) arm();
  panel.startWrite();
  for(int y=0;y<cfg::side;y+=cfg::rows){
    auto *dst=strips[(y/cfg::rows)&1];
    const auto *src=canvas+y*cfg::side;
    for(int i=0;i<cfg::side*cfg::rows;i++) dst[i]=wireLut[src[i]];
    // 2.5.43 waits for the previous strip before queueing the next one.
    if(active) panel.pushImageDMA(v.x,v.y+y,cfg::side,cfg::rows,dst);
    else panel.pushImage(v.x,v.y+y,cfg::side,cfg::rows,dst);
  }
  if(active) panel.dmaWait();
  panel.endWrite();
  if(active) disarm();
}
bool setBrightness(int pct){
  if(pct!=-1 && (pct<5 || pct>100)) return false;
  manual=pct;
  return true;
}
bool automatic(){return manual<0;}
float brightness(){return level;}
// Explicit diagnostic only. Preserve manual/automatic mode and restore even
// if the serial cable disconnects. Never drive PWM 0 during normal sampling.
static bool probing=false;
static uint32_t probeStart=0;
void blackout(){probeStart=millis();probing=true;}
void updateLight(float lux){
  if(probing){
    if(uint32_t(millis()-probeStart)<6000){
      level=0;
      pwm::writeRaw(pwm::Output::Backlight,0);
      return;
    }
    probing=false;
  }
  float wanted=16.f+68.f*lux;
  if(fabsf(wanted-target)>3.f) target=wanted;
  float goal=automatic()?target:manual;
  level+= (goal-level)*(automatic()?.045f:.22f);
  if(fabsf(goal-level)<.15f) level=goal;
  pwm::writeRaw(pwm::Output::Backlight,uint8_t(lroundf(level*2.55f)));
}
}

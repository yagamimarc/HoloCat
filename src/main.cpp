#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_arduino_version.h>
#include "config.h"
#include "render/output_controls.h"
#include "debug/serial_cli.h"

namespace {
Controller app;
portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
SensorSnapshot inputs,telemetry;
CatPose targets;

void renderTask(void*){
  TickType_t last=xTaskGetTickCount();
  uint32_t prev=millis(),window=0,frames=0,pushTime=0;
  int phase=0;
  SensorSnapshot info;
  for(;;){
    SensorSnapshot s;
    CatPose p;
    portENTER_CRITICAL(&mux);
    s=inputs;p=targets;
    portEXIT_CRITICAL(&mux);
    applyControls(p,s);
    uint32_t now=millis();
    float dt=(now-prev)*.001f;
    prev=now;
    float breath=evalBreath((now%4400)*.001f);
    auto color=cat.frame(display::surface(),display::palette(),dt,(now%3600000)*.001f,breath,s.eyeLux);
    display::updateLight(s.luxNorm);
    rgb::tick(breath,color);
    uint32_t start=micros();
    display::present();
    uint32_t end=micros();
    if(!window)window=end;
    else{pushTime+=end-start;frames++;}
    if(end-window>=1000000 && frames){
      ++info.fpsSample;
      info.fps=frames*1000000.f/(end-window);
      info.pushMs=pushTime/(frames*1000.f);
      info.stack1=uxTaskGetStackHighWaterMark(nullptr);
      window=end;frames=pushTime=0;
    }
    info.dma=display::dma();info.bl=display::brightness();info.mirror=display::mirror();
    info.pupil=cat.current().pupilW;info.hud=cat.current().hudAlpha;info.theme=cat.current().themeId;
    portENTER_CRITICAL(&mux);
    telemetry=info;
    portEXIT_CRITICAL(&mux);
    // Fractional scheduling gives exactly 30 frames per second.
    ++phase;
    TickType_t period=pdMS_TO_TICKS(cfg::frameMs+(phase==3?1:0));
    if(phase==3)phase=0;
    if(xTaskGetTickCount()-last>2*period)last=xTaskGetTickCount()-period;
    vTaskDelayUntil(&last,period);
  }
}

void logicTask(void*){
  app.sensors.begin(millis());
  char logline[200];
  app.sensors.hw.report(logline,sizeof(logline));
  Serial.println(logline);
  Serial.printf("[TIME] UTC+8 %s\n",app.sensors.clock.online()?"NTP pending":"offline 12:00");
  Serial.println("[M4] READY logic=0 render=1");
  TickType_t last=xTaskGetTickCount();
  uint32_t then=millis(),stackAt=then;
  bool first=true;
  for(;;){
    uint32_t now=millis();
    app.sensors.hw.tick(now);
    app.simElapsed+=app.sensors.clock.tick(now);
    if(first||now-then>=cfg::sensorMs){
      first=false;
      app.update(now,now-then,esp_random());
      then=now;
      portENTER_CRITICAL(&mux);
      inputs=app.sample;targets=app.pose;app.feedback=telemetry;
      portEXIT_CRITICAL(&mux);
    }
    if(!app.stack0||now-stackAt>=1000){
      app.stack0=uxTaskGetStackHighWaterMark(nullptr);stackAt=now;
    }
    cli::poll(app,now);
    constexpr auto period=pdMS_TO_TICKS(25);
    if(xTaskGetTickCount()-last>2*period)last=xTaskGetTickCount()-period;
    vTaskDelayUntil(&last,period);
  }
}
}
void setup(){
  Serial.begin(cfg::baud);
  delay(250);
  Serial.printf("\n[BOOT] Holo-Cat V1 M4 Core=%d.%d.%d\n",ESP_ARDUINO_VERSION_MAJOR,
      ESP_ARDUINO_VERSION_MINOR,ESP_ARDUINO_VERSION_PATCH);
  for(int pin:{cfg::red,cfg::green,cfg::blue}){
    pinMode(pin,OUTPUT);digitalWrite(pin,HIGH);
  }
  if(!loadCalibration())Serial.println("[NVS] defaults");
  app.controls.mirror=cal.mirror;targets.control=app.controls;
  if(!display::begin()||!rgb::begin()){
    Serial.println("[M4] FAIL display or PWM");return;
  }
  Serial.printf("[HAL] mirror=%u dma=%d FreeHeap=%u\n",unsigned(cal.mirror),display::dma(),unsigned(ESP.getFreeHeap()));
  if(xTaskCreatePinnedToCore(renderTask,"RenderTask",6144,nullptr,cfg::renderPriority,nullptr,cfg::renderCore)!=pdPASS){
    Serial.println("[M4] FAIL RenderTask");return;
  }
  if(xTaskCreatePinnedToCore(logicTask,"LogicTask",6144,nullptr,cfg::logicPriority,nullptr,cfg::logicCore)!=pdPASS)
    Serial.println("[M4] FAIL LogicTask");
}
void loop(){delay(1000);}

#pragma once
#include "../hal/hal_display.h"
#include "../hal/hal_rgb.h"
#include "cat_renderer.h"
// Only RenderTask may touch the live devices. DMA retry is edge-triggered.
inline void applyControls(const CatPose &p,const SensorSnapshot &s){
  static RenderControl last;
  static bool first=true;
  const auto &q=p.control;
  if(first || q.mirror!=last.mirror){
    if(display::mirror()!=unsigned(q.mirror))display::setMirror(q.mirror);
  }
  if(q.dmaRequest!=last.dmaRequest)display::setDMA(q.dma==1);
  if(q.blackout!=last.blackout)display::blackout();
  if(first||q.brightness!=last.brightness)display::setBrightness(q.brightness);
  if(q.rgbManual){
    if(!last.rgbManual||q.red!=last.red||q.green!=last.green||q.blue!=last.blue)
      rgb::manual(q.red,q.green,q.blue);
  }else if(first||last.rgbManual)rgb::breath();
  cat.accept(p,s);
  first=false;last=q;
}

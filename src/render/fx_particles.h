#pragma once
#include "indexed_canvas.h"
#include "types.h"
class FxParticles {
  struct Slot {float phase;int x,y;};
  Slot slots[16]={};
  SensorSnapshot values;
public:
  void readings(const SensorSnapshot &s){values=s;}
  FxParticles();
  void back(IndexedCanvas &c,Preview state,float t,float tilt);
  void front(IndexedCanvas &c,Preview state,float t,float tilt,int x,int y);
};

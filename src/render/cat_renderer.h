#pragma once
#include "types.h"
#include "fx_particles.h"
#include "palette_mgr.h"
#include "spring_math.h"

class CatRenderer {
  PaletteMgr palette;
  FxParticles fx;
  Preview state=Preview::Calm;
  CatPose pose,target;
  bool driven=false;
  RenderControl last;
  bool running=false;
  Spring1D eye{0,260,24}, pupil{.45f,260,24}, head{0,90,14};
  Spring1D scale{1,140,14}, jump{0,140,14};
  Spring1D left{.28f,70,9},right{.28f,70,9},tail{10,70,9};
  float roll=0,age=0,hudAge=5,blinkAge=1,blinkIn=5;
  void update(float dt,float t,float breath,float lux);
public:
  void accept(const CatPose &next,const SensorSnapshot &sensor);
  void theme(int id){pose.themeId=uint8_t(id);}
  bool preview(const char *name);
  void tilt(int angle){roll=angle;}
  void hud(){hudAge=0;}
  void blink(){blinkAge=0;blinkIn=5.6f;}
  const char *name() const;
  const CatPose &current() const {return pose;}
  Color888 frame(IndexedCanvas &c,uint16_t *wire,float dt,float t,float breath,float lux);
};
extern CatRenderer cat;

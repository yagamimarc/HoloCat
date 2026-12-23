#pragma once
#include <math.h>
#include "../hal/hal_sensors.h"
#include "pose_mapper.h"
#include "mood_engine.h"
#include "../debug/demo_scripts.h"

// Exclusively owned by LogicTask. Only the two value objects cross cores.
struct Controller {
  DemoScripts demo;
  HybridSensorProvider sensors;
  MoodEngine mood;
  PetFSM fsm;
  RenderControl controls;
  SensorSnapshot sample,feedback;
  CatPose pose;
  uint32_t stack0=0,previousTap=0,simElapsed=0;
  void update(uint32_t now,uint32_t dt,uint32_t random){
    demo.tick(*this,now);
    bool injected=(sensors.mask&Tap)!=0;
    sample=sensors.sample(now);
    bool tapped=injected || (!demo.running() && sample.lastTapMs && sample.lastTapMs!=previousTap);
    previousTap=sensors.hw.real.lastTapMs;
    mood.tick(sample,simElapsed,tapped||sample.shakeLevel>=1.8f||fabsf(sample.rollDeg)>=25);
    if(controls.preview<0)fsm.tick(sample,mood.v,simElapsed,dt,tapped,random);
    simElapsed=0;
    pose=mapPose(fsm,sample,mood.v);
    if(demo.happy(now)){pose.visual=Preview::Tap;pose.lidTop=.82f;}
    pose.control=controls;
    pose.control.blink+=fsm.blink;
    pose.control.hud+=fsm.hud;
    if(controls.tiltSet){
      pose.tilt=controls.tilt;pose.offsetX=.84f*controls.tilt;
      pose.lookX=fmaxf(-8,fminf(8,controls.tilt*.27f));
    }
  }
};

#pragma once
#include "../core/mood_engine.h"
#include "../core/pet_fsm.h"
struct Controller;
class DemoScripts {
  enum Id {None,Storm,Day,Poke} id=None;
  uint32_t start=0;
  unsigned stage=0;
  MoodEngine savedMood;
  PetFSM savedFsm;
public:
  bool running()const{return id!=None;}
  const char *name()const;
  bool run(Controller &app,const char *which,uint32_t now);
  void stop(Controller &app);
  void tick(Controller &app,uint32_t now);
  bool happy(uint32_t now)const{return id==Poke && now-start>=24000 && now-start<25800;}
};

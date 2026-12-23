#pragma once
#include "types.h"
struct PetFSM {
  PetState state=PetState::IDLE_CALM;
  IdleMicroAction micro=IdleMicroAction::NONE,previous=IdleMicroAction::NONE;
  bool hot=false,cold=false,storm=false,sleep=false;
  uint32_t age=0,dark=0,asleep=0,light=0,grumpy=0,ear=0,tap=0,shake=0;
  uint32_t idle=0,delayMs=0,microAge=0,interaction=0,blink=0,hud=0;
  void tick(const SensorSnapshot &s,const PetMoodVector &m,uint32_t virtualMs,
            uint32_t realMs,bool tapped,uint32_t random);
  const char *name()const;
};

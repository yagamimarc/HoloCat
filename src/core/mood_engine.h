#pragma once
#include "types.h"
struct MoodEngine {
  PetMoodVector v;
  uint32_t remainder=0,hungrySec=0,dirtySec=0;
  bool eating=false,washing=false;
  void tick(const SensorSnapshot &s,uint32_t elapsed,bool contact);
  void care(bool hunger,bool cause);
};

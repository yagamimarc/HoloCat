#pragma once
#include "hal_i2c_sensors.h"
#include "hal_time.h"
enum OverrideMask : uint16_t {Lux=1,Temp=2,Hum=4,Drop=8,Tilt=16,Shake=32,Tap=64,Clock=128};
struct HybridSensorProvider {
  I2CSensors hw;
  PetClock clock;
  SensorSnapshot mock;
  uint16_t mask=0;
  uint32_t lastLight=0,shakeAt=0;
  bool dead=false,curve=false;
  float blend=0;
  const char *source="R21";
  void begin(uint32_t now);
  SensorSnapshot sample(uint32_t now);
  void reset(){mask=0;mock={};clock.reset();}
};

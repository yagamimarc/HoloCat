#pragma once
#include <stdint.h>
struct Color888 {uint8_t r,g,b;};
class PaletteMgr {
  float channels[6]={184,242,255,255,200,87};
public:
  Color888 update(uint16_t *wire,uint8_t theme,float dt,float hudAlpha);
};

#pragma once
#include <stdint.h>
#include "../render/palette_mgr.h"
namespace rgb {
bool begin();
void manual(uint8_t r,uint8_t g,uint8_t b);
void breath();
void tick(float breath,Color888 color);
}

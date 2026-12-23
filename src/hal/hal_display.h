#pragma once
#include <stdint.h>
class IndexedCanvas;
namespace display {
IndexedCanvas &surface();
uint16_t *palette();
bool begin();
bool setMirror(unsigned mode);
bool setDMA(bool enable);
void present();
unsigned mirror();
bool dma();
bool setBrightness(int pct); // -1 is automatic
void blackout();
void updateLight(float lux);
float brightness();
bool automatic();
}

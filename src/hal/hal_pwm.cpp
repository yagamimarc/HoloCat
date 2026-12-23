#include <Arduino.h>
#include <esp_arduino_version.h>
#include "config.h"
#include "hal_pwm.h"

namespace pwm {
static constexpr uint8_t pins[]={cfg::backlight,cfg::red,cfg::green,cfg::blue};
static constexpr uint32_t hz=5000;
static bool attached[4]={};
bool writeRaw(Output output,uint8_t duty) {
 const uint8_t i=static_cast<uint8_t>(output);
 if(i>=4 || !attached[i]) return false;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
 return ledcWrite(pins[i],duty);
#else
 ledcWrite(i,duty);
 return true;
#endif
}
bool attach(Output output) {
 const uint8_t i=static_cast<uint8_t>(output);
 if(i>=4) return false;
 if(attached[i]) return true;
 const uint8_t off=i==0 ? 0 : 255;
 pinMode(pins[i],OUTPUT);
 digitalWrite(pins[i],off ? HIGH : LOW);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
 if(!ledcAttach(pins[i],hz,8)) return false;
#else
 if(ledcSetup(i,hz,8)<=0) return false;
 ledcAttachPin(pins[i],i);
#endif
 attached[i]=true;
 if(writeRaw(output,off)) return true;
 attached[i]=false;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
 ledcDetach(pins[i]);
#else
 ledcDetachPin(pins[i]);
#endif
 return false;
}
}

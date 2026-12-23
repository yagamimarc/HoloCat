#pragma once
#include <stdint.h>
class PetClock {
  uint32_t last=0,attempt=0,wall=43200000,sim=43200000;
  bool connecting=false,waiting=false,valid=false,manual=false;
  uint16_t speed=1;
  const char *result="idle";
  void start(uint32_t now);
  void stop();
public:
  void begin(uint32_t now);
  void sync(uint32_t now);
  const char *outcome()const{return result;}
  uint32_t tick(uint32_t now);
  uint32_t minutes()const{return sim/60000;}
  bool synced()const{return valid;}
  bool overridden()const{return manual||speed!=1;}
  bool online()const{return connecting;}
  uint16_t scale()const{return speed;}
  void set(int minutes){sim=minutes*60000u;manual=true;}
  void setScale(uint16_t n){speed=n;manual=true;}
  void reset(){manual=false;speed=1;sim=wall;}
};

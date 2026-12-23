#pragma once
#include <stdint.h>
#include <type_traits>

enum class Preview : uint8_t { Calm,Sleep,Hot,Cold,Storm,Hungry,Poop,Tap,Shake,Tilt };
struct RenderControl {
  int8_t mirror=4, brightness=-1, dma=-1, theme=-1, preview=-1;
  int8_t tilt=0;
  bool tiltSet=false, rgbManual=false;
  uint8_t red=0,green=0,blue=0;
  uint32_t blink=0,hud=0,blackout=0,scene=0,dmaRequest=0;
};
struct SensorSnapshot {
 bool hasBh=false, validTemp=false, validHum=false;
 float eyeLux=.5f;
 // Feedback travels in a separate snapshot owned by the render task.
 float fps=0,pushMs=0,bl=0,pupil=0,hud=0;
 uint32_t stack1=0,fpsSample=0;
 uint8_t mirror=4,theme=0;
 bool dma=false;
 bool hasLdr=false, hasTempHum=false, hasPressure=false, hasImu=false, hasValidTime=false;
 float luxNorm=.5f, tempC=24.f, humidityPct=50.f, pressureHpa=1013.2f, pressDelta3h=0.f;
 float rollDeg=0.f, pitchDeg=0.f, shakeLevel=0.f;
 uint32_t lastTapMs=0;
 uint8_t hour=12, minute=0;
};
struct PetMoodVector {
 float energy=.85f, comfort=.90f, hunger=.15f, dirt=0.f, arousal=.10f;
};
enum class PetState : uint8_t {
 IDLE_CALM=0, SLEEP_LIGHT, SLEEP_DEEP, ENV_HOT, ENV_COLD, ENV_STORM,
 CARE_HUNGRY, CARE_POOP, REACT_TAP, REACT_TILT, REACT_SHAKE
};
enum class IdleMicroAction : uint8_t {
 NONE=0, LOOK_LEFT, LOOK_RIGHT, EAR_TWITCH_L, EAR_TWITCH_R, DOUBLE_BLINK, YAWN_STRETCH, TAIL_SWISH
};
struct CatPose {
 RenderControl control;
 Preview visual=Preview::Calm;
 float tilt=0;
 uint32_t interaction=0;
 bool grumpy=false, yawn=false;
 float offsetX=0.f, offsetY=0.f, scaleY=1.f, lookX=0.f, lookY=0.f, pupilW=.45f;
 float lidTop=0.f, lidBot=0.f, lidSlant=0.f;
 float earAngleL=.28f, earAngleR=.28f, tailFreq=1.2f, tailAmp=10.f;
 bool tailCurled=false, tailBristle=false, tongueOut=false;
 uint8_t themeId=0;
 float hudAlpha=0.f;
};
static_assert(std::is_trivially_copyable<SensorSnapshot>::value &&
 std::is_trivially_copyable<CatPose>::value,"Cross-core snapshots must be copyable");

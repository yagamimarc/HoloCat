#include "pose_mapper.h"
#include "../render/spring_math.h"

CatPose mapPose(const PetFSM &f,const SensorSnapshot &s,const PetMoodVector &m){
  using P=PetState;
  using A=IdleMicroAction;
  CatPose p;
  p.interaction=f.interaction;
  p.pupilW=pupilFor(s.eyeLux);
  p.tilt=limit(s.rollDeg,-40,40);
  p.offsetX=.84f*p.tilt;
  p.lookX=limit(p.tilt*.27f,-8,8);
  p.lookY=limit(s.pitchDeg*.07f,-1,1);
  p.tailAmp=6+4*m.energy+3*m.arousal;
  p.tailFreq=.95f+.3f*m.comfort;
  p.lidTop=.1f*(1-m.energy);
  switch(f.state){
    case P::SLEEP_LIGHT:case P::SLEEP_DEEP:
      p.visual=Preview::Sleep;p.themeId=1;p.scaleY=f.state==P::SLEEP_DEEP?.76f:.82f;
      p.offsetY=7;p.tailCurled=true;p.tailAmp=2;p.lidTop=1;
      p.earAngleL=p.earAngleR=.76f;
      if(f.ear)p.earAngleL+=.18f*sinf(f.ear*.015708f);
      break;
    case P::ENV_HOT:p.visual=Preview::Hot;p.themeId=2;p.tongueOut=true;
      p.scaleY=.91f;p.lookY=1;p.lidTop=.42f;break;
    case P::ENV_COLD:p.visual=Preview::Cold;p.themeId=3;p.tailCurled=true;break;
    case P::ENV_STORM:p.visual=Preview::Storm;p.themeId=4;p.lookY=-1;
      p.lidTop=.18f;p.lidSlant=-1;p.earAngleL=p.earAngleR=.63f;break;
    case P::CARE_HUNGRY:p.visual=Preview::Hungry;p.themeId=5;p.lookY=-1;
      p.lookX=0;p.lidBot=.08f;p.lidSlant=-1;if(f.age<800)p.pupilW=.84f;break;
    case P::CARE_POOP:p.visual=Preview::Poop;p.offsetX-=21;p.lookX=7;
      p.earAngleL=p.earAngleR=1.18f;p.lidTop=.27f;p.lidSlant=1;break;
    case P::REACT_TAP:p.visual=Preview::Tap;p.lookX=p.lookY=0;
      if(f.age<800)p.pupilW=.84f;
      if(f.age<250){p.earAngleL+=.18f;p.offsetY=-9;}
      if(f.age>800&&f.age<2100)p.lidTop=.82f;
      break;
    case P::REACT_SHAKE:p.visual=Preview::Shake;p.themeId=6;p.scaleY=1.09f;
      p.tailBristle=f.age<350;p.tailFreq=5;p.tailAmp=16;p.earAngleL=p.earAngleR=1.18f;
      if(f.age<800)p.pupilW=.84f;
      break;
    case P::REACT_TILT:p.visual=Preview::Tilt;break;
    case P::IDLE_CALM:{
      float pulse=sinf(f.microAge*.00104719755f);
      switch(f.micro){
        case A::LOOK_LEFT:p.lookX=-8*pulse;break;
        case A::LOOK_RIGHT:p.lookX=8*pulse;break;
        case A::EAR_TWITCH_L:case A::EAR_TWITCH_R:
          if(f.microAge<600)(f.micro==A::EAR_TWITCH_L?p.earAngleL:p.earAngleR)+=.18f*sinf(f.microAge*.015708f);
          break;
        case A::YAWN_STRETCH:p.scaleY+=.12f*pulse;p.yawn=pulse>.65f;p.lidTop=.88f*pulse;break;
        case A::TAIL_SWISH:p.tailAmp+=9*pulse;p.tailFreq=3;break;
        default:break;
      }
      break;
    }
  }
  if(f.grumpy){
    p.grumpy=true;p.earAngleL=p.earAngleR=1.18f;p.lidTop=.31f;p.lidSlant=1;
  }
  return p;
}

#pragma once
#include <math.h>
inline float limit(float x,float lo=0,float hi=1){return x<lo?lo:x>hi?hi:x;}
inline float smooth01(float x){x=limit(x);return x*x*(3-2*x);}
inline float evalBreath(float t){
  t=fmodf(t,4.4f);
  return smooth01(t<1.7f?t/1.7f:t<2.1f?1.f:(4.4f-t)/2.3f);
}
struct Spring1D {
  float pos,vel,target,k,d;
  Spring1D(float initial,float stiffness,float damping):
    pos(initial),vel(0),target(initial),k(stiffness),d(damping){}
  float step(float goal,float dt){
    dt=limit(dt,0,.05f);target=goal;
    vel+=((target-pos)*k-vel*d)*dt;
    return pos+=vel*dt;
  }
};
inline float pupilFor(float lux){
  return limit(.78f-.62f*powf(limit(lux),.7f),.16f,.78f);
}

#include "fx_particles.h"
#include <math.h>
FxParticles::FxParticles(){
  for(int i=0;i<16;i++) slots[i]={i*.76f,16+(i*67)%169,30+(i*43)%143};
}
void FxParticles::back(IndexedCanvas &c,Preview s,float t,float tilt){
  for(int i=0;i<9;i++){
    const auto &p=slots[i];
    int x=p.x+lroundf(3*sinf(t*.48f+p.phase)-.35f*tilt);
    if(i<5) c.pixel(x,p.y+int(4*sinf(t*.6f+p.phase)),2+int(sinf(p.phase+t)+1));
    else if(s==Preview::Storm){
      int y=int(fmodf(t*77+p.y,172))+24;
      c.line(x,y,x-3,y+8,32+i%3);
    }
  }
}
static void star(IndexedCanvas &c,int x,int y,int a){
  c.drawHLine(x-3,y,7,a);c.drawVLine(x,y-3,7,a);c.rect(x-1,y-1,3,3,a,true);
  c.pixel(x,y,15);
}
void FxParticles::front(IndexedCanvas &c,Preview s,float t,float tilt,int x,int y){
  int shift=lroundf(.65f*tilt);
  for(int i=9;i<16;i++){
    auto &p=slots[i];
    int j=i-9,u=p.x+shift,v=p.y+int(5*sinf(t+p.phase));
    float a=t*2.6f+j*2.0944f;
    switch(s){
      case Preview::Storm:
        v=int(fmodf(t*104+p.y,176))+23;
        u-=v/7;c.line(u,v,u-2,v+6,33);c.pixel(u-2,v+6,35);break;
      case Preview::Cold:star(c,u,v,32+j%3);break;
      case Preview::Shake:
        if(j<3) star(c,x+shift+int(35*cosf(a)),y-39+int(5*sinf(a)),43);
        break;
      case Preview::Hot:
        if(j<2){
          u=x+shift+(j?47:-46);v=y-21+int(fmodf(17*t+j*19,35));
          c.fillTriangle(u,v,u-2,v+5,u+2,v+5,38);c.fillCircle(u,v+5,2,39);
        }break;
      case Preview::Sleep:
        if(j<2)c.text(int(fminf(193,x+36+shift+j*10)),y-32-int(fmodf(t*8+j*17,32)),"Z",9+j);
        break;
      case Preview::Hungry:
        if(!j){
          u=x+shift;v=y-39+int(2*sinf(a));
          c.drawHLine(u-8,v,16,42);c.drawTriangle(u-7,v,u-12,v-4,u-12,v+4,43);
          for(int k=-4;k<=2;k+=3)c.line(u+k-1,v-3,u+k+1,v+3,42);
          c.drawTriangle(u+5,v-4,u+11,v,u+5,v+4,43);
        }break;
      case Preview::Poop:
        u=166+shift;v=156;
        if(!j){
          for(int k=0;k<3;k++)c.fillRoundRect(u-10+3*k,v-5*k,21-6*k,7,3,45+k);
          c.fillCircle(u+2,v-10,3,47);
        }else if(j<3){
          int b=v-15-int(fmodf(7*t+6*j,13)),h=u-9+j*6;
          c.line(h,b,h+2,b-3,45);c.line(h+2,b-3,h,b-6,44);
        }break;
      default:if(j<3)c.pixel(u,v,4);break;
    }
  }
  // HUD indices become black at zero alpha. Reserve y=8..22 exclusively.
  char clock[]="00:00";
  clock[0]+=values.hour/10;clock[1]+=values.hour%10;
  clock[3]+=values.minute/10;clock[4]+=values.minute%10;
  c.text(32,9,clock,62,2);
  auto number=[&](int x,int v,char unit,bool valid){
    char str[6]="--";
    if(valid){
      int k=0;
      if(v<0){str[k++]='-';v=-v;}
      if(v>=100)str[k++]='1';
      if(v>=10)str[k++]='0'+v/10%10;
      str[k++]='0'+v%10;str[k++]=unit;str[k]=0;
    }
    c.text(x,13,str,60);
  };
  number(103,lroundf(values.tempC),'C',values.validTemp);
  number(146,lroundf(values.humidityPct),'%',values.validHum);
  c.drawRoundRect(94,9,5,11,2,57);
  c.fillCircle(96,19,3,61);c.drawVLine(96,13,6,61);
  c.fillTriangle(137,10,133,17,141,17,58);c.fillCircle(137,18,4,58);
  c.pixel(135,18,63);
}

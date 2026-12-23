#include "cat_renderer.h"
#include <string.h>
#include <initializer_list>

CatRenderer cat;
namespace {
constexpr int BASE_CX=100,BASE_CY=106;
constexpr const char *states[]={"calm","sleep","hot","cold","storm","hungry","poop","tap","shake","tilt"};
constexpr uint8_t themesByState[]={0,1,2,3,4,5,0,0,6,0};
int ir(float v){return int(lroundf(v));}
float closePulse(float t){return smooth01(t/.075f)*smooth01((.17f-t)/.08f);}
// A seated silhouette. The tail grows from behind the right haunch.
void drawTail(IndexedCanvas &c,const CatPose &p,int x,int y,float t){
  int xs[9],ys[9];
  float swing=sinf(t*p.tailFreq)*p.tailAmp;
  for(int i=0;i<=8;i++){
    float q=i/8.f;
    float dx=23+32*sinf(q*1.83f)+swing*q*q;
    float dy=-10+8*sinf(q*3.5f)-35*q*q;
    if(p.visual==Preview::Hungry){dx=24+23*sinf(q*1.9f)+swing*.35f*q;dy=-10-54*q;}
    if(p.tailCurled){
      dx=23+22*sinf(q*3.5f);
      dy=-13+13*cosf(q*3.9f);
    }
    if(p.tailBristle){dx+=((i%2)?2:-2)+sinf(60*t);dy-=17*q;}
    xs[i]=ir(x+dx);ys[i]=ir(y+dy);
  }
  for(int pass=0;pass<3;pass++)for(int i=1;i<=8;i++){
    int w=11-i/3+(p.tailBristle?3:0);
    c.drawThickLine(xs[i-1],ys[i-1],xs[i],ys[i],w-2*pass,
                    pass==0?3:pass==1?12:6);
  }
  c.fillCircle(xs[8],ys[8],3,13);
}

void paw(IndexedCanvas &c,int x,int y,int w,int edge){
  c.fillRoundRect(x-w,y-5,2*w+1,11,5,7);
  c.drawRoundRect(x-w,y-5,2*w+1,11,5,edge,2);
  for(int s:{-1,1})c.drawVLine(x+2*s,y+1,3,10);
}

void seated(IndexedCanvas &c,int x,int foot,int neck,float breath,float roll,bool tucked,bool wave){
  int shoulder=neck+9;
  int chest=22+ir(2*breath);
  // Folded thighs and the rear feet sit behind the tapered chest.
  for(int s:{-1,1}){
    int hx=x+s*23;
    c.fillEllipse(hx,foot-16,13,17,11);
    c.fillEllipse(hx,foot-16,11,15,6);
    paw(c,x+24*s,foot-3,9,11);
  }
  for(int y=neck;y<=foot-4;y++){
    float q=float(y-neck)/(foot-neck);
    int width=chest+ir(3*q*q-4*smooth01(1-3*q));
    c.drawHLine(x-width,y,width*2+1,13);
    c.drawHLine(x-width+2,y,width*2-3,6);
  }
  c.drawHLine(x-22,foot-4,45,12);
  c.drawHLine(x-22,foot-3,45,12);
  // Ruffled bib and a short luminous V under the chin.
  c.fillTriangle(x-16,shoulder,x+16,shoulder,x,shoulder+18,7);
  for(int s:{-1,1}){
    c.line(x+14*s,shoulder+4,x+7*s,shoulder+12,10);
    c.line(x+7*s,shoulder+12,x+7*s,shoulder+8,10);
    c.line(x+7*s,shoulder+8,x,shoulder+16,10);
  }
  for(int s:{-1,1}){
    bool lift=wave&&s<0;
    int px=x+s*(lift?29:11)+ir(roll*.08f);
    int py=foot-(lift?23:0);
    int elbow=x+s*14,top=shoulder+15;
    if(!tucked){
      c.drawThickLine(elbow,top,px,py-2,15,11);
      c.drawThickLine(elbow,top,px,py-2,11,6);
      c.fillEllipse(elbow,top,7,5,6);
    }
    paw(c,px,py,9,13);
    if(lift)c.fillEllipse(px,py,3,2,38);
  }
}

// Scan-convert a superellipse with exponent 3 using a single quarter profile.
void faceContour(IndexedCanvas &c,int x,int y,int rx,int ry){
  static float profile[257];
  static bool ready=false;
  if(!ready){
    for(int i=0;i<=256;i++){float q=i/256.f;profile[i]=cbrtf(1-q*q*q);}
    ready=true;
  }
  for(int layer=0;layer<3;layer++){
    int pad=layer==0?1:layer==1?0:-2;
    int h=ry+pad,w=rx+pad;
    for(int j=-h;j<=h;j++){
      int dx=ir(w*profile[(j<0?-j:j)*256/h]);
      c.drawHLine(x-dx,y+j,2*dx+1,layer==0?3:layer==1?13:6);
    }
  }
}
void ear(IndexedCanvas &c,int x,int y,int side,float angle){
  float flat=limit((angle-.28f)/.9f);
  float height=23*(1-.28f*flat);
  float dx=side*sinf(angle),dy=-cosf(angle);
  auto triangle=[&](float k,int ink,bool outline){
    int bx=x+ir(3*(1-k)*dx),by=y+ir(3*(1-k)*dy);
    int a=ir(-10*k*dy),b=ir(10*k*dx);
    int tx=bx+ir(height*k*dx),ty=by+ir(height*k*dy);
    if(outline)c.drawTriangle(bx-a,by-b,tx,ty,bx+a,by+b,ink);
    else c.fillTriangle(bx-a,by-b,tx,ty,bx+a,by+b,ink);
  };
  triangle(1.10f,3,false);triangle(1,13,false);triangle(.84f,6,false);
  triangle(1,13,true);triangle(.55f,9,false);
}
void drawEye(IndexedCanvas &c,const CatPose &p,int side,int x,int y,Preview s){
  int w=ir(20*(1-(side*p.lookX<0?.18f*fabsf(p.lookX)/8:0)));
  int l=x-w/2;
  for(int j=-8;j<=8;j++){
    int span=ir(w*sqrtf(1-j*j/76.f));
    c.drawHLine(x-span/2,y+j,span,24+(j+8)*5/16);
  }
  int r=ir((w/2-1)*p.pupilW);
  int px=x+ir(limit(p.lookX*.38f,-float(w/2-r-1),float(w/2-r-1)));
  int py=y+ir(p.lookY);
  c.fillEllipse(px,py,r,7,0);
  c.rect(px-(r>2?2:1),py-4,2,2,15,true);
  if(r>=4)c.pixel(px+2,py+4,28);
  int top=ir(17*p.lidTop),bottom=ir(17*p.lidBot);
  c.rect(l,y-8,w,top,6,true);
  c.rect(l,y+9-bottom,w,bottom,6,true);
  if(p.lidSlant!=0){
    int u=p.lidSlant>0?l:l+w-1,v=p.lidSlant>0?l+w-1:l;
    if(side<0){int tmp=u;u=v;v=tmp;}
    c.fillTriangle(u,y-8+top,v,y-8+top,u,y-8+top+ir(6*fabsf(p.lidSlant)),6);
  }
  if(s==Preview::Sleep || (s==Preview::Tap && p.lidTop>.7f)){
    c.rect(l,y-8,w,17,6,true);
    int bend=s==Preview::Sleep?3:-4;
    for(int j=-7;j<=7;j++) c.drawVLine(x+j,y+ir(bend*(1-j*j/49.f)),2,12);
  }
}
}
const char *CatRenderer::name()const{return states[int(state)];}
bool CatRenderer::preview(const char *value){
  for(unsigned i=0;i<sizeof(themesByState);i++) if(!strcmp(value,states[i])){
    state=Preview(i);theme(themesByState[i]);age=0;roll=state==Preview::Tilt?30:0;
    blinkAge=1;blinkIn=4.8f;
    if(state==Preview::Tap||state==Preview::Tilt) hud();else hudAge=5;
    return true;
  }
  return false;
}
void CatRenderer::accept(const CatPose &next,const SensorSnapshot &sensor){
  const auto &ctl=next.control;
  fx.readings(sensor);
  bool change=ctl.scene!=last.scene || !running;
  if(ctl.preview>=0){
    if(change)preview(states[ctl.preview]);
    driven=false;
    if(ctl.tiltSet)roll=ctl.tilt;
  }else{
    if(change||!driven||state!=next.visual||next.interaction!=target.interaction)
      preview(states[int(next.visual)]);
    target=next;
    driven=true;roll=next.tilt;
    pose.themeId=next.themeId;
  }
  if(ctl.theme>=0)pose.themeId=ctl.theme;
  if(ctl.blink!=last.blink)blink();
  if(ctl.hud!=last.hud)hud();
  last=ctl;running=true;
}
void CatRenderer::update(float dt,float t,float b,float lux){
  age+=dt;hudAge+=dt;blinkAge+=dt;blinkIn-=dt;
  if(!driven && blinkIn<=0) blink();
  bool sleep=state==Preview::Sleep,hot=state==Preview::Hot,cold=state==Preview::Cold;
  bool shock=state==Preview::Shake,poop=state==Preview::Poop,tap=state==Preview::Tap;
  bool hungry=state==Preview::Hungry,storm=state==Preview::Storm;
  float blinkV=closePulse(blinkAge)+closePulse(blinkAge-.235f);
  pose.hudAlpha=smooth01(hudAge/.32f)*smooth01((4-hudAge)/.65f);
  pose.visual=state;
  pose.yawn=false;
  if(driven){
    pose.lookX=limit(eye.step(target.lookX,dt),-8,8);
    pose.lookY=target.lookY;
    pose.pupilW=limit(pupil.step(target.pupilW,dt),.16f,.84f);
    pose.scaleY=scale.step(target.scaleY+.043f*b,dt);
    pose.offsetX=head.step(limit(target.offsetX,-35,34),dt)+(cold?1.2f*sinf(t*34):0);
    pose.offsetY=jump.step(target.offsetY-6*b,dt);
    pose.earAngleL=limit(left.step(target.earAngleL,dt),.1f,1.18f);
    pose.earAngleR=limit(right.step(target.earAngleR,dt),.1f,1.18f);
    pose.tailCurled=target.tailCurled;pose.tailBristle=target.tailBristle;
    pose.tailAmp=tail.step(target.tailAmp,dt);pose.tailFreq=target.tailFreq;
    pose.tongueOut=target.tongueOut;pose.yawn=target.yawn;
    pose.lidTop=target.lidTop+(1-target.lidTop)*blinkV;
    pose.lidBot=target.lidBot;pose.lidSlant=target.lidSlant;
    return;
  }
  float gaze=roll!=0?roll*.27f:poop?7.f:tap||sleep?0:2.8f*sinf(t*.65f);
  pose.lookX=limit(eye.step(limit(gaze,-8,8),dt),-8,8);
  pose.lookY=hungry?-1.f:hot?1.f:0;
  bool wide=(tap||hungry||shock)&&age<.8f;
  pose.pupilW=limit(pupil.step(wide?.84f:pupilFor(lux),dt),.16f,.84f);
  float squeeze=sleep?.80f:hot?.91f:shock?1.09f:1;
  pose.scaleY=scale.step(squeeze+.043f*b,dt);
  pose.offsetX=head.step(limit(.84f*roll-(poop?21:0),-35,34),dt);
  pose.offsetY=jump.step((sleep?7:0)-6*b-(tap&&age<.25f?9:0),dt);
  if(cold) pose.offsetX+=1.2f*sinf(t*34);
  float angle=shock||poop?1.18f:sleep?.76f:storm?.63f:.28f;
  float twitch=age<.23f&&tap?.18f:(fmodf(t,8.f)<.14f?.18f:0);
  pose.earAngleL=limit(left.step(angle+twitch,dt),.10f,1.18f);
  pose.earAngleR=limit(right.step(angle,dt),.10f,1.18f);
  pose.tailCurled=cold||sleep;pose.tailBristle=shock&&age<.35f;
  pose.tailAmp=tail.step(shock?16:sleep?2:10,dt);
  pose.tailFreq=shock?5:1.2f;
  pose.tongueOut=hot;
  float lid=hot?.42f:poop?.27f:storm?.18f:0;
  if(tap && age>.65f && age<2.2f) lid=.82f;
  pose.lidTop=lid+(1-lid)*blinkV;
  pose.lidBot=hungry?.08f:0;
  pose.lidSlant=poop?1:hungry||storm?-1:0;
}
Color888 CatRenderer::frame(IndexedCanvas &c,uint16_t *wire,float dt,float t,float b,float lux){
  update(limit(dt,0,.05f),t,b,lux);
  auto &p=pose;
  Color888 led=palette.update(wire,p.themeId,dt,p.hudAlpha);
  bool tucked=state==Preview::Sleep || state==Preview::Cold;
  int base=BASE_CX+ir(p.offsetX),x=base+ir(p.lookX*.45f);
  int foot=BASE_CY+44+ir(.44f*p.offsetY);
  int y=BASE_CY-31+ir(p.offsetY)+(tucked?16:0);
  int rx=ir(36/sqrtf(p.scaleY)),ry=ir(27*p.scaleY);
  c.clear();fx.back(c,state,t,roll); // L0
  float scaleRing=1-.12f*b;
  c.drawEllipse(100,170,ir(44*scaleRing),ir(10*scaleRing),3-ir(b*2));
  c.drawEllipse(100,170,ir(30*scaleRing),ir(7*scaleRing),4-ir(b*2));
  drawTail(c,p,base,foot,t);
  seated(c,base,foot,y+ry-8,b,roll,tucked,state==Preview::Tap && age<2.2f);
  faceContour(c,x,y,rx,ry);
  for(int s:{-1,1})ear(c,x+23*s,y-17,s,s<0?p.earAngleL:p.earAngleR);
  for(int s:{-1,1}){
    for(int j=0;j<2;j++){
      int u=x+s*(rx-4),v=y+4+6*j;
      int bend=state==Preview::Sleep?5:state==Preview::Tap?-3:0;
      c.line(u,v,u+7*s,v+j*2-1,9);
      c.line(u+7*s,v+j*2-1,u+14*s,v+5*j-3+bend,9);
    }
  }
  for(int s:{-1,1})drawEye(c,p,s,x+s*15+ir(p.lookX*.36f),y-2,state);
  c.fillTriangle(x-2,y+6,x+2,y+6,x,y+8,14);
  if(state==Preview::Shake||p.yawn)c.drawEllipse(x,y+13,3,4,13);
  else{
    if(p.tongueOut)c.fillRoundRect(x-2,y+12,5,7,2,39);
    for(int s:{-1,1}){
      c.line(x,y+10,x+3*s,y+13,12);
      c.line(x+3*s,y+13,x+6*s,y+11,12);
    }
  }
  fx.front(c,state,t,roll,x,y);
  return led;
}

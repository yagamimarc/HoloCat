#include "indexed_canvas.h"
#include "config.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

void IndexedCanvas::clear(uint8_t a){ memset(p,a,cfg::side*cfg::side); }
void IndexedCanvas::pixel(int x,int y,uint8_t a){
  if(unsigned(x)<cfg::side && unsigned(y)<cfg::side) p[y*cfg::side+x]=a;
}
void IndexedCanvas::line(int x,int y,int u,int v,uint8_t a){
  int dx=abs(u-x), dy=-abs(v-y), sx=x<u?1:-1, sy=y<v?1:-1, err=dx+dy;
  for(;;){
    pixel(x,y,a);
    if(x==u && y==v) break;
    int e=2*err;
    if(e>=dy){err+=dy;x+=sx;}
    if(e<=dx){err+=dx;y+=sy;}
  }
}
void IndexedCanvas::rect(int x,int y,int w,int h,uint8_t a,bool fill){
  if(w<1 || h<1) return;
  if(fill){
    int left=x<0?0:x, right=x+w>cfg::side?cfg::side:x+w;
    if(right<=left) return;
    for(int j=y<0?0:y;j<y+h && j<cfg::side;j++)
      memset(p+j*cfg::side+left,a,right-left);
    return;
  }
  line(x,y,x+w-1,y,a); line(x,y+h-1,x+w-1,y+h-1,a);
  line(x,y,x,y+h-1,a); line(x+w-1,y,x+w-1,y+h-1,a);
}
void IndexedCanvas::ellipse(int x,int y,int rx,int ry,uint8_t a,bool fill){
  if(rx<0 || ry<0) return;
  if(!rx || !ry){line(x-rx,y-ry,x+rx,y+ry,a);return;}
  for(int j=0;j<=ry;j++){
    int k=lroundf(rx*sqrtf(1.f-float(j*j)/(ry*ry)));
    if(fill){rect(x-k,y+j,2*k+1,1,a,true);rect(x-k,y-j,2*k+1,1,a,true);}
    else {pixel(x-k,y+j,a);pixel(x+k,y+j,a);pixel(x-k,y-j,a);pixel(x+k,y-j,a);}
  }
  if(!fill) for(int i=0;i<=rx;i++){
    int k=lroundf(ry*sqrtf(1.f-float(i*i)/(rx*rx)));
    pixel(x-i,y+k,a);pixel(x+i,y+k,a);pixel(x-i,y-k,a);pixel(x+i,y-k,a);
  }
}

// Five columns, bit 0 at the top. Unknown characters advance one blank cell.
void IndexedCanvas::text(int x,int y,const char *s,uint8_t a,int n){
  static constexpr char keys[]="0123456789:.-ABCDEFGHIJKLMNOPQRSTUVWXYZ%";
  static constexpr uint8_t font[][5]={
    {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
    {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,41,30},{0,54,54,0,0},{0,96,96,0,0},{8,8,8,8,8},
    {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
    {7,8,112,8,7},{97,81,73,69,67},{35,19,8,100,98}
  };
  static_assert(sizeof(font)==5*(sizeof(keys)-1),"glyph count");
  for(;*s;s++,x+=6*n){
    const char *key=strchr(keys,*s);
    if(key) for(int i=0;i<5;i++) for(int j=0;j<7;j++)
      if(font[key-keys][i] & (1<<j)) rect(x+i*n,y+j*n,n,n,a,true);
  }
}

void IndexedCanvas::drawThickLine(int x,int y,int u,int v,int width,uint8_t a){
  if(width<=0) return;
  if(width==1){line(x,y,u,v,a);return;}
  float dx=u-x,dy=v-y,inv=(dx||dy)?1.f/(dx*dx+dy*dy):0;
  float bias=(width%2)?0:.5f;
  int r=width/2;
  for(int j=(y<v?y:v)-r;j<=(y>v?y:v)+r;j++)
    for(int i=(x<u?x:u)-r;i<=(x>u?x:u)+r;i++){
      float px=i-x+bias,py=j-y+bias,k=(px*dx+py*dy)*inv;
      k=k<0?0:k>1?1:k;
      px-=k*dx;py-=k*dy;
      if(px*px+py*py<=width*width*.25f) pixel(i,j,a);
    }
}
static int inset(int j,int h,int r){
  int d=r-(j<h-1-j?j:h-1-j);
  return d>0?r-int(sqrtf(float(r*r-d*d))):0;
}
void IndexedCanvas::fillRoundRect(int x,int y,int w,int h,int r,uint8_t a){
  drawRoundRect(x,y,w,h,r,a,h);
}
void IndexedCanvas::drawRoundRect(int x,int y,int w,int h,int r,uint8_t a,int n){
  if(w<1||h<1||n<1||r<0) return;
  if(2*r>w) r=w/2;
  if(2*r>h) r=h/2;
  for(int j=0;j<h;j++){
    int m=inset(j,h,r);
    if(j<n||j>=h-n||w<=2*n) drawHLine(x+m,y+j,w-2*m,a);
    else{
      int b=n+inset(j-n,h-2*n,r>n?r-n:0);
      drawHLine(x+m,y+j,b-m,a);
      drawHLine(x+w-b,y+j,b-m,a);
    }
  }
}
void IndexedCanvas::drawTriangle(int x,int y,int u,int v,int s,int t,uint8_t a){
  line(x,y,u,v,a);line(u,v,s,t,a);line(s,t,x,y,a);
}
void IndexedCanvas::fillTriangle(int x,int y,int u,int v,int s,int t,uint8_t a){
  auto order=[](int &x,int &y,int &u,int &v){
    if(y>v){int p=x,q=y;x=u;y=v;u=p;v=q;}
  };
  order(x,y,u,v);order(u,v,s,t);order(x,y,u,v);
  if(y==t){drawTriangle(x,y,u,v,s,t,a);return;}
  for(int j=y<0?0:y;j<=t && j<cfg::side;j++){
    int l=x+(s-x)*(j-y)/(t-y);
    int r=(j<v||v==t)?x+(u-x)*(j-y)/(v-y):u+(s-u)*(j-v)/(t-v);
    drawHLine(l<r?l:r,j,abs(l-r)+1,a);
  }
}

void calibration(IndexedCanvas &c){
  c.clear();
  c.rect(0,0,200,200,1); c.rect(10,10,180,180,2);
  c.text(18,18,"TL",2,2);
  c.line(100,17,100,34,2); c.line(92,25,100,17,2); c.line(108,25,100,17,2);
  c.text(89,40,"UP",1,2);
  c.text(19,90,"L",1,3); c.text(166,90,"R",1,3);
  c.circle(100,100,22,6);
  c.line(68,100,132,100,1); c.line(100,68,100,132,1);
  c.rect(98,98,5,5,2);
  for(int i=0;i<3;i++){
    c.rect(36+46*i,144,36,22,3+i,true);
    c.text(49+46*i,170,i==0?"R":i==1?"G":"B",1,2);
  }
}

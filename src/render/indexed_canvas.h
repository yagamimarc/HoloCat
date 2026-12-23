#pragma once
#include <stdint.h>

class IndexedCanvas {
  uint8_t *p;
public:
  explicit IndexedCanvas(uint8_t *data):p(data){}
  void clear(uint8_t ink=0);
  void pixel(int x,int y,uint8_t ink);
  void line(int x,int y,int x1,int y1,uint8_t ink);
  void rect(int x,int y,int w,int h,uint8_t ink,bool fill=false);
  void ellipse(int x,int y,int rx,int ry,uint8_t ink,bool fill=false);
  void circle(int x,int y,int r,uint8_t ink,bool fill=false){ellipse(x,y,r,r,ink,fill);}
  void putPixel(int x,int y,uint8_t a){pixel(x,y,a);}
  void drawHLine(int x,int y,int w,uint8_t a){rect(x,y,w,1,a,true);}
  void drawVLine(int x,int y,int h,uint8_t a){rect(x,y,1,h,a,true);}
  void drawLine(int x,int y,int u,int v,uint8_t a){line(x,y,u,v,a);}
  void drawThickLine(int x,int y,int u,int v,int width,uint8_t a);
  void fillCircle(int x,int y,int r,uint8_t a){circle(x,y,r,a,true);}
  void drawCircle(int x,int y,int r,uint8_t a){circle(x,y,r,a);}
  void fillEllipse(int x,int y,int rx,int ry,uint8_t a){ellipse(x,y,rx,ry,a,true);}
  void drawEllipse(int x,int y,int rx,int ry,uint8_t a){ellipse(x,y,rx,ry,a);}
  void fillRoundRect(int x,int y,int w,int h,int r,uint8_t a);
  void drawRoundRect(int x,int y,int w,int h,int r,uint8_t a,int width=1);
  void fillTriangle(int x,int y,int u,int v,int s,int t,uint8_t a);
  void drawTriangle(int x,int y,int u,int v,int s,int t,uint8_t a);
  void text(int x,int y,const char *s,uint8_t ink,int scale=1);
};
void calibration(IndexedCanvas &c);

#include "palette_mgr.h"
#include "spring_math.h"
#include "config.h"

static constexpr uint8_t themes[][6]={
 {184,242,255,255,200,87},{168,116,56,255,186,112},{255,123,84,255,225,105},
 {136,217,255,200,182,255},{155,137,255,156,236,251},{255,209,102,255,159,28},
 {224,255,255,135,251,255}
};
static uint16_t encode(float r,float g,float b,float gain){
  auto byte=[gain](float c){return int(limit(c*gain+.5f,0,255));};
  return cfg::spi565(((byte(r)>>3)<<11)|((byte(g)>>2)<<5)|(byte(b)>>3));
}
Color888 PaletteMgr::update(uint16_t *w,uint8_t theme,float dt,float alpha){
  if(theme>6) theme=0;
  for(int i=0;i<6;i++) channels[i]+=(themes[theme][i]-channels[i])*limit(dt/1.8f);
  const float gain[]={0,.055f,.09f,.16f,.21f,.065f,.115f,.22f,.32f,.48f,.6f,.72f,.86f,1,1.18f};
  w[0]=0;
  for(int i=1;i<15;i++) w[i]=encode(channels[0],channels[1],channels[2],gain[i]);
  w[15]=0xffff;
  for(int i=0;i<16;i++){
    w[16+i]=encode(channels[3],channels[4],channels[5],.1f+.069f*i);
    w[48+i]=encode(255,255,255,limit(alpha)*(i+1)/16);
  }
  static constexpr uint8_t fx[][3]={{114,218,255},{255,104,103},{255,205,78},{185,122,44}};
  for(int i=0;i<16;i++){
    const auto &f=fx[i/4];
    w[32+i]=encode(f[0],f[1],f[2],.24f+.25f*(i%4));
  }
  return {uint8_t(channels[0]+.5f),uint8_t(channels[1]+.5f),uint8_t(channels[2]+.5f)};
}

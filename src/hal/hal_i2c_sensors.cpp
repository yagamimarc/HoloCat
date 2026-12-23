#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "hal_i2c_sensors.h"

namespace {
bool ping(uint8_t a){
  Wire.beginTransmission(a);
  return Wire.endTransmission()==0;
}
bool sendBytes(uint8_t a,uint8_t reg,int v=-1,int w=-1){
  Wire.beginTransmission(a);Wire.write(reg);
  if(v>=0)Wire.write(uint8_t(v));
  if(w>=0)Wire.write(uint8_t(w));
  return Wire.endTransmission()==0;
}
bool readBytes(uint8_t a,uint8_t *data,size_t len,int reg=-1){
  if(reg>=0){
    Wire.beginTransmission(a);Wire.write(uint8_t(reg));
    if(Wire.endTransmission(false)!=0)return false;
  }
  if(Wire.requestFrom(a,len)!=len)return false;
  for(size_t i=0;i<len;i++)data[i]=Wire.read();
  return true;
}
int16_t be16(const uint8_t *p){return int16_t((p[0]<<8)|p[1]);}
float squared(float v){return v*v;}
float deg(float x,float y,float z){
  return atan2f(x,sqrtf(squared(y)+squared(z)))*57.29578f;
}
}
float PressureTrend::push(uint32_t now,float hpa){
  if(!count && !used)since=now;
  if(count && now-since>=300000u){
    bins[next]=sum/count;
    next=(next+1)%36;
    if(used<36)used++;
    since+=300000u;
    sum=0;count=0;
  }
  sum+=hpa;count++;
  return hpa-(used?bins[used==36?next:0]:sum/count);
}
void MotionFilter::feed(float x,float y,float z,uint32_t now,const Calibration &p){
  if(p.imuSwap){float tmp=x;x=y;y=tmp;}
  if(p.imuInvX)x=-x;
  if(p.imuInvY)y=-y;
  if(!ready){gx=x;gy=y;gz=z;ready=true;}
  gx+=.12f*(x-gx);gy+=.12f*(y-gy);gz+=.12f*(z-gz);
  roll=deg(gx,gy,gz);pitch=deg(gy,gx,gz);
  float hp=fabsf(sqrtf(squared(x)+squared(y)+squared(z))-sqrtf(squared(gx)+squared(gy)+squared(gz)));
  peakHp=fmaxf(peakHp,hp);
  // Store only peaks, expire by wall time even if one read was missed.
  if(hp>=cfg::shakeG){
    peaks[peakIndex]=now;peakIndex=(peakIndex+1)%12;
    if(filled<12)filled++;
    lastPeak=now;
  }
  int hits=0;
  for(int i=0;i<filled;i++)if(now-peaks[i]<300)hits++;
  if(hits>=3)shake=fmaxf(1.95f,shake*.7f+.3f*hp);
  else shake*=.78f;
  if(hp>p.tapTh){
    if(!high){start=now;high=true;}
  }else if(high){
    if(now-start<180 && (!hasTap||now-lastTap>=800) && hits<2 && shake<.5f){
      lastTap=now;hasTap=true;
    }
    high=false;
  }
}
bool I2CSensors::setupBmp(uint8_t a){
  uint8_t id=0,raw[24];
  if(!readBytes(a,&id,1,0xd0)||(id!=0x58&&id!=0x60)||!readBytes(a,raw,24,0x88))return false;
  for(int i=0;i<12;i++){
    uint16_t u=raw[i*2]|(raw[i*2+1]<<8);
    coef[i]=(i==0||i==3)?int32_t(u):int32_t(int16_t(u));
  }
  if(!coef[0]||!coef[3]||coef[3]==65535)return false;
  if(!sendBytes(a,0xf5,0xa0)||!sendBytes(a,0xf4,0x27))return false;
  bmpId=id;return true;
}
// Bosch floating point compensation, coefficients T1..T3 and P1..P9.
float I2CSensors::pressure(const int32_t *c,int32_t t,int32_t p){
  double a=(t/16384.-c[0]/1024.)*c[1],b=t/131072.-c[0]/8192.;
  a=(a+b*b*c[2])*.5-64000.;
  b=a*a*c[8]/32768.+a*c[7]*2.;
  b=b/4.+c[6]*65536.;
  a=(c[5]*a*a/524288.+c[4]*a)/524288.;
  a=(1.+a/32768.)*c[3];
  if(a==0)return NAN;
  double pressure=((1048576.-p)-b/4096.)*6250./a;
  return (pressure+(c[11]*pressure*pressure/2147483648.+c[10]*pressure/32768.+c[9])/16.)/100.;
}
bool I2CSensors::readBmp(uint32_t now){
  uint8_t d[6];
  if(!readBytes(bmp.addr,d,6,0xf7))return false;
  int32_t p=(d[0]<<12)|(d[1]<<4)|(d[2]>>4),t=(d[3]<<12)|(d[4]<<4)|(d[5]>>4);
  if(p==0x80000||t==0x80000)return false;
  float hpa=pressure(coef,t,p);
  if(!(hpa>=300&&hpa<=1100))return false;
  real.pressureHpa=hpa;real.pressDelta3h=trend.push(now,hpa);
  return true;
}
bool I2CSensors::readAht(){
  uint8_t d[7];
  if(!readBytes(aht.addr,d,7)||(d[0]&0x88)!=0x08)return false;
  uint8_t crc=0xff;
  for(int i=0;i<6;i++){
    crc^=d[i];
    for(int j=0;j<8;j++)crc=(crc&128)?(crc<<1)^0x31:crc<<1;
  }
  if(crc!=d[6])return false;
  real.humidityPct=((d[1]<<12)|(d[2]<<4)|(d[3]>>4))*100.f/1048576;
  real.tempC=(((d[3]&15)<<16)|(d[4]<<8)|d[5])*200.f/1048576-50+cal.tempOff;
  return true;
}
bool I2CSensors::readImu(uint32_t now){
  uint8_t d[6];
  if(!readBytes(mpu.addr,d,6,0x3b))return false;
  motion.feed(be16(d)/4096.f,be16(d+2)/4096.f,be16(d+4)/4096.f,now,cal);
  real.rollDeg=fminf(90,fmaxf(-90,motion.roll-cal.imuZeroR));
  real.pitchDeg=fminf(90,fmaxf(-90,motion.pitch-cal.imuZeroP));
  real.shakeLevel=motion.shake;real.lastTapMs=motion.lastTap;
  return true;
}
// No-hold commands leave the bus available to the MPU between conversions.
void I2CSensors::pollSht(uint32_t now,bool start){
  if(!sht.addr)return;
  auto failed=[&](){
    shtPhase=ShtPhase::Idle;
    sht.result(false,errorCount);
    if(!sht.addr)real.hasTempHum=false;
  };
  if(shtPhase==ShtPhase::Idle){
    if(!start)return;
    if(!sendBytes(sht.addr,0xf3)){failed();return;}
    shtSince=now;shtPhase=ShtPhase::Temperature;
    return;
  }
  bool humidity=shtPhase==ShtPhase::Humidity;
  if(now-shtSince<(humidity?50u:100u))return;
  uint8_t d[3];
  if(!readBytes(sht.addr,d,3)){failed();return;}
  // SHT2x CRC starts at 0 and covers the unmasked data including status bits.
  uint8_t crc=0;
  for(int i=0;i<2;i++){
    crc^=d[i];
    for(int j=0;j<8;j++)crc=uint8_t((crc<<1)^((crc&0x80)?0x31:0));
  }
  if(crc!=d[2] || bool(d[1]&2)!=humidity){failed();return;}
  uint16_t value=(uint16_t(d[0])<<8)|(d[1]&0xfc);
  if(!humidity){
    shtTemp=value;
    if(!sendBytes(sht.addr,0xf5)){failed();return;}
    shtSince=now;shtPhase=ShtPhase::Humidity;
    return;
  }
  float temp=-46.85f+175.72f*shtTemp/65536.f;
  if(temp < -40.f || temp>125.f){failed();return;}
  real.tempC=temp+cal.tempOff;
  real.humidityPct=fminf(100.f,fmaxf(0.f,-6.f+125.f*value/65536.f));
  real.hasTempHum=true;
  sht.result(true,errorCount);
  shtPhase=ShtPhase::Idle;
}
void I2CSensors::detect(uint32_t now){
  sht={};shtPhase=ShtPhase::Idle;
  aht={};bmp={};mpu={};bh={};pending=false;bmpId=0;
  real={};motion={};trend={};
  if(found[0x38]){
    uint8_t status=0;
    if(sendBytes(0x38,0x71) && readBytes(0x38,&status,1) &&
       ((status&8)||sendBytes(0x38,0xbe,8,0)))aht.addr=0x38;
  }
  if(!aht.addr && found[0x40])sht.addr=0x40;
  for(int a=0x76;a<=0x77;a++)if(found[a] && setupBmp(a)){bmp.addr=a;break;}
  for(int a=0x68;a<=0x69;a++){
    uint8_t id=0;
    if(found[a] && readBytes(a,&id,1,0x75) && (id==0x68||id==0x70||id==0x98) &&
       sendBytes(a,0x6b,1) && sendBytes(a,0x1c,0x10) && sendBytes(a,0x1a,3)){
      mpu.addr=a;break;
    }
  }
  if(found[0x23] && sendBytes(0x23,1) && sendBytes(0x23,0x10))bh.addr=0x23;
  lastEnv=now-4900;lastBh=imuStart=now;
}
void I2CSensors::begin(uint32_t now){
  bus=Wire.begin(cfg::sda,cfg::scl,100000);
  Wire.setTimeOut(20);
  if(!bus){++errorCount;return;}
  const uint8_t known[]={0x38,0x40,0x76,0x77,0x68,0x69,0x23};
  for(auto a:known)found[a]=ping(a);
  detect(now);
}
void I2CSensors::scan(bool reprobe,uint32_t now){
  if(!bus){begin(now);if(!bus)return;}
  memset(found,0,sizeof(found));scanAt=8;
  pendingRescan=reprobe;
}
void I2CSensors::report(char *buf,unsigned len)const{
  int n=snprintf(buf,len,"[I2C] CN1 SDA=27 SCL=22 100kHz timeout=20ms bus=%d ACK=",bus);
  bool any=false;
  for(int i=8;i<120 && n+4<int(len);i++)if(found[i]){
    n+=snprintf(buf+n,len-n,"%02X ",i);any=true;
  }
  if(n<int(len))snprintf(buf+n,len-n,"%s AHT=%02X SHTprobe=%02X BMP=%02X(id=%02X) MPU=%02X BH=%02X",
      any?"":"none",aht.addr,sht.addr,bmp.addr,bmpId,mpu.addr,bh.addr);
}
void I2CSensors::tick(uint32_t now){
  if(!bus)return;
  if(mpu.addr && now-imuStart>=100){
    if(mpu.result(readImu(now),errorCount))real.hasImu=true;
    if(!mpu.addr){real.hasImu=false;real.rollDeg=real.pitchDeg=real.shakeLevel=0;real.lastTapMs=0;}
  }
  if(scanAt){
    found[scanAt]=ping(scanAt);
    if(++scanAt==120){scanAt=0;if(pendingRescan)detect(now);}
  }
  if(pending && now-trigger>=100){
    pending=false;
    if(aht.result(readAht(),errorCount))real.hasTempHum=true;
    if(!aht.addr)real.hasTempHum=false;
  }
  if(bh.addr && now-lastBh>=250){
    lastBh=now;uint8_t d[2];
    if(bh.result(readBytes(bh.addr,d,2),errorCount)){
      float lux=((d[0]<<8)|d[1])/1.2f;
      real.luxNorm=fminf(1,log1pf(lux)/logf(1001.f));
      real.hasBh=true;
    }
    if(!bh.addr)real.hasBh=false;
  }
  pollSht(now,now-lastEnv>=5000);
  if(now-lastEnv>=5000){
    lastEnv=now;
    if(aht.addr){
      pending=sendBytes(aht.addr,0xac,0x33,0);
      trigger=now;
      if(!pending){aht.result(false,errorCount);if(!aht.addr)real.hasTempHum=false;}
    }
    if(bmp.addr){
      if(bmp.result(readBmp(now),errorCount))real.hasPressure=true;
      if(!bmp.addr)real.hasPressure=false;
    }
  }
}

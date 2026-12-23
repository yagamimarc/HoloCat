#include <Arduino.h>
#include <esp_heap_caps.h>
#include <stdarg.h>
#include <errno.h>
#include <esp_system.h>
#include <math.h>
#include "serial_cli.h"
#include "../hal/hal_ldr.h"

namespace cli {
static char line[144],reply[960];
static size_t used=0,sent=0,length=0;
static bool invalid=false,scanReply=false;
static const char *const scenes[]={"calm","sleep","hot","cold","storm","hungry","poop","tap","shake","tilt"};
static void respond(const char *fmt,...){
  va_list args;
  va_start(args,fmt);
  int n=vsnprintf(reply,sizeof(reply),fmt,args);
  va_end(args);
  length=n<0?0:(size_t(n)<sizeof(reply)?size_t(n):sizeof(reply)-1);
  sent=0;
}
static bool eq(const char *a,const char *b){return strcmp(a,b)==0;}
static bool number(const char *s,int lo,int hi,int &out){
  char *end;
  errno=0;
  long v=strtol(s,&end,10);
  if(errno||s==end||*end||v<lo||v>hi)return false;
  out=int(v);return true;
}
static bool decimal(const char *s,float lo,float hi,float &out){
  char *end;
  out=strtof(s,&end);
  return end!=s && !*end && isfinite(out) && out>=lo && out<=hi;
}
static bool save(const Calibration &p){
  if(saveCalibration(p))return true;
  respond("ERR NVS\r\n");return false;
}
static bool axis(const char *v,const char *prefix,int &value){
  size_t n=strlen(prefix);
  return number(strncmp(v,prefix,n)==0?v+n:v,0,1,value);
}
static void status(Controller &app){
  const auto &s=app.sample;const auto &f=app.feedback;
  const auto &h=app.sensors.hw.real;const auto &m=app.mood.v;
  const auto &q=app.controls;
  respond("State=%s preview=%s theme=%u micro=%u grumpy=%d Mood(E/C/H/D/A)=%.3f/%.3f/%.3f/%.3f/%.3f\r\n"
    "HW AHT=%d SHT=%d BMP=%d MPU=%d LDR=%d BH=%d source=%s mask=0x%X valid(TH/P/IMU/time)=%d/%d/%d/%d "
    "clock=%02u:%02u scale=%u NTP=%d WiFi=%d\r\n"
    "temp=%.2f hum=%.1f hPa=%.2f delta3h=%.2f roll=%.1f pitch=%.1f shake=%.2f tap=%u "
    "tempOff=%.2f tapTh=%.2f axis=%d%d%d zero=%.2f,%.2f\r\n"
    "FreeHeap=%u MinFreeHeap=%u LargestInternal=%u Core0=%u Core1=%u FPS=%.2f pushMs=%.2f "
    "mirror=%u dma=%d ldrRaw=%d luxNorm=%.3f bl=%.1f%% %s pupil=%.3f eyeLux=%.3f hud=%.2f\r\n",
    app.fsm.name(),q.preview<0?"off":scenes[q.preview],unsigned(f.theme),unsigned(app.fsm.micro),
    app.fsm.grumpy!=0,m.energy,m.comfort,m.hunger,m.dirt,m.arousal,
    h.hasTempHum&&!app.sensors.hw.usingSht(),app.sensors.hw.usingSht(),
    h.hasPressure,h.hasImu,HOLO_LDR_ENABLED&&!app.sensors.dead,h.hasBh,
    app.sensors.source,unsigned(app.sensors.mask),s.hasTempHum,s.hasPressure,s.hasImu,s.hasValidTime,
    unsigned(s.hour),unsigned(s.minute),unsigned(app.sensors.clock.scale()),app.sensors.clock.synced(),app.sensors.clock.online(),
    s.tempC,s.humidityPct,s.pressureHpa,s.pressDelta3h,s.rollDeg,s.pitchDeg,s.shakeLevel,unsigned(s.lastTapMs),
    cal.tempOff,cal.tapTh,cal.imuSwap,cal.imuInvX,cal.imuInvY,cal.imuZeroR,cal.imuZeroP,
    unsigned(ESP.getFreeHeap()),unsigned(ESP.getMinFreeHeap()),
    unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),
    unsigned(app.stack0),unsigned(f.stack1),f.fps,f.pushMs,unsigned(f.mirror),f.dma,ldr::raw(),s.luxNorm,
    f.bl,q.brightness<0?"auto":"manual",f.pupil,s.eyeLux,f.hud);
}
static bool live=false,notifyNtp=false;
static uint32_t lastLive=0,lastFps=0,prevMs=0;
static uint64_t uptime=0;
static float low=0,high=0;
static void monitor(const SensorSnapshot &f,uint32_t now){
  uptime+=uint32_t(now-prevMs);prevMs=now;
  if(f.fpsSample==lastFps)return;
  lastFps=f.fpsSample;
  if(low==0 || f.fps<low)low=f.fps;
  if(f.fps>high)high=f.fps;
}
static void health(Controller &a){
  const auto &f=a.feedback;
  respond("Uptime=%llus ResetReason=%d FPS(cur/min/max)=%.2f/%.2f/%.2f demo=%s\r\n"
          "FreeHeap=%u MinFreeHeap=%u LargestInternal=%u Core0 Stack MinFree=%u Core1 Stack MinFree=%u\r\n"
          "I2C Error Count=%u NVS=%s mirror=%u ldrMode=%u tempOff=%.2f axis=%d%d%d zero=%.2f,%.2f "
          "tapTh=%.2f wifi=%s NTP=%s\r\n",
          (unsigned long long)(uptime/1000),int(esp_reset_reason()),f.fps,low,high,a.demo.name(),
          unsigned(ESP.getFreeHeap()),unsigned(ESP.getMinFreeHeap()),
          unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),
          unsigned(a.stack0),unsigned(f.stack1),unsigned(a.sensors.hw.errorCount),
          nvsReady()?"ready":"defaults",unsigned(cal.mirror),unsigned(cal.ldrMode),cal.tempOff,
          cal.imuSwap,cal.imuInvX,cal.imuInvY,cal.imuZeroR,cal.imuZeroP,cal.tapTh,wifiSource(),a.sensors.clock.outcome());
}
static void help(){
  respond("Optics: disp mirror 0..7 | disp bl auto/5..100 | disp dma 0/1 | rgb R G B | rgb breath\r\n"
          "LDR: ldr mode auto/ntp/hw | ldr scan/bright/dark/auto/reset/blackout\r\n"
          "Cat: cat theme 0..6 | cat tilt -40..40 | cat hud/blink\r\n"
          "cat preview off/calm/sleep/hot/cold/storm/hungry/poop/tap/shake/tilt\r\n"
          "Mock: env lux N/temp C/hum PCT/press_drop hPa/reset | imu tap/shake G/tilt R P\r\n"
          "CN1: i2c scan/rescan | sensor live on/off | imu cal/axis SWAP INVX INVY/tap_th G | env temp_off C\r\n"
          "Time: wifi set SSID PASS | wifi sync/clear | time set HH:MM | time scale 1..3600\r\n"
          "Care: care feed/clean/hungry/poop\r\n"
          "Demo: demo list/stop | demo run storm_night/full_day/poke_cat\r\n"
          "System: pet status | pet health [reset] | help\r\n");
}
// Allow double quotes around fields containing spaces. Reject incomplete commands.
static int tokens(char **v){
  char *p=line;
  int n=0;
  while(*(p+=strspn(p," \t"))){
    if(n==6)return -1;
    if(*p=='"'){
      v[n++]=++p;
      p=strchr(p,'"');
      if(!p || (p[1] && p[1]!=' ' && p[1]!='\t'))return -1;
      *p++=0;
    }else{
      v[n++]=p;p+=strcspn(p," \t");
      if(*p)*p++=0;
    }
  }
  return n;
}
static void run(Controller &app,uint32_t now){
  char *v[6];
  int n=0,a=0,b=0,c=0;float x=0,y=0;
  n=tokens(v);
  if(n==1 && eq(v[0],"help")){help();return;}
  if(!n)return;
  if(n<2){respond("ERR missing argument\r\n");return;}
  auto &sensor=app.sensors;auto &q=app.controls;auto &mock=sensor.mock;
  auto &hw=sensor.hw;auto &clock=sensor.clock;
  Calibration next=cal;
  auto cmd=[&](const char *g,const char *key,int argc){return n==argc&&eq(v[0],g)&&eq(v[1],key);};
  if(cmd("demo","list",2)){
    respond("storm_night 60s dusk/rain/sleep/tap/shake\r\nfull_day 90s 960x heat/hunger/self-care/sleep\r\npoke_cat 30s tap/tilt/poop/clean\r\n");return;
  }
  if(cmd("demo","run",3)){
    if(app.demo.run(app,v[2],now))respond("OK demo %s\r\n",app.demo.name());
    else respond("ERR demo name\r\n");
    return;
  }
  if(cmd("demo","stop",2)||cmd("env","reset",2)){
    app.demo.stop(app);respond("OK reset scale=1\r\n");return;
  }
  if(cmd("sensor","live",3)&&(eq(v[2],"on")||eq(v[2],"off"))){
    live=eq(v[2],"on");lastLive=now;hw.motion.peakHp=0;
    respond("OK live %d\r\n",live);return;
  }
  if(cmd("pet","health",3)&&eq(v[2],"reset")){
    low=high=0;lastFps=app.feedback.fpsSample;respond("OK FPS reset\r\n");return;
  }
  if(cmd("pet","health",2)){health(app);return;}
  if(eq(v[0],"wifi")){
    if(cmd("wifi","clear",2)){
      if(!saveWifi("","")){respond("ERR NVS\r\n");return;}
      clock.sync(now);notifyNtp=false;respond("OK wifi offline\r\n");return;
    }
    if(cmd("wifi","set",4)){
      if(!*v[2] || strlen(v[2])>32 || !*v[3] || strlen(v[3])>64){
        respond("ERR wifi length\r\n");return;
      }
      if(!saveWifi(v[2],v[3])){respond("ERR NVS\r\n");return;}
    }else if(!cmd("wifi","sync",2)){respond("ERR wifi syntax\r\n");return;}
    if(!wifiProfile().ssid[0]){respond("ERR wifi offline\r\n");return;}
    clock.sync(now);notifyNtp=true;respond("OK NTP pending\r\n");return;
  }
  if(app.demo.running() && (eq(v[0],"env")||eq(v[0],"imu")||eq(v[0],"time")||
      eq(v[0],"cat")||eq(v[0],"care"))){respond("ERR demo active: demo stop first\r\n");return;}
  if(cmd("pet","status",2)){status(app);return;}
  if(cmd("i2c","scan",2)||cmd("i2c","rescan",2)){
    if(hw.scanning()){respond("ERR scan busy\r\n");return;}
    hw.scan(eq(v[1],"rescan"),now);scanReply=true;
    respond("OK scanning 08..77\r\n");return;
  }
  if(cmd("imu","cal",2)){
    if(!hw.real.hasImu || !hw.motion.ready){respond("ERR MPU offline\r\n");return;}
    next.imuZeroR=hw.motion.roll;next.imuZeroP=hw.motion.pitch;
    if(!save(next))return;
  }else if(cmd("imu","axis",5)&&axis(v[2],"swap",a)&&axis(v[3],"invX",b)&&axis(v[4],"invY",c)){
    next.imuSwap=a;next.imuInvX=b;next.imuInvY=c;
    next.imuZeroR=next.imuZeroP=0;
    if(!save(next))return;
    hw.motion={};
  }else if(cmd("imu","tap_th",3)&&decimal(v[2],.05f,1.79f,next.tapTh)){
    if(!save(next))return;
  }else if(cmd("env","temp_off",3)&&decimal(v[2],-30,30,next.tempOff)){
    float diff=next.tempOff-cal.tempOff;
    if(!save(next))return;
    if(hw.real.hasTempHum)hw.real.tempC+=diff;
  }else if(cmd("ldr","mode",3)&&(eq(v[2],"auto")||eq(v[2],"ntp")||eq(v[2],"hw"))){
    next.ldrMode=eq(v[2],"auto")?0:eq(v[2],"ntp")?1:2;
    if(!save(next))return;
  }else if(cmd("disp","mirror",3)&&number(v[2],0,7,a)){
    next.mirror=a;if(!save(next))return;q.mirror=a;
  }else if(cmd("disp","bl",3)&&(eq(v[2],"auto")||number(v[2],5,100,a))){
    q.brightness=eq(v[2],"auto")?-1:a;
  }else if(cmd("disp","dma",3)&&number(v[2],0,1,a)){
    q.dma=a;q.dmaRequest++;
  }else if(cmd("ldr","blackout",2))q.blackout++;
  else if(n==2 && eq(v[0],"ldr")){
    if(!HOLO_LDR_ENABLED){respond("ERR LDR disabled\r\n");return;}
    if(eq(v[1],"scan")){char buf[176];ldr::report(buf,sizeof(buf));respond("%s\r\n",buf);return;}
    if(!ldr::command(v[1])){respond("ERR ldr command, unstable or insufficient span\r\n");return;}
  }else if(cmd("cat","theme",3)&&number(v[2],0,6,a)){
    q.theme=a;q.rgbManual=false;
  }else if(cmd("cat","preview",3)){
    int which=-1;
    for(int i=0;i<10;i++)if(eq(v[2],scenes[i]))which=i;
    if(which<0&&!eq(v[2],"off")){respond("ERR scene\r\n");return;}
    q.preview=which;q.theme=-1;q.tiltSet=q.rgbManual=false;q.scene++;
  }else if(cmd("cat","tilt",3)&&number(v[2],-40,40,a)){q.tilt=a;q.tiltSet=true;}
  else if(cmd("cat","blink",2))q.blink++;
  else if(cmd("cat","hud",2))q.hud++;
  else if(cmd("rgb","breath",2))q.rgbManual=false;
  else if(n==4&&eq(v[0],"rgb")&&number(v[1],0,255,a)&&number(v[2],0,255,b)&&number(v[3],0,255,c)){
    q.rgbManual=true;q.red=a;q.green=b;q.blue=c;
  }
  else if(cmd("env","lux",3)&&decimal(v[2],0,1,x)){mock.luxNorm=x;sensor.mask|=Lux;}
  else if(cmd("env","temp",3)&&decimal(v[2],-50,150,x)){mock.tempC=x;sensor.mask|=Temp;}
  else if(cmd("env","hum",3)&&decimal(v[2],0,100,x)){mock.humidityPct=x;sensor.mask|=Hum;}
  else if(cmd("env","press_drop",3)&&decimal(v[2],-150,150,x)){mock.pressDelta3h=x;sensor.mask|=Drop;}
  else if(cmd("imu","tap",2)){mock.lastTapMs=now;sensor.mask|=Tap;}
  else if(cmd("imu","tilt",4)&&decimal(v[2],-90,90,x)&&decimal(v[3],-90,90,y)){
    mock.rollDeg=x;mock.pitchDeg=y;sensor.mask|=Tilt;q.tiltSet=false;
  }else if(cmd("imu","shake",3)&&decimal(v[2],0,16,x)){
    mock.shakeLevel=x;sensor.shakeAt=now;sensor.mask|=Shake;
  }else if(cmd("time","set",3)&&strlen(v[2])==5 && v[2][2]==':' &&
           strspn(v[2],"0123456789")==2 && strspn(v[2]+3,"0123456789")==2 &&
           sscanf(v[2],"%2d:%2d",&a,&b)==2&&a<24&&b<60){
    clock.set(a*60+b);sensor.mask|=Clock;
  }else if(cmd("time","scale",3)&&number(v[2],1,3600,a)){
    clock.setScale(a);sensor.mask|=Clock;
  }else if(n==2&&eq(v[0],"care")&&(eq(v[1],"feed")||eq(v[1],"clean")||eq(v[1],"hungry")||eq(v[1],"poop"))){
    app.mood.care(eq(v[1],"feed")||eq(v[1],"hungry"),eq(v[1],"hungry")||eq(v[1],"poop"));
  }else{respond("ERR command or range\r\n");return;}
  respond("OK %s %s\r\n",v[0],v[1]);
}
void poll(Controller &app,uint32_t now){
  monitor(app.feedback,now);
  if(sent<length){
    int room=Serial.availableForWrite();
    if(room>0)sent+=Serial.write((const uint8_t*)reply+sent,size_t(room)<length-sent?size_t(room):length-sent);
    return;
  }
  if(notifyNtp && !app.sensors.clock.online()){
    notifyNtp=false;
    respond("[NTP] %s WiFi=OFF\r\n",app.sensors.clock.outcome());return;
  }
  if(scanReply&&!app.sensors.hw.scanning()){
    app.sensors.hw.report(reply,sizeof(reply)-3);length=strlen(reply);
    reply[length++]='\r';reply[length++]='\n';sent=0;scanReply=false;return;
  }
  for(int i=0;i<64&&Serial.available();i++){
    int ch=Serial.read();if(ch<0)break;
    if(ch=='\r'||ch=='\n'){
      line[used]=0;
      if(invalid)respond("ERR invalid line\r\n");else run(app,now);
      memset(line,0,sizeof line);
      invalid=false;used=0;if(length>sent)return;
    }else if(used>=sizeof(line)-1||(ch<32&&ch!='\t')||ch==127)invalid=true;
    else line[used++]=char(ch);
  }
  if(live && now-lastLive>=200){
    lastLive=now;
    const auto &s=app.sample;
    auto &motion=app.sensors.hw.motion;
    respond("[LIVE] ldr=%d lux=%.2f T=%.1f H=%.1f P=%.1f dP3h=%.2f roll=%.1f pitch=%.1f a_hp=%.3f shake=%.2f state=%s valid=%d%d%d\r\n",
      ldr::raw(),s.luxNorm,s.tempC,s.humidityPct,s.pressureHpa,s.pressDelta3h,
      s.rollDeg,s.pitchDeg,motion.peakHp,s.shakeLevel,app.fsm.name(),s.hasTempHum,s.hasPressure,s.hasImu);
    motion.peakHp=0;
  }
}
}

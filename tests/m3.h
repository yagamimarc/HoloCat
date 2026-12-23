#pragma once
void m3tests(){
 using P=PetState;
 auto &a=testApp;
 auto tick=[&](int n=1){
   while(n--){
     clockMs+=100;
     a.simElapsed+=a.sensors.clock.tick(clockMs);
     a.update(clockMs,100,7919);
     applyControls(a.pose,a.sample);
   }
 };
 a.sensors.begin(clockMs);
 assert(Wire.timeout==20&&!a.sensors.hw.real.hasImu);
#ifdef TEST_ONLINE
 assert(WiFi.on);
 PetClock ntp;ntp.begin(0);
 ntp.tick(9999);assert(ntp.online());
 ntp.tick(10000);assert(!WiFi.on&&!ntp.synced());
 ntp.tick(28800000);assert(ntp.online());
 WiFi.connected=true;ntp.tick(28800100);assert(ntpStarted);
 ntpResult=1;ntp.tick(28800200);assert(ntp.synced()&&!WiFi.on&&!ntpStarted);
 WiFi.connected=false;ntpResult=0;
#else
 assert(!WiFi.on && a.sensors.clock.minutes()==720);
#endif
 command("cat preview off");tick();
 assert(a.fsm.state==P::IDLE_CALM);
 command("imu cal","ERR");
 command("env temp 30");tick();assert(a.fsm.state==P::ENV_HOT);
 command("env temp 28");tick();assert(a.fsm.state==P::ENV_HOT);
 command("env temp 27.5");tick();assert(a.fsm.state==P::IDLE_CALM);
 command("env temp 13");tick();assert(a.fsm.state==P::ENV_COLD);
 command("env temp 15");tick();assert(a.fsm.state==P::ENV_COLD);
 command("env temp 16");command("env press_drop -4");tick();assert(a.fsm.state==P::ENV_STORM);
 command("env press_drop -2");tick();assert(a.fsm.state==P::ENV_STORM);
 command("imu tap");tick();assert(a.fsm.state==P::REACT_TAP);
 command("imu tilt -30 0");tick();assert(a.fsm.state==P::REACT_TILT);
 command("imu shake 2.1");tick();assert(a.fsm.state==P::REACT_SHAKE);
 command("env reset");tick(20);assert(a.sensors.mask==0&&a.fsm.state==P::IDLE_CALM);
 command("care hungry");tick();assert(a.fsm.state==P::CARE_HUNGRY);
 command("care feed");command("care poop");tick();assert(a.fsm.state==P::CARE_POOP);
 command("care clean");command("env lux 0.1");command("time set 23:30");command("time scale 60");
 tick(19);assert(a.fsm.state==P::IDLE_CALM);
 tick();assert(a.fsm.state==P::SLEEP_LIGHT);
 tick(100);assert(a.fsm.state==P::SLEEP_DEEP);
 command("imu tap");tick();assert(a.fsm.state==P::SLEEP_DEEP&&a.fsm.ear>0);
 command("imu shake 2");tick();assert(!a.fsm.sleep && a.fsm.grumpy);
 command("env reset");tick(320);assert(!a.fsm.grumpy);
 command("cat preview sleep");command("env temp 33");tick();assert(a.fsm.state==P::IDLE_CALM);
 command("cat preview off");tick();assert(a.fsm.state==P::ENV_HOT);
 command("env reset");tick();
 command("time set 24:00","ERR");command("time scale 0","ERR");
 command("env temp nan","ERR");command("imu tilt 90 inf","ERR");
 command("ldr mode ntp");command("imu axis swap1 invX0 invY1");command("imu tap_th 0.7");
 command("env temp_off -3");command("disp mirror 6");cal={};
 assert(loadCalibration() && cal.mirror==6 && cal.ldrMode==1 && cal.imuSwap && cal.imuInvY &&
        cal.tempOff==-3 && cal.tapTh==.7f);
 command("ldr mode auto");command("imu axis 0 0 0");command("imu tap_th 0.45");
 command("env temp_off -2");command("disp mirror 4");
 command("pet status","Core1=");
 PetFSM sleep;
 SensorSnapshot s;s.hour=23;s.luxNorm=.1f;
 PetMoodVector m;
 sleep.tick(s,m,120000,100,false,42);assert(sleep.sleep);
 s.hour=7;s.minute=30;
 sleep.tick(s,m,59999,100,false,42);assert(sleep.sleep);
 sleep.tick(s,m,1,100,false,42);assert(!sleep.sleep);
 int actions=0;
 for(int i=0;i<700;i++){
   auto last=sleep.previous;
   sleep.tick(s,m,100,100,false,42);
   if(sleep.micro!=IdleMicroAction::NONE && sleep.microAge==0){
     assert(last!=sleep.micro);actions++;
   }
 }
 assert(actions>=3);
 MoodEngine mood;mood.care(true,true);mood.care(false,true);
 mood.tick(s,2699000,false);assert(!mood.eating&&!mood.washing);
 mood.tick(s,800000,false);assert(mood.v.hunger<.4f&&mood.v.dirt<.4f);
 PressureTrend history;
 for(int i=0;i<=2160;i++)history.push(i*5000,1000.f-i*.002f);
 assert(history.used==36 && fabsf(history.push(10800001,995)+4.941f)<.01f);
 MotionFilter motion;
 motion.feed(0,0,1,1000,cal);
 motion.feed(0,0,1.7f,1100,cal);motion.feed(0,0,1,1125,cal);
 assert(motion.lastTap==1125);
 motion.feed(0,0,1.7f,1200,cal);motion.feed(0,0,1,1225,cal);
 assert(motion.lastTap==1125);
 for(int i=0;i<3;i++)motion.feed(0,0,5,1500+i*25,cal);
 assert(motion.shake>=1.8f);
 auto &bus=a.sensors.hw;
 for(int addr:{0x38,0x77,0x69,0x23,0x40})Wire.connected[addr]=true;
 Wire.bytes[0x69][0x75]=0x68;Wire.bytes[0x69][0x3f]=16;
 Wire.bytes[0x77][0xd0]=0x58;
 int32_t co[]={27504,26435,-1000,36477,-10685,3024,2855,140,-7,15500,-14600,6000};
 assert(fabsf(I2CSensors::pressure(co,519888,415148)-1006.53f)<.02f);
 for(int i=0;i<12;i++){
   Wire.bytes[0x77][0x88+2*i]=co[i]&255;
   Wire.bytes[0x77][0x89+2*i]=co[i]>>8;
 }
 for(int i=0;i<3;i++){
   Wire.bytes[0x77][0xf7+i]=(415148<<4)>>(16-8*i);
   Wire.bytes[0x77][0xfa+i]=(519888<<4)>>(16-8*i);
 }
 Wire.bytes[0x38][0x71]=8;
 uint8_t aht[]={8,128,0,6,0,0,255};
 for(int i=0;i<6;i++){
   aht[6]^=aht[i];for(int j=0;j<8;j++)aht[6]=(aht[6]&128)?(aht[6]<<1)^0x31:aht[6]<<1;
 }
 memcpy(Wire.bytes[0x38]+0xac,aht,7);Wire.bytes[0x23][0x11]=120;
 bus.scan(true,clockMs);
 for(int i=0;i<130;i++)bus.tick(clockMs+=25);
 char log[512];bus.report(log,sizeof(log));assert(strstr(log,"40 "));
 assert(bus.real.hasBh&&bus.real.hasImu&&bus.real.hasTempHum&&bus.real.hasPressure);
 assert(!bus.usingSht()); // AHT20 wins when both addresses respond.
 assert(bus.real.tempC==23.f&&bus.real.humidityPct==50.f);
 assert(fabsf(bus.real.pressureHpa-1006.53f)<.02f);
 command("imu cal");command("env hum 88");tick();
 assert(a.sample.tempC==23 && a.sample.humidityPct==88 && a.sample.hasBh);
 command("env reset");tick();assert(a.sample.humidityPct==50 && !strcmp(a.sensors.source,"BH1750"));
 for(int i:{0x69,0x77,0x38,0x23})Wire.fail[i]=true;
 for(int i=0;i<1100;i++)bus.tick(clockMs+=25);
 assert(!bus.real.hasImu&&!bus.real.hasBh&&!bus.real.hasTempHum&&!bus.real.hasPressure);
 int before=Wire.reads[0x69];
 for(int i=0;i<100;i++)bus.tick(clockMs+=25);
 assert(before==Wire.reads[0x69]);
 adcIn=0;tick(360);
 assert(a.sensors.curve && a.sensors.blend==1.f);
 adcIn=20;tick(5);
 assert(!a.sensors.curve && a.sample.eyeLux<.32f);
 I2CSensors shtBus;
 Wire.connected[0x38]=false;
 for(int i:{0x69,0x77,0x23})Wire.connected[i]=false;
 uint8_t tempFrame[]={0x68,0x38,0x1e},humFrame[]={0x63,0x52,0x64};
 memcpy(Wire.shtTemp,tempFrame,3);
 memcpy(Wire.shtHum,humFrame,3);
 shtBus.begin(0);
 shtBus.tick(100);shtBus.tick(200);
 assert(!shtBus.real.hasTempHum);
 shtBus.tick(250);
 assert(shtBus.usingSht()&&fabsf(shtBus.real.tempC-22.6864f)<.01f);
 assert(fabsf(shtBus.real.humidityPct-42.4924f)<.01f);
 Wire.shtHum[2]^=1;
 for(int j=1;j<=5;j++){
   shtBus.tick(j*5000+100);shtBus.tick(j*5000+200);shtBus.tick(j*5000+250);
 }
 assert(!shtBus.real.hasTempHum && shtBus.errorCount==5);
 puts("PASS SHT2x: paired readings, offset, CRC rejection and offline handling");
 puts("PASS M3: sensors, Bosch vector, time, NVS, IMU, priorities, sleep, care and mock reset");
}

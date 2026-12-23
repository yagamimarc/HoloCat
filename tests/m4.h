#pragma once
void m4tests(){
  auto &a=testApp;
  using P=PetState;
  auto step=[&](int count){
    while(count--){
      clockMs+=100;
      a.simElapsed+=a.sensors.clock.tick(clockMs);
      a.update(clockMs,100,123);
      applyControls(a.pose,a.sample);
    }
  };
  command("help","pet health");command("demo list","full_day");
  command("demo run bad","ERR");
  for(int repeat=0;repeat<10;repeat++){
    if(!repeat)clockMs=UINT32_MAX-30500;
    command("demo run storm_night");
    step(150);assert(a.sample.luxNorm>.32f&&a.sample.luxNorm<.36f);
    step(50);assert(a.fsm.state==P::ENV_STORM);
    step(140);assert(a.fsm.state==P::SLEEP_LIGHT);
    step(100);assert(a.fsm.sleep&&a.fsm.ear);
    step(60);assert(a.fsm.state==P::REACT_SHAKE&&a.fsm.grumpy);
    step(100);assert(!a.demo.running()&&!a.sensors.mask&&a.sensors.clock.scale()==1);
    command("demo run full_day");
    step(510);assert(a.fsm.state==P::ENV_HOT);
    step(170);assert(a.fsm.state==P::CARE_HUNGRY);
    step(50);assert(a.fsm.state==P::IDLE_CALM);
    step(150);assert(a.fsm.sleep);
    step(20);assert(!a.demo.running()&&a.sensors.clock.scale()==1);
    command("demo run poke_cat");step(1);assert(a.fsm.state==P::REACT_TAP);
    step(60);assert(a.sample.rollDeg==-32);
    step(50);assert(a.sample.rollDeg==32);
    step(50);assert(a.fsm.state==P::CARE_POOP);
    step(80);assert(a.fsm.state==P::IDLE_CALM&&a.pose.lidTop>.7f);
    step(59);assert(!a.demo.running()&&!a.sensors.mask);
  }
  command("demo run full_day");step(10);command("demo stop");
  assert(!a.demo.running()&&!a.sensors.mask&&a.sensors.clock.scale()==1);
  assert(a.sensors.hw.errorCount==20);
  command("pet health reset");
  a.feedback.fpsSample++;a.feedback.fps=29;
  command("pet health","29.00/29.00/29.00");
  command("sensor live on");step(2);
  a.sensors.hw.motion.peakHp=.35f;
  Serial.out.clear();for(int i=0;i<22;i++)cli::poll(a,clockMs);
  assert(Serial.out.find("a_hp=0.350")!=std::string::npos);
  command("sensor live off");
  command("wifi set \"test network\" \"secret test\"");
  assert(Serial.out.find("secret")==std::string::npos && WiFi.on);
  assert(loadCalibration()&&!strcmp(wifiProfile().ssid,"test network"));
  step(101);assert(!WiFi.on);
  command("wifi sync");assert(WiFi.on);
  WiFi.connected=true;step(1);ntpResult=1;step(1);
  assert(!WiFi.on&&a.sensors.clock.synced());
  command("wifi clear");assert(loadCalibration()&&!wifiProfile().ssid[0]);
  command("wifi sync","ERR");
  puts("PASS M4: 30 simulated minutes, rollover, live peaks, health, WiFi and demo cleanup");
}

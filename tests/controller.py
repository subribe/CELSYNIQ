"""Run production controlTick/relayWrite on a host with simulated clock and GPIO."""
from pathlib import Path
import tempfile, subprocess
source=Path("CELSYNIQ/App.cpp").read_text()
def section(start,end):
    return source[source.index(start):source.index(end,source.index(start))]
code = '''
#include "ControlRules.h"
#include "BuildConfig.h"
#include <cassert>
#include <cstdio>
constexpr uint32_t SEC=1000, MINUTE=60000;
constexpr int SCHED_LEN=1800;
constexpr int HIGH=1,LOW=0;
bool gpio=false,decisionFsReady=false;
int decisionLogBytes=0,decisionLogEvents=0;
uint16_t lastCycleRunMinutes=0,lastOffDurationMinutes=0;
void logDecision(const char*,const char*){}
void copyText(char* out,size_t n,const char* text){snprintf(out,n,"%s",text);}
void digitalWrite(int pin,int level){assert(pin==16);gpio=level;}
void addHistory(){}
void calculateTarget(){}
rules::Trends trends;rules::Ventilation vent;rules::EncoderOffDelay encoderOff;
'''
code+=section("enum class Mode","struct Slot")+section("struct Snapshot","struct History")
code+="Settings cfg; Snapshot live;\n"+section("uint32_t lastOff=","char suffix[")
code+=section("void relayWrite(","void markDirty(")+section("void controlTick(","void taskControl(")
code+='''
void step(unsigned seconds,float t,bool sensor=true){
  sensorLastOk=seconds*1000;
  live.temp=filtered=t; live.sensor=sensor; live.hum=55;
  controlTick(sensorLastOk);
  assert(gpio==live.physical && gpio==(live.relay&&!CELSYNIQ_BENCH_ONLY));
}
int main(){
  live.target=22;live.hyst=.5f;
  step(300,21.55);assert(!live.relay);
  step(310,21.5);assert(!live.relay);
  step(340,21.5);assert(live.relay);
  step(350,21.9);assert(live.relay);
  step(360,22);assert(!live.relay);
  cfg.ventEnable=false;
  step(659,21);assert(!live.relay);
  step(660,21);assert(live.relay);
  step(661,21,false);assert(!live.relay);
  step(970,21);assert(live.relay);
  controlTick(981000);assert(!live.relay);
  cfg.mode=Mode::Off;step(1300,15);assert(!live.relay);
  for(auto mode:{Mode::Normal,Mode::Manual}){
    cfg.mode=mode;cfg.ventEnable=true;
    unsigned m=mode==Mode::Normal?1500:2500;
    step(m,21.4);step(m+30,21.4);assert(live.relay);
    step(m+60,19.1);assert(vent.active&&!live.relay);
    step(m+70,17);assert(!vent.active&&!live.relay);
    step(m+400,17);assert(live.relay);
    cfg.mode=Mode::Off;step(m+401,17);assert(!live.relay);
  }
}
'''
with tempfile.TemporaryDirectory() as d:
    for bench in [0,1]:
        exe=d+"/test"
        subprocess.run(["c++","-std=c++17","-ICELSYNIQ",f"-DCELSYNIQ_BENCH_ONLY={bench}","-x","c++","-","-o",exe],input=code,text=True,check=True)
        subprocess.run([exe],check=True)
print("PASS controlTick BENCH + CO, hysteresis, ventilation, stale sensor, lockout, OFF")

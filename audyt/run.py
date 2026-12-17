# SPDX-License-Identifier: GPL-3.0-or-later
import sys,pathlib,subprocess,tempfile
P=pathlib.Path
base=P(sys.argv[1]).resolve()
d=base/'CELSYNIQ'
def part(i,j,file='App.cpp'):
 if file=='App.cpp':
  src=(d/file).read_text()
  if i==71:return src[src.index('  bool complete()'):src.index('struct NetworkInfo')]
  if i==252:return src[src.index('#include "Planner.h"'):src.index('void commandResult')]
  if i==318:return src[src.index('void sendNeuron'):src.index('void taskControl')]
  i+=3+(8 if i>=76 else 0);j+=3+(8 if j>=76 else 0)
 return '\n'.join((d/file).read_text().splitlines()[i-1:j])+'\n'
with tempfile.TemporaryDirectory() as t:
 p=P(t)/'check.cpp'
 p.write_text('''#include "BuildConfig.h"
#include "ControlRules.h"
#include "NeuralControl.h"
#include <atomic>
#include <ctime>
#include <cstdio>
#include <cstring>
#include <vector>
#include <iostream>
using namespace std;
'''+part(38,39)+part(42,58)+part(71,72)+part(76,86)+part(122,122)+part(129,132)+part(5,15,'NeuronTask.h')+'''
Settings cfg; Snapshot live; Schedule schedule; NeuralView v;
rules::EncoderOffDelay encoderOff; rules::Ventilation vent; rules::Trends trends;
atomic<bool> offConfirmed;bool neuralFrames=true,decisionFsReady=false;int decisionLogBytes=0,decisionLogEvents=0;
void logDecision(const char*,const char*){}void addHistory(){} void digitalWrite(int,int){} enum{LOW,HIGH};
bool finiteRange(float a,float b,float c){return isfinite(a)&&a>=b&&a<=c;}
void copyText(char* a,size_t n,const char*b){snprintf(a,n,"%s",b);}
neuron::Learner l; vector<neuron::Example> buf(3670016/sizeof(neuron::Example));
auto nnRead(){return v;}
void xQueueOverwrite(bool,neuron::Frame*f){
 l.room(*f);v.noHeat=l.state.blocked;v.generation=f->generation;v.relay=f->relay;v.target=f->target;v.hyst=f->hyst;v.t15=l.plan.ready?l.plan.p[1]:NAN;v.t30=l.plan.ready?l.plan.p[2]:NAN;v.seq=f->seq;v.stamp=f->ms;v.scores=l.state.scores;v.online=true;v.paths=l.plan.paths;v.change=l.plan.change;v.runs=l.state.home.runs;v.lag=l.state.home.lag;v.rise=l.state.home.rise;v.bias=l.state.home.preBias;
}
'''+part(194,201)+part(252,252)+part(318,401)+(P(__file__).parent/'test.inc').read_text())
 exe=P(t)/'test'
 subprocess.run(['g++','-std=c++17','-O3','-I',str(d),str(p),'-o',exe],check=True)
 for name in sys.argv[2:] or ['manual','off','SHT','fallback','pending','fault','schedule','short','wrap','baseline','smart','slow','warm','plan','planCold','planWarm']:
  subprocess.run([exe,name],check=True)

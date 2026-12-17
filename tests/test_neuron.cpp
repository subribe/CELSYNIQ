// SPDX-License-Identifier: GPL-3.0-or-later
#include "../CELSYNIQ/NeuralControl.h"
#include "../CELSYNIQ/Planner.h"
#include <cassert>
#include <iostream>
using namespace neuron;
static Learner l;
static Example pool[128];
int main(){
 static_assert(N==13388);
 l.pool=pool;l.cap=128;l.reset(2);
 std::cout<<"bytes state "<<sizeof(State)<<" learner "<<sizeof(Learner)<<" example "<<sizeof(Example)<<" frame "<<sizeof(Frame)<<"\n";
 Frame f;f.ms=UINT32_MAX-90000;f.t=19;f.ok=true;f.target=22;f.rh=55;f.relay=true;
 for(float& g:f.goals)g=22;
 auto tick=[&](){f.seq++;f.ms+=60000;f.age++;l.room(f);};
 for(int i=0;i<4320;i++)tick();
 assert(l.state.blocked==1&&!l.state.trained&&!l.size);
 f.t=19.25;tick();assert(!l.state.blocked&&!l.used);
 for(int i=0;i<500;i++){f.t+=.008f;tick();}
 assert(l.state.trained>120&&l.size==l.cap&&l.state.valid());
 for(int i=0;i<6;i++)assert(l.state.scores.count[i]>0);
 f.ok=false;f.window=true;tick();assert(l.used==0&&!l.plan.ready);
 f.t=20;f.window=false;f.recovery=true;tick();f.recovery=false;f.ok=true;f.t=20.25;tick();
 assert(l.state.home.windows==1&&l.state.home.afterWindow>0);
 auto n=l.state.trained;f.mode=3;for(int i=0;i<300;i++)tick();assert(l.state.trained==n&&!l.plan.ready);
 l.reset(4);assert(!l.size&&!l.state.trained&&l.state.reset==4);
 f.mode=1;f.out=-12;f.t5=f.t15=-.4f;
 for(int i=0;i<121;i++){f.t-=.005f;tick();}assert(l.state.blocked==2&&!l.state.trained);
 l.reset(5);f.relay=false;for(int i=0;i<190;i++)tick();assert(l.alarm==4);
 l.reset(6);
 f.age=125;assert(search(f,l.state).paths==12);assert(search(f,l.state,true).paths==4);
 f.mode=2;assert(search(f,l.state).paths==1);
 auto& s=l.state;s.trial.w[C]=.25f;
 for(int i=0;i<180;i++)s.compare(.8f,.3f,.8f,.2f);
 assert(s.promotions==1&&s.net.w[C]==.25f);
 for(int i=0;i<180;i++)s.compare(.8f,.9f,.3f,.4f);
 assert(s.rollbacks==1&&s.net.w[C]==0);
 for(int period:{7,14,28}){
  Climate c;
  for(int d=1;d<120;d++)for(int h=0;h<24;h++){
   f.day=d;f.minute=h*60;
   float val=(d%period<period/2)?1.f:-1.f;
   for(int j=0;j<20;j++)c.add(f,val);
  }
  std::cout<<"period "<<period<<" classified "<<(7<<c.pattern())<<"\n";
  assert(c.pattern()>=0&&(7<<c.pattern())==period);
 }
 struct Table {struct Slot{int start;float t;}; int count=2;Slot row[2]={{0,22},{720,19}};} table;
 Warmup warm;warm.plan(table,1430,19,19,true);assert(warm.active&&warm.working==22);
 warm.plan(table,719,22,22,true);assert(!warm.active&&warm.working==22);
 warm.plan(table,1430,19,19,false);assert(!warm.active);
 std::cout<<"PASS 72h no response, recovery, OFF, wrap, window, six horizons, limited resources, promotion, rollback, cold deficit, stable sensor, midnight"<<std::endl;
}

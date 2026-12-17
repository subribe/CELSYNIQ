// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Local upward schedule planner. Only the next change matters.
// Estimate delay and net rise from uninterrupted calls. All times in minutes.
struct Warmup {
 float delay=35,rate=1.30f,low=0,begin=0,working=0,upcoming=0;
 bool active=false;
 template<class Table> void plan(const Table& table,int minute,float base,float t,bool enabled){
  working=base;active=false;
  if(!enabled||!std::isfinite(t))return;
  int left=361;float goal=base;
  for(int i=0;i<table.count;i++){
   int m=table.row[i].start;
   int until=(m-minute+1440)%1440;
   if(until>0&&until<left&&table.row[i].t!=base){left=until;goal=table.row[i].t;}
  }
  if(left>360||goal<=base)return;
  upcoming=goal;
  working=std::min(goal,std::max(base,goal-rate*std::max(0.f,left-delay)/60.f));
  active=working>base+.001f;
 }
};

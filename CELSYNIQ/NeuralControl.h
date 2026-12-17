// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "Neuron.h"
namespace neuron {
struct Plan {
 Features features;
 float p[6]={},plant[6]={},raw[Y]={},quality[6]={};
 float cost=1e8f,heat=0;
 int change=0,paths=0;
 bool ready=false;
};
inline float scale(int j){return float(minutes[j])/60*3.f+.20f;}
inline Features inputs(const Frame& f,const Climate& c,float heat){
 float a=f.minute<0?0:6.2831853f*f.minute/1440;
 float w=f.day?6.2831853f*(f.day%7)/7:0;
 float m=f.day?6.2831853f*(f.day%28)/28:0;
 Features v{{(f.t-21)/5,(f.target-f.t)/3,f.hyst*.5f,f.relay?1.f:-1.f,f.age/120.f,f.off/180.f,f.prev/120.f,
 f.t5/3,f.t15/3,f.t30/3,(f.rh-50)/40,(f.out-5)/35,std::isfinite(f.out)?1.f:0.f,(f.outRH-60)/40,
 std::isfinite(f.outRH)?1.f:0.f,std::sin(a),f.minute<0?0.f:std::cos(a),std::sin(w),f.day?std::cos(w):0.f,
 std::sin(m),f.day?std::cos(m):0.f,std::sin(2*m),f.day?std::cos(2*m):0.f,
 f.mode==1?1.f:0.f,f.mode==2?1.f:0.f,heat,c.lag/90,c.loss/3,c.rise/4,c.tail,c.context(f)/3,c.context(f,true)/90,
 c.afterWindow/3,c.weather[Climate::band(f.out)].drift/3,f.recovery?1.f:0.f,c.changed,
 (f.goals[3]-f.target)/3,(f.goals[6]-f.target)/3,(f.goals[12]-f.target)/3,(f.goals[24]-f.target)/3,
 (f.goals[36]-f.target)/3,(f.goals[72]-f.target)/3}};
 for(float& x:v.x)x=clip(x);
 return v;
}
// One plan per minute. Compare a switch now, waits, and holding the initial state.
// Only the first command can reach the controller. Re-evaluate from live data.
inline Plan search(const Frame& f,const State& s,bool reduced=false){
 Plan best;const Climate& c=s.home;
 float heat=f.relay?bound((f.age-c.lag+5)/20,0,1):std::exp(-f.age/16.f)*bound(f.prev/45.f,0,1);
 auto x=inputs(f,c,heat);
 const auto& w=c.weather[Climate::band(f.out)];
 float loss=w.visits>=3?mix(c.loss,-w.drift,.40f):c.loss;
 if(!f.relay&&f.age>24&&std::isfinite(f.t15))loss=mix(loss,bound(-f.t15,.03f,3.8f),.65f);
 float lag=bound(c.lag+bound(c.context(f,true)-c.lag,0,20),4,90);
 float rate=c.rise;
 float aux[Y];s.net.predict(x,aux);
 float cred=s.scores.trust(2)*.25f;
 loss=mix(loss,bound(-aux[6]*4,.05f,4),cred);
 rate=mix(rate,bound(aux[7]*4,.25f,4),cred);
 lag=mix(lag,bound(aux[8]*90,4,90),cred);
 const int delays[]={0,5,10,15,20,25,30,40,50,60,90,360};
 int paths=0;
 for(int d:delays){
  if(reduced&&d!=0&&d!=15&&d!=30&&d!=360)continue;
  if(f.mode!=1&&d!=360)continue;
  if(d<360&&f.age+d<(f.relay?f.minOn:f.minOff))continue;
  Plan z;z.features=x;z.change=d;z.heat=heat;paths++;
  bool on=f.relay;int age=f.age,j=0,run=0,span=0;
  float t=f.t,power=heat,starts=0,duty=0,cost=0;
  float path[73];path[0]=t;
  for(int i=1;i<=72;i++){
   int elapsed=(i-1)*5;
   // Downward transitions must never initiate advance cooling.
   float goal=f.goals[i];
   bool next=on;
   if(elapsed==d)next=!on;
   else if(elapsed>d){
    if(on&&age>=f.minOn&&t>=goal-.12f)next=false;
    if(!on&&age>=f.minOff&&t<=goal-.18f)next=true;
   }
   if(t>=goal+.65f)next=false;
   if(next!=on){on=next;age=0;if(on)starts+=1;}
   age+=5;duty+=on;run+=on;span++;
   float drive=on&&age>=std::max(0.f,lag-10)?1.f:0.f;
   power=mix(power,drive,drive?.30f:.32f);
   float drift=clip(c.context(f)+loss,.45f)*.16f;
   t+=(power*(loss+rate)-loss+drift)/12.f;
   path[i]=t;
   if(j<6&&i*5==minutes[j]){
    z.features.x[42+j]=2.f*run/span-1;z.plant[j++]=t;run=span=0;
   }
  }
  s.net.predict(z.features,z.raw);
  float old=0;int last=0;
  for(int k=0;k<6;k++){
   float conf=s.scores.trust(k);
   z.quality[k]=conf;
   float pred=f.t+z.raw[k]*scale(k);
   float delta=clip(pred-z.plant[k],.50f)*conf*.65f;
   z.p[k]=z.plant[k]+delta;
   int end=minutes[k]/5;
   for(int i=last+1;i<=end;i++)path[i]+=mix(old,delta,float(i-last)/(end-last));
   old=delta;last=end;
  }
  // Optimise comfort first. Ignore benefits from cooling before a reduction.
  float deadline=0,excess=0,total=0;
  for(int i=1;i<=72;i++){
   if(f.goals[i]<f.goals[i-1])break;
   float weight=1.f/(1.f+i*.15f);
   float err=clip(path[i]-f.goals[i],4);
   float dist=std::fabs(err);
   cost+=weight*dist*dist;total+=weight;
   excess+=weight*std::max(0.f,dist-.3f);
   if(f.goals[i]>f.goals[i-1])deadline+=weight*dist*dist;
  }
  z.cost=(.55f*cost+.15f*excess)/std::max(.1f,total)+.20f*deadline+.08f*starts/8+.02f*duty/72;
  if(z.cost<best.cost)best=z;
 }
 best.paths=paths;best.ready=paths>0&&std::isfinite(best.p[2])&&best.cost<1e7f;
 return best;
}
struct Record {
 Frame f;Plan plan;float trial=0,previous=0;uint32_t version=0;
};
struct Learner {
 State state;
 Example* pool=nullptr;uint32_t cap=0,size=0,next=0;
 Record history[320];int index=0,used=0,held=0;
 float low=NAN,begin=NAN,post=NAN,postPeak=0,windowEnd=NAN,lastT=NAN,lastRH=NAN;
 int lowAge=0,repeat=0,delayed=0,alarm=0;
 bool waiting=false,recovering=false,wasWindow=false,wasExtra=false;
 Plan plan;float lr=.002f;
 uint32_t rejected=0,planUs=0;
 void reset(uint32_t id){
  new(&state)State{};state.init();state.reset=id;
  used=held=size=next=repeat=alarm=delayed=0;
  waiting=wasWindow=wasExtra=recovering=false;plan=Plan{};
  low=begin=post=lastT=lastRH=windowEnd=NAN;
 }
 Record& ago(int n){return history[(index+320-1-n)%320];}
 void replay(const Example& a,int band,bool light){
  State& s=state;
  lr=s.trained<1200?.004f:s.home.changed>.45f?.0025f:.001f;
  s.trial.train(a,lr);s.trained++;
  if(pool&&cap){
   pool[next]=a;next=(next+1)%cap;size=std::min(size+1,cap);
   if(!light){
    unsigned pick=draw(s.rng)%size;
    if(draw(s.rng)%4)for(int j=0;j<4;j++){
     unsigned b=draw(s.rng)%size;if(pool[b].priority>pool[pick].priority)pick=b;
    }
    s.trial.train(pool[pick],lr*.55f);pool[pick].priority*=.94f;
   }
  }
  if(a.priority>1.3f||draw(s.rng)%40==0)s.season[band][s.seasonNext[band]++%12]=a;
  if(!light&&s.trained%5==0){
   auto& b=s.season[band][draw(s.rng)%12];if(b.mask)s.trial.train(b,lr*.35f);
  }
 }
 void accept(int offset,bool light){
  auto& now=ago(offset).f;auto& s=state;auto& c=s.home;
  int band=Climate::band(now.out);
  if(!now.relay&&now.age>=35&&std::isfinite(now.t15)&&now.t15<0){
   c.loss=mix(c.loss,bound(-now.t15,.03f,4),.036f);
   c.weather[band].add(now.t15,-1,now.day?now.day:1);
  }
  if(now.relay&&now.t15>.15f&&now.age>lowAge+10)c.rise=mix(c.rise,bound(now.t15,.25f,4),.032f);
  if(std::isfinite(now.t15))c.add(now,now.t15);
  float dist=std::fabs(now.t-now.target);
  c.comfort=mix(c.comfort,dist,1.f/std::min<uint32_t>(1440,++c.decisions));
  c.hits+=dist<=.3f;
  int which=now.seq%6;
  for(int k=0;k<6;k++){
   int age=minutes[k];if(offset+age>=used)break;
   auto& r=ago(offset+age);auto& z=r.plan;
   if(!z.ready||std::abs(int(now.ms-r.f.ms)-age*60000)>30000)continue;
   float pred=r.f.t+z.raw[k]*scale(k);
   s.scores.add(k,now.t,z.p[k],r.f.t,pred,z.plant[k]);
   float error=std::fabs(now.t-z.p[k]);
   if(k==2){
    c.changed=mix(c.changed,bound((error-.20f)*2,0,1),.012f);
    if(r.version==s.version)s.compare(std::fabs(now.t-pred),std::fabs(now.t-r.trial),std::fabs(now.t-r.previous),dist);
   }
   if(k!=which||std::fabs(now.t-r.f.t)>scale(k))continue;
   Example e;e.f=z.features;
   // Replace proposed duty with observed duty. Future labels are never used in validation.
   int prev=0;
   for(int m=0;m<6;m++){
    int end=minutes[m],count=0;
    if(m<=k)for(int n=prev;n<end;n++)count+=ago(offset+age-1-n).f.relay;
    e.f.x[42+m]=m<=k?2.f*count/(end-prev)-1.f:0;prev=end;
   }
   e.mask=(1u<<k)|0xfc0u;e.y[k]=(now.t-r.f.t)/scale(k);
   e.y[6]=-c.loss/4;e.y[7]=c.rise/4;e.y[8]=c.lag/90;e.y[9]=clip(c.tail);
   e.y[10]=bound(c.changed,0,1);e.y[11]=bound(error/2,0,1);
   e.priority=.6f+std::min(2.f,error)+(now.out<-10?.6f:0)+(c.lag>35?.35f:0)+(dist<.05f?.2f:0);
   replay(e,band,light);
  }
 }
 void cut(){used=held=0;waiting=false;low=begin=post=NAN;postPeak=0;}
 void room(const Frame& f,bool light=false){
  auto& s=state;auto& c=s.home;plan=Plan{};
  if(f.mode==3){cut();repeat=0;alarm=0;return;}
  if(f.window&&!wasWindow)c.windows++;
  if(!f.window&&wasWindow){recovering=true;windowEnd=f.t;}
  if(f.extra&&!wasExtra)c.extra++;
  wasExtra=f.extra;wasWindow=f.window;
  if(!f.ok||!std::isfinite(f.t)||!std::isfinite(f.target)||f.t<0||f.t>50||f.minute>1439){
   cut();repeat=0;return;
  }
  if(recovering){if(std::isfinite(windowEnd))c.afterWindow=mix(c.afterWindow,clip(f.t-windowEnd,3),.25f);recovering=false;}
  if(used){
   auto& prev=ago(0).f;
   uint32_t dt=f.ms-prev.ms;
   if(f.generation!=prev.generation||f.seq!=prev.seq+1||dt<50000||dt>70000||std::fabs(f.t-prev.t)>.6f)cut();
  }
  repeat=(f.t==lastT&&f.rh==lastRH)?repeat+1:0;lastT=f.t;lastRH=f.rh;
  if(repeat>=180&&!s.blocked){alarm=4;cut();return;}
  alarm=0;
  if(s.blocked){
   if(!std::isfinite(low)||f.t<low)low=f.t;
   alarm=s.blocked==2?3:2;
   if(f.t-low>=.2f){s.blocked=0;cut();alarm=0;}
   return;
  }
  bool start=f.relay&&(!used||!ago(0).f.relay);
  bool end=!f.relay&&used&&ago(0).f.relay;
  if(end){
   if(held){rejected+=held;cut();}
   post=f.t;postPeak=0;
  }
  if(!f.relay&&std::isfinite(post)&&f.age<=35){
   postPeak=std::max(postPeak,f.t-post);
   if(f.age==30)c.tail=mix(c.tail,bound(postPeak,0,1),.2f);
  }
  if(start){c.starts++;delayed=0;begin=low=f.t;lowAge=f.age;held=0;}
  if(f.relay){
   if(!std::isfinite(low)||f.t<low){low=f.t;lowAge=f.age;}
   if(++held>=120&&f.t-low<.12f){
    s.blocked=std::isfinite(f.out)&&f.out<-5&&f.t5<-.1f&&f.t15<-.1f&&f.t<begin-.25f?2:1;
    alarm=s.blocked==2?3:2;rejected+=held;cut();low=f.t;return;
   }
   if(!delayed&&held>c.lag+20)alarm=1;
  }
  if(used&&f.target>ago(0).f.target&&f.mode==1&&f.minute>=0){
   float deficit=f.target-f.t;c.goals++;c.met+=std::fabs(deficit)<=.3f;
   c.preBias=bound(c.preBias+clip(deficit*18,16),-15,60);
  }
#ifdef ARDUINO
  uint32_t started=micros();
#endif
  plan=search(f,s,light);
#ifdef ARDUINO
  planUs=micros()-started;
#endif
  Record& r=history[index];index=(index+1)%320;used=std::min(320,used+1);
  r.f=f;r.plan=plan;r.version=s.version;
  float y[Y];s.trial.predict(plan.features,y);r.trial=f.t+y[2]*scale(2);
  s.prior.predict(plan.features,y);r.previous=f.t+y[2]*scale(2);
  waiting=f.relay&&f.t-low<.12f;
  if(waiting)return;
  if(f.relay&&!delayed){
   delayed=1;
   if(f.age>=4&&lowAge<=75&&std::isfinite(begin)&&f.age<=120){
    float lag=std::max(4,lowAge);
    if(lag>c.lag+15)c.delays++;
    c.lag=mix(c.lag,lag,.20f);c.runs++;
    if(held<=used)c.add(ago(held-1).f,0,lag);
   }
  }
  for(int m=std::min(held,used)-1;m>0;m--)accept(m,true);
  accept(0,light);held=0;low=f.t;
 }
};
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
namespace neuron {
constexpr int X=48,H=96,K=64,L=32,Y=12,A=H*(X+1),B=A+K*(H+1),C=B+L*(K+1),N=C+Y*(L+1);
constexpr int minutes[6]={5,15,30,60,120,180};
inline float bound(float x,float a,float b){return std::isfinite(x)?std::min(b,std::max(a,x)):a;}
inline float clip(float x,float m=1){return std::isfinite(x)?bound(x,-m,m):0;}
inline uint32_t draw(uint32_t& s){s^=s<<13;s^=s>>17;s^=s<<5;return s;}
inline float mix(float a,float b,float w){return a+(b-a)*w;}
struct Frame {
 uint32_t seq=0,ms=0,generation=0,reset=0,day=0;
 float t=NAN,rh=NAN,out=NAN,target=NAN,t5=NAN,t15=NAN,hyst=1,outRH=NAN,t30=NAN;
 int age=0,off=0,prev=0,minute=-1,week=-1,mode=1,minOn=30,minOff=30;
 bool relay=false,ok=false,window=false,recovery=false,extra=false;
 float goals[73]={};
};
struct Features {float x[X]={};};
struct Example {Features f;float y[Y]={};uint32_t mask=0;float priority=1;};
struct Net {
 float w[N];
 void init(){
  uint32_t r=0x5ab14;
  for(int i=0;i<N;i++)w[i]=i>=C?0:((draw(r)%20001)*.0001f-1)*.20f;
 }
 bool valid()const{for(float a:w)if(!std::isfinite(a)||std::fabs(a)>3.01f)return false;return true;}
 static void layer(const float* x,int n,const float* p,float* y,int m,bool hidden=true){
  for(int j=0;j<m;j++,p+=n+1){
   float z=p[n];for(int i=0;i<n;i++)z+=p[i]*x[i];
   y[j]=hidden?clip(z<0?.12f*z:z,3):clip(z,1);
  }
 }
 void forward(const Features& x,float* y,float* h,float* k,float* l)const{
  layer(x.x,X,w,h,H);layer(h,H,w+A,k,K);layer(k,K,w+B,l,L);layer(l,L,w+C,y,Y,false);
 }
 void predict(const Features& x,float* y)const{float h[H],k[K],l[L];forward(x,y,h,k,l);}
 static void back(const float* x,int n,float* p,const float* d,int m,float* prev,float lr){
  if(prev)std::fill(prev,prev+n,0.f);
  for(int j=0;j<m;j++,p+=n+1){
   if(!d[j])continue;
   for(int i=0;i<n;i++){if(prev)prev[i]+=d[j]*p[i];p[i]=clip(p[i]-lr*d[j]*x[i],3);}
   p[n]=clip(p[n]-lr*d[j],3);
  }
  if(prev)for(int i=0;i<n;i++)prev[i]=std::fabs(x[i])>=3?0:clip(prev[i]*(x[i]<0?.12f:1.f),.4f);
 }
 void train(const Example& a,float lr){
  float h[H],k[K],l[L],d[Y],dh[H],dk[K],dl[L];
  forward(a.f,d,h,k,l);
  for(int i=0;i<Y;i++)d[i]=(a.mask&(1u<<i))?clip(d[i]-a.y[i],.22f)*(i<6?1.f:.25f):0;
  back(l,L,w+C,d,Y,dl,lr);back(k,K,w+B,dl,L,dk,lr);back(h,H,w+A,dk,K,dh,lr);back(a.f.x,X,w,dh,H,nullptr,lr);
 }
};
struct Scores {
 uint32_t n=0,count[6]={};
 float mae15=0,mae30=0,flat30=0,err[6]={},ref[6]={},raw[6]={},base[6]={};
 float trust(int j)const{
  return std::min(1.f,count[j]/240.f)*bound((base[j]+.04f-raw[j])/(base[j]+.06f),0,1);
 }
 void add(int j,float actual,float forecast,float flat,float pure,float plant){
  float a=1.f/std::min<uint32_t>(720,++count[j]);
  err[j]=mix(err[j],std::fabs(actual-forecast),a);
  ref[j]=mix(ref[j],std::fabs(actual-flat),a);
  raw[j]=mix(raw[j],std::fabs(actual-pure),a);
  base[j]=mix(base[j],std::fabs(actual-plant),a);
  n=count[2];mae15=err[1];mae30=err[2];flat30=ref[2];
 }
};
struct Profile {
 float drift=0,slow=0;uint32_t day=0;uint16_t visits=0;
 void add(float rate,float delay,uint32_t today){
  if(day!=today){day=today;if(visits<60000)visits++;}
  float a=visits<=1?.10f:.035f;drift=mix(drift,clip(rate,3),a);
  if(delay>=0)slow=mix(slow,delay,.35f);
 }
};
struct Climate {
 Profile hour[24],phase[49][24],weather[9];
 float loss=.7f,rise=1.5f,lag=24,tail=.15f,afterWindow=0,preBias=0;
 uint32_t runs=0,delays=0,windows=0,extra=0,decisions=0,hits=0,goals=0,met=0,starts=0;
 float comfort=0,changed=0,periodError[3]={};
 uint32_t checked[3]={};
 static int band(float t){return std::isfinite(t)?int(bound((t+30)/7.f,0,7)):8;}
 static int slot(int k,uint32_t day){return (k==0?0:k==1?7:21)+day%(7<<k);}
 int pattern()const{
  int best=-1;
  for(int k=0;k<3;k++)if(checked[k]>=72&&(best<0||periodError[k]<periodError[best]*.96f))best=k;
  return best;
 }
 float context(const Frame& f,bool delay=false)const{
  if(f.minute<0||!f.day)return 0;
  int h=f.minute/60,k=pattern();const Profile& b=hour[h];
  float val=delay?b.slow:b.drift;
  if(k>=0){auto& a=phase[slot(k,f.day)][h];if(a.visits>=2)val=mix(val,delay?a.slow:a.drift,.65f);}
  return val;
 }
 void add(const Frame& f,float rate,float delay=-1){
  if(f.minute<0||!f.day)return;
  int h=f.minute/60;
  for(int k=0;k<3;k++){
   auto& a=phase[slot(k,f.day)][h];
   if(a.day&&a.day!=f.day){
    float err=std::fabs(a.drift-rate);
    periodError[k]=mix(periodError[k],err,1.f/std::min<uint32_t>(336,++checked[k]));
   }
   a.add(rate,delay,f.day);
  }
  hour[h].add(rate,delay,f.day);
 }
};
struct State {
 uint32_t magic=0x53593201,reset=0,serial=0,rng=0x92411;
 Net net,trial,prior;
 Scores scores;Climate home;
 uint32_t trained=0,promotions=0,rollbacks=0,compared=0,version=0,blocked=0,seasonNext[9]={};
 float currentError=0,trialError=0,priorError=0,previousComfort=0,trialComfort=0;
 Example season[9][12];
 uint32_t crc=0;
 void init(){net.init();trial=net;prior=net;}
 bool valid()const{
  return magic==0x53593201&&rng&&net.valid()&&trial.valid()&&prior.valid()&&home.rise>=.2f&&home.rise<=5&&home.lag>=0&&home.lag<=120&&blocked<=2;
 }
 void compare(float err,float challenger,float previous,float actualComfort){
  currentError+=err;trialError+=challenger;priorError+=previous;trialComfort+=actualComfort;
  if(++compared<180)return;
  float c=trialComfort/compared;
  if(promotions&&priorError+1.8f<currentError*.91f&&(!previousComfort||c>previousComfort*.98f)){
   net=prior;trial=net;rollbacks++;version++;
  }else if(trialError+1.f<currentError*.97f&&(!previousComfort||c<previousComfort*1.35f+.05f)){
   prior=net;net=trial;promotions++;version++;
  }else if(trialError>currentError*1.20f+3)trial=net;
  previousComfort=c;compared=0;currentError=trialError=priorError=trialComfort=0;
 }
};
}

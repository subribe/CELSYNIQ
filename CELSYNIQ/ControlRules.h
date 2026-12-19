/* CELSYNIQ HYST 2.0 RC1 — Copyright (C) 2026 subribe <subribe@gmail.com> */
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace rules {
inline uint32_t elapsed(uint32_t now,uint32_t then){return now-then;}
inline bool hysteresis(float t,float target,float h,bool relay){return std::isfinite(t)&&(relay?t<target: t<=target-h);}
inline bool relayAllowed(bool desired,bool relay,uint32_t now,uint32_t lastOff,uint32_t minOffMs,bool safe){return safe&&desired&&(relay||elapsed(now,lastOff)>=minOffMs);}
// One sample per minute. Advisory alarm only, never bypasses relay safety.
struct ResponseWatch {
  float last=NAN,rh=NAN,low=NAN;
  unsigned same=0,minutes=0;
  bool sample(float t,float humidity,bool valid,bool heating){
    if(!valid){*this=ResponseWatch{};return false;}
    if(t==last && humidity==rh) same++; else same=0;
    last=t; rh=humidity;
    if(!heating){minutes=0;low=NAN;}
    else {
      ++minutes;
      if(!std::isfinite(low)||t<low)low=t;
      if(t>=low+.2f){minutes=0;low=t;}
    }
    return same>=180 || (minutes>=120 && t-low<.12f);
  }
};
struct EncoderOffDelay {
  static constexpr uint32_t DURATION_MS=30000UL;
  bool active=false;uint32_t deadline=0;
  bool start(uint32_t now){if(active)return false;active=true;deadline=now+DURATION_MS;return true;}
  bool cancel(){if(!active)return false;active=false;deadline=0;return true;}
  bool expire(uint32_t now){if(!active||(int32_t)(now-deadline)<0)return false;cancel();return true;}
  uint32_t remainingSeconds(uint32_t now)const{if(!active)return 0;int32_t left=(int32_t)(deadline-now);return left>0?(uint32_t(left)+999U)/1000U:0;}
};
inline float absoluteHumidity(float temperature,float relativeHumidity){
  if(!std::isfinite(temperature)||!std::isfinite(relativeHumidity)||temperature<=-40||temperature>80||relativeHumidity<0||relativeHumidity>100)return NAN;
  const float vapor=6.112f*std::exp((17.67f*temperature)/(temperature+243.5f))*(relativeHumidity/100.0f);
  return 216.7f*vapor/(273.15f+temperature);
}
// Regression on actual timestamps; do not bridge missing sensor data.
struct Trends {
  float t[31]={};uint32_t stamp[31]={};int head=0,size=0;
  void clear(){head=size=0;}
  void push(float value,uint32_t now){if(!std::isfinite(value)){clear();return;}if(size&&elapsed(now,stamp[(head+30)%31])>90000)clear();t[head]=value;stamp[head]=now;head=(head+1)%31;if(size<31)size++;}
  float rate(uint32_t now,uint32_t window)const{
    float sx=0,sy=0,sxx=0,sxy=0;int n=0;uint32_t oldest=0;
    for(int i=0;i<size;i++){uint32_t a=elapsed(now,stamp[i]);if(a>window)continue;float x=-(float)a/3600000.0f,y=t[i];sx+=x;sy+=y;sxx+=x*x;sxy+=x*y;n++;oldest=std::max(oldest,a);}
    float den=n*sxx-sx*sx;return n>=3&&oldest>=window*0.8f&&den>1e-8f?(n*sxy-sx*sy)/den:NAN;
  }
};
inline float vaporPressure(float t,float rh){if(!std::isfinite(absoluteHumidity(t,rh)))return NAN;return 6.112f*std::exp(17.67f*t/(t+243.5f))*rh/100.0f;}
struct Ventilation {
  static constexpr int CAP=361;
  float history[CAP]={},humHistory[CAP]={},absHistory[CAP]={};uint32_t stamps[CAP]={};int size=0,head=0;uint32_t started=0,cancelled=0,stabilizedAt=0;
  bool active=false,lockout=false,stabilizing=false,suspect=false;uint32_t events=0,suspectAt=0,suppressUntil=0,extension=0;
  float lastTempDrop=0,lastHumidityDrop=0,lastAbsoluteHumidityDrop=0,fastRate=NAN,fastMoisture=NAN;
  bool evidence=false;
  void clearHistory(){size=head=0;}
  void reset(){active=lockout=stabilizing=suspect=false;clearHistory();lastTempDrop=lastHumidityDrop=lastAbsoluteHumidityDrop=0;extension=0;suppressUntil=0;fastRate=fastMoisture=NAN;evidence=false;}
  void end(uint32_t now){active=false;suspect=false;lockout=true;cancelled=now;stabilizing=true;stabilizedAt=now;clearHistory();extension=0;evidence=false;}
  void tick(uint32_t now,uint32_t duration,uint32_t recovery,bool comfortGuard=false){
    if(suspect&&elapsed(now,suspectAt)>=120000){suspect=false;suppressUntil=now+120000;}
    if(active&&(comfortGuard||elapsed(now,started)>=duration+extension)){
      if(!comfortGuard&&evidence&&extension<3600000UL)extension+=600000UL;else end(now);
    }
    if(lockout&&elapsed(now,cancelled)>=300000UL){lockout=false;clearHistory();}
    if(stabilizing&&elapsed(now,stabilizedAt)>=recovery)stabilizing=false;
  }
  bool sample(float t,float humidity,uint32_t now,uint32_t window,float threshold,bool enabled,float expectedRate,float outT=NAN,float outRh=NAN){
    if(!enabled||!std::isfinite(t)){clearHistory();suspect=false;evidence=false;return false;}
    if(size&&elapsed(now,stamps[(head+CAP-1)%CAP])>120000)clearHistory();
    float best=t,bestHum=humidity,bestAbs=absoluteHumidity(t,humidity);uint32_t age=0;
    float oldT=t,oldRh=humidity;uint32_t fastAge=0;
    for(int i=0;i<size;i++){uint32_t a=elapsed(now,stamps[i]);if(a<=window&&a>=20000&&history[i]>best){best=history[i];bestHum=humHistory[i];bestAbs=absHistory[i];age=a;}if(a>=20000&&a<=120000&&a>fastAge){fastAge=a;oldT=history[i];oldRh=humHistory[i];}}
    history[head]=t;humHistory[head]=humidity;absHistory[head]=absoluteHumidity(t,humidity);stamps[head]=now;head=(head+1)%CAP;if(size<CAP)size++;
    const float ahNow=absoluteHumidity(t,humidity),vp=vaporPressure(t,humidity),vpOld=vaporPressure(oldT,oldRh),vpOutside=vaporPressure(outT,outRh);
    const float drop=best-t,expected=std::fmax(0.0f,expectedRate)*age/3600000.0f;
    const float rhDrop=std::isfinite(bestHum)&&std::isfinite(humidity)?bestHum-humidity:0;
    const float ahDrop=std::isfinite(bestAbs)&&std::isfinite(ahNow)?bestAbs-ahNow:0;
    lastTempDrop=drop;lastHumidityDrop=rhDrop;lastAbsoluteHumidityDrop=ahDrop;
    float fastDrop=oldT-t;float fastExpected=std::fmax(0.0f,expectedRate)*fastAge/3600000.0f;
    fastRate=fastAge?-(fastDrop*3600000.0f/fastAge):NAN;fastMoisture=std::isfinite(vp)&&std::isfinite(vpOld)?vp-vpOld:NAN;
    bool towardOutside=std::isfinite(vpOutside)&&std::isfinite(vpOld)&&std::isfinite(vp)&&std::fabs(vpOutside-vpOld)>1.0f&&std::fabs(vpOutside-vpOld)-std::fabs(vpOutside-vp)>=0.35f;
    float ahOut=absoluteHumidity(outT,outRh);
    bool exchange=std::isfinite(ahOut)&&std::isfinite(bestAbs)&&std::isfinite(ahNow)&&
      std::fabs(bestAbs-ahOut)>1.0f&&std::fabs(bestAbs-ahOut)-std::fabs(ahNow-ahOut)>=.45f;
    bool moist= rhDrop>=7||ahDrop>=1.2f||towardOutside||exchange;
    evidence=fastAge>=20000&&((fastDrop>=0.15f&&fastDrop>fastExpected+0.12f)||(towardOutside&&fastDrop>=0.04f));
    if(active||lockout)return false;
    bool early=fastAge>=20000&&((fastDrop>=(moist?.14f:.18f)&&fastDrop>fastExpected+.09f)||(towardOutside&&fastDrop>=0.07f));
    if(early&&!suspect&&(!suppressUntil||(int32_t)(now-suppressUntil)>=0)){suspect=true;suspectAt=now;}
    if(suspect&&fastAge>=60000&&!early&&fastDrop<0.05f)suspect=false;
    bool strong=age>=20000&&drop>=threshold&&drop>expected+0.8f;
    bool supported=age>=20000&&drop>=std::max(0.32f,threshold*0.22f)&&drop>expected+0.23f&&moist;
    if(strong||supported){active=true;suspect=false;started=now;extension=0;events++;return true;}
    return false;
  }
  bool sample(float t,uint32_t now,uint32_t window,float threshold,bool enabled,float expectedRate){return sample(t,NAN,now,window,threshold,enabled,expectedRate);}
  uint32_t remaining(uint32_t now,uint32_t duration)const{return active&&elapsed(now,started)<duration+extension?(duration+extension-elapsed(now,started)+999)/1000:0;}
};
} // namespace rules

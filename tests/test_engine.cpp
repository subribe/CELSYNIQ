// SPDX-License-Identifier: GPL-3.0-or-later
#include "../CELSYNIQ/Insight.h"
#include "../CELSYNIQ/ControlRules.h"
#include <cassert>
#include <iostream>
#include <vector>

int main(){
  rules::ResponseWatch response;
  for(int m=0;m<119;m++)assert(!response.sample(21,50,true,true));
  assert(response.sample(21,50,true,true));
  assert(!response.sample(21.3f,50,true,true));
  assert(!response.sample(NAN,50,false,true));
  assert(!rules::hysteresis(21.9f,22,.5f,false));
  assert(rules::hysteresis(21.5f,22,.5f,false));
  assert(rules::hysteresis(21.9f,22,.5f,true));
  assert(!rules::hysteresis(22,22,.5f,true));
  assert(rules::hysteresis(21.0f,22,1,false));assert(!rules::hysteresis(21.1f,22,1,false));assert(rules::hysteresis(21.9f,22,1,true));assert(!rules::hysteresis(22,22,1,true));assert(!rules::hysteresis(NAN,22,1,true));
  assert(!rules::relayAllowed(true,false,299999,0,300000,true));assert(rules::relayAllowed(true,false,300000,0,300000,true));assert(!rules::relayAllowed(true,true,999,0,300000,false));assert(rules::relayAllowed(true,false,1000,UINT32_MAX-1000,2000,true));
  rules::EncoderOffDelay offDelay;assert(offDelay.start(1000));assert(offDelay.active);assert(offDelay.remainingSeconds(1000)==30);assert(offDelay.remainingSeconds(29999)==2);assert(!offDelay.expire(30999));assert(offDelay.remainingSeconds(30999)==1);assert(offDelay.expire(31000));assert(!offDelay.active);assert(!offDelay.expire(31001));
  assert(offDelay.start(50000));assert(offDelay.cancel());assert(!offDelay.active);assert(!offDelay.expire(80000));
  uint32_t wrapStart=UINT32_MAX-10000U;assert(offDelay.start(wrapStart));assert(offDelay.remainingSeconds(wrapStart)==30);assert(!offDelay.expire(wrapStart+29999U));assert(offDelay.expire(wrapStart+30000U));assert(!offDelay.active);
  rules::Ventilation slow;for(uint32_t m=1;m<=30;m++)assert(!slow.sample(22.0f-.04f*m,m*60000,600000,2,true,1));
  rules::Ventilation fast;assert(!fast.sample(22.1,60000,600000,2,true,1));assert(!fast.sample(21.7,120000,600000,2,true,1));assert(fast.sample(19.8,180000,600000,2,true,1));assert(fast.active&&fast.remaining(180000,1800000)==1800);fast.end(200000);assert(!fast.active&&fast.stabilizing&&fast.lockout);fast.tick(200000+900000,1800000,900000);assert(!fast.stabilizing&&!fast.lockout);fast.tick(200000+1800000,1800000,900000);assert(!fast.lockout);
  rules::Ventilation humidityVent;assert(!humidityVent.sample(22.0f,65.0f,60000,600000,2.0f,true,1.0f));humidityVent.sample(21.6f,55.0f,120000,600000,2.0f,true,1.0f);humidityVent.sample(21.0f,52.0f,180000,600000,2.0f,true,1.0f);assert(humidityVent.active);
  rules::Ventilation humidityOnly;assert(!humidityOnly.sample(22.0f,65.0f,60000,600000,2.0f,true,1.0f));assert(!humidityOnly.sample(22.0f,55.0f,120000,600000,2.0f,true,1.0f));assert(!humidityOnly.sample(22.0f,48.0f,180000,600000,2.0f,true,1.0f));
  rules::Ventilation rainyWindow;assert(!rainyWindow.sample(22.0f,80.0f,60000,600000,2.0f,true,1.0f));assert(!rainyWindow.sample(21.0f,82.0f,120000,600000,2.0f,true,1.0f));assert(rainyWindow.sample(19.8f,84.0f,180000,600000,2.0f,true,1.0f));
  rules::Ventilation expiry;expiry.sample(22,60000,600000,2,true,1);expiry.sample(21,120000,600000,2,true,1);expiry.sample(19.5,180000,600000,2,true,1);expiry.tick(180000+1800000,1800000,900000);assert(expiry.active&&expiry.extension==600000);expiry.evidence=false;expiry.tick(180000+2400000,1800000,900000);assert(!expiry.active&&expiry.stabilizing);
  rules::Ventilation early;early.sample(21.3f,65,10000,600000,2,true,1);early.sample(21.22f,64,20000,600000,2,true,1);early.sample(21.10f,63,30000,600000,2,true,1);assert(early.suspect&&!early.active);early.sample(20.8f,55,40000,600000,2,true,1);assert(early.active);early.tick(40000+3600000,3600000,900000,true);assert(!early.active);
  rules::Trends trends;for(int m=0;m<=30;m++)trends.push(22.0f-.02f*m,60000*m);assert(std::fabs(trends.rate(1800000,900000)+1.2f)<.01f);assert(std::fabs(trends.rate(1800000,300000)+1.2f)<.01f);assert(std::fabs(trends.rate(1800000,1800000)+1.2f)<.01f);trends.push(21,2000000);assert(std::isnan(trends.rate(2000000,900000)));
 insight::Display d;assert(d.read(21.1f,0)==21.1f);for(int i=1;i<100;i++)assert(d.read(i%2?21.2f:21.1f,i*160)==21.1f);
 std::cout<<"PASS relay limits, hysteresis, ventilation, trends, LCD, OFF\n";
}

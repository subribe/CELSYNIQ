// SPDX-License-Identifier: GPL-3.0-or-later
// CELSYNIQ NEURON 1.1 — autonomiczny regulator predykcyjny.
#include <cstring>
#include <new>
#include <cstddef>
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Adafruit_SHT4x.h>
#include <RTClib.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <esp_task_wdt.h>
#include <driver/gpio.h>
#include <cstddef>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <time.h>
#include <sys/time.h>
#include <atomic>
#include <cstdlib>
#include <cerrno>
#include "App.h"
#include "BuildConfig.h"
#include "Insight.h"
#include "ControlRules.h"
#include "WebPage.h"
#include "Neuron.h"
#include "NeuralControl.h"
namespace {
constexpr uint32_t SEC=1000, MINUTE=60000;
constexpr int SCHED_LEN=1800, HIST_LEN=720;
constexpr char TZ_DEFAULT[]="CET-1CEST,M3.5.0/2,M10.5.0/3";
constexpr char DEFAULT_SCHEDULE[]="00:00-06:00,19,1\n06:00-08:00,21,1\n08:00-16:00,19,1\n16:00-22:30,21,1\n22:30-00:00,19,1";
enum class Mode:uint8_t{Normal,Smart,Manual,Off};
enum class Reg:uint8_t{Normal,Learning,Smart,Failure,Off,Vent,SensorError,Stabilize,OffPending};
const char* modeName(Mode m){switch(m){case Mode::Normal:return "Harmonogram";case Mode::Smart:return "Inteligentny";case Mode::Manual:return "Manualny";default:return "OFF";}}
const char* regName(Reg r){switch(r){case Reg::Normal:return "Histereza";case Reg::Learning:return "Uczenie";case Reg::Smart:return "Inteligentny";case Reg::Failure:return "Samodzielny";case Reg::Off:return "Wyłączony";case Reg::Vent:return "Wykryto wietrzenie";case Reg::SensorError:return "Błąd czujnika wewnętrznego";case Reg::OffPending:return "Wyłączanie za 30 s";default:return "Stabilizacja";}}
struct Settings {
  uint32_t version=3;
  Mode mode=Mode::Smart, previous=Mode::Smart, manualBase=Mode::Smart;
  float manual=21.0f,hysteresis=1.0f, tempCorrection=0,humidityCorrection=0,outCorrection=0,tolerance=0.3f,ventDrop=2.0f;
  uint16_t timeout=300,maxAge=60,minOff=5,aiMinOn=30,aiMinOff=30,horizon=360,ventWindow=10,ventDuration=60,ventRecover=15;
  uint8_t brightness=80,standbyBrightness=10,standbyMinutes=5,telemetry=2;
  bool external=true,smartStart=true,smartStop=true,ventEnable=true,ntp=false,manualTimeOverride=false;
  uint32_t resetId=0,saveId=0;
  char outdoorTopic[160]="celsyniq/outdoor/set",haEntity[120]="sensor.temperatura_zewnetrzna",tz[80]="CET-1CEST,M3.5.0/2,M10.5.0/3";
  char schedule[SCHED_LEN]={};
};
struct Slot{int start,end;float t,h;};
struct Schedule {Slot row[24];int count=0;
  bool parse(const char* raw){
    String src(raw);src.replace("\r", "");int pos=0;Schedule tmp;
    while(pos<(int)src.length()){
      int e=src.indexOf('\n',pos);if(e<0)e=src.length();String l=src.substring(pos,e);pos=e+1;l.trim();if(!l.length()||l.startsWith("#"))continue;
      if(tmp.count>=24)return false;
      int a,b,c,d,used=0;float t,h;
      if(sscanf(l.c_str(),"%d:%d-%d:%d,%f,%f%n",&a,&b,&c,&d,&t,&h,&used)!=6||used!=(int)l.length())return false;
      if(a<0||a>24||c<0||c>24||b<0||b>59||d<0||d>59||(a==24&&b)||(c==24&&d)||!std::isfinite(t)||!std::isfinite(h)||t<5||t>35||h<0.1||h>5)return false;
      tmp.row[tmp.count++]={(a*60+b)%1440,(c*60+d)%1440,t,h};
    }
    if(!tmp.count)return false;*this=tmp;return true;
  }
  bool complete()const{
    for(int m=0;m<1440;m++){
      int hits=0;
      for(int i=0;i<count;i++){auto s=row[i];hits+=s.start==s.end||(s.start<s.end?(m>=s.start&&m<s.end):(m>=s.start||m<s.end));}
      if(hits!=1)return false;
    }
    return true;
  }
  Slot at(int m)const{m=(m%1440+1440)%1440;for(int i=0;i<count;i++){const Slot& s=row[i];if(s.start==s.end||(s.start<s.end?(m>=s.start&&m<s.end):(m>=s.start||m<s.end)))return s;}return {0,0,21,1};}
};
struct NetworkInfo {bool wifi=false,ap=false,mqtt=false,haOnline=false;int rssi=0;uint32_t wifiDrops=0,mqttDrops=0;char ip[40]="—",ssid[40]="",password[20]="",base[200]="";};
struct Command {char key[32];char value[SCHED_LEN];};
struct Outdoor {float temp=NAN,rh=NAN;bool valid=false;uint32_t received=0;int64_t measured=0,rhMeasured=0;};
struct Snapshot {
  char rhEntity[120]={};int32_t rhAge=-1;float nnCorrection=0,workingTarget=0;bool warmup=false;
  Settings cfg;Mode mode=Mode::Normal;Reg reg=Reg::Normal;
  float temp=NAN,hum=NAN,out=NAN,target=21,hyst=1,trend=NAN,trend5=NAN,trend30=NAN,outHum=NAN;
  bool ventSuspect=false,heatDisturbance=false;uint32_t ventExtension=0;
  bool sensor=false,rtc=false,timeOk=false,relay=false,physical=false,outOk=false,menu=false,learning=false,anomaly=false,encoderOffPending=false;
  uint32_t cycles=0,day=0,relaySince=0,heatingSec=0,blockSec=0,ventSec=0,ventCount=0,outAge=0,outRxAge=0,sensorErrors=0,seq=0,learningEpoch=0;
  bool aiProblem=false;uint32_t logBytes=0,logEvents=0;bool logReady=false;
  uint32_t commandSeq=0,aiMs=0,encoderOffRemaining=0;bool commandOk=true;char commandMsg[120]="Gotowy",reason[120]="Uruchamianie",clock[16]="--:--",dateTime[24]="";
  int64_t epochTime=0;
};
struct History {uint32_t nnSeq,nnCount;float nn15,nn30,nnMAE;int64_t epoch;uint32_t seq,uptime,aiAge;float t,h,out,target,rhOut,trend5,trend15,trend30,hyst;
  uint32_t relaySince,cycles,heatingSec,blockSec,ventSec,ventCount,ventExtension,outAge,outRxAge,wifiDrops,mqttDrops,sensorErrors,heap,psram,resetReason,modelSaved;
  int16_t rssi;uint8_t relay,reg,mode,physical,outOk,ventSuspect,heatDisturbance,learning,anomaly,wifi,mqtt,ha,sensor,rtc,timeOk,watchdog,aiProblem,offPending;uint32_t offRemaining,previousRun,offAge,aiMs;
  char reason[96];};
struct PersistSettings {Settings cfg;uint32_t crc;};
// Układ ustawień Alpha 1 (wersja 2) do bezpiecznej migracji NVS bez kasowania danych.
struct LegacySettingsV2 {
  uint32_t version=2; Mode mode=Mode::Normal, previous=Mode::Normal, manualBase=Mode::Smart;
  float manual=21.0f,hysteresis=1.0f,tempCorrection=0,humidityCorrection=0,outCorrection=0,tolerance=0.3f,ventDrop=2.0f;
  uint16_t timeout=300,maxAge=60,minOff=5,aiMinOn=30,aiMinOff=30,horizon=360,ventWindow=10,ventDuration=30,ventRecover=15;
  uint8_t brightness=80,telemetry=2;
  bool external=true,smartStart=true,smartStop=true,ventEnable=true,ntp=true;
  uint32_t resetId=0,saveId=0;
  char outdoorTopic[160]="celsyniq/outdoor/set",haEntity[120]="sensor.temperatura_zewnetrzna",tz[80]="CET-1CEST,M3.5.0/2,M10.5.0/3";
  char schedule[SCHED_LEN]={};
};
struct PersistSettingsV2 {LegacySettingsV2 cfg;uint32_t crc;};
static_assert(sizeof(PersistSettings)==2236,"settings layout");
bool freshInstall=false;
Settings cfg;Schedule schedule;Snapshot live,shared;NetworkInfo networkShared;
std::atomic<uint32_t> uiActivityAt{0},lastBackupEpoch{0};
uint32_t bootCount=0;
std::atomic<bool> watchdogConfigured{false};
constexpr int DECISION_LOG_LEN=80;
constexpr size_t DECISION_LOG_MAX_BYTES=64UL*1024UL;
struct DecisionEvent {int64_t epoch=0;uint32_t uptime=0;char action[32]={};char reason[128]={};};
DecisionEvent decisionLog[DECISION_LOG_LEN];uint16_t decisionHead=0,decisionCount=0;QueueHandle_t decisionQueue=nullptr;
portMUX_TYPE decisionMux=portMUX_INITIALIZER_UNLOCKED;
Outdoor outdoor;rules::Trends trends;rules::Ventilation vent;rules::EncoderOffDelay encoderOff;
Preferences controlPrefs;
QueueHandle_t commands=nullptr,outdoorQueue=nullptr;
SemaphoreHandle_t snapshotMutex=nullptr,networkMutex=nullptr,historyMutex=nullptr,modelWriteMutex=nullptr;
std::atomic<bool> restoringBackup{false};
History* history=nullptr;int histHead=0,histSize=0,historyCapacity=0;
std::atomic<bool> wifiReset{false},requestNtp{false};
uint16_t lastCycleRunMinutes=0,lastOffDurationMinutes=0;
bool decisionFsReady=false;uint32_t decisionLogBytes=0,decisionLogEvents=0,lastDecisionPrune=0;
char lastLoggedReason[128]="";uint32_t lastReasonLogAt=0;uint32_t rejectedLogged[2]={},jumpLogged[2]={};

Adafruit_SHT4x sht;RTC_DS3231 rtc;bool rtcPresent=false,rtcValid=false;
Adafruit_ST7789 tft(&SPI,PIN_CS,PIN_DC,PIN_RST);
GFXcanvas16* canvas=nullptr;
uint32_t lastOff=0,lastOn=0,lastSense=0,lastMinute=0,lastClock=0,lastSnapshot=0,lastSave=0,lastRtcSync=0,menuAt=0;
uint32_t decisionEpoch=1,learningEpoch=1,bootResetId=0;bool dirty=false,manualSave=false;
uint32_t sensorLastOk=0,lastVentSample=0,disturbUntil=0,startRequestedAt=0;bool startPending=false;float filtered=NAN;int localMinute=0;
uint32_t lastStats=0,relaySecRemainder=0;bool ntpSyncPending=true;
char suffix[7]={};
portMUX_TYPE encoderMux=portMUX_INITIALIZER_UNLOCKED;volatile int32_t encDelta=0;volatile int8_t encAccumulator=0;volatile uint8_t encOld=0;
const int8_t DRAM_ATTR transition[16]={0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
uint32_t crc32(const void* ptr,size_t n){uint32_t c=0xffffffff;const uint8_t* p=(const uint8_t*)ptr;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320UL&-(int32_t)(c&1));}return ~c;}
#include "NeuronTask.h"
void copyText(char* out,size_t n,const String& v){if(n)snprintf(out,n,"%s",v.c_str());}
bool finiteRange(float f,float lo,float hi){return std::isfinite(f)&&f>=lo&&f<=hi;}
bool strictFloat(String v,float &out){v.trim();if(!v.length())return false;char* end=nullptr;errno=0;out=strtof(v.c_str(),&end);return end&&*end=='\0'&&end!=v.c_str()&&!errno&&std::isfinite(out);}
bool parseBool(String s,bool& v){s.trim();s.toLowerCase();if(s=="1"||s=="on"||s=="true"){v=true;return true;}if(s=="0"||s=="off"||s=="false"){v=false;return true;}return false;}
bool validTopic(const String& s){if(!s.length()||s.length()>=160||s.indexOf('+')>=0||s.indexOf('#')>=0)return false;for(unsigned i=0;i<s.length();i++)if((uint8_t)s[i]<33)return false;return true;}
bool validEntity(const String& s){if(!s.startsWith("sensor.")||s.length()<8||s.length()>=120)return false;for(unsigned i=7;i<s.length();i++)if(!((s[i]>='a'&&s[i]<='z')||(s[i]>='0'&&s[i]<='9')||s[i]=='_'))return false;return true;}
String fmt(float n,int places=1){return std::isfinite(n)?String(n,places):String("—");}
String fmtPl(float n,int places=1){String s=fmt(n,places);s.replace('.',',');return s;}
void feed(){if(esp_task_wdt_status(nullptr)==ESP_OK)esp_task_wdt_reset();}
void addWdt(){esp_task_wdt_add(nullptr);}
Snapshot getSnapshot(){Snapshot s;if(xSemaphoreTake(snapshotMutex,pdMS_TO_TICKS(100))==pdTRUE){s=shared;xSemaphoreGive(snapshotMutex);}return s;}
NetworkInfo getNetwork(){NetworkInfo n;if(xSemaphoreTake(networkMutex,pdMS_TO_TICKS(100))==pdTRUE){n=networkShared;xSemaphoreGive(networkMutex);}return n;}
void setNetwork(const NetworkInfo& n){if(xSemaphoreTake(networkMutex,pdMS_TO_TICKS(100))==pdTRUE){networkShared=n;xSemaphoreGive(networkMutex);}}
void setSnapshot(){live.cfg=cfg;if(xSemaphoreTake(snapshotMutex,pdMS_TO_TICKS(20))==pdTRUE){shared=live;xSemaphoreGive(snapshotMutex);}}
void saveSettings(){if(restoringBackup.load())return;cfg.version=3;PersistSettings p{};p.cfg=cfg;p.crc=crc32(&p.cfg,sizeof(p.cfg));if(controlPrefs.putBytes("settings",&p,sizeof(p))==sizeof(p))dirty=false;lastSave=millis();}
void migrateV2(const LegacySettingsV2& o){
  cfg=Settings{};cfg.version=3;cfg.mode=o.mode;cfg.previous=o.previous;cfg.manualBase=o.manualBase;cfg.manual=o.manual;cfg.hysteresis=o.hysteresis;
  cfg.tempCorrection=o.tempCorrection;cfg.humidityCorrection=o.humidityCorrection;cfg.outCorrection=o.outCorrection;cfg.tolerance=o.tolerance;cfg.ventDrop=o.ventDrop;
  cfg.timeout=o.timeout;cfg.maxAge=o.maxAge;cfg.minOff=o.minOff;cfg.aiMinOn=o.aiMinOn;cfg.aiMinOff=o.aiMinOff;cfg.horizon=o.horizon;cfg.ventWindow=o.ventWindow;cfg.ventDuration=o.ventDuration;cfg.ventRecover=o.ventRecover;
  cfg.brightness=o.brightness;cfg.telemetry=o.telemetry;cfg.external=o.external;cfg.smartStart=o.smartStart;cfg.smartStop=o.smartStop;cfg.ventEnable=o.ventEnable;cfg.ntp=o.ntp;cfg.resetId=o.resetId;cfg.saveId=o.saveId;
  memcpy(cfg.outdoorTopic,o.outdoorTopic,sizeof(cfg.outdoorTopic));memcpy(cfg.haEntity,o.haEntity,sizeof(cfg.haEntity));memcpy(cfg.tz,o.tz,sizeof(cfg.tz));memcpy(cfg.schedule,o.schedule,sizeof(cfg.schedule));
}
bool loadSettings(){
  bool validRecord=false;
  copyText(cfg.schedule,sizeof(cfg.schedule),DEFAULT_SCHEDULE);
  if(!controlPrefs.begin("celsyniq2",false))return false;size_t stored=controlPrefs.getBytesLength("settings");freshInstall=stored==0;
  String rhSetting=controlPrefs.getString("rhEntity","");
  if(validEntity(rhSetting))copyText(live.rhEntity,sizeof(live.rhEntity),rhSetting);
  if(stored==sizeof(PersistSettings)){
    PersistSettings p{};if(controlPrefs.getBytes("settings",&p,sizeof(p))==sizeof(p)&&p.cfg.version==3&&p.crc==crc32(&p.cfg,sizeof(p.cfg))){cfg=p.cfg;validRecord=true;}
  }else if(stored==sizeof(PersistSettingsV2)){
    PersistSettingsV2 old{};if(controlPrefs.getBytes("settings",&old,sizeof(old))==sizeof(old)&&old.cfg.version==2&&old.crc==crc32(&old.cfg,sizeof(old.cfg))){migrateV2(old.cfg);validRecord=true;}
  }
  if(stored&&!validRecord)return false;
  if(freshInstall){
    Preferences check;
    if(check.begin("celsyniqAI2",true)){
      bool orphan=check.isKey("model")||check.isKey("champion")||check.isKey("plant");
      check.end();if(orphan)return false;
    }
  }
  if(!finiteRange(cfg.manual,5,35))cfg.manual=21;if(!finiteRange(cfg.hysteresis,.1,5))cfg.hysteresis=1;
  cfg.brightness=std::min((int)cfg.brightness,100);cfg.standbyBrightness=std::min((int)cfg.standbyBrightness,50);cfg.standbyMinutes=std::max(1,std::min((int)cfg.standbyMinutes,60));
  if(!schedule.parse(cfg.schedule)){copyText(cfg.schedule,sizeof(cfg.schedule),DEFAULT_SCHEDULE);schedule.parse(cfg.schedule);}
  if((int)cfg.mode>3)cfg.mode=Mode::Normal;if(cfg.previous!=Mode::Smart&&cfg.previous!=Mode::Normal)cfg.previous=Mode::Normal;if(cfg.manualBase!=Mode::Smart&&cfg.manualBase!=Mode::Normal)cfg.manualBase=Mode::Smart;
  setenv("TZ",cfg.tz,1);tzset();live.mode=cfg.mode;saveSettings();return true;
}
void logDecision(const char* action,const char* reason){
  DecisionEvent event{};event.epoch=live.epochTime;event.uptime=millis()/1000;
  snprintf(event.action,sizeof(event.action),"%s",action?action:"");snprintf(event.reason,sizeof(event.reason),"%s",reason?reason:"");
  portENTER_CRITICAL(&decisionMux);
  if(decisionCount){auto& prev=decisionLog[(decisionHead+DECISION_LOG_LEN-1)%DECISION_LOG_LEN];
    if(event.uptime-prev.uptime<60&&!strcmp(event.action,prev.action)&&!strcmp(event.reason,prev.reason)){portEXIT_CRITICAL(&decisionMux);return;}}
  decisionLog[decisionHead]=event;decisionHead=(decisionHead+1)%DECISION_LOG_LEN;if(decisionCount<DECISION_LOG_LEN)decisionCount++;portEXIT_CRITICAL(&decisionMux);
  if(decisionQueue)xQueueSend(decisionQueue,&event,0);
}
void relayWrite(bool on,uint32_t now){
  if(on==live.relay){if(!on){digitalWrite(PIN_RELAY,RELAY_ACTIVE_HIGH?LOW:HIGH);live.physical=false;}return;}
  live.relay=on;if(on){lastOffDurationMinutes=(uint16_t)std::min<uint32_t>(65535,(now-lastOff)/MINUTE);lastOn=now;live.cycles++;}else{lastCycleRunMinutes=(uint16_t)std::min<uint32_t>(65535,(now-lastOn)/MINUTE);lastOff=now;}
  // Jedyne miejsce sterujące fizycznym wyjściem po setup().
  bool physical=on&&!CELSYNIQ_BENCH_ONLY;digitalWrite(PIN_RELAY,(physical==RELAY_ACTIVE_HIGH)?HIGH:LOW);live.physical=physical;logDecision(on?"Żądanie grzania ON":"Żądanie grzania OFF",live.reason);
}
bool wantsAI(){return cfg.mode==Mode::Smart;}
void invalidate(bool learning=true){decisionEpoch++;if(learning)learningEpoch++;}
void markDirty(){dirty=true;lastSave=millis();}
void changeMode(Mode m);
bool cancelEncoderOff(const char* reason){if(!encoderOff.cancel())return false;invalidate();logDecision("Anulowano odroczenie OFF",reason?reason:"Anulowano");return true;}
void requestEncoderOff(uint32_t now){if(encoderOff.start(now)){invalidate();logDecision("Odroczone wyłączenie","OFF z enkodera: 30 s na anulowanie; przekaźnik pozostaje w dotychczasowym stanie");}}
void changeMode(Mode m){if(restoringBackup.load())return;
  
  if(cfg.mode==m)return;
  if(m==Mode::Manual){if(cfg.mode==Mode::Normal||cfg.mode==Mode::Smart)cfg.manualBase=cfg.mode;else cfg.manualBase=cfg.previous;cfg.manual=live.target;}
  if(m==Mode::Normal||m==Mode::Smart)cfg.previous=m;
  if(m==Mode::Off){relayWrite(false,millis());vent.reset();}
  cfg.mode=m;live.mode=m;invalidate();markDirty();logDecision("Zmiana trybu",modeName(m));if(m==Mode::Off)saveSettings();
}
void shortClick(){uint32_t now=millis();if(encoderOff.active){cancelEncoderOff("Anulowano ponownym kliknięciem enkodera");return;}if(live.menu){live.menu=false;return;}if(vent.active||vent.suspect){vent.end(now);invalidate();return;}if(cfg.mode==Mode::Manual){changeMode(Mode::Smart);return;}if(cfg.mode==Mode::Off){changeMode(cfg.previous);return;}requestEncoderOff(now);}
void IRAM_ATTR encoderISR(){uint8_t next=(gpio_get_level((gpio_num_t)PIN_CLK)<<1)|gpio_get_level((gpio_num_t)PIN_DT);portENTER_CRITICAL_ISR(&encoderMux);encAccumulator+=transition[(encOld<<2)|next];encOld=next;if(encAccumulator>=2){encDelta++;encAccumulator=0;}else if(encAccumulator<=-2){encDelta--;encAccumulator=0;}portEXIT_CRITICAL_ISR(&encoderMux);}
void encoderTick(uint32_t now){
  static bool raw=false,stable=false,longDone=false,resetDone=false,suppressReleaseClick=false;static uint32_t changed=0,pressed=0,resetAt=0;
  bool r=digitalRead(PIN_SW)==LOW;
  if(r!=raw){raw=r;changed=now;uiActivityAt.store(now);
    // Naciśnięcie rozpoczęte przed terminem anuluje odroczenie. Pomijamy
    // odpowiadające mu zwolnienie, aby nie uruchomić od razu kolejnego OFF.
    if(r&&encoderOff.active&&(int32_t)(encoderOff.deadline-now)>=0){cancelEncoderOff("Anulowano naciśnięciem enkodera");suppressReleaseClick=true;}
    else if(!r&&suppressReleaseClick&&!stable){suppressReleaseClick=false;}
  }
  if(encoderOff.expire(now)){logDecision("Zakończono odroczenie OFF","Upłynęło 30 s od kliknięcia enkodera");changeMode(Mode::Off);}
  portENTER_CRITICAL(&encoderMux);int32_t d=encDelta;encDelta=0;portEXIT_CRITICAL(&encoderMux);
  if(d){uiActivityAt.store(now);if(encoderOff.active)cancelEncoderOff("Anulowano obrotem enkodera");if(live.menu)menuAt=now;else if(cfg.mode!=Mode::Off&&!vent.active){if(cfg.mode!=Mode::Manual)changeMode(Mode::Manual);cfg.manual=std::clamp<float>(cfg.manual+0.5f*d,5,35);invalidate();markDirty();}}
  if(r!=stable&&now-changed>=35){stable=r;if(r){pressed=now;longDone=false;}else{if(!longDone&&!suppressReleaseClick)shortClick();suppressReleaseClick=false;}}
  if(stable&&!longDone&&now-pressed>=5000){longDone=true;live.menu=!live.menu;menuAt=now;}
  if(live.menu&&!stable&&now-menuAt>=20000)live.menu=false;
  if(digitalRead(PIN_WIFI_RESET)==LOW){if(!resetAt)resetAt=now;if(!resetDone&&now-resetAt>=4000){wifiReset.store(true);resetDone=true;}}else{resetDone=false;resetAt=0;}
}
void readSensor(uint32_t now){
  static bool initialized=false;static uint32_t retry=0;
  if(!initialized){if(retry&&now-retry<10000)return;retry=now;initialized=sht.begin(&Wire);if(initialized){sht.setPrecision(SHT4X_HIGH_PRECISION);sht.setHeater(SHT4X_NO_HEATER);}}
  sensors_event_t h,t;
  if(initialized&&sht.getEvent(&h,&t)&&finiteRange(t.temperature,-20,60)&&finiteRange(h.relative_humidity,0,100)){
    live.sensor=true;live.temp=t.temperature+cfg.tempCorrection;live.hum=std::clamp<float>(h.relative_humidity+cfg.humidityCorrection,0,100);sensorLastOk=now;
    filtered=std::isfinite(filtered)?filtered+0.35f*(live.temp-filtered):live.temp;
  }else{live.sensorErrors++;live.sensor=false;live.temp=live.hum=filtered=NAN;initialized=false;retry=now;invalidate();}
}
void updateClock(uint32_t now){
  time_t sys=time(nullptr);bool systemOk=cfg.ntp&&!cfg.manualTimeOverride&&sys>1700000000;
  if(systemOk&&rtcPresent&&(ntpSyncPending||now-lastRtcSync>=6UL*60UL*MINUTE)){struct tm tm{};localtime_r(&sys,&tm);rtc.adjust(DateTime(tm.tm_year+1900,tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min,tm.tm_sec));rtcValid=true;lastRtcSync=now;ntpSyncPending=false;}
  DateTime dt(2000,1,1,0,0,0);live.rtc=rtcPresent&&rtcValid;
  if(live.rtc){dt=rtc.now();if(!dt.isValid()||dt.year()<2024||dt.year()>2099){rtcValid=false;live.rtc=false;}}
  static uint32_t lastRtcValue=0,lastRtcAdvance=0;
  if(live.rtc){
   uint32_t raw=dt.unixtime();
   if(lastRtcValue!=raw){lastRtcValue=raw;lastRtcAdvance=now;}
   else if(now-lastRtcAdvance>5000){rtcValid=false;live.rtc=false;}
  }
  if(live.rtc){struct tm tm{};tm.tm_year=dt.year()-1900;tm.tm_mon=dt.month()-1;tm.tm_mday=dt.day();tm.tm_hour=dt.hour();tm.tm_min=dt.minute();tm.tm_sec=dt.second();tm.tm_isdst=-1;live.epochTime=mktime(&tm);live.timeOk=live.epochTime>1700000000;}
  else if(systemOk){struct tm tm{};localtime_r(&sys,&tm);dt=DateTime(tm.tm_year+1900,tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min,tm.tm_sec);live.epochTime=sys;live.timeOk=true;}
  else{live.timeOk=false;live.epochTime=0;}
  if(live.timeOk){localMinute=dt.hour()*60+dt.minute();snprintf(live.clock,sizeof(live.clock),"%02d:%02d",dt.hour(),dt.minute());snprintf(live.dateTime,sizeof(live.dateTime),"%04d-%02d-%02dT%02d:%02d",dt.year(),dt.month(),dt.day(),dt.hour(),dt.minute());uint32_t day=dt.unixtime()/86400;if(live.day&&day!=live.day){live.cycles=0;live.heatingSec=0;vent.events=0;}live.day=day;}else{strcpy(live.clock,"--:--");live.dateTime[0]='\0';}
}
#include "Planner.h"
Warmup warm;
void calculateTarget(){if(cfg.mode==Mode::Manual){live.target=cfg.manual;live.hyst=cfg.hysteresis;}else if(live.timeOk){Slot s=schedule.at(localMinute);live.target=s.t;live.hyst=s.h;}else if(!finiteRange(live.target,5,35)){live.target=21;live.hyst=1;}}
void commandResult(bool ok,const char* msg){live.commandSeq++;live.commandOk=ok;copyText(live.commandMsg,sizeof(live.commandMsg),msg);}
void applyCommand(const Command& c){if(restoringBackup.load()){commandResult(false,"Przywracanie kopii w toku");return;}
  String k(c.key),v(c.value);v.trim();bool changed=false,resetModel=false,b=false;float f=0;bool num=strictFloat(v,f);uint32_t now=millis();
  if(k=="resetSynapse"){
    if(cfg.mode!=Mode::Off||!offConfirmed.load()){commandResult(false,"Wymagany OFF");return;}
    cfg.resetId++;markDirty();saveSettings();invalidate();commandResult(!dirty,dirty?"Błąd zapisu":"Zlecono reset modelu. Poczekaj na nową próbkę.");return;
  }
  if(k=="mode"){
    Mode requested;
    if(v=="Harmonogram"||v=="Normalny"||v=="normal")requested=Mode::Normal;else if(v=="Inteligentny"||v=="smart")requested=Mode::Smart;else if(v=="Manualny"||v=="manual"||v=="heat")requested=Mode::Manual;else if(v=="OFF"||v=="off")requested=Mode::Off;else if(v=="auto")requested=cfg.previous;else{commandResult(false,"Nieznany tryb");return;}
    cancelEncoderOff("Zmieniono tryb z WebGUI lub Home Assistant");changeMode(requested);commandResult(true,"Tryb zastosowany");return;
  }
  if(k=="setpoint"){
    if(!num||!finiteRange(f,5,35)||cfg.mode==Mode::Off){commandResult(false,"Niedozwolona nastawa lub tryb OFF");return;}
    cancelEncoderOff("Zmieniono nastawę z WebGUI lub Home Assistant");if(cfg.mode!=Mode::Manual)changeMode(Mode::Manual);cfg.manual=f;changed=true;
  }else if(k=="schedule"){
    Schedule nextTable;if(v.length()>=sizeof(cfg.schedule)||!nextTable.parse(v.c_str())||!nextTable.complete()){commandResult(false,"Niepoprawny harmonogram");return;}schedule=nextTable;copyText(cfg.schedule,sizeof(cfg.schedule),v);changed=true;
  }else if(k=="outTopic"&&validTopic(v)){copyText(cfg.outdoorTopic,sizeof(cfg.outdoorTopic),v);outdoor=Outdoor{};changed=true;}
  else if(k=="rhEntity"&&(!v.length()||validEntity(v))){
    if(v.length()?controlPrefs.putString("rhEntity",v)!=v.length():(controlPrefs.isKey("rhEntity")&&!controlPrefs.remove("rhEntity"))){commandResult(false,"Błąd zapisu encji");return;}
    copyText(live.rhEntity,sizeof(live.rhEntity),v);commandResult(true,"Zapisano encję wilgotności");return;
  }
  else if(k=="haEntity"&&validEntity(v)){copyText(cfg.haEntity,sizeof(cfg.haEntity),v);changed=true;}
  else if(k=="external"&&parseBool(v,b)){cfg.external=b;changed=true;}
  else if(k=="smartStart"&&parseBool(v,b)){cfg.smartStart=b;changed=true;}
  else if(k=="smartStop"&&parseBool(v,b)){cfg.smartStop=b;changed=true;}
  else if(k=="ventEnable"&&parseBool(v,b)){cfg.ventEnable=b;if(!b&&vent.active)vent.end(now);changed=true;}
  else if(k=="ntp"&&parseBool(v,b)){cfg.ntp=b;if(b)cfg.manualTimeOverride=false;requestNtp.store(b);ntpSyncPending=b;changed=true;}
  else if(k=="hysteresis"&&num&&finiteRange(f,.1,5)){cfg.hysteresis=f;changed=true;}
  else if(k=="tempCorrection"&&num&&finiteRange(f,-5,5)){resetModel=cfg.tempCorrection!=f;cfg.tempCorrection=f;filtered=NAN;live.sensor=false;lastSense=0;changed=true;}
  else if(k=="humidityCorrection"&&num&&finiteRange(f,-20,20)){cfg.humidityCorrection=f;changed=true;}
  else if(k=="outCorrection"&&num&&finiteRange(f,-10,10)){resetModel=cfg.outCorrection!=f;cfg.outCorrection=f;changed=true;}
  else if(k=="timeout"&&num&&finiteRange(f,60,3600)){cfg.timeout=f;changed=true;}
  else if(k=="maxAge"&&num&&finiteRange(f,1,1440)){cfg.maxAge=f;changed=true;}
  else if(k=="minOff"&&num&&finiteRange(f,1,120)){cfg.minOff=f;changed=true;}
  else if(k=="aiMinOn"&&num&&finiteRange(f,5,120)){cfg.aiMinOn=f;changed=true;}
  else if(k=="aiMinOff"&&num&&finiteRange(f,5,180)){cfg.aiMinOff=f;changed=true;}
  else if(k=="ventDrop"&&num&&finiteRange(f,.5,5)){cfg.ventDrop=f;changed=true;}
  else if(k=="ventWindow"&&num&&finiteRange(f,2,60)){cfg.ventWindow=f;vent.clearHistory();changed=true;}
  else if(k=="ventDuration"&&num&&finiteRange(f,5,60)){cfg.ventDuration=f;changed=true;}
  else if(k=="ventRecover"&&num&&finiteRange(f,5,120)){cfg.ventRecover=f;changed=true;}
  else if(k=="brightness"&&num&&finiteRange(f,0,100)){cfg.brightness=f;changed=true;}
  else if(k=="standbyBrightness"&&num&&finiteRange(f,0,50)){cfg.standbyBrightness=f;changed=true;}
  else if(k=="standbyMinutes"&&num&&finiteRange(f,1,60)){cfg.standbyMinutes=f;changed=true;}
  else if(k=="telemetry"&&num&&finiteRange(f,0,2)){cfg.telemetry=f;changed=true;}
  else if(k=="saveAI"&&v=="ON"){cfg.saveId++;saveNeuron.store(true);markDirty();commandResult(true,"Zlecono zapis sieci");return;}
  else if(k=="cancelVent"&&v=="ON"){cancelEncoderOff("Anulowano odroczenie z Home Assistant");if(vent.active||vent.suspect){vent.end(now);invalidate();}commandResult(true,"Wietrzenie anulowane");return;}
  else if(k=="syncTime"&&v=="ON"){if(!cfg.ntp){commandResult(false,"NTP wyłączone");return;}cfg.manualTimeOverride=false;requestNtp.store(true);ntpSyncPending=true;changed=true;}
  else if(k=="clock"){
    int y,mo,d,h,m,s=0,n=0;int count=sscanf(v.c_str(),"%d-%d-%dT%d:%d:%d%n",&y,&mo,&d,&h,&m,&s,&n);if(count<5){commandResult(false,"Nieprawidłowa data");return;}
    if(count==5&&v.length()!=16){commandResult(false,"Nieprawidłowa data");return;}
    if(count==6&&n!=(int)v.length()){commandResult(false,"Nieprawidłowa data");return;}
    if(y<2024||y>2099||mo<1||mo>12||d<1||d>31||h<0||h>23||m<0||m>59||s<0||s>59||!rtcPresent){commandResult(false,"Nieprawidłowa data lub brak RTC");return;}
    DateTime dt(y,mo,d,h,m,s);if(!dt.isValid()){commandResult(false,"Nieprawidłowa data");return;}rtc.adjust(dt);rtcValid=true;cfg.manualTimeOverride=true;ntpSyncPending=false;lastRtcSync=now;struct tm localTm{};localTm.tm_year=y-1900;localTm.tm_mon=mo-1;localTm.tm_mday=d;localTm.tm_hour=h;localTm.tm_min=m;localTm.tm_sec=s;localTm.tm_isdst=-1;time_t epoch=mktime(&localTm);struct timeval tv{epoch,0};settimeofday(&tv,nullptr);invalidate();markDirty();commandResult(true,"Zegar zapisany ręcznie");return;
  }else{commandResult(false,"Nieznane pole lub wartość poza zakresem");return;}
  if(resetModel){cfg.resetId++;saveSettings();}
  if(changed){invalidate();markDirty();commandResult(true,"Ustawienie zastosowane");}
}
void updateOutdoor(uint32_t now,const NetworkInfo& net){
  Outdoor m;while(xQueueReceive(outdoorQueue,&m,0)==pdTRUE)outdoor=m;
  bool old=live.outOk;live.outRxAge=outdoor.received?(now-outdoor.received)/1000:0;
  int64_t age=live.epochTime-outdoor.measured;live.outAge=(age>=0&&age<INT32_MAX)?(uint32_t)age:0;
  live.outOk=cfg.external&&net.wifi&&net.mqtt&&outdoor.valid&&outdoor.received&&now-outdoor.received<=cfg.timeout*SEC&&live.timeOk&&outdoor.measured>1700000000&&age>=-120&&age<=(int64_t)cfg.maxAge*60&&finiteRange(outdoor.temp,-50,60);
  live.out=live.outOk?outdoor.temp+cfg.outCorrection:NAN;int64_t rhAge=live.epochTime-outdoor.rhMeasured;live.rhAge=outdoor.rhMeasured>0&&rhAge>=-120&&rhAge<INT32_MAX?(int32_t)std::max<int64_t>(0,rhAge):-1;live.outHum=live.outOk&&rhAge>=-120&&rhAge<=(int64_t)cfg.maxAge*60&&finiteRange(outdoor.rh,0,100)?outdoor.rh:NAN;
  if(old!=live.outOk&&cfg.external){invalidate(false);logDecision(live.outOk?"Pogoda dostępna":"Pogoda niedostępna",live.outOk?"Odzyskano aktualny pomiar zewnętrzny":"Sieć pracuje bez danych zewnętrznych");}
}
void addHistory(){if(!history)return;NetworkInfo n=getNetwork();History h{};auto view=nnRead();h.nnSeq=view.seq;h.nn15=view.t15;h.nn30=view.t30;h.nnCount=view.scores.n;h.nnMAE=h.nnCount?view.scores.mae30:NAN;h.epoch=live.epochTime;h.seq=live.seq;h.uptime=millis()/1000;h.aiAge=(millis()-view.stamp)/1000;h.t=live.temp;h.h=live.hum;h.out=live.out;h.target=live.target;h.rhOut=live.outHum;h.trend5=live.trend5;h.trend15=live.trend;h.trend30=live.trend30;h.hyst=live.hyst;
  h.relaySince=live.relaySince;h.cycles=live.cycles;h.heatingSec=live.heatingSec;h.blockSec=live.blockSec;h.ventSec=live.ventSec;h.ventCount=live.ventCount;h.ventExtension=live.ventExtension;h.outAge=live.outAge;h.outRxAge=live.outRxAge;h.wifiDrops=n.wifiDrops;h.mqttDrops=n.mqttDrops;h.sensorErrors=live.sensorErrors;h.heap=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);h.psram=ESP.getFreePsram();h.resetReason=esp_reset_reason();h.modelSaved=view.serial;h.rssi=n.rssi;h.relay=live.relay;h.reg=(uint8_t)live.reg;h.mode=(uint8_t)live.mode;h.physical=live.physical;h.outOk=live.outOk;h.ventSuspect=live.ventSuspect;h.heatDisturbance=live.heatDisturbance;h.learning=live.learning;h.anomaly=live.anomaly;h.wifi=n.wifi;h.mqtt=n.mqtt;h.ha=n.haOnline;h.sensor=live.sensor;h.rtc=live.rtc;h.timeOk=live.timeOk;h.watchdog=watchdogConfigured.load();h.aiProblem=live.aiProblem;h.offPending=live.encoderOffPending;h.offRemaining=live.encoderOffRemaining;h.previousRun=lastCycleRunMinutes;h.offAge=live.relay?lastOffDurationMinutes:live.relaySince/60;h.aiMs=view.us/1000;snprintf(h.reason,sizeof(h.reason),"%s",live.reason);
  if(xSemaphoreTake(historyMutex,0)==pdTRUE){history[histHead]=h;histHead=(histHead+1)%historyCapacity;if(histSize<historyCapacity)histSize++;xSemaphoreGive(historyMutex);}}
void sendNeuron(uint32_t now){
  live.anomaly=vent.active||vent.suspect||vent.stabilizing||live.heatDisturbance;
  neuron::Frame f;
  f.seq=++live.seq;f.ms=now;f.generation=learningEpoch;f.reset=cfg.resetId;
  f.t=filtered;f.rh=live.hum;f.target=live.target;f.out=live.outOk?live.out:NAN;
  f.t5=live.trend5;f.t15=live.trend;f.hyst=live.hyst;
  f.age=std::min<uint32_t>(1440,(now-(live.relay?lastOn:lastOff))/MINUTE);
  f.off=live.relay?lastOffDurationMinutes:f.age;f.prev=lastCycleRunMinutes;f.relay=live.relay;
  f.ok=live.sensor&&now-sensorLastOk<=10000&&cfg.mode!=Mode::Off&&!encoderOff.active&&!live.anomaly;
  if(live.timeOk&&live.epochTime>1700000000){
    time_t ts=live.epochTime;struct tm dt{};
    if(localtime_r(&ts,&dt)){f.minute=localMinute;f.week=dt.tm_wday==0?2:dt.tm_wday==6?1:0;}
  }
  f.day=live.timeOk?live.day:0;f.mode=int(cfg.mode);f.t30=live.trend30;f.outRH=live.outHum;
  f.window=vent.active;f.extra=live.heatDisturbance;f.recovery=vent.stabilizing;
  f.minOn=cfg.aiMinOn;f.minOff=std::max(cfg.minOff,cfg.aiMinOff);if(f.t15>-.9f&&f.t>f.target-.25f)f.minOff=std::max(f.minOff,45);
  for(int i=0;i<=72;i++)f.goals[i]=live.timeOk&&wantsAI()&&cfg.smartStart?schedule.at(localMinute+5*i).t:f.target;
  if(neuralFrames)xQueueOverwrite(neuralFrames,&f);
}
void controlTick(uint32_t now){
  calculateTarget();
  bool safe=live.sensor&&std::isfinite(live.temp)&&(now-sensorLastOk<=10000)&&cfg.mode!=Mode::Off;
  bool smart=wantsAI();
  bool wasVent=vent.active,wasSuspect=vent.suspect;uint32_t oldExtension=vent.extension;
  bool newMinute=now-lastMinute>=MINUTE;
  if(!smart||!cfg.ventEnable){vent.reset();}
  if(now-lastVentSample>=10000){lastVentSample=now;
    if(vent.sample(filtered,live.hum,now,cfg.ventWindow*MINUTE,cfg.ventDrop,safe&&smart&&cfg.ventEnable,1.0f,live.out,live.outHum)){
      invalidate();copyText(live.reason,sizeof(live.reason),"Nagłe wychładzanie; wykryto wietrzenie");logDecision("Wykryto wietrzenie",live.reason);relayWrite(false,now);
    }
  }
  bool comfortGuard=live.sensor&&live.temp<=std::max(12.0f,live.target-4.0f);
  vent.tick(now,cfg.ventDuration*MINUTE,cfg.ventRecover*MINUTE,comfortGuard);
  if(wasVent&&!vent.active){invalidate();logDecision("Koniec wietrzenia",comfortGuard?"Ochrona przed wychłodzeniem":"Upłynął czas; brak wystarczających oznak dalszego wietrzenia lub limit przedłużeń");}
  if(vent.extension>oldExtension)logDecision("Przedłużono wietrzenie","Nadal obserwowane oznaki wymiany powietrza; dodatkowe 10 min");
  if(vent.suspect&&!wasSuspect){invalidate();logDecision("Podejrzenie wietrzenia","Wstrzymano nowe żądanie CO maks. 2 min podczas potwierdzania");}
  if(wasSuspect&&!vent.suspect)invalidate();
  live.ventSuspect=vent.suspect;live.ventExtension=vent.extension/1000;
  if(newMinute){lastMinute=now;trends.push(filtered,now);live.trend5=trends.rate(now,5*MINUTE);live.trend=trends.rate(now,15*MINUTE);live.trend30=trends.rate(now,30*MINUTE);
    // External heat is a hypothesis, not a sensor for an oven. Ignore normal residual heat.
    bool extraHeat=!live.relay&&now-lastOff>=8*MINUTE&&std::isfinite(live.trend5)&&live.trend5>2.8f&&live.temp>live.target+0.35f;
    if(extraHeat){if(!live.heatDisturbance){invalidate();logDecision("Zakłócenie cieplne","Nietypowy wzrost temperatury bez żądania CO");}disturbUntil=now+15*MINUTE;}
    live.heatDisturbance=disturbUntil&&(int32_t)(disturbUntil-now)>0;
    sendNeuron(now);
  }
  auto v=nnRead();
  bool current=v.online&&v.seq&&v.seq==live.seq&&v.reset==cfg.resetId&&v.generation==learningEpoch&&
    now-v.stamp<=90000&&v.relay==live.relay&&v.target==live.target&&v.hyst==live.hyst&&
    std::isfinite(v.t15)&&std::isfinite(v.t30);
  live.aiProblem=v.noHeat||smart&&live.seq&&(!v.online||(v.seq&&now-v.stamp>150000)||(!v.seq&&live.seq>=3));
  live.aiMs=v.us/1000;live.nnCorrection=0;
  bool desired=rules::hysteresis(live.temp,live.target,live.hyst,live.relay);
  if(!live.sensor||!std::isfinite(live.temp)||now-sensorLastOk>10000){live.reg=Reg::SensorError;copyText(live.reason,sizeof(live.reason),"Brak prawidłowego pomiaru SHT41");desired=false;}
  else if(cfg.mode==Mode::Off){live.reg=Reg::Off;copyText(live.reason,sizeof(live.reason),"Ogrzewanie wyłączone");desired=false;}
  else if(vent.active){live.reg=Reg::Vent;copyText(live.reason,sizeof(live.reason),"Gwałtowny spadek temperatury — wykryto wietrzenie");desired=false;}
  else if(vent.suspect&&!live.relay&&!comfortGuard){live.reg=Reg::Learning;copyText(live.reason,sizeof(live.reason),"Podejrzenie wietrzenia — krótkie wstrzymanie startu");desired=false;}
  else if(encoderOff.active){live.reg=Reg::OffPending;copyText(live.reason,sizeof(live.reason),"OFF za 30 s — można anulować");}
  else if(!smart){live.reg=Reg::Normal;copyText(live.reason,sizeof(live.reason),"Histereza według harmonogramu lub nastawy ręcznej");}
  else if(vent.stabilizing){live.reg=Reg::Stabilize;copyText(live.reason,sizeof(live.reason),"Stabilizacja po wietrzeniu — uczenie wstrzymane");}
  else if(v.noHeat){live.reg=Reg::Failure;copyText(live.reason,sizeof(live.reason),"Brak reakcji CO lub stały odczyt. Sprawdź ogrzewanie i czujnik.");}else if(current&&!vent.suspect&&!live.heatDisturbance&&!live.anomaly){
    bool canStart=cfg.smartStart&&!live.relay&&now-lastOff>=std::max(cfg.minOff,cfg.aiMinOff)*MINUTE;
    bool canStop=cfg.smartStop&&live.relay&&now-lastOn>=cfg.aiMinOn*MINUTE;
    bool changeNow=v.paths&&v.change==0;
    bool start=canStart&&changeNow&&!desired&&live.temp<live.target-.06f&&live.trend5<.05f;
    bool stop=canStop&&changeNow&&desired&&live.temp>=live.target-.25f&&live.trend5>.05f;
    if(start||stop){desired=start;live.nnCorrection=start?live.temp-live.target+live.hyst:live.temp-live.target;}
    live.reg=v.scores.n?Reg::Smart:Reg::Learning;
    copyText(live.reason,sizeof(live.reason),start?"SYNAPSE: start przed spadkiem temperatury":stop?"SYNAPSE: dogrzanie ciepłem resztkowym":"SYNAPSE: ocena wariantów CO");
  }else{live.reg=Reg::Learning;copyText(live.reason,sizeof(live.reason),"Histereza: oczekiwanie na aktualną prognozę sieci");}
  bool clean=safe&&!vent.active&&!vent.suspect&&!vent.stabilizing&&!live.heatDisturbance&&!encoderOff.active&&!v.noHeat;
  if(v.online&&v.reset==cfg.resetId&&v.runs){warm.delay=std::clamp(v.lag+12.f+v.bias,5.f,105.f);warm.rate=std::clamp(v.rise,.35f,4.f);}else{warm.delay=35;warm.rate=1.30f;}
  warm.plan(schedule,localMinute,live.target,filtered,smart&&live.timeOk&&cfg.smartStart&&clean);
  live.workingTarget=warm.working;live.warmup=warm.active;
  if(warm.active){
    bool early=!live.relay&&filtered<=warm.working-.08f&&now-lastOff>=std::max(cfg.minOff,cfg.aiMinOff)*MINUTE;
    bool keep=live.relay&&live.temp<warm.working+.45f;
    float goal=warm.upcoming;
    float limit=goal+std::clamp((v.lag-23.f)*.018f,-.04f,.28f);if((early||keep)&&live.temp<limit){desired=true;copyText(live.reason,sizeof(live.reason),"Dogrzewanie przed podwyżką w harmonogramie");}
  }
  if(safe&&smart&&live.temp<=live.target-5.f&&!encoderOff.active)desired=true;
  if(!safe||vent.active||(vent.suspect&&!live.relay&&!comfortGuard))desired=false;
  uint32_t required=cfg.minOff*MINUTE;
  uint32_t sinceOff=now-lastOff;live.blockSec=!live.relay&&sinceOff<required?(required-sinceOff+999)/1000:0;
  bool next=rules::relayAllowed(desired,live.relay,now,lastOff,required,safe&&!vent.active);
  if(encoderOff.active&&safe&&!vent.active)next=live.relay;if(live.sensor&&live.temp>=live.workingTarget+1.f)next=false;
  if(desired&&!next&&safe&&!vent.active&&!encoderOff.active)copyText(live.reason,sizeof(live.reason),"Oczekiwanie na zakończenie minimalnego postoju przekaźnika");
  // Short grace period on a new start only in smart mode with ventilation detection.
  // Gives the rapid sampling path time to catch a window opening at the threshold.
  if(next&&!live.relay&&smart&&cfg.ventEnable&&!comfortGuard){if(!startPending){startPending=true;startRequestedAt=now;}if(now-startRequestedAt<30000){next=false;copyText(live.reason,sizeof(live.reason),"Potwierdzanie startu CO — maks. 30 s");}}else if(!next||live.relay)startPending=false;
  if(next!=live.relay){relayWrite(next,now);startPending=false;}
  live.relaySince=(now-(live.relay?lastOn:lastOff))/SEC;live.ventSec=vent.remaining(now,cfg.ventDuration*MINUTE);live.ventCount=vent.events;
  live.learning=v.online&&!v.noHeat&&safe&&!encoderOff.active&&!vent.active&&!vent.suspect&&!vent.stabilizing&&!live.heatDisturbance;live.anomaly=vent.active||vent.suspect||vent.stabilizing||live.heatDisturbance;
  live.encoderOffPending=encoderOff.active;live.encoderOffRemaining=encoderOff.remainingSeconds(now);
  offConfirmed.store(cfg.mode==Mode::Off&&!live.physical&&!live.relay);
  live.logReady=decisionFsReady;live.logBytes=decisionLogBytes;live.logEvents=decisionLogEvents;
  uint32_t diff=now-lastStats;lastStats=now;if(live.relay){relaySecRemainder+=diff;live.heatingSec+=relaySecRemainder/1000;relaySecRemainder%=1000;}
  if(newMinute)addHistory();
}
void taskControl(void*){
  addWdt();lastStats=millis();lastOff=lastStats;lastOn=lastStats;lastMinute=lastStats;lastSense=lastStats-2000;lastClock=lastStats-1000;
  Wire.begin(PIN_SDA,PIN_SCL);Wire.setClock(400000);Wire.setTimeOut(100);rtcPresent=rtc.begin(&Wire);rtcValid=rtcPresent&&!rtc.lostPower();
  for(;;){uint32_t now=millis();Command c;int processed=0;while(processed++<4&&xQueueReceive(commands,&c,0)==pdTRUE)applyCommand(c);
    encoderTick(now);if(now-lastSense>=2000){lastSense=now;readSensor(now);}if(now-lastClock>=1000){lastClock=now;updateClock(now);}
    NetworkInfo net=getNetwork();updateOutdoor(now,net);controlTick(now);
    if(dirty&&now-lastSave>=1200)saveSettings();if(now-lastSnapshot>=250){lastSnapshot=now;setSnapshot();}
    feed();vTaskDelay(pdMS_TO_TICKS(30));
  }
}
// --------------------- Interfejs LCD (tylko rdzeń 0) ---------------------
// Własne, małe glify 5x8: polskie znaki, bez zewnętrznych plików czcionek.
struct PlGlyph{uint16_t code;uint8_t row[8];};
constexpr PlGlyph glyphs[]={
 {0x104,{14,17,17,31,17,17,2,1}}, {0x105,{0,0,14,1,15,17,15,2}},
 {0x106,{2,4,14,17,16,16,17,14}}, {0x107,{2,4,14,16,16,16,14,0}},
 {0x118,{31,16,16,30,16,16,31,2}}, {0x119,{0,0,14,17,31,16,14,2}},
 {0x141,{16,16,18,28,16,16,31,0}}, {0x142,{8,8,10,12,8,8,4,0}},
 {0x143,{2,4,17,25,21,19,17,17}}, {0x144,{2,4,22,25,17,17,17,0}},
 {0xd3,{2,4,14,17,17,17,17,14}}, {0xf3,{2,4,14,17,17,17,14,0}},
 {0x15a,{2,4,15,16,14,1,1,30}}, {0x15b,{2,4,15,16,14,1,30,0}},
 {0x179,{2,4,31,2,4,8,16,31}}, {0x17a,{2,4,31,2,4,8,31,0}},
 {0x17b,{4,0,31,2,4,8,16,31}}, {0x17c,{4,0,31,2,4,8,31,0}},
 {0xb0,{6,9,9,6,0,0,0,0}}, {0x2014,{0,0,0,31,0,0,0,0}}, {0x2212,{0,0,0,14,0,0,0,0}}
};
uint16_t col(int r,int g,int b){return tft.color565(r,g,b);}
uint16_t nextCode(const char*& p){uint8_t a=*p++;if(a<128)return a;if((a&0xe0)==0xc0&&*p){uint8_t b=*p++;return ((a&31)<<6)|(b&63);}if((a&0xf0)==0xe0&&p[0]&&p[1]){uint8_t b=*p++,c=*p++;return ((a&15)<<12)|((b&63)<<6)|(c&63);}while((*p&0xc0)==0x80)++p;return '?';}
int textWidth(const String& s,int scale){const char* p=s.c_str();int n=0;while(*p){nextCode(p);n++;}return n*6*scale;}
void pl(GFXcanvas16& c,int x,int y,const String& s,uint16_t color,int scale=1,int maxX=320){const char* p=s.c_str();while(*p&&x+6*scale<=maxX){uint16_t cp=nextCode(p);bool custom=false;for(const auto& g:glyphs)if(g.code==cp){for(int a=0;a<8;a++)for(int b=0;b<5;b++)if(g.row[a]&(1<<(4-b)))c.fillRect(x+b*scale,y+a*scale,scale,scale,color);custom=true;break;}if(!custom)c.drawChar(x,y,cp<128?(unsigned char)cp:'?',color,color,scale);x+=6*scale;}}
void plMedium(GFXcanvas16& c,int x,int y,const String& s,uint16_t color,int maxX=320){static GFXcanvas16 glyph(6,8);const char* q=s.c_str();if(!glyph.getBuffer()){pl(c,x,y,s,color,1,maxX);return;}while(*q&&x+8<=maxX){const char* begin=q;nextCode(q);String ch;while(begin<q)ch+=*begin++;glyph.fillScreen(0);pl(glyph,0,0,ch,1,1,6);for(int yy=0;yy<10;yy++)for(int xx=0;xx<7;xx++)if(glyph.getBuffer()[(yy*8/10)*6+xx*6/7])c.drawPixel(x+xx,y+yy,color);x+=8;}}
void right(GFXcanvas16& c,int x,int y,const String& s,uint16_t color,int size=1){pl(c,std::max(0,x-textWidth(s,size)),y,s,color,size,x+1);}
void large(GFXcanvas16& c,int x,int y,const String& s,uint16_t fg,const GFXfont* f){c.setFont(f);c.setTextSize(1);c.setTextColor(fg);c.setCursor(x,y);c.print(s);c.setFont(nullptr);}
String mmss(uint32_t s){char b[16];snprintf(b,sizeof(b),"%02lu:%02lu",(unsigned long)(s/60),(unsigned long)(s%60));return b;}
void drawWifiIcon(GFXcanvas16& c,int x,int y,uint16_t color){
  c.drawLine(x+1,y+5,x+5,y+1,color);c.drawLine(x+5,y+1,x+9,y+5,color);c.drawLine(x+3,y+7,x+5,y+5,color);c.drawLine(x+5,y+5,x+7,y+7,color);c.fillCircle(x+5,y+10,1,color);
}
void drawHaIcon(GFXcanvas16& c,int x,int y,uint16_t color){
  c.drawLine(x,y+5,x+6,y,color);c.drawLine(x+6,y,x+12,y+5,color);c.drawRect(x+2,y+5,9,7,color);c.drawRect(x+5,y+8,3,4,color);c.fillCircle(x+10,y+3,1,color);
}
void drawModeIcon(GFXcanvas16& c,int x,int y,Mode mode,Reg reg,uint16_t color){
  if(reg==Reg::Vent){c.drawRect(x,y+2,14,11,color);c.drawLine(x+7,y+2,x+7,y+13,color);c.drawLine(x+1,y+6,x+5,y+6,color);c.drawLine(x+9,y+9,x+14,y+9,color);c.drawLine(x+10,y+5,x+14,y+5,color);return;}
  if(reg==Reg::Failure){c.drawLine(x,y+7,x+7,y,color);c.drawLine(x+7,y,x+14,y+7,color);c.drawRect(x+2,y+7,10,7,color);c.drawRect(x+6,y+9,3,5,color);return;}
  if(mode==Mode::Off){c.drawCircle(x+7,y+8,6,color);c.drawLine(x+7,y,x+7,y+8,color);c.drawLine(x+3,y+2,x+11,y+2,col(7,11,15));return;}
  if(mode==Mode::Smart){c.drawLine(x+7,y+7,x+2,y+2,color);c.drawLine(x+7,y+7,x+12,y+2,color);c.drawLine(x+7,y+7,x+2,y+13,color);c.drawLine(x+7,y+7,x+12,y+13,color);c.fillCircle(x+7,y+7,2,color);c.drawCircle(x+2,y+2,1,color);c.drawCircle(x+12,y+2,1,color);c.drawCircle(x+2,y+13,1,color);c.drawCircle(x+12,y+13,1,color);return;}
  if(mode==Mode::Manual){c.drawCircle(x+7,y+8,6,color);c.drawCircle(x+7,y+8,2,color);c.drawLine(x+7,y+2,x+10,y+5,color);return;}
  // Tryb Harmonogram: termometr.
  c.drawRoundRect(x+5,y,5,11,2,color);c.drawLine(x+7,y+3,x+7,y+10,color);c.drawCircle(x+7,y+12,3,color);c.fillCircle(x+7,y+12,1,color);
}
void drawHeatMark(GFXcanvas16& c,int x,int y,uint16_t color,uint32_t now){
  int phase=(now/140)%12;
  for(int i=0;i<3;i++){int yy=y+i*4;int shift=(phase+i*4)%12;c.drawLine(x+shift,yy+3,x+shift+2,yy,color);c.drawLine(x+shift+2,yy,x+shift+4,yy+3,color);}
}
void renderLCD(const Snapshot& s,const NetworkInfo& n){
  if(!canvas)return;GFXcanvas16& c=*canvas;
  const uint16_t white=col(240,245,249),muted=col(151,168,181),panel=col(18,26,34),line=col(39,51,60),green=col(92,218,180),blue=col(132,188,231),orange=col(255,172,90),red=col(245,103,103),yellow=col(228,186,85);
  uint32_t now=millis();c.fillScreen(col(7,11,15));
  if(s.menu){
    pl(c,9,7,"INFORMACJE",white,2);right(c,311,9,"SERWIS",muted);c.drawFastHLine(8,27,304,line);
    pl(c,10,33,n.wifi?"ADRES IP - WI-FI":n.ap?"ADRES IP - HOTSPOT":"ADRES IP - BRAK",muted);pl(c,10,49,n.ip,white,2);
    c.drawFastHLine(8,69,304,line);pl(c,10,76,"Sieć",muted);right(c,309,76,n.ssid,white);
    pl(c,10,90,"Sygnał",muted);right(c,309,90,n.wifi?String(n.rssi)+" dBm":n.ap?String("Punkt dostępowy"):String("Brak połączenia"),blue);
    pl(c,10,104,"Home Assistant",muted);right(c,309,104,n.haOnline?"Połączono":"Brak sygnału",n.haOnline?green:yellow);
    pl(c,10,118,"Kod serwisowy",muted);right(c,309,118,n.password,white);
    pl(c,10,132,"Data i godzina",muted);right(c,309,132,s.timeOk?String(s.dateTime).substring(0,10)+" "+s.clock:String("Nieustawiony"),white);
    c.drawFastHLine(8,146,304,line);pl(c,10,153,"Przytrzymaj 5 s, aby wyjść",muted);right(c,309,153,"20 s",muted);
  }else if(s.reg==Reg::Vent){
    pl(c,10,8,CELSYNIQ_BENCH_ONLY?"TEST · CO OFF":"CELSYNIQ",white);right(c,309,8,s.clock,muted);if(n.wifi)drawWifiIcon(c,268,4,green);if(n.haOnline)drawHaIcon(c,286,4,blue);c.drawFastHLine(8,22,304,line);
    drawModeIcon(c,10,31,s.mode,s.reg,blue);pl(c,31,32,"WYKRYTO WIETRZENIE",blue,2);large(c,12,100,mmss(s.ventSec),white,&FreeSansBold24pt7b);
    plMedium(c,10,110,"Do ponownej oceny grzania",muted);c.fillRoundRect(10,125,300,5,2,line);int w=(int)(300.0f*s.ventSec/(s.cfg.ventDuration*60));if(w>0)c.fillRoundRect(10,125,std::min(w,300),5,2,blue);
    pl(c,10,138,"W domu: "+fmtPl(s.temp)+"°C",white);right(c,310,138,"Zadana: "+fmtPl(s.target)+"°C",white);plMedium(c,10,155,"Kliknij, aby wznowić",blue);
  }else{
    pl(c,10,8,CELSYNIQ_BENCH_ONLY?"TEST · CO OFF":"CELSYNIQ",white);right(c,255,8,s.clock,muted);if(n.wifi)drawWifiIcon(c,268,4,green);if(n.haOnline)drawHaIcon(c,286,4,blue);
    uint16_t modeColor=s.mode==Mode::Smart?green:s.mode==Mode::Manual?orange:s.mode==Mode::Off?red:blue;
    drawModeIcon(c,181,4,s.mode,s.reg,s.reg==Reg::Failure?yellow:modeColor);
    c.drawFastHLine(8,23,304,line);pl(c,10,34,s.aiProblem?"SPRAWDŹ CO / CZUJNIK":"TEMPERATURA W DOMU",s.aiProblem?red:muted);
    uint16_t tempColor=white;if(s.sensor&&std::isfinite(s.temp)){if(s.temp>s.target+s.hyst)tempColor=red;else if(s.temp<s.target-s.hyst)tempColor=blue;}
    large(c,10,92,fmtPl(s.temp),s.sensor?tempColor:red,&FreeSansBold24pt7b);pl(c,151,66,"°C",white,2);
    c.fillRoundRect(209,31,102,90,8,panel);pl(c,220,40,"ZADANA",muted);large(c,216,85,(s.mode==Mode::Off||s.encoderOffPending)?String("OFF"):fmtPl(s.target),white,&FreeSansBold18pt7b);right(c,305,105,modeName(s.mode),s.mode==Mode::Manual?orange:muted);
    plMedium(c,10,109,"RH "+fmtPl(s.hum,0)+"%",blue,89);
    if(s.outOk){plMedium(c,91,109,"Zew."+fmtPl(s.out)+"°",blue,197);if(s.out<=0){int x=201,y=108;for(int a=0;a<6;a++){float ang=a*1.04719755f;c.drawLine(x,y,x+(int)(5*cosf(ang)),y+(int)(5*sinf(ang)),blue);}c.fillCircle(x,y,1,blue);}}
    
    c.drawFastHLine(8,132,304,line);
    String foot=s.ventSuspect&&!s.encoderOffPending?"WIETRZENIE?":s.encoderOffPending?"OFF · "+mmss(s.encoderOffRemaining):s.mode==Mode::Off?"WYŁĄCZONY":s.reg==Reg::SensorError?"BŁĄD CZUJNIKA":s.reg==Reg::Failure?"SAMODZIELNY":s.blockSec&&!s.relay?"BLOKADA "+mmss(s.blockSec):s.relay?"OGRZEWANIE":"OCZEKIWANIE";
    uint16_t footColor=s.encoderOffPending?red:s.mode==Mode::Off||s.reg==Reg::SensorError?red:s.relay?orange:s.blockSec?yellow:muted;
    if(s.encoderOffPending||s.blockSec)plMedium(c,10,140,foot,footColor,155);else pl(c,10,140,foot,footColor);
    if(s.relay)drawHeatMark(c,158,136,orange,now);
    // Smukły, animowany wskaźnik przepływu ciepła zamiast zwykłego paska postępu.
    c.fillRoundRect(10,160,300,5,2,line);
    if(s.relay){int phase=(now/35)%340;for(int i=0;i<3;i++){int x=(phase+i*112)%340-40;if(x<300&&x+40>0)c.fillRoundRect(std::max(10,x+10),160,std::min(40,310-(x+10)),5,2,orange);}}
  }
  tft.drawRGBBitmap(0,0,c.getBuffer(),320,170);
}
void taskUI(void*){
  addWdt();SPI.begin(PIN_SCK,-1,PIN_MOSI,PIN_CS);tft.init(170,320);tft.setRotation(3);tft.invertDisplay(true);tft.setSPISpeed(40000000);tft.fillScreen(ST77XX_BLACK);canvas=new GFXcanvas16(320,170);if(!canvas||!canvas->getBuffer()){delete canvas;Serial.println("Brak bufora LCD; sterowanie działa niezależnie.");canvas=nullptr;}
  bool pwm=ledcAttach(PIN_BL,25000,8);if(!pwm){pinMode(PIN_BL,OUTPUT);digitalWrite(PIN_BL,HIGH);}int bright=-1;
  insight::Display display41;
  for(;;){Snapshot s=getSnapshot();s.temp=display41.read(s.sensor?s.temp:NAN,millis());NetworkInfo n=getNetwork();bool standby=s.cfg.standbyMinutes>0&&(millis()-uiActivityAt.load())>=(uint32_t)s.cfg.standbyMinutes*MINUTE;int target=standby?s.cfg.standbyBrightness:s.cfg.brightness;if(bright!=target){bright=target;if(pwm)ledcWrite(PIN_BL,bright*255/100);else digitalWrite(PIN_BL,bright?HIGH:LOW);}renderLCD(s,n);feed();vTaskDelay(pdMS_TO_TICKS(160));}
}
// --------------------- Sieć, WebGUI, MQTT (rdzeń 0) ---------------------
struct NetworkConfig{String name,ssid,pass,host,user,mqttPass,prefix,admin;uint16_t port=1883;bool discovery=true,webAuth=true;};
constexpr uint32_t BACKUP_MAGIC=0x43424B32; // CBK2
struct BackupBundle {
  uint32_t magic=BACKUP_MAGIC,format=11,createdEpoch=0;
  char firmware[24]={};PersistSettings settings{};
  char name[49]={},ssid[33]={},pass[64]={},host[121]={},user[81]={},mqttPass[121]={},prefix[101]={},admin[20]={};
  uint16_t port=1883;uint8_t discovery=1;char rhEntity[120]={};uint32_t crc=0;
};
NetworkConfig nc;Preferences netPrefs;WebServer http(80);WiFiClient tcp;PubSubClient mqtt(tcp);NetworkInfo ni;
String subscribedOutdoor,csrfToken,haHeartbeatTopic;uint32_t wifiStarted=0,wifiTry=0,connectedSince=0,lastMqttTry=0,lastPublish=0,restartAt=0,lastHaHeartbeat=0;bool wasWifi=false,wasMqtt=false,ap=false,mdns=false,networkChanged=false,mqttConfigChanged=false,discoveryPending=false,haOnline=false;
uint8_t importBuffer[sizeof(BackupBundle)]={};size_t importSize=0;bool importStarted=false,importReady=false;uint8_t deleteAttempts=0;uint32_t deleteLockUntil=0;
String uid(){return String("esp32s3_thermostat_")+suffix+"_v2alpha1";}
String base(){return nc.prefix+"/esp32s3_thermostat_"+suffix+"/v2alpha1";}
String apName(){return String("CELSYNIQ-")+suffix;}
String randomHex(){char b[17];snprintf(b,sizeof(b),"%08lX%08lX",(unsigned long)esp_random(),(unsigned long)esp_random());return b;}
void saveNet(){netPrefs.putString("name",nc.name);netPrefs.putString("ssid",nc.ssid);netPrefs.putString("pass",nc.pass);netPrefs.putString("host",nc.host);netPrefs.putString("user",nc.user);netPrefs.putString("mqttPass",nc.mqttPass);netPrefs.putString("prefix",nc.prefix);netPrefs.putString("admin",nc.admin);netPrefs.putUShort("port",nc.port);netPrefs.putBool("discovery",nc.discovery);netPrefs.putBool("webAuth",nc.webAuth);netPrefs.putBool("init",true);}
void loadNet(){
  netPrefs.begin("celsyniqNet2",false);nc.name=String("CELSYNIQ-")+suffix;nc.prefix="home/thermostat";
  if(!netPrefs.getBool("init",false)){Preferences old;if(old.begin("thermostat",true)){nc.name=old.getString("devName",nc.name);nc.ssid=old.getString("wifiSsid","");nc.pass=old.getString("wifiPass","");nc.host=old.getString("mqttHost","");nc.user=old.getString("mqttUser","");nc.mqttPass=old.getString("mqttPass","");nc.prefix=old.getString("mqttPrefix",nc.prefix);nc.port=old.getUShort("mqttPort",1883);nc.discovery=old.getBool("mqttDisc",true);old.end();}nc.admin=randomHex().substring(0,12);saveNet();}
  else{nc.name=netPrefs.getString("name",nc.name);nc.ssid=netPrefs.getString("ssid","");nc.pass=netPrefs.getString("pass","");nc.host=netPrefs.getString("host","");nc.user=netPrefs.getString("user","");nc.mqttPass=netPrefs.getString("mqttPass","");nc.prefix=netPrefs.getString("prefix",nc.prefix);nc.port=netPrefs.getUShort("port",1883);nc.discovery=netPrefs.getBool("discovery",true);nc.admin=netPrefs.getString("admin","");if(nc.admin.length()<8){nc.admin=randomHex().substring(0,12);saveNet();}}
  if(nc.name.endsWith(" (test 2.0)")){nc.name.remove(nc.name.length()-11);netPrefs.putString("name",nc.name);}if(!nc.name.length())nc.name=String("CELSYNIQ-")+suffix;
  nc.webAuth=netPrefs.getBool("webAuth",true);if(!validTopic(nc.prefix))nc.prefix="home/thermostat";csrfToken=randomHex();haHeartbeatTopic=base()+"/ha/heartbeat";
}
void fillInfo(){ni.wifi=WiFi.status()==WL_CONNECTED;ni.ap=ap;ni.mqtt=mqtt.connected();ni.haOnline=haOnline&&lastHaHeartbeat&&millis()-lastHaHeartbeat<90000;ni.rssi=ni.wifi?WiFi.RSSI():0;copyText(ni.ip,sizeof(ni.ip),ni.wifi?WiFi.localIP().toString():ap?WiFi.softAPIP().toString():String("—"));copyText(ni.ssid,sizeof(ni.ssid),ni.wifi?WiFi.SSID():ap?apName():String("Łączenie…"));copyText(ni.password,sizeof(ni.password),nc.admin);copyText(ni.base,sizeof(ni.base),base());setNetwork(ni);}
void disconnectMqtt(){if(mqtt.connected()){mqtt.publish((base()+"/availability").c_str(),"offline",true);mqtt.disconnect();}haOnline=false;lastHaHeartbeat=0;subscribedOutdoor="";Outdoor o;xQueueOverwrite(outdoorQueue,&o);}
void startWifi(){disconnectMqtt();if(mdns){MDNS.end();mdns=false;}WiFi.persistent(false);WiFi.mode(WIFI_AP_STA);WiFi.setAutoReconnect(true);WiFi.setSleep(false);WiFi.disconnect(false,false);if(nc.ssid.length())WiFi.begin(nc.ssid.c_str(),nc.pass.c_str());wifiStarted=wifiTry=millis();connectedSince=0;}
void startAP(){if(ap)return;WiFi.mode(WIFI_AP_STA);ap=WiFi.softAP(apName().c_str(),nc.admin.c_str());}
void wifiTick(uint32_t now,const Snapshot& s){
  if(networkChanged){networkChanged=false;startWifi();}
  if(wifiReset.exchange(false)){nc.ssid="";nc.pass="";saveNet();startWifi();}
  bool ok=WiFi.status()==WL_CONNECTED;
  if(ok){if(!wasWifi){connectedSince=now;String host=String("celsyniq-")+suffix;host.toLowerCase();mdns=MDNS.begin(host.c_str());if(mdns)MDNS.addService("http","tcp",80);if(s.cfg.ntp)configTzTime(s.cfg.tz,"pool.ntp.org","time.cloudflare.com");}
    if(ap&&connectedSince&&now-connectedSince>=30000){WiFi.softAPdisconnect(true);ap=false;}}
  else{if(wasWifi){ni.wifiDrops++;wifiStarted=now;disconnectMqtt();if(mdns){MDNS.end();mdns=false;}}
    if(!nc.ssid.length()||now-wifiStarted>=20000)startAP();if(nc.ssid.length()&&now-wifiTry>=60000){wifiTry=now;WiFi.begin(nc.ssid.c_str(),nc.pass.c_str());}}
  if(requestNtp.exchange(false)&&ok&&s.cfg.ntp)configTzTime(s.cfg.tz,"pool.ntp.org","time.cloudflare.com");
  if(haOnline&&lastHaHeartbeat&&now-lastHaHeartbeat>=90000)haOnline=false;wasWifi=ok;
}
struct Def{const char* key;const char* name;const char* kind;const char* unit;float min,max,step;};
const Def controls[]={
 {"setpoint","Temperatura zadana","number","°C",5,35,.5},{"hysteresis","Histereza ręczna","number","°C",.1,5,.1},{"humidityCorrection","Korekta wilgotności","number","%",-20,20,1},
 {"external","Używaj czujnika zewnętrznego","switch","",0,1,1},{"smartStart","Inteligentny start","switch","",0,1,1},{"smartStop","Inteligentne zakończenie","switch","",0,1,1},{"ventEnable","Wykrywanie wietrzenia","switch","",0,1,1},{"ntp","Synchronizacja NTP","switch","",0,1,1},
 {"timeout","Limit komunikacji zewnętrznej","number","s",60,3600,1},{"maxAge","Maksymalny wiek pomiaru","number","min",1,1440,1},{"minOff","Minimalny postój przekaźnika","number","min",1,120,1},{"aiMinOn","Minimalne grzanie AI","number","min",5,120,1},{"aiMinOff","Minimalny postój AI","number","min",5,180,1},
 {"ventDrop","Próg spadku przy wietrzeniu","number","°C",.5,5,.1},{"ventWindow","Czas analizy wietrzenia","number","min",2,60,1},{"ventDuration","Czas wietrzenia","number","min",5,60,1},{"ventRecover","Stabilizacja po wietrzeniu","number","min",5,120,1},{"brightness","Jasność LCD","number","%",0,100,1},{"standbyBrightness","Jasność LCD w standby","number","%",0,50,1},{"standbyMinutes","Czas bezczynności do standby","number","min",1,60,1},{"telemetry","Częstotliwość aktualizacji Home Assistant","number","",0,2,1},
 {"outTopic","Temat MQTT temperatury zewnętrznej","text","",0,159,1},{"haEntity","Encja czujnika HA","text","",0,119,1},{"schedule","Harmonogram dobowy (krótki)","text","",0,255,1},
 {"deviceName","Nazwa urządzenia HA","text","",0,48,1},{"wifiSsid","SSID Wi-Fi","text","",0,32,1},{"mqttHost","Adres brokera MQTT","text","",0,120,1},{"mqttPort","Port MQTT","number","",1,65535,1},{"mqttUser","Użytkownik MQTT","text","",0,80,1},{"mqttPrefix","Prefiks tematów MQTT","text","",0,100,1},{"mqttDiscovery","MQTT Discovery","switch","",0,1,1},
 {"cancelVent","Anuluj wietrzenie","button","",0,1,1},{"saveAI","Zapisz model AI","button","",0,1,1},{"clock","Ręczne ustawienie daty i godziny RTC","text","",0,24,1},{"syncTime","Synchronizuj zegar","button","",0,1,1},{"restart","Restart (tylko OFF)","button","",0,1,1}
};
const Def sensors[]={
 {"historyCapacity","Pojemność historii pomiarów","sensor","min",0,0,0},
 {"trend5","Trend temperatury 5 min","sensor","°C/h",0,0,0},{"trend30","Trend temperatury 30 min","sensor","°C/h",0,0,0},{"outHumidity","Wilgotność zewnętrzna","sensor","%",0,0,0},{"absHumidity","Wilgotność bezwzględna wewnętrzna","sensor","g/m³",0,0,0},{"outAbsHumidity","Wilgotność bezwzględna zewnętrzna","sensor","g/m³",0,0,0},{"ventSuspect","Podejrzenie wietrzenia","binary_sensor","",0,0,0},{"ventExtension","Przedłużenie wietrzenia","sensor","s",0,0,0},{"heatDisturbance","Zakłócenie cieplne","binary_sensor","",0,0,0},
 {"temperature","Temperatura wewnętrzna","sensor","°C",0,0,0},{"humidity","Wilgotność","sensor","%",0,0,0},{"outdoor","Temperatura zewnętrzna","sensor","°C",0,0,0},{"outOk","Dane zewnętrzne dostępne","binary_sensor","",0,0,0},{"outAge","Wiek pomiaru zewnętrznego","sensor","s",0,0,0},{"outRxAge","Czas od wiadomości z HA","sensor","s",0,0,0},{"regulation","Rzeczywista regulacja","sensor","",0,0,0},{"relay","Żądanie grzania","binary_sensor","",0,0,0},{"physical","Fizyczne wyjście przekaźnika","binary_sensor","",0,0,0},{"encoderOffPending","Odroczone OFF z enkodera","binary_sensor","",0,0,0},{"encoderOffRemaining","Czas do OFF z enkodera","sensor","s",0,0,0},{"blockSec","Pozostała blokada przekaźnika","sensor","s",0,0,0},{"cycles","Cykle przekaźnika dzisiaj","sensor","",0,0,0},{"heatingSec","Żądanie grzania dzisiaj","sensor","s",0,0,0},{"relaySince","Czas aktualnego stanu przekaźnika","sensor","s",0,0,0},{"ventActive","Wykryto wietrzenie","binary_sensor","",0,0,0},{"ventSec","Pozostały czas wietrzenia","sensor","s",0,0,0},{"ventCount","Wietrzenia dzisiaj","sensor","",0,0,0},{"anomaly","Wietrzenie lub stabilizacja","binary_sensor","",0,0,0},{"learning","Zbieranie danych do nauki","binary_sensor","",0,0,0},{"trend","Trend temperatury (1 min)","sensor","°C/h",0,0,0},
 {"forecast15","NEURON za 15 min","sensor","°C",0,0,0},{"forecast30","NEURON za 30 min","sensor","°C",0,0,0},{"mae30","NEURON błąd 30 min","sensor","°C",0,0,0},
 {"sensorOk","Sprawność SHT41","binary_sensor","",0,0,0},{"sensorErrors","Błędy SHT41","sensor","",0,0,0},{"rtcOk","Sprawność RTC","binary_sensor","",0,0,0},{"timeOk","Zegar prawidłowy","binary_sensor","",0,0,0},{"ip","Adres IP","sensor","",0,0,0},{"wifiRssi","Sygnał Wi-Fi","sensor","dBm",0,0,0},{"wifiDrops","Rozłączenia Wi-Fi","sensor","",0,0,0},{"mqttDrops","Rozłączenia MQTT","sensor","",0,0,0},{"heap","Wolna pamięć wewnętrzna","sensor","B",0,0,0},{"psram","Wolna PSRAM","sensor","B",0,0,0},{"uptime","Czas pracy urządzenia","sensor","s",0,0,0},{"resetReason","Kod przyczyny restartu","sensor","",0,0,0},{"resetCount","Liczba uruchomień urządzenia","sensor","",0,0,0},{"watchdog","Watchdog aktywny","binary_sensor","",0,0,0},{"haOnline","Home Assistant dostępny","binary_sensor","",0,0,0},{"creatorEmail","Kontakt twórcy","sensor","",0,0,0},{"logReady","Dziennik trwały dostępny","binary_sensor","",0,0,0},{"logBytes","Zajętość dziennika","sensor","B",0,0,0},{"logEvents","Zdarzenia w dzienniku","sensor","",0,0,0},{"decisionCount","Liczba decyzji w dzienniku","sensor","",0,0,0},{"lastDecisionAction","Ostatnia akcja regulatora","sensor","",0,0,0},{"lastDecisionReason","Powód ostatniej decyzji","sensor","",0,0,0},{"firmware","Wersja firmware","sensor","",0,0,0},{"manualTimeOverride","Zegar ustawiony ręcznie","binary_sensor","",0,0,0},{"backupCreated","Data ostatniej kopii zapasowej","sensor","",0,0,0},{"backupFormat","Wersja formatu kopii","sensor","",0,0,0},{"resetReasonText","Opis przyczyny restartu","sensor","",0,0,0}
};
const char* resetReasonName(esp_reset_reason_t r){switch(r){case ESP_RST_POWERON:return "Włączenie zasilania";case ESP_RST_EXT:return "Reset zewnętrzny";case ESP_RST_SW:return "Restart programowy";case ESP_RST_PANIC:return "Awaria programu";case ESP_RST_INT_WDT:return "Wewnętrzny watchdog";case ESP_RST_TASK_WDT:return "Watchdog zadania";case ESP_RST_WDT:return "Watchdog";case ESP_RST_DEEPSLEEP:return "Wybudzenie z uśpienia";case ESP_RST_BROWNOUT:return "Spadek napięcia";case ESP_RST_SDIO:return "Reset SDIO";default:switch((int)r){case 11:return "Reset USB";case 12:return "Reset JTAG";case 13:return "Błąd eFuse";case 14:return "Zakłócenie zasilania";case 15:return "Zablokowanie CPU";default:return "Nieznana przyczyna";}}}
void stateDoc(JsonDocument& j,const Snapshot& s){
  j["rhEntity"]=s.rhEntity;j["rhAge"]=s.rhAge;
  if(history&&xSemaphoreTake(historyMutex,pdMS_TO_TICKS(5))==pdTRUE){j["histUsed"]=histSize;xSemaphoreGive(historyMutex);}
  const Settings& c=s.cfg;j["mode"]=modeName(s.mode);j["regulation"]=regName(s.reg);j["temperature"]=s.temp;j["humidity"]=s.hum;j["outdoor"]=s.out;j["outOk"]=s.outOk;if(s.outOk){j["outAge"]=s.outAge;j["outRxAge"]=s.outRxAge;}else{j["outAge"]=nullptr;j["outRxAge"]=nullptr;}j["setpoint"]=s.target;j["warmup"]=s.warmup;j["workingTarget"]=s.workingTarget;j["hysteresis"]=c.hysteresis;j["activeHysteresis"]=s.hyst;j["tempCorrection"]=c.tempCorrection;j["humidityCorrection"]=c.humidityCorrection;j["outCorrection"]=c.outCorrection;j["external"]=c.external;j["smartStart"]=c.smartStart;j["smartStop"]=c.smartStop;j["ventEnable"]=c.ventEnable;j["ntp"]=c.ntp;j["timeout"]=c.timeout;j["maxAge"]=c.maxAge;j["minOff"]=c.minOff;j["aiMinOn"]=c.aiMinOn;j["aiMinOff"]=c.aiMinOff;j["ventDrop"]=c.ventDrop;j["ventWindow"]=c.ventWindow;j["ventDuration"]=c.ventDuration;j["ventRecover"]=c.ventRecover;j["brightness"]=c.brightness;j["standbyBrightness"]=c.standbyBrightness;j["standbyMinutes"]=c.standbyMinutes;j["telemetry"]=c.telemetry;j["manualTimeOverride"]=c.manualTimeOverride;j["outTopic"]=c.outdoorTopic;j["haEntity"]=c.haEntity;j["schedule"]=c.schedule;
  j["relay"]=s.relay;j["physical"]=s.physical;j["encoderOffPending"]=s.encoderOffPending;j["encoderOffRemaining"]=s.encoderOffRemaining;j["blockSec"]=s.blockSec;j["cycles"]=s.cycles;j["heatingSec"]=s.heatingSec;j["relaySince"]=s.relaySince;j["ventActive"]=s.reg==Reg::Vent;j["ventSec"]=s.ventSec;j["ventCount"]=s.ventCount;j["anomaly"]=s.anomaly;j["learning"]=s.learning;j["trend"]=s.trend;j["trend5"]=s.trend5;j["trend30"]=s.trend30;j["outHumidity"]=s.outHum;j["outAbsHumidity"]=rules::absoluteHumidity(s.out,s.outHum);j["absHumidity"]=rules::absoluteHumidity(s.temp,s.hum);j["ventSuspect"]=s.ventSuspect;j["ventExtension"]=s.ventExtension;j["heatDisturbance"]=s.heatDisturbance;j["reason"]=s.reason;
  auto neural=nnRead();
  bool fresh=neural.seq&&millis()-neural.stamp<=90000&&s.mode!=Mode::Off;
  j["forecast15"]=fresh?neural.t15:NAN;j["forecast30"]=fresh?neural.t30:NAN;
  j["mae30"]=neural.scores.n?neural.scores.mae30:NAN;
  j["aiProblem"]=s.aiProblem||neural.noHeat;j["logReady"]=decisionFsReady;j["logBytes"]=decisionLogBytes;j["logEvents"]=decisionLogEvents;
  DecisionEvent latest{};uint16_t logged=0;portENTER_CRITICAL(&decisionMux);logged=decisionCount;if(logged)latest=decisionLog[(decisionHead+DECISION_LOG_LEN-1)%DECISION_LOG_LEN];portEXIT_CRITICAL(&decisionMux);
  j["decisionCount"]=decisionFsReady?decisionLogEvents:logged;j["lastDecisionAction"]=logged?latest.action:"Brak decyzji";j["lastDecisionReason"]=logged?latest.reason:"Brak decyzji";
  j["sensorOk"]=s.sensor;j["sensorErrors"]=s.sensorErrors;j["rtcOk"]=s.rtc;j["timeOk"]=s.timeOk;j["clock"]=s.dateTime;j["clockTime"]=s.clock;j["dateTime"]=s.dateTime;j["ip"]=ni.ip;j["wifi"]=ni.wifi;j["ap"]=ni.ap;j["mqtt"]=ni.mqtt;j["wifiRssi"]=ni.rssi;j["wifiDrops"]=ni.wifiDrops;j["mqttDrops"]=ni.mqttDrops;j["haOnline"]=ni.haOnline;j["heap"]=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);j["psram"]=ESP.getFreePsram();j["uptime"]=esp_timer_get_time()/1000000ULL;j["resetReason"]=(int)esp_reset_reason();j["resetReasonText"]=resetReasonName(esp_reset_reason());j["resetCount"]=bootCount;j["watchdog"]=watchdogConfigured.load();j["creatorEmail"]="subribe@gmail.com";j["firmware"]=CELSYNIQ_VERSION;j["bench"]=bool(CELSYNIQ_BENCH_ONLY);j["backupFormat"]=11;uint32_t backupEpoch=lastBackupEpoch.load();if(backupEpoch){time_t bt=(time_t)backupEpoch;struct tm btm{};localtime_r(&bt,&btm);char bb[24];snprintf(bb,sizeof(bb),"%04d-%02d-%02d %02d:%02d",btm.tm_year+1900,btm.tm_mon+1,btm.tm_mday,btm.tm_hour,btm.tm_min);j["backupCreated"]=bb;}else j["backupCreated"]="Brak kopii";j["lastCommand"]=s.commandMsg;j["commandOk"]=s.commandOk;j["commandSeq"]=s.commandSeq;j["base"]=base();j["ssid"]=ni.ssid;j["deviceName"]=nc.name;j["wifiSsid"]=nc.ssid;j["mqttHost"]=nc.host;j["mqttPort"]=nc.port;j["mqttUser"]=nc.user;j["mqttPrefix"]=nc.prefix;j["mqttDiscovery"]=nc.discovery;j["webAuth"]=nc.webAuth;j["historyCapacity"]=historyCapacity;
}
// Network task owns samples. No memory allocations or task walks on the control core.
struct Health {
 float cpu[2]={NAN,NAN};
 uint32_t idle[2]={},stamp=0,heapStamp=0,base=0;
 int declines=0;
 void sample(uint32_t now){
  if(now-stamp<10000)return;
#if configGENERATE_RUN_TIME_STATS && configUSE_TRACE_FACILITY
  for(int i=0;i<2;i++){
   TaskStatus_t t{};
   vTaskGetInfo(xTaskGetIdleTaskHandleForCore(i),&t,pdFALSE,eInvalid);
   uint32_t ticks=t.ulRunTimeCounter;
   if(stamp)cpu[i]=std::clamp(100.f-(ticks-idle[i])*.1f/(now-stamp),0.f,100.f);
   idle[i]=ticks;
  }
#endif
  stamp=now;
  if(now-heapStamp>=600000){
   uint32_t free=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
   declines=base>free+1024?std::min(6,declines+1):std::max(0,declines-1);
   heapStamp=now;base=free;
  }
 }
} health;
String stateJson(const Snapshot& s){JsonDocument j;stateDoc(j,s);
  auto v=nnRead();bool fresh=v.online&&v.seq&&millis()-v.stamp<=90000&&s.mode!=Mode::Off;auto n=j["nn"].to<JsonObject>();
  n["noHeat"]=v.noHeat;n["waiting"]=v.waiting;n["online"]=v.online;n["seq"]=v.seq;n["age"]=v.seq&&s.mode!=Mode::Off?(int)((millis()-v.stamp)/1000):-1;
  n["p15"]=s.mode==Mode::Off?NAN:v.t15;n["p30"]=s.mode==Mode::Off?NAN:v.t30;n["examples"]=v.trained;n["samples"]=v.size;n["cap"]=v.capacity;
  n["us"]=v.us;n["stack"]=v.stack;n["saved"]=v.reset==s.cfg.resetId?v.serial:0;n["fs"]=v.fs;n["error"]=v.writeError;
  n["recovered"]=v.recovered;n["resumed"]=v.fromDisk;
  n["cpu0"]=health.cpu[0];n["cpu1"]=health.cpu[1];n["leak"]=health.declines>=4;n["planUs"]=v.planUs;
  n["pattern"]=v.pattern;n["runs"]=v.runs;n["lags"]=v.delays;n["lag"]=v.lag;n["rate"]=v.rise;n["tail"]=v.tail;n["after"]=v.after;
  n["windows"]=v.windows;n["extra"]=v.extra;n["paths"]=v.paths;n["change"]=v.change;n["heat"]=v.heat;
  n["alarm"]=v.alarm;n["lr"]=v.lr;n["reduced"]=v.reduced;n["writes"]=v.writes;
  n["promotions"]=v.up;n["rollbacks"]=v.back;n["rejected"]=v.rejected;n["bytes"]=sizeof(neuron::Example);
  n["mae"]=v.total?v.comfort:NAN;n["inside"]=v.total?100.f*v.hits/v.total:NAN;n["goals"]=v.goals;n["punctual"]=v.goals?100.f*v.met/v.goals:NAN;
  n["minHeap"]=heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  n["minPS"]=heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  n["block"]=heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  for(int i=0;i<6;i++){n["future"][i]=fresh?v.horizon[i]:NAN;n["trust"][i]=v.trust[i];n["err"][i]=v.scores.count[i]?v.scores.err[i]:NAN;}
  n["n"]=v.scores.n;n["shift"]=s.nnCorrection;
  if(v.scores.n){n["m15"]=v.scores.mae15;n["m30"]=v.scores.mae30;n["flat"]=v.scores.flat30;}
  String out;serializeJson(j,out);return out;}
bool parseDecisionLine(const String& line,DecisionEvent& event){
  long long epoch=0;unsigned uptime=0;char action[32]={},reason[128]={};
  if(sscanf(line.c_str(),"%lld;%u;%31[^;];%127[^\r\n]",&epoch,&uptime,action,reason)<3)return false;
  event.epoch=epoch;event.uptime=uptime;snprintf(event.action,sizeof(event.action),"%s",action);snprintf(event.reason,sizeof(event.reason),"%s",reason);return true;
}
void pruneDecisionLog(){
  if(!decisionFsReady)return;
  File src=LittleFS.open("/decisions.log",FILE_READ);if(!src){decisionLogBytes=0;decisionLogEvents=0;return;}
  const size_t size=src.size();
  if(size>DECISION_LOG_MAX_BYTES){
    // Zostaw 75% najnowszych wpisów. Zmiana nazwy dopiero po udanym zapisie.
    if(src.seek(size-3*DECISION_LOG_MAX_BYTES/4,SeekSet)){
      while(src.available()&&src.read()!='\n'){}
      size_t remaining=size-src.position();File tmp=LittleFS.open("/decisions.tmp",FILE_WRITE);
      if(tmp){uint8_t buf[512];while(remaining){
        size_t n=src.read(buf,std::min(remaining,sizeof(buf)));if(!n||tmp.write(buf,n)!=n)break;
        remaining-=n;feed();
      }
      tmp.flush();tmp.close();src.close();
      if(!remaining)LittleFS.rename("/decisions.tmp","/decisions.log");}
    }
  }
  src.close();
  File finalFile=LittleFS.open("/decisions.log",FILE_READ);decisionLogBytes=finalFile?finalFile.size():0;decisionLogEvents=0;if(finalFile){while(finalFile.available()){String line=finalFile.readStringUntil('\n');DecisionEvent e{};if(parseDecisionLine(line,e))decisionLogEvents++;}finalFile.close();}lastDecisionPrune=millis();
}
void flushDecisionQueue(){
  if(!decisionQueue)return;DecisionEvent e{};bool wrote=false;uint32_t wroteCount=0;
  while(xQueueReceive(decisionQueue,&e,0)==pdTRUE){
    if(decisionFsReady){char line[220];for(char& c:e.action)if(c==';'||c=='\n'||c=='\r')c=' ';for(char& c:e.reason)if(c==';'||c=='\n'||c=='\r')c=' ';
      int n=snprintf(line,sizeof(line),"%lld;%lu;%s;%s\n",(long long)e.epoch,(unsigned long)e.uptime,e.action,e.reason);
      if(n>0){File f=LittleFS.open("/decisions.log",FILE_APPEND);if(f){f.write((const uint8_t*)line,std::min((size_t)n,sizeof(line)-1));f.close();wrote=true;wroteCount++;}}
    }
  }
  if(decisionFsReady&&(wrote||millis()-lastDecisionPrune>6UL*60UL*MINUTE)){
    File f=LittleFS.open("/decisions.log",FILE_READ);size_t size=f?f.size():0;if(f)f.close();if(wrote&&size<=DECISION_LOG_MAX_BYTES){decisionLogBytes=size;decisionLogEvents+=wroteCount;}else pruneDecisionLog();
  }
}
String decisionsJson(){
  constexpr uint16_t LIMIT=250;DecisionEvent* copy=(DecisionEvent*)heap_caps_malloc(sizeof(DecisionEvent)*LIMIT,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!copy)copy=(DecisionEvent*)malloc(sizeof(DecisionEvent)*LIMIT);if(!copy)return "{\"events\":[]}";
  uint16_t count=0;
  if(decisionFsReady){File f=LittleFS.open("/decisions.log",FILE_READ);if(f){while(f.available()){String line=f.readStringUntil('\n');DecisionEvent e{};if(parseDecisionLine(line,e)){copy[count%LIMIT]=e;if(count<LIMIT)count++;else count=(uint16_t)(count+1);}feed();}f.close();}}
  if(!decisionFsReady){uint16_t n=0,head=0;portENTER_CRITICAL(&decisionMux);n=decisionCount;head=decisionHead;for(uint16_t i=0;i<n;i++)copy[i]=decisionLog[(head+DECISION_LOG_LEN-n+i)%DECISION_LOG_LEN];portEXIT_CRITICAL(&decisionMux);count=std::min<uint16_t>(n,LIMIT);}
  JsonDocument j;JsonArray a=j["events"].to<JsonArray>();uint16_t start=count>LIMIT?count%LIMIT:0;uint16_t n=count>LIMIT?LIMIT:count;
  for(uint16_t i=0;i<n;i++){DecisionEvent& e=copy[(start+n-1-i)%LIMIT];JsonObject o=a.add<JsonObject>();o["epoch"]=e.epoch;o["uptime"]=e.uptime;o["action"]=e.action;o["reason"]=e.reason;}
  free(copy);String out;serializeJson(j,out);return out;
}
bool publish(const String& t,const String& v,bool retain=true){return mqtt.connected()&&mqtt.publish(t.c_str(),v.c_str(),retain);}
void commonDiscovery(JsonDocument& j,const String& key,const char* name){
  j["name"]=name;j["unique_id"]=uid()+"_"+key;j["availability_topic"]=base()+"/availability";j["payload_available"]="online";j["payload_not_available"]="offline";
  JsonObject d=j["device"].to<JsonObject>();d["identifiers"].to<JsonArray>().add(uid());d["name"]=nc.name;d["manufacturer"]="CELSYNIQ";d["model"]="ESP32-S3 N16R8";d["sw_version"]=CELSYNIQ_VERSION;d["serial_number"]=suffix;
}
void discoverySend(const char* type,const String& key,JsonDocument& j){String p;serializeJson(j,p);publish(String("homeassistant/")+type+"/"+uid()+"_"+key+"/config",p);feed();}
void discoveryDef(const Def& d,bool diagnostic){
  JsonDocument j;String key=d.key;commonDiscovery(j,key,d.name);String type=d.kind;
  if(type!="button"){j["state_topic"]=base()+"/state";j["value_template"]=(type=="switch"||type=="binary_sensor")?String("{{ 'ON' if value_json.")+key+" else 'OFF' }}":String("{{ value_json.")+key+" }}";}
  if(type=="number"||type=="switch"||type=="text"||type=="button"){j["command_topic"]=base()+"/"+key+"/set";j["retain"]=false;if(type!="button")j["optimistic"]=false;if(key!="setpoint")j["entity_category"]="config";}
  if(type=="number"){j["min"]=d.min;j["max"]=d.max;j["step"]=d.step;j["mode"]="box";}
  if(type=="text"){j["min"]=0;j["max"]=(int)d.max;j["mode"]="text";}
  if(type=="button")j["payload_press"]="ON";
  if(type=="switch"||type=="binary_sensor"){j["payload_on"]="ON";j["payload_off"]="OFF";}
  if(d.unit[0])j["unit_of_measurement"]=d.unit;
  if(diagnostic)j["entity_category"]="diagnostic";
  if(key=="temperature"||key=="outdoor") {j["device_class"]="temperature";j["state_class"]="measurement";}else if(key=="humidity"){j["device_class"]="humidity";j["state_class"]="measurement";}else if(key=="wifiRssi"){j["device_class"]="signal_strength";j["state_class"]="measurement";}
  discoverySend(d.kind,key,j);
}
void discoveryAll(){if(!mqtt.connected())return;
  // Usuń retained discovery starego przycisku resetAI z Alpha 1.
  publish(String("homeassistant/button/")+uid()+"_resetAI/config",String(""),true);
  publish(String("homeassistant/number/")+uid()+"_tempCorrection/config",String(""),true);publish(String("homeassistant/number/")+uid()+"_outCorrection/config",String(""),true);
  if(!nc.discovery){
    publish(String("homeassistant/select/")+uid()+"_mode/config",String(""),true);publish(String("homeassistant/climate/")+uid()+"_climate/config",String(""),true);
    for(const Def& d:controls)publish(String("homeassistant/")+d.kind+"/"+uid()+"_"+d.key+"/config",String(""),true);
    for(const Def& d:sensors)publish(String("homeassistant/")+d.kind+"/"+uid()+"_"+d.key+"/config",String(""),true);
    return;
  }
  JsonDocument j;commonDiscovery(j,"mode","Tryb pracy");j["state_topic"]=base()+"/state";j["value_template"]="{{ value_json.mode }}";j["command_topic"]=base()+"/mode/set";j["retain"]=false;auto options=j["options"].to<JsonArray>();options.add("Inteligentny");options.add("Harmonogram");options.add("Manualny");options.add("OFF");discoverySend("select","mode",j);
  j.clear();commonDiscovery(j,"climate","Termostat");j["current_temperature_topic"]=base()+"/temperature/state";j["current_humidity_topic"]=base()+"/humidity/state";j["temperature_state_topic"]=base()+"/setpoint/state";j["temperature_command_topic"]=base()+"/setpoint/set";j["mode_state_topic"]=base()+"/mode/state";j["mode_command_topic"]=base()+"/mode/set";j["action_topic"]=base()+"/action/state";j["temperature_unit"]="C";j["min_temp"]=5;j["max_temp"]=35;j["temp_step"]=0.5;j["retain"]=false;auto modes=j["modes"].to<JsonArray>();modes.add("auto");modes.add("heat");modes.add("off");discoverySend("climate","climate",j);
  for(const Def& d:controls)discoveryDef(d,false);for(const Def& d:sensors)discoveryDef(d,String(d.key)!="temperature"&&String(d.key)!="humidity"&&String(d.key)!="outdoor"&&String(d.key)!="relay");
}
bool enqueue(const String& k,const String& v){if(k.length()>=sizeof(Command::key)||v.length()>=sizeof(Command::value))return false;Command c{};copyText(c.key,sizeof(c.key),k);copyText(c.value,sizeof(c.value),v);return xQueueSend(commands,&c,0)==pdTRUE;}
void mqttCallback(char* topic,uint8_t* payload,unsigned int length){if(restoringBackup.load())return;String t(topic);if(length>=SCHED_LEN+256)return;
  String payloadText;payloadText.reserve(length+1);for(unsigned int i=0;i<length;i++)payloadText+=(char)payload[i];payloadText.trim();
  if(t=="homeassistant/status"){if(payloadText.equalsIgnoreCase("online"))discoveryPending=true;else{haOnline=false;lastHaHeartbeat=0;}return;}
  if(t==haHeartbeatTopic){haOnline=payloadText.equalsIgnoreCase("online");if(haOnline)lastHaHeartbeat=millis();return;}
  if(t==subscribedOutdoor){Outdoor o;o.received=millis();JsonDocument j;if(!deserializeJson(j,payload,length)){o.valid=(j["valid"]|false)&&j["temperature"].is<float>()&&j["measured_at"].is<int64_t>();if(o.valid){o.temp=j["temperature"].as<float>();o.measured=j["measured_at"].as<int64_t>();if(j["humidity"].is<float>()&&j["humidity_measured_at"].is<int64_t>()){o.rh=j["humidity"].as<float>();o.rhMeasured=j["humidity_measured_at"].as<int64_t>();}}}xQueueOverwrite(outdoorQueue,&o);return;}
  String prefix=base()+"/";if(!t.startsWith(prefix)||!t.endsWith("/set"))return;String key=t.substring(prefix.length(),t.length()-4);String v;v.reserve(length+1);for(unsigned i=0;i<length;i++)v+=(char)payload[i];for(unsigned i=0;i<length;i++)if(payload[i]==0)return;
  if(key=="restart"&&v=="ON"){if(getSnapshot().mode==Mode::Off)restartAt=millis()+2000;return;}
  if(key=="deviceName"){if(v.length()&&v.length()<=48){nc.name=v;if(nc.name.endsWith(" (test 2.0)"))nc.name.remove(nc.name.length()-11);saveNet();discoveryPending=true;mqttConfigChanged=true;}return;}
  if(key=="wifiSsid"){if(v.length()<=32){nc.ssid=v;saveNet();networkChanged=true;}return;}
  if(key=="mqttHost"){if(v.length()<=120){nc.host=v;saveNet();mqttConfigChanged=true;}return;}
  if(key=="mqttPort"){float n=0;if(strictFloat(v,n)&&n>=1&&n<=65535){nc.port=(uint16_t)n;saveNet();mqttConfigChanged=true;}return;}
  if(key=="mqttUser"){if(v.length()<=80){nc.user=v;saveNet();mqttConfigChanged=true;}return;}
  if(key=="mqttPrefix"){if(validTopic(v)&&v.length()<=100){nc.prefix=v;saveNet();mqttConfigChanged=true;discoveryPending=true;}return;}
  if(key=="mqttDiscovery"){bool b=false;if(parseBool(v,b)){nc.discovery=b;saveNet();mqttConfigChanged=true;discoveryPending=true;}return;}
  if(key=="tempCorrection"||key=="outCorrection"||key=="resetSynapse")return; // Changing calibration can erase AI, service-only.
  enqueue(key,v);
}
void mqttTick(uint32_t now,const Snapshot& s){
  if(WiFi.status()!=WL_CONNECTED||!nc.host.length()){if(mqtt.connected())disconnectMqtt();return;}
  if(!mqtt.connected()){
    if(now-lastMqttTry<5000)return;lastMqttTry=now;mqtt.setServer(nc.host.c_str(),nc.port);String lwt=base()+"/availability";bool ok=nc.user.length()?mqtt.connect(uid().c_str(),nc.user.c_str(),nc.mqttPass.c_str(),lwt.c_str(),1,true,"offline"):mqtt.connect(uid().c_str(),lwt.c_str(),1,true,"offline");if(!ok){haOnline=false;return;}
    mqtt.subscribe((base()+"/+/set").c_str(),1);mqtt.subscribe("homeassistant/status",1);haHeartbeatTopic=base()+"/ha/heartbeat";mqtt.subscribe(haHeartbeatTopic.c_str(),1);subscribedOutdoor=s.cfg.outdoorTopic;mqtt.subscribe(subscribedOutdoor.c_str(),1);publish(lwt,"online");discoveryPending=true;lastPublish=0;
  }
  if(subscribedOutdoor!=s.cfg.outdoorTopic){mqtt.unsubscribe(subscribedOutdoor.c_str());subscribedOutdoor=s.cfg.outdoorTopic;mqtt.subscribe(subscribedOutdoor.c_str(),1);Outdoor o;xQueueOverwrite(outdoorQueue,&o);}
  mqtt.loop();if(discoveryPending){discoveryPending=false;discoveryAll();lastPublish=0;}
  static bool prevRelay=false,prevOffPending=false;static Mode prevMode=Mode::Off;static uint32_t prevCmd=0;static Reg prevReg=Reg::Off;static uint8_t prevOffBucket=255;
  uint32_t period=s.cfg.telemetry==0?30000:s.cfg.telemetry==1?15000:10000;
  uint8_t offBucket=s.encoderOffPending?(uint8_t)((s.encoderOffRemaining+4)/5):0;
  if(!lastPublish||now-lastPublish>=period||s.relay!=prevRelay||s.mode!=prevMode||s.commandSeq!=prevCmd||s.reg!=prevReg||s.encoderOffPending!=prevOffPending||offBucket!=prevOffBucket){
    lastPublish=now;prevRelay=s.relay;prevMode=s.mode;prevCmd=s.commandSeq;prevReg=s.reg;prevOffPending=s.encoderOffPending;prevOffBucket=offBucket;
    publish(base()+"/state",stateJson(s));publish(base()+"/temperature/state",std::isfinite(s.temp)?String(s.temp,2):String("None"));publish(base()+"/humidity/state",std::isfinite(s.hum)?String(s.hum,2):String("None"));publish(base()+"/setpoint/state",String(s.target,2));publish(base()+"/mode/state",s.mode==Mode::Off?"off":s.mode==Mode::Manual?"heat":"auto");publish(base()+"/action/state",s.mode==Mode::Off?"off":s.relay?"heating":"idle");
  }
}
bool serviceAuthenticated(){if(http.authenticate("admin",nc.admin.c_str()))return true;http.requestAuthentication(BASIC_AUTH,"CELSYNIQ","Wpisz kod serwisowy z LCD.");return false;}
bool authenticated(){return !nc.webAuth||serviceAuthenticated();}
bool validPost(){if(!authenticated())return false;if(restoringBackup.load()){http.send(409,"text/plain","Przywracanie kopii w toku");return false;}if(http.header("X-Celsyniq-CSRF")!=csrfToken){http.send(403,"text/plain; charset=utf-8","Brak tokenu sesji. Odśwież stronę.");return false;}return true;}
bool serviceCode(const String& code){uint32_t now=millis();if(deleteLockUntil&&(int32_t)(deleteLockUntil-now)>0){http.send(429,"text/plain; charset=utf-8","Blokada prób kodu serwisowego");return false;}if(code!=nc.admin){if(++deleteAttempts>=5){deleteAttempts=0;deleteLockUntil=now+300000UL;}http.send(403,"text/plain; charset=utf-8","Nieprawidłowy kod serwisowy");return false;}deleteAttempts=0;deleteLockUntil=0;return true;}
bool settingsBackupValid(const PersistSettings& settings,const char* prefix){
  const Settings& c=settings.cfg;
  if(c.version!=3||settings.crc!=crc32(&c,sizeof(c)))return false;
  if(!memchr(c.outdoorTopic,0,sizeof(c.outdoorTopic))||!memchr(c.haEntity,0,sizeof(c.haEntity))||!memchr(c.tz,0,sizeof(c.tz))||!memchr(c.schedule,0,sizeof(c.schedule)))return false;
  if((int)c.mode>3||(int)c.previous>3||(int)c.manualBase>3||!finiteRange(c.manual,5,35)||!finiteRange(c.hysteresis,.1,5)||c.brightness>100||c.standbyBrightness>50||c.standbyMinutes<1||c.standbyMinutes>60||c.telemetry>2)return false;
  if(!validTopic(String(c.outdoorTopic))||!validEntity(String(c.haEntity))||!validTopic(String(prefix)))return false;
  if(c.timeout<60||c.timeout>3600||c.maxAge<1||c.maxAge>1440||c.minOff<1||c.minOff>120||c.aiMinOn<5||c.aiMinOn>120||c.aiMinOff<5||c.aiMinOff>180||c.horizon<30||c.horizon>360||c.ventWindow<2||c.ventWindow>60||c.ventDuration<5||c.ventDuration>60||c.ventRecover<5||c.ventRecover>120||!finiteRange(c.ventDrop,.5,5)||!finiteRange(c.tolerance,.2,1))return false;Schedule check;return check.parse(c.schedule)&&check.complete();
}
bool commonBackupFieldsValid(const char* name,const char* ssid,const char* pass,const char* host,const char* user,const char* mqttPass,const char* prefix,const char* admin,uint16_t port,uint8_t discovery){
  if(!memchr(name,0,49)||!memchr(ssid,0,33)||!memchr(pass,0,64)||!memchr(host,0,121)||!memchr(user,0,81)||!memchr(mqttPass,0,121)||!memchr(prefix,0,101)||!memchr(admin,0,20))return false;
  return name[0]&&strlen(name)<=48&&strlen(ssid)<=32&&strlen(pass)<=63&&strlen(host)<=120&&strlen(user)<=80&&strlen(mqttPass)<=120&&strlen(prefix)<=100&&strlen(admin)>=8&&strlen(admin)<=19&&port>0&&discovery<=1;
}
bool backupValid(const BackupBundle& b){
  if(b.magic!=BACKUP_MAGIC||b.format!=11||b.crc!=crc32(&b,offsetof(BackupBundle,crc)))return false;
  if(!settingsBackupValid(b.settings,b.prefix)||!commonBackupFieldsValid(b.name,b.ssid,b.pass,b.host,b.user,b.mqttPass,b.prefix,b.admin,b.port,b.discovery))return false;
  if(!memchr(b.rhEntity,0,sizeof(b.rhEntity))||(b.rhEntity[0]&&!validEntity(String(b.rhEntity))))return false;
  return true;
}
bool buildBackupBundle(BackupBundle& b){
  b=BackupBundle{};Snapshot snap=getSnapshot();b.magic=BACKUP_MAGIC;b.format=11;b.createdEpoch=(uint32_t)std::max<int64_t>(0,snap.epochTime);copyText(b.rhEntity,sizeof(b.rhEntity),snap.rhEntity);snprintf(b.firmware,sizeof(b.firmware),"%s",CELSYNIQ_VERSION);
  b.settings.cfg=snap.cfg;b.settings.cfg.version=3;b.settings.crc=crc32(&b.settings.cfg,sizeof(b.settings.cfg));
  copyText(b.name,sizeof(b.name),nc.name);copyText(b.ssid,sizeof(b.ssid),nc.ssid);copyText(b.pass,sizeof(b.pass),nc.pass);copyText(b.host,sizeof(b.host),nc.host);copyText(b.user,sizeof(b.user),nc.user);copyText(b.mqttPass,sizeof(b.mqttPass),nc.mqttPass);copyText(b.prefix,sizeof(b.prefix),nc.prefix);copyText(b.admin,sizeof(b.admin),nc.admin);b.port=nc.port;b.discovery=nc.discovery?1:0;
  b.crc=crc32(&b,offsetof(BackupBundle,crc));return backupValid(b);
}
bool restoreBackup(const BackupBundle& b){
  if(!backupValid(b))return false;
  Preferences a;if(!a.begin("celsyniq2",false))return false;
  PersistSettings restored=b.settings;restored.cfg.mode=Mode::Off;restored.cfg.resetId=getSnapshot().cfg.resetId+1;
  restored.crc=crc32(&restored.cfg,sizeof(restored.cfg));
  size_t w=a.putBytes("settings",&restored,sizeof(restored));a.putString("rhEntity",b.rhEntity);a.end();if(w!=sizeof(restored))return false;
  lastBackupEpoch.store(b.createdEpoch);Preferences bp;if(bp.begin("celsyniqBkp",false)){bp.putUInt("last",b.createdEpoch);bp.end();}
  Preferences n;if(!n.begin("celsyniqNet2",false))return false;
  auto store=[&](const char* k,const char* val){n.putString(k,val);return n.getString(k,"missing")==val;};
  bool ok=store("name",b.name)&&store("ssid",b.ssid)&&store("pass",b.pass)&&store("host",b.host)&&store("user",b.user)&&store("mqttPass",b.mqttPass)&&store("prefix",b.prefix)&&store("admin",b.admin)&&n.putUShort("port",b.port)&&n.putBool("discovery",b.discovery!=0)&&n.putBool("init",true);n.putBool("webAuth",true);n.end();return ok;
}
void sendBackup(){
  if(!serviceAuthenticated())return;BackupBundle b{};if(!buildBackupBundle(b)){http.send(500,"text/plain; charset=utf-8","Nie udało się przygotować kopii. Sprawdź zapis modelu AI.");return;}
  lastBackupEpoch.store(b.createdEpoch);Preferences bp;if(bp.begin("celsyniqBkp",false)){bp.putUInt("last",b.createdEpoch);bp.end();}http.sendHeader("Content-Disposition","attachment; filename=celsyniq-config-11.bin");http.setContentLength(sizeof(b));http.send(200,"application/octet-stream","");http.sendContent((const char*)&b,sizeof(b));
}
void sendJson(int status,const String& body){http.sendHeader("Cache-Control","no-store");http.send(status,"application/json; charset=utf-8",body);}
void networkJson(){JsonDocument j;j["name"]=nc.name;j["ssid"]=nc.ssid;j["host"]=nc.host;j["port"]=nc.port;j["user"]=nc.user;j["prefix"]=nc.prefix;j["discovery"]=nc.discovery;j["webAuth"]=nc.webAuth;String out;serializeJson(j,out);sendJson(200,out);}
String csvQuote(const char* raw){String v(raw);v.replace("\"","\"\"");v.replace("\r"," ");v.replace("\n"," ");return String("\"")+v+"\"";}
void exportHistory(){if(!authenticated())return;http.sendHeader("Content-Disposition","attachment; filename=celsyniq-synapse-2.0.csv");http.setContentLength(CONTENT_LENGTH_UNKNOWN);http.send(200,"text/csv; charset=utf-8","");http.sendContent("epoch;temperatura;wilgotność;zewnętrzna;zadana;przekaźnik;regulacja;seq;uptime_s;tryb;wilgotnosc_zewn_pct;wilgotnosc_abs_wewn_gm3;wilgotnosc_abs_zewn_gm3;trend5_C_h;trend15_C_h;trend30_C_h;histereza;stan_fizyczny;czas_stanu_s;cykle_dzis;grzanie_dzis_s;blokada_s;wietrzenie_s;wietrzenia;podejrzenie_wietrzenia;przedluzenie_s;zaklocenie_cieplne;anomalia;off_pending;off_remaining_s;poprzednie_grzanie_min;postoj_min;pogoda_ok;pogoda_wiek_s;pogoda_rx_wiek_s;wifi;mqtt;ha;rssi_dbm;wifi_drops;mqtt_drops;sht41;sht_errors;rtc;czas_ok;watchdog;ram_B;psram_B;reset_code;nn_zapis_nr;ai_wiek_s;ai_ms;uczenie;problem_ai;powod;nn_seq;nn_15_C;nn_30_C;nn_oceny;nn_mae30_C\n");
  int start=0,count=0;uint32_t first=0,last=0;if(history&&xSemaphoreTake(historyMutex,pdMS_TO_TICKS(50))==pdTRUE){count=histSize;start=(histHead-histSize+historyCapacity)%historyCapacity;if(count){first=history[start].seq;last=history[(histHead+historyCapacity-1)%historyCapacity].seq;}xSemaphoreGive(historyMutex);}
  for(int i=0;i<count;i++){History h{};if(xSemaphoreTake(historyMutex,pdMS_TO_TICKS(50))!=pdTRUE)continue;h=history[(start+i)%historyCapacity];xSemaphoreGive(historyMutex);if(h.seq<first||h.seq>last)continue;char epoch[32];snprintf(epoch,sizeof(epoch),"%lld",(long long)h.epoch);String row;row.reserve(1500);auto append=[&](const String& v){if(row.length())row+=';';row+=v;};
  append(String(epoch));
  append(fmt(h.t,5));
  append(fmt(h.h,5));
  append(fmt(h.out,5));
  append(fmt(h.target,5));
  append(String(h.relay));
  append(String(regName((Reg)h.reg)));
  append(String(h.seq));
  append(String(h.uptime));
  append(String(modeName((Mode)h.mode)));
  append(fmt(h.rhOut,5));
  append(fmt(rules::absoluteHumidity(h.t,h.h),3));
  append(fmt(rules::absoluteHumidity(h.out,h.rhOut),3));
  append(fmt(h.trend5,5));
  append(fmt(h.trend15,5));
  append(fmt(h.trend30,5));
  append(fmt(h.hyst,5));
  append(String(h.physical));
  append(String(h.relaySince));
  append(String(h.cycles));
  append(String(h.heatingSec));
  append(String(h.blockSec));
  append(String(h.ventSec));
  append(String(h.ventCount));
  append(String(h.ventSuspect));
  append(String(h.ventExtension));
  append(String(h.heatDisturbance));
  append(String(h.anomaly));
  append(String(h.offPending));
  append(String(h.offRemaining));
  append(String(h.previousRun));
  append(String(h.offAge));
  append(String(h.outOk));
  append(h.outOk?String(h.outAge):String("—"));
  append(h.outOk?String(h.outRxAge):String("—"));
  append(String(h.wifi));
  append(String(h.mqtt));
  append(String(h.ha));
  append(String(h.rssi));
  append(String(h.wifiDrops));
  append(String(h.mqttDrops));
  append(String(h.sensor));
  append(String(h.sensorErrors));
  append(String(h.rtc));
  append(String(h.timeOk));
  append(String(h.watchdog));
  append(String(h.heap));
  append(String(h.psram));
  append(String(h.resetReason));
  append(String(h.modelSaved));
  append(String(h.aiAge));
  append(String(h.aiMs));
  append(String(h.learning));
  append(String(h.aiProblem));
  append(csvQuote(h.reason));
  append(String(h.nnSeq));append(fmt(h.nn15,5));append(fmt(h.nn30,5));append(String(h.nnCount));append(fmt(h.nnMAE,5));
  row+='\n';http.sendContent(row);feed();if(!http.client().connected())break;vTaskDelay(1);}http.sendContent("");}
void setupHttp(){
  const char* headers[]={"X-Celsyniq-CSRF","X-Celsyniq-Service"};http.collectHeaders(headers,2);
  http.on("/",HTTP_GET,[]{if(authenticated()){http.sendHeader("Cache-Control","no-store");http.send_P(200,"text/html; charset=utf-8",WEB_PAGE);}});
  http.on("/api/session",HTTP_GET,[]{if(authenticated())sendJson(200,String("{\"token\":\"")+csrfToken+"\"}");});
  http.on("/api/state",HTTP_GET,[]{if(authenticated())sendJson(200,stateJson(getSnapshot()));});
  http.on("/api/decisions",HTTP_GET,[]{if(authenticated())sendJson(200,decisionsJson());});
  http.on("/api/backup/export",HTTP_GET,sendBackup);
  http.on("/api/backup/import",HTTP_POST,[]{
    if(!validPost()||!serviceCode(http.header("X-Celsyniq-Service")))return;if(getSnapshot().mode!=Mode::Off){http.send(409,"text/plain; charset=utf-8","Przywracanie jest możliwe wyłącznie w trybie OFF.");importReady=false;return;}
    bool restored=false;restoringBackup.store(true);if(xSemaphoreTake(modelWriteMutex,pdMS_TO_TICKS(2000))!=pdTRUE){restoringBackup.store(false);http.send(503,"text/plain","Zapis AI zajęty");return;}
    if(importReady&&importSize==sizeof(BackupBundle)){BackupBundle b{};memcpy(&b,importBuffer,sizeof(b));restored=restoreBackup(b);}
    xSemaphoreGive(modelWriteMutex);if(!restored){restoringBackup.store(false);http.send(400,"text/plain; charset=utf-8","Plik kopii jest nieprawidłowy lub niekompletny albo nie udało się zapisać danych.");importReady=false;return;}
    importReady=false;sendJson(200,"{\"ok\":true,\"message\":\"Kopia przywrócona. Restart urządzenia.\"}");restartAt=millis()+2500;
  },[]{
    HTTPUpload& u=http.upload();feed();
    if(u.status==UPLOAD_FILE_START){importStarted=false;importReady=false;importSize=0;memset(importBuffer,0,sizeof(importBuffer));if(getSnapshot().mode!=Mode::Off||http.header("X-Celsyniq-Service")!=nc.admin||http.header("X-Celsyniq-CSRF")!=csrfToken||!u.filename.endsWith(".bin"))return;importStarted=true;}
    else if(u.status==UPLOAD_FILE_WRITE&&importStarted){if(importSize+u.currentSize>sizeof(importBuffer)){importStarted=false;return;}memcpy(importBuffer+importSize,u.buf,u.currentSize);importSize+=u.currentSize;}
    else if(u.status==UPLOAD_FILE_END){importReady=importStarted&&importSize==sizeof(BackupBundle);importStarted=false;}
    else if(u.status==UPLOAD_FILE_ABORTED){importStarted=false;importReady=false;}
  });
  http.on("/api/net",HTTP_GET,[]{if(authenticated())networkJson();});
  http.on("/api/set",HTTP_POST,[]{if(!validPost())return;String key=http.arg("key");if((key=="tempCorrection"||key=="outCorrection"||key=="resetSynapse")&&!serviceCode(http.arg("code")))return;if(enqueue(key,http.arg("value")))sendJson(202,"{\"queued\":true}");else sendJson(400,"{\"queued\":false}");});
  http.on("/api/net",HTTP_POST,[]{if(!validPost())return;String ssid=http.arg("ssid"),name=http.arg("name"),host=http.arg("host"),prefix=http.arg("prefix"),user=http.arg("user"),pass=http.arg("pass"),mp=http.arg("mqttPass"),admin=http.arg("admin");float port=0;bool disc=false;
    if((!nc.webAuth||admin.length())&&!serviceCode(http.arg("serviceCode")))return;
    if(!name.length()||name.length()>48||ssid.length()>32||host.length()>120||user.length()>80||!validTopic(prefix)||prefix.length()>100||!strictFloat(http.arg("port"),port)||port<1||port>65535||!parseBool(http.arg("discovery"),disc)||pass.length()>63||mp.length()>120||(admin.length()&&(admin.length()<8||admin.length()>19))){http.send(400,"text/plain; charset=utf-8","Nieprawidłowa konfiguracja");return;}
    if(name.endsWith(" (test 2.0)"))name.remove(name.length()-11);disconnectMqtt();nc.name=name;nc.ssid=ssid;nc.host=host;nc.user=user;nc.prefix=prefix;nc.port=port;nc.discovery=disc;if(pass.length()||http.arg("clearPass")=="1")nc.pass=pass;if(mp.length()||http.arg("clearMqttPass")=="1")nc.mqttPass=mp;if(admin.length())nc.admin=admin;saveNet();sendJson(200,"{\"ok\":true}");networkChanged=true;
  });
  http.on("/api/security",HTTP_POST,[]{if(!validPost()||!serviceCode(http.arg("code")))return;bool enabled;if(!parseBool(http.arg("enabled"),enabled)){http.send(400,"text/plain","Nieprawidłowa opcja");return;}nc.webAuth=enabled;saveNet();csrfToken=randomHex();sendJson(200,"{\"ok\":true}");});
  http.on("/api/mqtt/test",HTTP_POST,[]{if(!validPost())return;if(!nc.webAuth&&!serviceCode(http.arg("code")))return;
    if(WiFi.status()!=WL_CONNECTED){http.send(409,"text/plain; charset=utf-8","Brak połączenia Wi-Fi");return;}
    String host=http.arg("host"),user=http.arg("user"),pass=http.arg("mqttPass");float port=0;
    if(!host.length()||host.length()>120||user.length()>80||pass.length()>120||!strictFloat(http.arg("port"),port)||port<1||port>65535||floorf(port)!=port){http.send(400,"text/plain; charset=utf-8","Nieprawidłowy adres lub port");return;}
    if(!pass.length()&&http.arg("clearMqttPass")!="1")pass=nc.mqttPass;
    WiFiClient probe;probe.setTimeout(1500);if(!probe.connect(host.c_str(),(uint16_t)port,1500)){http.send(502,"text/plain; charset=utf-8","Nieosiągalny adres/port TCP lub błąd DNS");return;}
    PubSubClient test(probe);test.setServer(host.c_str(),(uint16_t)port);test.setSocketTimeout(2);String id=String("celsyniq-test-")+randomHex();bool ok=user.length()?test.connect(id.c_str(),user.c_str(),pass.c_str()):test.connect(id.c_str());int state=test.state();if(ok)test.disconnect();probe.stop();
    if(ok)http.send(200,"text/plain; charset=utf-8","Połączenie TCP i logowanie MQTT poprawne");else if(state==4||state==5)http.send(403,"text/plain; charset=utf-8","Broker odrzucił login, hasło lub uprawnienia");else http.send(502,"text/plain; charset=utf-8",String("TCP osiągalne, MQTT nie odpowiada lub odrzucił połączenie. Kod: ")+state);
  });
  http.on("/api/history",HTTP_GET,exportHistory);
  http.on("/api/restart",HTTP_POST,[]{if(!validPost())return;if(!nc.webAuth&&!serviceCode(http.arg("code")))return;if(getSnapshot().mode!=Mode::Off){http.send(409,"text/plain; charset=utf-8","Najpierw wybierz OFF.");return;}sendJson(200,"{\"ok\":true}");restartAt=millis()+2000;});
  http.on("/api/discovery",HTTP_POST,[]{if(!validPost())return;discoveryPending=true;sendJson(200,"{\"ok\":true}");});
  http.onNotFound([](){http.send(404,"text/plain; charset=utf-8","Nie znaleziono");});http.begin();
}
void taskNetwork(void*){
  // Sieć jest opcjonalna; lokalny regulator działa niezależnie od Wi-Fi, MQTT i HA.
  loadNet();Preferences bp;if(bp.begin("celsyniqBkp",true)){lastBackupEpoch.store(bp.getUInt("last",0));bp.end();}
  if(!mqtt.setBufferSize(12288))Serial.println("MQTT: nie udało się powiększyć bufora");mqtt.setKeepAlive(30);mqtt.setSocketTimeout(2);tcp.setTimeout(2000);mqtt.setCallback(mqttCallback);startWifi();if(!nc.ssid.length())startAP();fillInfo();setupHttp();
  for(;;){uint32_t now=millis();Snapshot s=getSnapshot();health.sample(now);wifiTick(now,s);http.handleClient();flushDecisionQueue();if(mqttConfigChanged){mqttConfigChanged=false;disconnectMqtt();discoveryPending=true;}mqttTick(now,s);bool current=mqtt.connected();if(wasMqtt&&!current)ni.mqttDrops++;wasMqtt=current;fillInfo();if(restartAt&&(int32_t)(now-restartAt)>=0){disconnectMqtt();ESP.restart();}feed();vTaskDelay(pdMS_TO_TICKS(25));}
}
} // namespace
void celsyniqSetup(){
  Serial.begin(115200);digitalWrite(PIN_RELAY,RELAY_ACTIVE_HIGH?LOW:HIGH);pinMode(PIN_RELAY,OUTPUT);digitalWrite(PIN_RELAY,RELAY_ACTIVE_HIGH?LOW:HIGH);
  pinMode(PIN_CLK,INPUT_PULLUP);pinMode(PIN_DT,INPUT_PULLUP);pinMode(PIN_SW,INPUT_PULLUP);pinMode(PIN_WIFI_RESET,INPUT_PULLUP);encOld=(digitalRead(PIN_CLK)<<1)|digitalRead(PIN_DT);attachInterrupt(digitalPinToInterrupt(PIN_CLK),encoderISR,CHANGE);attachInterrupt(digitalPinToInterrupt(PIN_DT),encoderISR,CHANGE);
  snprintf(suffix,sizeof(suffix),"%06lX",(unsigned long)(ESP.getEfuseMac()&0xffffff));
  snapshotMutex=xSemaphoreCreateMutex();networkMutex=xSemaphoreCreateMutex();historyMutex=xSemaphoreCreateMutex();modelWriteMutex=xSemaphoreCreateMutex();commands=xQueueCreate(5,sizeof(Command));outdoorQueue=xQueueCreate(1,sizeof(Outdoor));decisionQueue=xQueueCreate(32,sizeof(DecisionEvent));
  if(!snapshotMutex||!networkMutex||!historyMutex||!modelWriteMutex||!commands||!outdoorQueue){Serial.println("Brak zasobów RTOS — wyjście OFF.");return;}
  lastOff=lastOn=millis();if(!loadSettings()){Serial.println("NVS: błąd konfiguracji lub osierocony model. CO OFF. Sprawdź kopię V4, nie kasuj Flash.");return;}bootResetId=cfg.resetId;live.cfg=cfg;shared=live;uiActivityAt.store(millis());
  // V3 zmienia początek partycji systemu plików. Jeżeli stary obraz nie montuje
  // się pod nowym offsetem, formatujemy wyłącznie partycję LittleFS (nie NVS).
  decisionFsReady=decisionQueue&&LittleFS.begin(false);
  if(!decisionFsReady&&decisionQueue&&freshInstall)decisionFsReady=LittleFS.begin(true);
  if(!decisionFsReady&&decisionQueue)Serial.println("LittleFS: montowanie nieudane; nie formatujemy automatycznie zapisanych danych.");
  if(decisionFsReady)pruneDecisionLog();else Serial.println("Dziennik trwały niedostępny — regulator działa, pozostaje dziennik RAM.");
  Preferences diag;diag.begin("celsyniqDiag",false);bootCount=diag.getUInt("boots",0)+1;diag.putUInt("boots",bootCount);diag.end();size_t available=heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);constexpr size_t reserve=2UL*1024*1024;
  historyCapacity=available>reserve?(int)std::min<size_t>(HIST_LEN,(available-reserve)/sizeof(History)):0;
  if(historyCapacity>0)history=(History*)heap_caps_malloc(sizeof(History)*historyCapacity,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(history){for(int i=0;i<historyCapacity;i++)new(&history[i]) History{};}else{historyCapacity=0;Serial.println("Brak PSRAM na historię CSV; regulator działa bez historii.");}
  esp_task_wdt_config_t w{};w.timeout_ms=8000;w.idle_core_mask=0;w.trigger_panic=true;esp_err_t r=esp_task_wdt_init(&w);if(r==ESP_ERR_INVALID_STATE)r=esp_task_wdt_reconfigure(&w);watchdogConfigured.store(r==ESP_OK);
  neuralViews=xQueueCreate(1,sizeof(NeuralView));
  if(neuralViews)neuralFrames=xQueueCreate(1,sizeof(neuron::Frame));
  if(xTaskCreatePinnedToCore(taskControl,"sterowanie",12288,nullptr,4,nullptr,1)!=pdPASS){Serial.println("Brak zadania sterowania — OFF.");return;}
  if(xTaskCreatePinnedToCore(taskUI,"LCD",10240,nullptr,2,nullptr,0)!=pdPASS)Serial.println("Brak zadania LCD.");
  if(xTaskCreatePinnedToCore(taskNetwork,"sieć",20480,nullptr,1,nullptr,0)!=pdPASS)Serial.println("Brak zadania sieci — praca lokalna.");
  if(!neuralFrames||xTaskCreatePinnedToCore(taskNeuron,"neuron",18432,nullptr,1,nullptr,1)!=pdPASS)
    Serial.println("NEURON: brak zasobów. Regulacja podstawowa pozostaje aktywna.");
  Serial.printf("CELSYNIQ %s — blokada wyjścia przekaźnika: %s\n",CELSYNIQ_VERSION,CELSYNIQ_BENCH_ONLY?"AKTYWNA":"NIEAKTYWNA");
}


// SPDX-License-Identifier: GPL-3.0-or-later
// Included once by App.cpp. The controller consumes only a timestamped forecast snapshot.

struct NeuralView {
 neuron::Scores scores;
 uint32_t generation=0,reset=0;bool relay=false;float target=NAN,hyst=NAN;
 float t15=NAN,t30=NAN;
 uint32_t seq=0,stamp=0,capacity=0,size=0,trained=0,serial=0,us=0,stack=0;
 float horizon[6]={},trust[6]={},lag=24,rise=1.5f,bias=0,comfort=0,heat=0,lr=0,tail=0,after=0;
 uint32_t planUs=0,runs=0,delays=0,windows=0,extra=0,hits=0,total=0,met=0,goals=0,up=0,back=0,rejected=0,writes=0;
 int pattern=0,paths=0,change=0,alarm=0;
 bool reduced=false;
 bool noHeat=false,waiting=false,online=false,fs=false,writeError=false,recovered=false,fromDisk=false;
};
QueueHandle_t neuralFrames=nullptr,neuralViews=nullptr;
std::atomic<bool> saveNeuron{false};
NeuralView nnRead(){
 NeuralView v;if(neuralViews)xQueuePeek(neuralViews,&v,0);return v;
}
const char* nnSlot(int i){if(CELSYNIQ_BENCH_ONLY)return i?"/bench20B.bin":"/bench20A.bin";return i?"/syn20B.bin":"/syn20A.bin";}
bool nnLoad(const char* path,neuron::State& s,uint32_t reset){
 if(!decisionFsReady||!LittleFS.exists(path))return false;
 File f=LittleFS.open(path,FILE_READ);
 return f&&f.size()==sizeof(s)&&f.read((uint8_t*)&s,sizeof(s))==sizeof(s)&&
  s.magic==0x53593201&&s.reset==reset&&s.crc==crc32(&s,offsetof(neuron::State,crc))&&s.valid();
}
bool nnWrite(neuron::State& s,neuron::State& check){
 if(!decisionFsReady||restoringBackup.load()||!s.valid())return false;
 check=s;check.serial++;check.crc=crc32(&check,offsetof(neuron::State,crc));
 const char* path=nnSlot(check.serial&1);
 File f=LittleFS.open(path,FILE_WRITE);
 if(!f)return false;
 bool ok=f.write((uint8_t*)&check,sizeof(check))==sizeof(check);
 f.flush();f.close();
 if(!ok||!nnLoad(path,check,s.reset)||check.serial!=s.serial+1)return false;
 s.serial=check.serial;s.crc=check.crc;return true;
}

// Mailbox publishes immutable summaries. Only this task changes model parameters.
std::atomic<bool> offConfirmed{false};
void taskNeuron(void*){
 using namespace neuron;
 auto* l=(Learner*)heap_caps_malloc(sizeof(Learner),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 auto* check=(State*)heap_caps_malloc(sizeof(State),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(!l||!check){free(l);free(check);vTaskDelete(nullptr);return;}
 new(l)Learner;new(check)State;
 NeuralView view;view.fs=decisionFsReady;view.online=true;
 State& st=l->state;st.reset=bootResetId;st.init();

 for(int i=0;i<2;i++){
  if(!decisionFsReady||!LittleFS.exists(nnSlot(i)))continue;

  if(nnLoad(nnSlot(i),*check,bootResetId)){
   if(!view.fromDisk||check->serial>st.serial){st=*check;view.fromDisk=true;}
  }else view.recovered=true;
 }

 // Reserve a contiguous safety margin for AI workspaces, networking and UI.
 const size_t avail=heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 constexpr size_t reserve=2560UL*1024;
 if(avail>reserve){
  l->cap=std::min<size_t>(3UL*1024*1024+512UL*1024,avail-reserve)/sizeof(Example);
  if(l->cap){
   l->pool=(Example*)heap_caps_malloc(l->cap*sizeof(Example),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
   if(!l->pool)l->cap=0;
   else for(uint32_t i=0;i<l->cap;i++)new(l->pool+i)Example;
  }
 }
 uint32_t last=millis(),savedN=st.trained;
 bool retry=false;
 auto publishView=[&](){
  auto& h=st.home;auto& p=l->plan;
  view.noHeat=st.blocked||l->alarm==4;view.waiting=l->waiting;view.alarm=l->alarm;
  view.reset=st.reset;view.capacity=l->cap;view.size=l->size;view.trained=st.trained;view.serial=st.serial;
  view.scores=st.scores;view.stack=uxTaskGetStackHighWaterMark(nullptr);
  view.lag=h.lag;view.rise=h.rise;view.bias=h.preBias;view.tail=h.tail;view.after=h.afterWindow;
  view.comfort=h.comfort;view.hits=h.hits;view.total=h.decisions;view.met=h.met;view.goals=h.goals;
  view.runs=h.runs;view.windows=h.windows;view.extra=h.extra;view.delays=h.delays;
  view.up=st.promotions;view.back=st.rollbacks;view.rejected=l->rejected;
  int k=h.pattern();view.pattern=k<0?0:7<<k;
  view.paths=p.paths;view.change=p.change;view.heat=p.heat;view.lr=l->lr;view.planUs=l->planUs;
  for(int j=0;j<6;j++){view.horizon[j]=p.ready?p.p[j]:NAN;view.trust[j]=p.quality[j];}
  view.t15=view.horizon[1];view.t30=view.horizon[2];
  xQueueOverwrite(neuralViews,&view);
 };
 publishView();
 for(;;){
  Frame f;bool got=xQueueReceive(neuralFrames,&f,pdMS_TO_TICKS(250))==pdTRUE;
  bool save=saveNeuron.exchange(false);
  if(got){
   view.generation=f.generation;view.relay=f.relay;view.target=f.target;view.hyst=f.hyst;
   if(f.reset!=st.reset){l->reset(f.reset);view.fromDisk=false;save=true;}
   uint32_t before=st.blocked,version=st.version,start=micros();
   view.reduced=view.us>1500000||heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<49152;
   l->room(f,view.reduced);view.us=micros()-start;view.seq=f.seq;view.stamp=f.ms;
   if(st.blocked!=before||st.version!=version)save=true;
   publishView();
  }
  if((save||((st.trained!=savedN||retry)&&millis()-last>=120UL*MINUTE))&&!restoringBackup.load()){
   last=millis();bool ok=false;
   if(xSemaphoreTake(modelWriteMutex,pdMS_TO_TICKS(100))==pdTRUE){
    ok=nnWrite(st,*check);xSemaphoreGive(modelWriteMutex);
   }
   view.writeError=retry=!ok;if(ok){savedN=st.trained;view.writes++;}
   publishView();
  }
 }
}

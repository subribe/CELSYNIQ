int main(int argc,char**argv){
 string m=argv[1];cout<<m<<" ";l.state.init();l.pool=buf.data();l.cap=buf.size();
 live.sensor=true;live.hum=51;live.timeOk=true;live.epochTime=1797157745;
 schedule.row[0]={0,0,22,1};schedule.count=1;
 auto tick=[](uint32_t t,float T){sensorLastOk=t;live.temp=filtered=T;controlTick(t);};
 if(m=="manual"){
 cfg.mode=Mode::Manual;cfg.manual=22;live.seq=v.seq=1;v.generation=1;v.online=true;v.target=22;v.hyst=1;v.trained=1000;v.change=0;v.paths=12;v.stamp=lastMinute=3600000;
 v.t15=20.7;v.t30=20.5;live.trend5=live.trend=-1;
 tick(3600000,21.05);tick(3630000,21.05);cout<<live.relay<<" "<<live.reason<<endl;return 0;}
 if(m=="off"||m=="SHT"||m=="pending"){live.relay=true;if(m=="off")cfg.mode=Mode::Off;if(m=="SHT")live.sensor=false;if(m=="pending")encoderOff.start(1000);tick(1001,m=="pending"?23.5:18);cout<<live.relay<<" "<<live.reason<<endl;return 0;}
 if(m=="fallback"){schedule.row[0]={120,300,18,1};tick(1000,20);cout<<live.target<<" ";localMinute=150;tick(2000,20);live.timeOk=false;localMinute=500;tick(3000,20);cout<<live.target<<endl;return 0;}
 if(m=="wrap"){lastOff=UINT32_MAX-999;tick(1000,19);cout<<live.blockSec<<endl;return 0;}
 if(m=="short"){tick(3600000,20.9);tick(3630000,20.9);cout<<live.relay<<" ";tick(3690000,22.01);cout<<live.relay<<" "<<lastCycleRunMinutes<<endl;return 0;}
 if(m=="schedule"||m.find("plan")==0){schedule.row[0]={0,480,19,1};schedule.row[1]={480,1200,22,1};schedule.row[2]={1200,0,19,1};schedule.count=3;}
 if(m.find("Base")!=string::npos||m=="baseline")cfg.smartStart=cfg.smartStop=false;
 if(m.find("Tight")!=string::npos||m=="tight")schedule.row[0].h=.3;
 if(m=="mid"||m.find("Mid")!=string::npos)schedule.row[0].h=.5;
 bool extreme=m=="extreme",summer=m=="summer";bool plan=m.find("plan")==0,slow=extreme||m=="planCold"||m.find("slow")==0,warm=m=="planWarm"||m.find("warm")==0;
 double T=m=="fault"?19:m=="schedule"?19.5:22,power=0,sum=0,low=50,high=0;int starts=0,shorts=0,n=0,outside=0,age=0,early=0;
 for(int s=2;s<=86400*(m=="year"?365:m=="fault"?3:m=="schedule"?1:5);s+=2){
 localMinute=s/60%1440;live.epochTime+=2;live.day=20700+s/86400;
 if(m=="HA"){
  live.outOk=s<86400||s>259200;live.out=live.outOk?4:NAN;live.outHum=live.outOk?68:NAN;
 }
 bool on=live.relay;tick(uint32_t(s)*1000u,T);
 if(!on&&live.relay){age=0;if(s>86400)starts++;if(m=="schedule"&&s<=8*3600+60)cout<<"start "<<s<<" ";}
 if(on&&!live.relay&&s>86400&&age<1800)shorts++;
 if(plan&&s%86400==28800)cout<<T<<" ";if(m=="schedule"&&(s==71998||s==72000))cout<<" Tset@"<<s<<" "<<live.target<<" warm "<<::warm.active<<" ";if(m=="schedule"&&s==28800)cout<<"T8 "<<T<<" ";
 if(s>86400){n++;sum+=abs(T-22);low=min(low,T);high=max(high,T);outside+=abs(T-22)>.3;}
 age+=2;power+=((live.relay&&age>(slow?1800:900)?2.4:0)-power)*2/900;
 double outsideT=m=="year"?-5+16*sin(s*6.283185/31536000.)+3*cos(s*6.283185/86400.):(extreme?-30:summer?30:warm?10:slow?-6:4);
 if(m!="fault")T+=(power-(T-outsideT)/24)*2/3600;
 if(!isfinite(T)||(s%86400==0&&!l.state.valid()))return 4;if(m=="year"&&s%2592000==0)cerr<<"day "<<s/86400<<" T "<<T<<" n "<<l.state.scores.n<<endl;
 }
 cout<<"promotions "<<l.state.promotions<<" rollbacks "<<l.state.rollbacks<<" runs "<<l.state.home.runs<<" n "<<v.scores.n<<" replay "<<l.size<<" relay "<<live.relay;if(m=="schedule"||plan){cout<<endl;return 0;}cout<<" err "<<sum/max(1,n)<<" outside "<<100.*outside/max(1,n)<<" range "<<low<<" "<<high<<" starts "<<starts<<" short "<<shorts<<endl;
}

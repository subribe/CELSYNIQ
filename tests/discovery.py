"""Exercise discovery messages offline using the firmware's ArduinoJson headers."""
from pathlib import Path
import json,subprocess,tempfile,sys
source=Path("CELSYNIQ/App.cpp").read_text()
def discovery(source):
    def section(start,end):
        return source[source.index(start):source.index(end,source.index(start))]
    code='''
    #include <ArduinoJson.h>
    #include "BuildConfig.h"
    #include <iostream>
    using String=std::string;
    String suffix="123456";
    struct Net{String prefix="home/thermostat",name="HYST";bool discovery=true;}nc;
    struct Broker{bool connected(){return true;}}mqtt;
    void feed(){}
    void publish(String t,String s,bool retain=true){if(s.size())std::cout<<t<<" "<<s<<"\\n";}
    '''
    code+=section("String uid()","String apName()")+section("struct Def","const char* resetReasonName")
    code+=section("void commonDiscovery","bool enqueue(")+"int main(){discoveryAll();}"
    with tempfile.TemporaryDirectory() as d:
        exe=d+"/ha"
        subprocess.run(["c++","-std=c++17","-ICELSYNIQ","-I"+sys.argv[1],"-x","c++","-","-o",exe],input=code,text=True,check=True)
        messages=subprocess.check_output([exe],text=True).splitlines()
    return messages

messages=discovery(source)
uid='celsyniq_hyst_123456'
base='home/thermostat/'+uid
seen=set()
for line in messages:
    topic,payload=line.split(' ',1)
    j=json.loads(payload)
    assert j['device']['identifiers']==[uid]
    key=j['unique_id']
    assert key.startswith(uid+'_') and key not in seen and topic.endswith('/'+key+'/config')
    seen.add(key)
    assert all(v.startswith(base+'/') for k,v in j.items() if k.endswith('_topic'))
    if key==uid+'_mode':assert j['options']==['Harmonogram','Manualny','OFF']
    if key==uid+'_climate':assert j['modes']==['auto','heat','off']
assert all(uid+'_'+k in seen for k in ['mode','climate','ventEnable','cancelVent','minOff','relay','physical'])
print("PASS offline MQTT Discovery:",len(seen),"unique entities")


# Optional reference App.cpp from a different branch. Use identical MAC suffixes.
if len(sys.argv)>2:
    other=discovery(Path(sys.argv[2]).read_text())
    def identifiers(rows):
        result=set()
        for row in rows:
            topic,payload=row.split(" ",1)
            item=json.loads(payload)
            result.update(item["device"]["identifiers"])
            result.update([topic,item["unique_id"]])
            result.update(v for k,v in item.items() if k.endswith("_topic"))
        return result
    assert other and identifiers(messages).isdisjoint(identifiers(other))
    print("PASS independent device identifiers, entity IDs and MQTT topics")

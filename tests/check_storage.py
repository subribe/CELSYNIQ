"""Use the actual firmware checkpoint functions over an in-memory LittleFS stand-in."""
from pathlib import Path
import tempfile,subprocess
app=Path('CELSYNIQ/App.cpp').read_text()
task=Path('CELSYNIQ/NeuronTask.h').read_text()
with tempfile.TemporaryDirectory() as t:
 p=Path(t)
 code=r'''
#include "NeuralControl.h"
#include "BuildConfig.h"
#include <cassert>
#include <map>
#include <vector>
#include <string>
#include <cstring>
#include <cstddef>
#include <atomic>
#include <fstream>
bool decisionFsReady=true,partial=false;
std::atomic<bool> restoringBackup{false};
constexpr int FILE_READ=0,FILE_WRITE=1;
struct File {
 std::vector<uint8_t>& v;
 operator bool(){return true;}
 size_t size(){return v.size();}
 void flush(){}
 void close(){}
 size_t write(uint8_t* b,size_t s){if(partial)s/=2;v.assign(b,b+s);return s;}
 size_t read(uint8_t* b,size_t s){std::memcpy(b,v.data(),s);return s;}
};
struct FS {
 std::map<std::string,std::vector<uint8_t>> files;
 bool exists(const char* n){return files.count(n);}
 File open(const char* n,int){return {files[n]};}
} LittleFS;
''' + next(x for x in app.splitlines() if x.startswith('uint32_t crc32('))+'\n'+task[task.index('const char* nnSlot'):task.index('// Mailbox')]+r'''
int main(){
 neuron::State s,c;s.init();s.home.lag=54;s.blocked=1;s.reset=37;s.scores.n=4;
 assert(nnWrite(s,c)&&s.serial==1);
 partial=true;assert(!nnWrite(s,c)&&s.serial==1);
 assert(nnLoad(nnSlot(1),c,37)&&!nnLoad(nnSlot(0),c,37));
 partial=false;assert(nnWrite(s,c)&&s.serial==2);
 auto& bytes=LittleFS.files[nnSlot(0)];
 std::ofstream("ok.bin",std::ios::binary).write((char*)bytes.data(),bytes.size());
 bytes[35]^=1;assert(!nnLoad(nnSlot(0),c,37)&&nnLoad(nnSlot(1),c,37)&&c.scores.n==4&&c.home.lag==54&&c.blocked==1);
 assert(!nnLoad(nnSlot(1),c,38));
 std::ofstream("bad.bin",std::ios::binary).write((char*)bytes.data(),bytes.size());
 restoringBackup=true;assert(!nnWrite(s,c));
}
'''
 (p/'test.cpp').write_text(code)
 subprocess.run(['g++','-std=c++17','-ICELSYNIQ',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True,cwd=t)
 print('PASS A/B checkpoint, interrupted write, CRC corruption, reset, persisted delay and alarm')

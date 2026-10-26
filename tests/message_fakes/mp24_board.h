#pragma once
// In-memory SD adapter for the actual message service. No hardware, serial or
// user files are accessed by these tests.
#include <stdint.h>
#include <stdlib.h>
#include <string>
#include <map>
#include <memory>
#include <algorithm>
#include <cstring>
#include <cstdio>
using String=std::string;
inline constexpr int FILE_APPEND=1,FILE_WRITE=2;
struct File {
 std::shared_ptr<std::string> data;size_t pos=0;bool writable=false;
 explicit operator bool()const{return bool(data);}
 size_t size()const{return data?data->size():0;}
 size_t position()const{return pos;}
 bool seek(size_t offset){if(!data||offset>data->size())return false;pos=offset;return true;}
 bool available()const{return data&&pos<data->size();}
 int read(){return available()?uint8_t((*data)[pos++]):-1;}
 size_t write(const uint8_t* p,size_t n);
 size_t print(const String& s){return write(reinterpret_cast<const uint8_t*>(s.data()),s.size());}
 size_t print(char c){return write(reinterpret_cast<const uint8_t*>(&c),1);}
 void flush(){}
 void close(){data.reset();}
};
struct FakeSd {
 std::map<std::string,std::shared_ptr<std::string>> files;size_t allowance=~size_t(0);
 void mkdir(const char*){}
 bool exists(const char* p){return files.count(p);}
 File open(const char* p,int mode=0){auto i=files.find(p);if(i==files.end()){if(!mode)return {};i=files.emplace(p,std::make_shared<std::string>()).first;}return {i->second,mode==FILE_APPEND?i->second->size():0,mode!=0};}
 void seed(const char* p,const std::string& contents){files[p]=std::make_shared<std::string>(contents);}
};
inline FakeSd SD;
inline size_t File::write(const uint8_t* p,size_t n){if(!data||!writable)return 0;n=std::min(n,SD.allowance);SD.allowance-=n;data->replace(pos,n,reinterpret_cast<const char*>(p),n);pos+=n;return n;}
namespace mp24 {inline bool cardReady=true;}
inline uint32_t millis(){static uint32_t clock=0;return ++clock;}
inline void* ps_calloc(size_t n,size_t size){return calloc(n,size);}
inline uint32_t esp_random(){static uint32_t value=100000;return ++value;}

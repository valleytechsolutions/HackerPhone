#include "contacts.h"
#include "phone_core.h"
#include <string.h>

namespace hackerphone {
namespace {
uint32_t crc(const uint8_t* p,size_t n){uint32_t c=~0u;for(size_t i=0;i<n;++i){c^=p[i];for(unsigned b=0;b<8;++b)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return ~c;}
uint32_t read32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
void put32(uint8_t* p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=uint8_t(n>>(i*8));}
bool nameOk(const char* p){if(!p||!*p)return false;unsigned n=0;bool visible=false;for(;*p;++p){if(++n>24||uint8_t(*p)<32||uint8_t(*p)>126)return false;if(*p!=' ')visible=true;}return visible;}
bool validBlob(const uint8_t* p,size_t size,uint32_t& generation){
  if(size!=ContactBook::BlobSize||memcmp(p,"HPCT",4)||p[4]!=1||p[5]>ContactBook::Capacity||p[6]||p[7])return false;
  // Include the version, count and generation in the checksum.
  if(read32(p+12)!=(crc(p+16,size-16)^crc(p,12)))return false;
  for(unsigned i=0;i<p[5];++i){const char* name=reinterpret_cast<const char*>(p+16+i*ContactBook::RecordSize);const char* number=name+25;
    if(!memchr(name,0,25)||!memchr(number,0,22)||!nameOk(name)||!validNumber(number))return false;
  }
  generation=read32(p+8);return true;
}
}
bool ContactBook::set(unsigned index,const char* name,const char* number){
  if(index>count_||index>=Capacity||!nameOk(name)||!validNumber(number))return false;
  entries_[index]={};strcpy(entries_[index].name,name);strcpy(entries_[index].number,number);if(index==count_)++count_;return true;
}
bool ContactBook::erase(unsigned index){if(index>=count_)return false;for(unsigned i=index+1;i<count_;++i)entries_[i-1]=entries_[i];entries_[--count_]={};return true;}
int ContactBook::find(const char* number) const{
  if(!validNumber(number))return -1;
  const char* digits=number+(*number=='+');size_t n=strlen(digits);int suffix=-1;
  for(unsigned i=0;i<count_;++i){const char* saved=entries_[i].number+(entries_[i].number[0]=='+');size_t m=strlen(saved);
    if(!strcmp(saved,digits))return int(i);
    if(n>=10&&m>=10&&!strcmp(saved+m-10,digits+n-10)){if(suffix!=-1)suffix=-2;else suffix=int(i);}
  }
  return suffix>=0?suffix:-1;
}
void ContactBook::encode(uint8_t* p,uint32_t generation) const{
  memset(p,0,BlobSize);memcpy(p,"HPCT",4);p[4]=1;p[5]=uint8_t(count_);put32(p+8,generation);
  for(unsigned i=0;i<count_;++i){memcpy(p+16+i*RecordSize,entries_[i].name,25);memcpy(p+16+i*RecordSize+25,entries_[i].number,22);}
  put32(p+12,crc(p+16,BlobSize-16)^crc(p,12));
}
bool ContactBook::decode(const uint8_t* p,size_t size,uint32_t& generation){
  if(!p||!validBlob(p,size,generation))return false;
  count_=p[5];for(unsigned i=0;i<count_;++i){memcpy(entries_[i].name,p+16+i*RecordSize,25);memcpy(entries_[i].number,p+16+i*RecordSize+25,22);}for(unsigned i=count_;i<Capacity;++i)entries_[i]={};return true;
}
bool loadContacts(ContactStorage& storage,ContactBook& book,uint32_t& generation){
  uint8_t bytes[ContactBook::BlobSize];bool found=false,empty=true;uint32_t newest=0;
  for(unsigned slot=0;slot<2;++slot){size_t size=storage.read(slot,bytes,sizeof(bytes));if(size)empty=false;uint32_t candidate=0;
    if(validBlob(bytes,size,candidate)&&(!found||int32_t(candidate-newest)>0)){book.decode(bytes,size,generation);newest=candidate;found=true;}}
  if(!found&&empty){book=ContactBook{};generation=0;return true;}return found;
}
bool saveContacts(ContactStorage& storage,const ContactBook& book,uint32_t& generation){
  uint8_t bytes[ContactBook::BlobSize];uint32_t next=generation+1;book.encode(bytes,next);uint32_t checksum=read32(bytes+12);
  if(!storage.write(next&1,bytes,sizeof(bytes)))return false;
  size_t size=storage.read(next&1,bytes,sizeof(bytes));uint32_t verified=0;
  if(!validBlob(bytes,size,verified)||verified!=next||read32(bytes+12)!=checksum)return false;
  generation=next;return true;
}
}

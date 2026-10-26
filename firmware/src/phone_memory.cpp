#include "phone_memory.h"
#include <string.h>
#include <stdio.h>
#include <memory>
#include <new>

namespace hackerphone {
SmsPage messagePage(const char* text,unsigned start){
  SmsPage page;if(!text)return page;unsigned length=strlen(text),p=start<length?start:length;
  for(auto& line:page.lines){
    if(p>=length)break;unsigned end=p;
    while(end<length&&end-p<24&&text[end]!='\n'&&text[end]!='\r')++end;
    unsigned next=end;
    if(end<length&&end-p==24&&text[end]!=' '&&text[end]!='\n'&&text[end]!='\r'){
      unsigned split=end;while(split>p&&text[split-1]!=' ')--split;
      if(split>p){end=split-1;next=split;}
    }
    memcpy(line,text+p,end-p);line[end-p]=0;p=next;
    while(p<length&&text[p]==' ')++p;
    if(p<length&&text[p]=='\r')++p;if(p<length&&text[p]=='\n')++p;
  }
  page.next=p;return page;
}
unsigned previousMessagePage(const char* text,unsigned start){unsigned p=0,previous=0;while(p<start){unsigned next=messagePage(text,p).next;if(next<=p||next>=start)return p;previous=p;p=next;}return previous;}
bool sameMessagePeer(const char* a,const char* b){
  if(!a||!b)return false;if(*a=='+')++a;if(*b=='+')++b;
  if(strlen(a)==11&&*a=='1')++a;if(strlen(b)==11&&*b=='1')++b;return !strcmp(a,b);
}
int MessageIndex::find(uint32_t id,bool outgoing)const{for(unsigned i=0;i<count_;++i)if(entries_[i].id==id&&entries_[i].outgoing==outgoing)return int(i);return -1;}
void MessageIndex::remember(const ChatMessage& m,uint32_t offset){
  if(!entries_||!capacity_)return;int slot=find(m.id,m.outgoing);
  if(slot<0){if(count_==capacity_){memmove(entries_,entries_+1,(count_-1)*sizeof(*entries_));--count_;}slot=count_++;}
  auto& e=entries_[slot];e={};e.id=m.id;e.offset=offset;e.outgoing=m.outgoing;e.unread=m.unread;
  e.status=m.status;e.part=m.part;e.parts=m.parts;e.photo=*m.mmsLocation;
  snprintf(e.peer,sizeof(e.peer),"%s",m.peer);snprintf(e.time,sizeof(e.time),"%s",m.time);
  snprintf(e.preview,sizeof(e.preview),"%.48s",m.text);
  // Don't let embedded control characters disturb menu rows.
  for(char* p=e.preview;*p;++p)if(uint8_t(*p)<32)*p=' ';
  ++revision_;
}
bool MessageIndex::markRead(uint32_t id,bool outgoing){int i=find(id,outgoing);if(i<0||!entries_[i].unread)return false;entries_[i].unread=false;++revision_;return true;}
namespace {
uint32_t crc(const uint8_t* p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;++i)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return ~c;}
uint32_t read32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
void put32(uint8_t* p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
void header(uint8_t* p,size_t size,const char* magic,unsigned count,uint32_t generation){memset(p,0,size);memcpy(p,magic,4);p[4]=1;p[5]=count;put32(p+8,generation);}
void checksum(uint8_t* p,size_t size){put32(p+12,crc(p,12)^crc(p+16,size-16));}
bool valid(const uint8_t* p,size_t n,unsigned size,const char* magic,unsigned capacity){return p&&n==size&&!memcmp(p,magic,4)&&p[4]==1&&p[5]<=capacity&&!p[6]&&!p[7]&&read32(p+12)==(crc(p,12)^crc(p+16,n-16));}
template<class Book> bool load(PhoneMemoryStorage& storage,Book& book,uint32_t& generation){
  std::unique_ptr<uint8_t[]> bytes(new(std::nothrow) uint8_t[Book::BlobSize]);
  std::unique_ptr<Book> candidate(new(std::nothrow) Book);if(!bytes||!candidate)return false;
  bool found=false,empty=true;uint32_t newest=0;
  for(unsigned slot=0;slot<2;++slot){size_t n=storage.read(slot,bytes.get(),Book::BlobSize);if(n)empty=false;uint32_t g=0;
    if(candidate->decode(bytes.get(),n,g)&&(!found||int32_t(g-newest)>0)){book=*candidate;newest=g;found=true;}}
  if(found){generation=newest;return true;}if(empty){book=Book{};generation=0;return true;}return false;
}
template<class Book> bool save(PhoneMemoryStorage& storage,const Book& book,uint32_t& generation){
  std::unique_ptr<uint8_t[]> bytes(new(std::nothrow) uint8_t[Book::BlobSize]);
  std::unique_ptr<Book> check(new(std::nothrow) Book);if(!bytes||!check)return false;
  uint32_t next=generation+1;book.encode(bytes.get(),next);uint32_t expected=read32(bytes.get()+12);
  if(!storage.write(next&1,bytes.get(),Book::BlobSize))return false;
  size_t n=storage.read(next&1,bytes.get(),Book::BlobSize);uint32_t g=0;
  if(!check->decode(bytes.get(),n,g)||g!=next||read32(bytes.get()+12)!=expected)return false;generation=next;return true;
}
}
int DraftBook::find(const char* peer)const{if(!peer)return -1;for(unsigned i=0;i<count_;++i)if(sameMessagePeer(entries_[i].peer,peer))return int(i);return -1;}
bool DraftBook::set(const char* peer,const char* text){
  if(!peer||!text||strlen(peer)>=48||strlen(text)>=161)return false;int slot=find(peer);
  if(!*text){if(slot>=0){for(unsigned i=slot+1;i<count_;++i)entries_[i-1]=entries_[i];entries_[--count_]={};}return true;}
  if(slot<0){if(count_==Capacity)return false;slot=count_++;}
  auto& d=entries_[slot];snprintf(d.peer,sizeof(d.peer),"%s",peer);snprintf(d.text,sizeof(d.text),"%s",text);return true;
}
void DraftBook::encode(uint8_t* p,uint32_t g)const{header(p,BlobSize,"HPDR",count_,g);for(unsigned i=0;i<count_;++i){memcpy(p+16+i*RecordSize,entries_[i].peer,48);memcpy(p+16+i*RecordSize+48,entries_[i].text,161);}checksum(p,BlobSize);}
bool DraftBook::decode(const uint8_t* p,size_t n,uint32_t& g){
  if(!valid(p,n,BlobSize,"HPDR",Capacity))return false;
  for(unsigned i=0;i<p[5];++i){auto* row=p+16+i*RecordSize;if(!memchr(row,0,48)||!row[48]||!memchr(row+48,0,161))return false;
    for(unsigned j=0;j<i;++j)if(sameMessagePeer(reinterpret_cast<const char*>(row),reinterpret_cast<const char*>(p+16+j*RecordSize)))return false;}
  count_=p[5];for(unsigned i=0;i<count_;++i){memcpy(entries_[i].peer,p+16+i*RecordSize,48);memcpy(entries_[i].text,p+16+i*RecordSize+48,161);}g=read32(p+8);return true;
}
bool loadDrafts(PhoneMemoryStorage& s,DraftBook& b,uint32_t& g){return load(s,b,g);}
bool saveDrafts(PhoneMemoryStorage& s,const DraftBook& b,uint32_t& g){return save(s,b,g);}
bool CallBook::observe(const PhoneState& s,uint32_t now){
  if(s.call!=Call::Idle){
    if(!tracking_){tracking_=true;incoming_=s.call==Call::Ringing||s.call==Call::Answering;connected_=declined_=false;pending_={};}
    if(*s.caller)snprintf(pending_.peer,sizeof(pending_.peer),"%s",s.caller);
    if(s.call==Call::Ringing)incoming_=true;
    if(s.call==Call::Active&&!connected_){connected_=true;connectedAt_=now;}
    if(s.call==Call::Ending&&incoming_&&!connected_)declined_=true;
    return false;
  }
  if(!tracking_)return false;tracking_=false;
  pending_.kind=!incoming_?CallKind::Dialled:connected_?CallKind::Received:declined_?CallKind::Declined:CallKind::Missed;
  pending_.seconds=connected_?uint32_t(now-connectedAt_)/1000:0;
  if(count_==Capacity){memmove(entries_,entries_+1,(Capacity-1)*sizeof(*entries_));--count_;}entries_[count_++]=pending_;return true;
}
void CallBook::encode(uint8_t* p,uint32_t g)const{header(p,BlobSize,"HPCL",count_,g);for(unsigned i=0;i<count_;++i){auto* row=p+16+i*RecordSize;memcpy(row,entries_[i].peer,24);row[24]=unsigned(entries_[i].kind);put32(row+25,entries_[i].seconds);}checksum(p,BlobSize);}
bool CallBook::decode(const uint8_t* p,size_t n,uint32_t& g){
  if(!valid(p,n,BlobSize,"HPCL",Capacity))return false;
  for(unsigned i=0;i<p[5];++i){auto* row=p+16+i*RecordSize;if(!memchr(row,0,24)||row[24]>unsigned(CallKind::Declined))return false;}
  count_=p[5];for(unsigned i=0;i<count_;++i){auto* row=p+16+i*RecordSize;memcpy(entries_[i].peer,row,24);entries_[i].kind=CallKind(row[24]);entries_[i].seconds=read32(row+25);}g=read32(p+8);return true;
}
bool loadCalls(PhoneMemoryStorage& s,CallBook& b,uint32_t& g){return load(s,b,g);}
bool saveCalls(PhoneMemoryStorage& s,const CallBook& b,uint32_t& g){return save(s,b,g);}
}

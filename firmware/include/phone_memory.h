#pragma once
#include "phone_core.h"

namespace hackerphone {
bool sameMessagePeer(const char* a,const char* b);
// Five word-wrapped lines for the 160px display, with stable paging offsets.
struct SmsPage {char lines[5][25]{};unsigned next=0;};
SmsPage messagePage(const char* text,unsigned start);
unsigned previousMessagePage(const char* text,unsigned start);
struct ChatMessage {
  uint32_t id=0;char peer[48]{},time[24]{},text[641]{},mmsLocation[384]{};
  uint8_t part=1,parts=1;bool outgoing=false,unread=false;Outcome status=Outcome::None;
};
struct MessageSummary {
  uint32_t id=0,offset=0;char peer[48]{},time[24]{},preview[49]{};
  uint8_t part=1,parts=1;bool outgoing=false,unread=false,photo=false;Outcome status=Outcome::None;
};
// Bodies stay on SD. Eviction only removes the oldest item from the RAM index.
class MessageIndex {
 public:
  static constexpr unsigned Capacity=1024;
  void begin(MessageSummary* entries,unsigned capacity=Capacity){entries_=entries;capacity_=capacity;count_=0;revision_=0;}
  unsigned count()const{return count_;}
  uint32_t revision()const{return revision_;}
  const MessageSummary* at(unsigned i)const{return entries_&&i<count_?entries_+i:nullptr;}
  int find(uint32_t id,bool outgoing)const;
  void remember(const ChatMessage& message,uint32_t offset);
  bool markRead(uint32_t id,bool outgoing);
 private:
  MessageSummary* entries_=nullptr;unsigned capacity_=0,count_=0;uint32_t revision_=0;
};

struct PhoneMemoryStorage {
  virtual ~PhoneMemoryStorage()=default;
  virtual size_t read(unsigned slot,uint8_t* bytes,size_t capacity)=0;
  virtual bool write(unsigned slot,const uint8_t* bytes,size_t size)=0;
};
struct SmsDraft {char peer[48]{},text[161]{};};
class DraftBook {
 public:
  static constexpr unsigned Capacity=8,RecordSize=48+161,BlobSize=16+Capacity*RecordSize;
  unsigned count()const{return count_;}
  const SmsDraft* at(unsigned i)const{return i<count_?entries_+i:nullptr;}
  int find(const char* peer)const;
  // Empty text removes a draft. A full book never overwrites another contact.
  bool set(const char* peer,const char* text);
  void encode(uint8_t* bytes,uint32_t generation)const;
  bool decode(const uint8_t* bytes,size_t size,uint32_t& generation);
 private:
  SmsDraft entries_[Capacity]{};unsigned count_=0;
};
bool loadDrafts(PhoneMemoryStorage&,DraftBook&,uint32_t& generation);
bool saveDrafts(PhoneMemoryStorage&,const DraftBook&,uint32_t& generation);

enum class CallKind:uint8_t {Dialled,Received,Missed,Declined};
struct RecentCall {char peer[24]{};CallKind kind=CallKind::Dialled;uint32_t seconds=0;};
class CallBook {
 public:
  static constexpr unsigned Capacity=32,RecordSize=29,BlobSize=16+Capacity*RecordSize;
  unsigned count()const{return count_;}
  const RecentCall* at(unsigned i)const{return i<count_?entries_+i:nullptr;}
  // Returns true once when a call ends. Duration counts connected time only.
  bool observe(const PhoneState& state,uint32_t now);
  void encode(uint8_t* bytes,uint32_t generation)const;
  bool decode(const uint8_t* bytes,size_t size,uint32_t& generation);
 private:
  RecentCall entries_[Capacity]{},pending_{};unsigned count_=0;
  bool tracking_=false,incoming_=false,connected_=false,declined_=false;
  uint32_t connectedAt_=0;
};
bool loadCalls(PhoneMemoryStorage&,CallBook&,uint32_t& generation);
bool saveCalls(PhoneMemoryStorage&,const CallBook&,uint32_t& generation);
}

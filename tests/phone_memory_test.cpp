#include "phone_memory.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
using namespace hackerphone;
struct Storage:PhoneMemoryStorage {
  std::vector<uint8_t> slots[2];size_t cut=~size_t(0);bool corrupt=false;
  size_t read(unsigned s,uint8_t* p,size_t cap)override{if(slots[s].size()>cap)return cap+1;memcpy(p,slots[s].data(),slots[s].size());return slots[s].size();}
  bool write(unsigned s,const uint8_t* p,size_t n)override{slots[s].assign(p,p+std::min(n,cut));if(corrupt&&!slots[s].empty())slots[s].back()^=1;return cut>=n;}
};
int main(){
  assert(sameMessagePeer("+15550100101","5550100101"));
  assert(!sameMessagePeer("+445550100101","5550100101"));
  assert(!sameMessagePeer(nullptr,""));assert(sameMessagePeer("NOTICE","NOTICE"));
  {
    std::vector<MessageSummary> storage(MessageIndex::Capacity);MessageIndex index;index.begin(storage.data());
    ChatMessage m;strcpy(m.peer,"+15550100101");strcpy(m.text,"hello\nworld");m.unread=true;
    for(unsigned i=1;i<=1100;++i){m.id=i;index.remember(m,i*300);}
    assert(index.count()==1024&&index.at(0)->id==77&&index.at(1023)->id==1100);
    assert(index.find(1,false)<0&&!index.at(1024));assert(!strcmp(index.at(0)->preview,"hello world"));
    assert(index.markRead(77,false)&&!index.at(0)->unread);auto revision=index.revision();
    assert(!index.markRead(77,false)&&index.revision()==revision);
    m.id=1100;m.outgoing=true;m.status=Outcome::Pending;index.remember(m,12345);
    assert(index.find(1100,false)>=0&&index.find(1100,true)>=0);
    m.status=Outcome::Accepted;index.remember(m,13000);
    assert(index.count()==1024&&index.at(1023)->offset==13000&&index.at(1023)->status==Outcome::Accepted);
    assert(sizeof(MessageSummary)*1024<sizeof(ChatMessage)*128+65536);
    printf("PASS message index: 1,024 records, dedupe, direction, read flags, eviction; %zu bytes\n",sizeof(MessageSummary)*1024);
  }
  {
    Storage store;DraftBook book;uint32_t generation=0;
    assert(loadDrafts(store,book,generation)&&!book.count());
    assert(book.set("+15550100101","First draft")&&saveDrafts(store,book,generation));
    assert(book.set("5550100101","Edited draft")&&book.count()==1);
    assert(book.set("+15550100102","Second contact"));
    Storage original=store;
    // Every possible interrupted write must preserve the last verified copy.
    for(unsigned cut=0;cut<DraftBook::BlobSize;++cut){store=original;store.cut=cut;uint32_t g=generation;
      assert(!saveDrafts(store,book,g)&&g==generation);DraftBook recovered;uint32_t rg=0;
      assert(loadDrafts(store,recovered,rg)&&rg==generation&&recovered.count()==1&&!strcmp(recovered.at(0)->text,"First draft"));}
    store=original;store.corrupt=true;assert(!saveDrafts(store,book,generation));store.corrupt=false;
    assert(saveDrafts(store,book,generation));DraftBook restored;uint32_t g=0;
    assert(loadDrafts(store,restored,g)&&g==generation&&restored.count()==2&&!strcmp(restored.at(1)->text,"Second contact"));
    for(unsigned i=2;i<8;++i){std::string peer="555010010"+std::to_string(i+1);assert(book.set(peer.c_str(),"draft"));}
    assert(book.count()==8&&!book.set("5550100999","must not replace"));
    assert(book.set("+15550100102","")&&book.count()==7&&book.find("5550100102")<0);
    assert(book.set("5550100999","new")&&book.count()==8);
    std::string big(641,'a');assert(!book.set("5550100999",big.c_str()));
    Storage broken;broken.slots[0]={1,2,3};assert(!loadDrafts(broken,restored,g));
    printf("PASS drafts: per-contact restore, eight-draft bounds, %u torn writes, corruption rollback\n",DraftBook::BlobSize);
  }
  {
    CallBook calls;PhoneState state;strcpy(state.caller,"5550100101");
    state.call=Call::Ringing;assert(!calls.observe(state,100));state.call=Call::Idle;assert(calls.observe(state,900));
    assert(calls.at(0)->kind==CallKind::Missed&&!calls.at(0)->seconds);assert(!calls.observe(state,1000));
    state.call=Call::Ringing;calls.observe(state,1100);state.call=Call::Ending;calls.observe(state,1200);state.call=Call::Idle;assert(calls.observe(state,1300));assert(calls.at(1)->kind==CallKind::Declined);
    state.call=Call::Ringing;calls.observe(state,2000);state.call=Call::Answering;calls.observe(state,2100);state.call=Call::Active;calls.observe(state,3000);state.call=Call::Idle;assert(calls.observe(state,6500));assert(calls.at(2)->kind==CallKind::Received&&calls.at(2)->seconds==3);
    for(unsigned i=0;i<40;++i){state.call=Call::Dialing;calls.observe(state,7000);state.call=Call::Active;calls.observe(state,0xfffffff0u);state.call=Call::Idle;assert(calls.observe(state,2984));}
    assert(calls.count()==32&&calls.at(31)->kind==CallKind::Dialled&&calls.at(31)->seconds==3);
    Storage store;uint32_t g=0;assert(saveCalls(store,calls,g));CallBook restored;assert(loadCalls(store,restored,g)&&restored.count()==32&&restored.at(0)->seconds==3);
    printf("PASS recent calls: missed/declined/received/dialled, rollover, capacity, persistence\n");
  }
  {
    std::string body="One two three four five six seven eight nine ten.\nNext paragraph. ";for(unsigned i=0;i<3;++i)body+=body;
    unsigned p=0,prior=0,pages=0;
    while(p<body.size()){auto page=messagePage(body.c_str(),p);assert(page.next>p&&page.next<=body.size());for(auto& line:page.lines)assert(strlen(line)<=24);if(p)assert(previousMessagePage(body.c_str(),p)==prior);prior=p;p=page.next;++pages;}
    assert(pages>1);auto page=messagePage("abcdefghijklmnopqrstuvwxYZ",0);assert(!strcmp(page.lines[0],"abcdefghijklmnopqrstuvwx")&&!strcmp(page.lines[1],"YZ"));
    page=messagePage("a\r\nb\nc",0);assert(!strcmp(page.lines[0],"a")&&!strcmp(page.lines[1],"b")&&!strcmp(page.lines[2],"c"));
    assert(messagePage("",99).next==0&&previousMessagePage("",99)==0);
    printf("PASS SMS word wrapping: long words, CRLF, paragraphs, forward/back paging\n");
  }
}

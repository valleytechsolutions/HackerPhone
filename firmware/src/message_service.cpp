#include "message_service.h"
#include "mp24_board.h"
#include "file_service.h"
#include "mms_format.h"
#include <ArduinoJson.h>
namespace hackerphone {
static constexpr unsigned MaxLog=32*1024*1024,MaxStateLog=4*1024*1024,RamCapacity=32;
static MessageIndex index;
static ChatMessage* ram=nullptr;
static MessageSummary* book=nullptr;
static uint32_t* seen=nullptr;
struct PushAssembly {uint16_t reference=0,mask=0,sizes[16]{};uint8_t parts=0;char peer[48]{};uint8_t bytes[2240]{};uint32_t at=0;};
static PushAssembly* pushes=nullptr;
static void noticeFor(const ReceivedSms& sms,MmsNotice& out){
 if(!sms.binarySize)return;
 if(sms.parts==1){if(sms.port==2948&&!parseMmsNotice(sms.binary,sms.binarySize,out))out={};return;}
 if(!pushes||sms.parts>16||(sms.port&&sms.port!=2948))return;
 PushAssembly* a=nullptr;for(unsigned i=0;i<4;++i)if(pushes[i].parts==sms.parts&&pushes[i].reference==sms.reference&&!strcmp(pushes[i].peer,sms.sender)&&uint32_t(millis()-pushes[i].at)<300000)a=pushes+i;
 if(!a){a=pushes;for(unsigned i=0;i<4;++i)if(!pushes[i].parts||pushes[i].at<a->at)a=pushes+i;*a={};a->parts=sms.parts;a->reference=sms.reference;snprintf(a->peer,sizeof(a->peer),"%s",sms.sender);}
 a->at=millis();a->mask|=1u<<(sms.part-1);a->sizes[sms.part-1]=sms.binarySize;memcpy(a->bytes+(sms.part-1)*140,sms.binary,sms.binarySize);
 if(a->mask==uint16_t((1u<<a->parts)-1)){uint8_t complete[2240];unsigned size=0;for(unsigned i=0;i<a->parts;++i){memcpy(complete+size,a->bytes+i*140,a->sizes[i]);size+=a->sizes[i];}if(!parseMmsNotice(complete,size,out))out={};}
}
static unsigned seenCount=0;
static uint32_t lineOffset=0;
static bool loadingState=false;
static File loading;
static String input;
static bool loaded=false,discard=false;
static uint32_t nextRead=0,seenNotice=0,pendingId=0;
char messagesStatus[80]="Starting inbox";
static const char* path="/hackerphone/messages/history.jsonl";
static const char* statePath="/hackerphone/messages/read.jsonl";
static void status(const char* s){snprintf(messagesStatus,sizeof(messagesStatus),"%s",s);}
bool messagesReady(){return book&&loaded;}
unsigned messagesCount(){return index.count();}
uint32_t messagesRevision(){return index.revision();}
const MessageSummary* messageAt(unsigned i){return index.at(i);}
static bool decode(const String& row,ChatMessage& m){
 StaticJsonDocument<3072> d;if(deserializeJson(d,row))return false;
 const char *peer=d["peer"]|"",*body=d["text"]|"",*time=d["time"]|"",*mms=d["mms"]|"";
 unsigned state=d["state"]|0,part=d["part"]|1,parts=d["parts"]|1;
 if(!d["id"].is<uint32_t>()||!*peer||strlen(peer)>=48||strlen(body)>=641||strlen(time)>=24||strlen(mms)>=384||state>unsigned(Outcome::Uncertain)||!part||part>parts||parts>255)return false;
 m={};m.id=d["id"];m.outgoing=d["out"]|false;m.unread=!m.outgoing&&(d["unread"]|false);
 m.status=state==unsigned(Outcome::Pending)?Outcome::Uncertain:Outcome(state);m.part=part;m.parts=parts;
 snprintf(m.peer,sizeof(m.peer),"%s",peer);snprintf(m.text,sizeof(m.text),"%s",body);snprintf(m.time,sizeof(m.time),"%s",time);
 if(mintMmsUrl(mms))snprintf(m.mmsLocation,sizeof(m.mmsLocation),"%s",mms);return true;
}
bool messageRead(unsigned i,ChatMessage& out){
 const auto* e=index.at(i);if(!e||!loaded)return false;
 if(ram){out=ram[i];return true;}
 if(fileBusy()){status("SD upload busy; try again");return false;}
 File f=SD.open(path);if(!f||!f.seek(e->offset)){f.close();status("Cannot open SD message");return false;}
 String row;bool complete=false;
 while(f.available()&&row.length()<8192){char c=f.read();if(c=='\n'){complete=true;break;}if(c!='\r')row+=c;}f.close();
 if(!complete||!decode(row,out)||out.id!=e->id||out.outgoing!=e->outgoing){status("Cannot read SD message");return false;}
 out.status=e->status;out.unread=e->unread;return true;
}
bool messageMarkRead(uint32_t id,bool outgoing){
 int i=index.find(id,outgoing);if(i<0)return false;if(!index.at(i)->unread)return true;
 if(ram){ram[i].unread=false;index.markRead(id,outgoing);return true;}
 if(fileBusy())return false;
 File f=SD.open(statePath,FILE_APPEND);if(!f||f.size()>=MaxStateLog){f.close();status("Cannot save read status");return false;}
 char row[80];int n=snprintf(row,sizeof(row),"\n{\"id\":%lu,\"out\":%s,\"read\":true}\n",(unsigned long)id,outgoing?"true":"false");
 bool ok=f.write(reinterpret_cast<const uint8_t*>(row),n)==size_t(n);f.flush();f.close();
 if(ok)index.markRead(id,outgoing);else status("Cannot save read status");return ok;
}
static void remember(const ChatMessage& m,uint32_t offset){
 if(!m.outgoing&&seen&&seenCount<16384){bool found=false;for(unsigned i=0;i<seenCount;++i)if(seen[i]==m.id)found=true;if(!found)seen[seenCount++]=m.id;}
 if(ram){int slot=index.find(m.id,m.outgoing);if(slot<0){if(index.count()==RamCapacity){memmove(ram,ram+1,(RamCapacity-1)*sizeof(*ram));slot=RamCapacity-1;}else slot=index.count();}ram[slot]=m;}
 index.remember(m,offset);
}
static bool save(const ChatMessage& m){
 if(ram){remember(m,0);status("SD missing: messages in RAM");return true;}
 if(fileBusy()){status("SD upload busy; try again");return false;}
 SD.mkdir("/hackerphone");SD.mkdir("/hackerphone/messages");File f=SD.open(path,FILE_APPEND);
 if(!f||f.size()>=MaxLog){f.close();status("Message archive full / SD error");return false;}
 StaticJsonDocument<3072> d;d["unread"]=m.unread;d["id"]=m.id;d["peer"]=m.peer;d["time"]=m.time;d["text"]=m.text;d["out"]=m.outgoing;d["state"]=unsigned(m.status);d["part"]=m.part;d["parts"]=m.parts;d["mms"]=m.mmsLocation;
 uint32_t offset=f.size()+1;String row;serializeJson(d,row);bool ok=!d.overflowed()&&f.print('\n')==1&&f.print(row)==row.length()&&f.print('\n')==1;f.flush();f.close();
 if(ok){remember(m,offset);status("Saved on SD");}else status("Message save failed");return ok;
}
struct InboxSink:SmsSink {void received(const ReceivedSms& sms)override{
 if(!messagesReady())return;MmsNotice notice;noticeFor(sms,notice);bool known=false;for(unsigned i=0;i<seenCount;++i)if(seen[i]==sms.fingerprint)known=true;
 if(known){if(!*notice.location)return;bool update=false;for(unsigned i=0;i<index.count();++i)if(!book[i].outgoing&&book[i].id==sms.fingerprint){if(book[i].photo&&sameMessagePeer(book[i].peer,*notice.sender?notice.sender:sms.sender))return;update=true;}if(!update)return;}
 if(seenCount>=16384){status("Archive index full");return;}
 ChatMessage m;m.unread=true;int existing=index.find(sms.fingerprint,false);if(existing>=0)m.unread=book[existing].unread;m.id=sms.fingerprint;snprintf(m.peer,sizeof(m.peer),"%s",*notice.sender?notice.sender:sms.sender);snprintf(m.time,sizeof(m.time),"%s",sms.timestamp);snprintf(m.text,sizeof(m.text),"%s",sms.text);m.part=sms.part;m.parts=sms.parts;snprintf(m.mmsLocation,sizeof(m.mmsLocation),"%s",notice.location);if(*notice.location)snprintf(m.text,sizeof(m.text),"Photo message. Choose Download photo to save it to your SD card.");
 // Preserve binary notifications locally for the separate MMS client; never
 // interpret an arbitrary message as an executable file or open its URLs.
 if(sms.binarySize&&mp24::cardReady&&!fileBusy()){
   SD.mkdir("/hackerphone");SD.mkdir("/hackerphone/messages");char name[96];snprintf(name,sizeof(name),"/hackerphone/messages/push-%08lx-%u.bin",(unsigned long)m.id,sms.part);
   if(!SD.exists(name)){File f=SD.open(name,FILE_WRITE);if(f){f.write(sms.binary,sms.binarySize);f.flush();f.close();}}
 }
 save(m);
}};static InboxSink sink;
void messagesBegin(){
 pushes=static_cast<PushAssembly*>(ps_calloc(4,sizeof(PushAssembly)));
 book=static_cast<MessageSummary*>(ps_calloc(MessageIndex::Capacity,sizeof(MessageSummary)));seen=static_cast<uint32_t*>(ps_calloc(16384,sizeof(uint32_t)));
 if(!mp24::cardReady)ram=static_cast<ChatMessage*>(ps_calloc(RamCapacity,sizeof(ChatMessage)));
 if(!book||!seen||(!mp24::cardReady&&!ram)){free(book);free(seen);free(ram);book=nullptr;seen=nullptr;ram=nullptr;status("No memory for chats");return;}
 index.begin(book,ram?RamCapacity:MessageIndex::Capacity);
 if(mp24::cardReady)loading=SD.open(path);loaded=!loading;
 status(loading?"Loading SD messages":mp24::cardReady?"Inbox ready":"SD missing: messages in RAM");
}
static void loadLine(){
 if(loadingState){StaticJsonDocument<192> d;if(!deserializeJson(d,input)&&d["id"].is<uint32_t>()&&(d["read"]|false))index.markRead(d["id"],d["out"]|false);}
 else {ChatMessage m;if(decode(input,m))remember(m,lineOffset);}
 input="";
}
Request messageSend(PhoneCore& phone,const char* to,const char* text,uint32_t now){
 if(!messagesReady()||pendingId)return Request::Busy;SmsPdu pdu;auto result=encodeSms(to,text,pdu);if(result!=Request::Accepted)return result;
 if(phone.busy()||phone.state().phonePriority())return Request::Busy;
 ChatMessage m;do{m.id=esp_random();}while(!m.id||index.find(m.id,true)>=0);m.outgoing=true;m.status=Outcome::Pending;snprintf(m.peer,sizeof(m.peer),"%s",to);snprintf(m.text,sizeof(m.text),"%s",text);snprintf(m.time,sizeof(m.time),"Outgoing SMS");
 if(!save(m))return Request::TransportError;result=phone.sendSms(to,text,now);
 if(result==Request::Accepted)pendingId=m.id;else{m.status=Outcome::Failed;save(m);}return result;
}
void messagesTick(PhoneCore& phone,uint32_t now,bool readInbox){
 if(!book)return;phone.smsSink(&sink);
 if(!loaded){if(phone.state().phonePriority()||fileBusy())return;uint32_t start=millis();for(unsigned budget=0;budget<2048&&millis()-start<4;++budget){int c=loading.read();if(c<0){loading.close();input="";discard=false;lineOffset=0;
 if(!loadingState){loadingState=true;loading=SD.open(statePath);if(loading)break;}
 loaded=true;status("Inbox ready");break;}if(c=='\n'){if(!discard)loadLine();input="";discard=false;lineOffset=loading.position();}else if(c!='\r'&&!discard){if(input.length()<8192)input+=char(c);else{input="";discard=true;}}}return;}
 if(pendingId&&phone.state().smsOutcome!=Outcome::Pending){for(unsigned i=0;i<index.count();++i)if(book[i].id==pendingId&&book[i].outgoing){ChatMessage m;if(messageRead(i,m)){m.status=phone.state().smsOutcome;if(save(m))pendingId=0;}break;}}
 if(readInbox&&!phone.state().phonePriority()&&!phone.busy()&&!fileBusy()&&phone.state().sim==Sim::Ready&&(int32_t(now-nextRead)>=0||seenNotice!=phone.state().inboxNotifications)){
   if(phone.readInbox(now)==Request::Accepted){nextRead=now+60000;seenNotice=phone.state().inboxNotifications;}
 }
}
}

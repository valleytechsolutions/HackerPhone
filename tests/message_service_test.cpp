#include "mp24_board.h"
#include "file_service.h"
#include "message_service.h"
#include <assert.h>
#include <ArduinoJson.h>
using namespace hackerphone;
struct Transport:AtTransport {std::string sent;bool write(const char* p,size_t n)override{sent.append(p,n);return true;}};
static const char* history="/hackerphone/messages/history.jsonl";
static std::string row(unsigned id,bool outgoing=false,bool unread=false,const char* body="Stored text"){
 StaticJsonDocument<2048> d;d["id"]=id;d["peer"]="5550100101";d["time"]="26/10/25,12:30:00+00";d["text"]=body;d["out"]=outgoing;d["state"]=outgoing?1:0;d["part"]=1;d["parts"]=1;d["unread"]=unread;
 std::string out;serializeJson(d,out);return out+"\n";
}
int main(int argc,char** argv){
 Transport transport;PhoneCore phone(transport);std::string mode=argc>1?argv[1]:"load";
 std::string input="\n";for(unsigned i=1;i<=1200;++i)input+=row(i,false,i>1198);
 input+="{bad json}\n";input+=row(1300,true);input+="{\"id\":99999"; // Torn last row must be ignored.
 SD.seed(history,input);SD.seed("/hackerphone/messages/read.jsonl","\n{\"id\":1199,\"read\":true}\n{\"id\":1200");
 if(mode=="ram")mp24::cardReady=false;
 messagesBegin();for(unsigned i=0;i<100000&&!messagesReady();++i)messagesTick(phone,i,false);
 assert(messagesReady());
 if(mode=="ram"){assert(!messagesCount());printf("PASS message service: SD absent, ready for RAM fallback\n");return 0;}
 assert(messagesCount()==1024);assert(messageAt(0)->id==178);assert(messageAt(1023)->id==1300&&messageAt(1023)->status==Outcome::Uncertain);
 assert(!messageAt(1021)->unread&&messageAt(1022)->unread);
 assert(*SD.files[history]==input); // Loading never rewrites the owner's archive.
 ChatMessage m;assert(messageRead(0,m)&&m.id==178&&!strcmp(m.text,"Stored text"));
 assert(messageRead(1023,m)&&m.outgoing&&m.status==Outcome::Uncertain);
 fakeFileBusy=true;assert(!messageRead(0,m)&&!messageMarkRead(1200,false));fakeFileBusy=false;
 SD.allowance=9;assert(!messageMarkRead(1200,false)&&messageAt(1022)->unread);SD.allowance=~size_t(0);
 assert(messageMarkRead(1200,false)&&!messageAt(1022)->unread);assert(*SD.files[history]==input);
 assert(messageRead(1022,m)&&!m.unread);
 assert(!messageRead(1024,m));
 printf("PASS actual message service: legacy JSONL, 1,201 messages, lazy body reads, malformed/torn records, read journal, failed writes, no archive rewrite\n");
}

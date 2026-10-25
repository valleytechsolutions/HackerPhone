#pragma once
#include "phone_core.h"
namespace hackerphone {
struct ChatMessage {uint32_t id=0;char peer[48]{},time[24]{},text[641]{},mmsLocation[384]{};uint8_t part=1,parts=1;bool outgoing=false;Outcome status=Outcome::None;};
void messagesBegin();
void messagesTick(PhoneCore& phone,uint32_t now,bool readInbox=true);
bool messagesReady();
unsigned messagesCount();
const ChatMessage* messageAt(unsigned index);
bool sameMessagePeer(const char* a,const char* b);
Request messageSend(PhoneCore& phone,const char* to,const char* text,uint32_t now);
extern char messagesStatus[80];
}

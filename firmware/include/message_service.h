#pragma once
#include "phone_memory.h"
namespace hackerphone {
void messagesBegin();
void messagesTick(PhoneCore& phone,uint32_t now,bool readInbox=true);
bool messagesReady();
unsigned messagesCount();
uint32_t messagesRevision();
const MessageSummary* messageAt(unsigned index);
bool messageRead(unsigned index,ChatMessage& out);
bool messageMarkRead(uint32_t id,bool outgoing);
Request messageSend(PhoneCore& phone,const char* to,const char* text,uint32_t now);
extern char messagesStatus[80];
}

#pragma once
#include "phone_core.h"
namespace hackerphone {
struct MmsStatus {bool busy=false,success=false;uint32_t id=0,bytes=0,expected=0,elapsedMs=0;int http=0;unsigned photos=0;char message[80]="No photo download",path[112]{};};
MmsStatus mmsStatus();
bool mmsStart(PhoneCore& phone,uint32_t id,const char* location);
void mmsTick(const PhoneState& phone);
void mmsCancel();
}

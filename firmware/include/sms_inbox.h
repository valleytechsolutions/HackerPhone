#pragma once
#include <stdint.h>
#include <stddef.h>
namespace hackerphone {
struct ReceivedSms {
  char sender[48]{},timestamp[24]{},text[641]{};
  uint8_t binary[140]{};
  uint16_t binarySize=0,port=0,reference=0;
  uint8_t part=1,parts=1;
  uint32_t fingerprint=0;
};
// SMS-DELIVER only. Rejects malformed/unsupported DCS, UDH and UTF-16.
bool decodeReceivedSms(const char* hex,ReceivedSms& out);
uint32_t smsFingerprint(const void* data,size_t size);
struct SmsSink {virtual ~SmsSink()=default;virtual void received(const ReceivedSms& sms)=0;};
}

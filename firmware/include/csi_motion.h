#pragma once
#include <stddef.h>
#include <stdint.h>
namespace hackerphone {
// Independent LLTF amplitude-change model, not Marauder's model or classifier.
class CsiMotion {
 public:
  void reset(){*this=CsiMotion{};}
  bool sample(const int8_t* iq,size_t size,const uint8_t mac[6],uint8_t channel,uint8_t format,uint32_t now);
  bool fresh(uint32_t now) const{return samples&&uint32_t(now-last)<3000;}
  bool calibrated=false;
  uint32_t samples=0,last=0;
  uint8_t source[6]{},channel=0,format=0;
  float score=0;
 private:
  float baseline_[62]{};
  uint32_t started_=0;
};
}

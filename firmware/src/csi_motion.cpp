#include "csi_motion.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
namespace hackerphone {
bool CsiMotion::sample(const int8_t* iq,size_t n,const uint8_t mac[6],uint8_t ch,uint8_t fmt,uint32_t now){
  if(!iq||!mac||n!=128||ch<1||ch>11||fmt>1||(mac[0]&1))return false;
  if(samples&&(memcmp(source,mac,6)||ch!=channel||fmt!=format))return false;
  float values[62],sum=0;
  // Always skip the first four bytes, including when first_word_invalid is set.
  for(unsigned i=0;i<62;++i){values[i]=float(abs(int(iq[4+i*2]))+abs(int(iq[5+i*2])));sum+=values[i];}
  if(sum<62)return false;
  if(!samples){memcpy(source,mac,6);channel=ch;format=fmt;started_=now;}
  ++samples;last=now;for(float& v:values)v/=sum;
  if(!calibrated){for(unsigned i=0;i<62;++i)baseline_[i]+=(values[i]-baseline_[i])/float(samples);if(samples>=32&&uint32_t(now-started_)>=4000)calibrated=true;return true;}
  float distance=0;for(unsigned i=0;i<62;++i)distance+=fabsf(values[i]-baseline_[i]);
  // Total variation distance in percent; uniform receive gain cancels out.
  score=.8f*score+.2f*fminf(100.f,50.f*distance);return true;
}
}

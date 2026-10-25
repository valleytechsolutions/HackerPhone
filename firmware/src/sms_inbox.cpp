#include "sms_inbox.h"
#include <string.h>
#include <stdio.h>
namespace hackerphone {
uint32_t smsFingerprint(const void* data,size_t size){uint32_t crc=~0u;auto p=static_cast<const uint8_t*>(data);while(size--){crc^=*p++;for(unsigned i=0;i<8;++i)crc=(crc>>1)^(0xedb88320u&uint32_t(-int(crc&1)));}return ~crc;}
namespace {
bool utf8(char* out,size_t cap,size_t& used,uint32_t c){
 if(c>0x10ffff||(c>=0xd800&&c<=0xdfff))return false;
 if(c<32&&c!=10&&c!=13)c=' ';if(c==13)c=10;
 unsigned n=c<128?1:c<2048?2:c<65536?3:4;if(used+n>=cap)return false;
 if(n==1)out[used++]=char(c);else{out[used++]=char((n==2?0xc0:n==3?0xe0:0xf0)|(c>>(6*(n-1))));for(int i=int(n)-2;i>=0;--i)out[used++]=char(0x80|((c>>(i*6))&63));}out[used]=0;return true;
}
uint32_t gsm(uint8_t c){
 static const uint16_t low[]={64,163,36,165,232,233,249,236,242,199,10,216,248,13,197,229,916,95,934,915,923,937,928,936,931,920,926,27,198,230,223,201};
 if(c<32)return low[c];switch(c){case 36:return 164;case 64:return 161;case 91:return 196;case 92:return 214;case 93:return 209;case 94:return 220;case 95:return 167;case 96:return 191;case 123:return 228;case 124:return 246;case 125:return 241;case 126:return 252;case 127:return 224;default:return c;}
}
bool septets(const uint8_t* bytes,size_t n,size_t bit,unsigned count,char* out,size_t cap){size_t used=0;bool escape=false;for(unsigned i=0;i<count;++i,bit+=7){if(bit+7>n*8)return false;unsigned value=bytes[bit/8]>>(bit%8);if(bit%8>1)value|=unsigned(bytes[bit/8+1])<<(8-bit%8);uint8_t c=value&127;uint32_t cp;
 if(escape){switch(c){case 10:cp=10;break;case 20:cp='^';break;case 40:cp='{';break;case 41:cp='}';break;case 47:cp='\\';break;case 60:cp='[';break;case 61:cp='~';break;case 62:cp=']';break;case 64:cp='|';break;case 101:cp=8364;break;default:return false;}escape=false;}
 else if(c==27){escape=true;continue;}else cp=gsm(c);if(!utf8(out,cap,used,cp))return false;}return !escape;}
int nib(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
int bcd(uint8_t c){return (c&15)>9||(c>>4)>9?-1:(c&15)*10+(c>>4);}
}
bool decodeReceivedSms(const char* hex,ReceivedSms& out){
 out={};if(!hex)return false;size_t len=strlen(hex);if(len<2||len>384||len%2)return false;uint8_t bytes[192]{};size_t n=len/2;
 for(size_t i=0;i<n;++i){int a=nib(hex[i*2]),b=nib(hex[i*2+1]);if(a<0||b<0)return false;bytes[i]=uint8_t(a*16+b);}
 size_t p=1u+bytes[0];if(p+3>n)return false;uint8_t first=bytes[p++];if((first&3)!=0)return false;
 unsigned digits=bytes[p++];uint8_t type=bytes[p++];size_t addressBytes=(digits+1)/2;if(!digits||digits>40||p+addressBytes+10>n)return false;
 if((type&0x70)==0x50){if(!septets(bytes+p,addressBytes,0,digits*4/7,out.sender,sizeof(out.sender)))return false;}
 else {if(digits>20)return false;unsigned j=0;if((type&0x70)==0x10)out.sender[j++]='+';for(unsigned i=0;i<digits;++i){unsigned d=(bytes[p+i/2]>>(i%2*4))&15;if(d>9)return false;out.sender[j++]=char('0'+d);}out.sender[j]=0;}
 p+=addressBytes;++p;uint8_t dcs=bytes[p++];unsigned alphabet;
 if((dcs&0xc0)==0){if(dcs&0x20)return false;alphabet=(dcs>>2)&3;}
 else if((dcs&0xf0)==0xf0)alphabet=dcs&4?1:0;
 else if((dcs&0xf0)==0xc0||(dcs&0xf0)==0xd0)alphabet=0;
 else if((dcs&0xf0)==0xe0)alphabet=2;else return false;
 if(alphabet==3)return false;
 int t[6];for(unsigned i=0;i<6;++i){t[i]=bcd(bytes[p+i]);if(t[i]<0)return false;}
 if(t[1]<1||t[1]>12||t[2]<1||t[2]>31||t[3]>23||t[4]>59||t[5]>59)return false;
 snprintf(out.timestamp,sizeof(out.timestamp),"%02d-%02d-%02d %02d:%02d:%02d",t[0],t[1],t[2],t[3],t[4],t[5]);p+=7;
 unsigned udl=bytes[p++];size_t dataBytes=alphabet==0?(udl*7+7)/8:udl;if(dataBytes>140||p+dataBytes!=n)return false;const uint8_t* data=bytes+p;size_t header=0;
 if(first&64){if(!dataBytes)return false;header=size_t(data[0])+1;if(header>dataBytes)return false;for(size_t q=1;q<header;){if(q+2>header)return false;uint8_t id=data[q++],size=data[q++];if(q+size>header)return false;
   if(id==0&&size==3){out.reference=data[q];out.parts=data[q+1];out.part=data[q+2];}
   else if(id==8&&size==4){out.reference=uint16_t(data[q]*256+data[q+1]);out.parts=data[q+2];out.part=data[q+3];}
   else if(id==5&&size==4)out.port=uint16_t(data[q]*256+data[q+1]);
   else if(id==4&&size==2)out.port=data[q];
   else if(id==0x24||id==0x25)return false; // National tables need a real decoder.
   q+=size;}
 }
 if(!out.parts||!out.part||out.part>out.parts)return false;
 if(alphabet==0){unsigned skip=(header*8+6)/7;if(udl<skip||!septets(data,dataBytes,skip*7,udl-skip,out.text,sizeof(out.text)))return false;}
 else if(alphabet==1){out.binarySize=dataBytes-header;memcpy(out.binary,data+header,out.binarySize);snprintf(out.text,sizeof(out.text),out.port==2948?"Picture message notification":"Binary SMS (saved locally)");}
 else {if((dataBytes-header)%2)return false;size_t used=0;for(size_t i=header;i<dataBytes;i+=2){uint32_t cp=data[i]*256+data[i+1];if(cp>=0xd800&&cp<=0xdbff){if(i+3>=dataBytes)return false;uint32_t lo=data[i+2]*256+data[i+3];if(lo<0xdc00||lo>0xdfff)return false;cp=0x10000+((cp-0xd800)<<10)+(lo-0xdc00);i+=2;}if(!utf8(out.text,sizeof(out.text),used,cp))return false;}}
 out.fingerprint=smsFingerprint(bytes,n);return true;
}
}

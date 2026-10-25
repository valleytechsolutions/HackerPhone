#include "mms_format.h"
#include <string.h>
#include <stdio.h>
namespace hackerphone {
bool parseMmsRange(const char* value,size_t& first,size_t& last,size_t& total){
 if(!value||strncmp(value,"bytes ",6))return false;const char* p=value+6;size_t parts[3]{};
 for(unsigned i=0;i<3;++i){if(*p<'0'||*p>'9')return false;while(*p>='0'&&*p<='9'){if(parts[i]>MmsMaxBytes/10)return false;parts[i]=parts[i]*10+(*p++-'0');if(parts[i]>MmsMaxBytes)return false;}if(i<2&&*p++!=(i==0?'-':'/'))return false;}
 if(*p||!parts[2]||parts[0]>parts[1]||parts[1]>=parts[2])return false;first=parts[0];last=parts[1];total=parts[2];return true;
}
namespace {
bool uintvar(const uint8_t* b,size_t n,size_t& p,size_t& out){out=0;for(unsigned i=0;i<5&&p<n;++i){uint8_t c=b[p++];if(out>0xffffff)return false;out=(out<<7)|(c&127);if(!(c&128))return true;}return false;}
bool value(const uint8_t* b,size_t n,size_t& p,size_t& begin,size_t& length){if(p>=n)return false;uint8_t c=b[p++];if(c<=31){length=c;if(c==31&&!uintvar(b,n,p,length))return false;begin=p;if(length>n-p)return false;p+=length;return true;}begin=p-1;if(c>=128){length=1;return true;}while(p<n&&b[p])++p;if(p>=n)return false;length=++p-begin;return true;}
bool textValue(const uint8_t* b,size_t n,char* out,size_t cap){if(n&&b[0]==127){++b;--n;}if(!n||b[n-1]!=0||n>cap)return false;for(size_t i=0;i+1<n;++i)if(b[i]<32||b[i]>126)return false;memcpy(out,b,n);return true;}
int media(const uint8_t* b,size_t n){if(!n)return -1;size_t p=0,start=0,length=0;if(b[0]<=31){if(!value(b,n,p,start,length)||!length)return -1;b+=start;n=length;}if(b[0]&128)return b[0]&127;const char* types[]={"image/jpeg","image/png","application/vnd.wap.multipart.related","application/vnd.wap.multipart.mixed","application/vnd.wap.mms-message"};const int codes[]={30,32,51,35,62};for(unsigned i=0;i<5;++i)if(n>strlen(types[i])&&!memcmp(b,types[i],strlen(types[i])+1))return codes[i];return -1;}
}
bool mintMmsUrl(const char* s){if(!s||strlen(s)>=384)return false;const char* host=!strncmp(s,"http://",7)?s+7:!strncmp(s,"https://",8)?s+8:nullptr;if(!host)return false;const char* path=strchr(host,'/');if(!path||!path[1])return false;size_t len=path-host;const char* allowed[]={"wholesale.mmsmvno.com","mms.msg.eng.t-mobile.com","mtc.t-mobile.com"};bool ok=false;for(auto h:allowed)if(strlen(h)==len&&!memcmp(h,host,len))ok=true;if(!ok)return false;for(const char* p=path;*p;++p)if(uint8_t(*p)<=32||uint8_t(*p)>126||*p=='\\'||*p=='#')return false;return true;}
bool parseMmsNotice(const uint8_t* b,size_t n,MmsNotice& out){out={};if(!b||n<5||n>4096||b[1]!=6)return false;size_t p=2,headers=0;if(!uintvar(b,n,p,headers)||headers>n-p||!headers||media(b+p,headers)!=62)return false;p+=headers;bool type=false;
 while(p<n){uint8_t tag=b[p++];if(tag<128)return false;size_t start,len;if(!value(b,n,p,start,len))return false;if(tag==0x8c){if(len!=1||b[start]!=0x82)return false;type=true;}else if(tag==0x83){if(!textValue(b+start,len,out.location,sizeof(out.location)))return false;}else if(tag==0x98){if(!textValue(b+start,len,out.transaction,sizeof(out.transaction)))return false;}else if(tag==0x89&&len>2&&b[start]==0x80){char address[64]{};if(textValue(b+start+1,len-1,address,sizeof(address))){char* type=strstr(address,"/TYPE=PLMN");if(type)*type=0;const char* digits=*address=='+'?address+1:address;size_t count=strlen(digits);if(count>=3&&count<=20&&strspn(digits,"0123456789")==count)snprintf(out.sender,sizeof(out.sender),"%s",address);}}}
 return type&&*out.transaction&&mintMmsUrl(out.location);
}
bool parseMmsPhotos(const uint8_t* b,size_t n,MmsPhoto out[8],unsigned& count){count=0;if(!b||!out||n>MmsMaxBytes)return false;size_t p=0;bool retrieve=false,multipart=false;
 while(p<n){uint8_t tag=b[p++];if(tag<128)return false;size_t start,len;if(!value(b,n,p,start,len))return false;if(tag==0x8c){if(len!=1||b[start]!=0x84)return false;retrieve=true;}if(tag==0x84){int type=media(b+start,len);multipart=type==35||type==51;break;}}
 if(!retrieve||!multipart)return false;size_t entries;if(!uintvar(b,n,p,entries)||!entries||entries>32)return false;
 for(size_t i=0;i<entries;++i){size_t headers,length;if(!uintvar(b,n,p,headers)||!uintvar(b,n,p,length)||!headers||headers>2048||headers>n-p)return false;int type=media(b+p,headers);p+=headers;if(length>n-p)return false;
  // Some MMSC responses label a PNG attachment as image/jpeg. Use the actual
  // signature for the saved extension, while accepting only image MIME parts.
  bool image=type==30||type==32;
  bool jpg=image&&length>=4&&b[p]==255&&b[p+1]==216&&b[p+length-2]==255&&b[p+length-1]==217;
  bool png=image&&length>=8&&!memcmp(b+p,"\x89PNG\r\n\x1a\n",8);
  if((jpg||png)&&count<8)out[count++]={p,length,jpg};p+=length;
 }return p==n&&count>0;
}
}

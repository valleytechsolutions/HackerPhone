#include "wallpaper_service.h"
#include "mp24_board.h"
#include "mp24_display.h"
#include "storage_service.h"
#include "capture_format.h"
#include "device_controls.h"
#include "logo_assets.h"
#include "sms_inbox.h"
#include <jpeg_decoder.h>
#include <PNGdec.h>
#include <new>
namespace hackerphone {
static unsigned mode=0,count=0;
static uint16_t* pixels=nullptr;
static String paths[24],chosen;
static uint32_t touch=0;
unsigned wallpaperMode(){return mode;}
const char* wallpaperSelectedPath(){return chosen.c_str();}
unsigned wallpaperCount(){return count+2;}
String wallpaperName(unsigned i){return i==0?"Matrix rain + VTS":i==1?"Theme logo":i<count+2?paths[i-2].substring(paths[i-2].lastIndexOf('/')+1):"";}
void wallpaperList(){count=0;if(!mp24::cardReady)return;File dir=SD.open("/hackerphone/wallpapers");if(!dir)return;while(count<24){File f=dir.openNextFile();if(!f)break;String name=f.name();if(!f.isDirectory()&&name.endsWith(".hpw")&&f.size()==WallpaperBytes){name=name.substring(name.lastIndexOf('/')+1);paths[count++]=String("/hackerphone/wallpapers/")+name;}f.close();}dir.close();}
static bool load(const char* path){
 if(!mp24::cardReady||!path||!safeSdPath(path)||strncmp(path,"/hackerphone/wallpapers/",24)||strlen(path)>140)return false;
 File f=SD.open(path);if(!f||f.size()!=WallpaperBytes){f.close();return false;}
 auto* data=static_cast<uint8_t*>(ps_malloc(WallpaperBytes));if(!data){f.close();return false;}bool ok=f.read(data,WallpaperBytes)==WallpaperBytes&&validWallpaper(data,WallpaperBytes);f.close();
 if(ok){if(!pixels)pixels=static_cast<uint16_t*>(ps_malloc(WallpaperBytes-16));if(!pixels)ok=false;else for(unsigned i=0;i<160*86;++i)pixels[i]=uint16_t(data[16+i*2]*256+data[17+i*2]);}free(data);return ok;
}
bool wallpaperApply(const char* path,Preferences& p){if(!load(path))return false;chosen=path;mode=2;p.putString("wallpath",chosen);p.putUChar("wallpaper",mode);return true;}
static uint16_t* photoPixels=nullptr;
static String openedPhoto;
struct PngPreview {
 PNG* decoder; uint16_t* target; uint16_t* row;
 unsigned width,height,dw,dh,nextRow=0;
};
static int pngLine(PNGDRAW* line){
 auto& ctx=*static_cast<PngPreview*>(line->pUser);
 if(line->iWidth!=int(ctx.width)||line->y<0||unsigned(line->y)>=ctx.height)return 0;
 if(ctx.nextRow<ctx.dh&&ctx.nextRow*ctx.height/ctx.dh==unsigned(line->y)){
   ctx.decoder->getLineAsRGB565(line,ctx.row,PNG_RGB565_LITTLE_ENDIAN,0);
   do {
     for(unsigned x=0;x<ctx.dw;++x)ctx.target[((86-ctx.dh)/2+ctx.nextRow)*160+(160-ctx.dw)/2+x]=ctx.row[x*ctx.width/ctx.dw];
     ++ctx.nextRow;
   }while(ctx.nextRow<ctx.dh&&ctx.nextRow*ctx.height/ctx.dh==unsigned(line->y));
 }
 if((line->y&31)==0)delay(1);
 return 1;
}
static bool decodePng(uint8_t* input,size_t size,uint16_t* target){
 // Decoder state includes its inflate window and two rows; keep it off the
 // small UI stack. Only one RGB565 row and the 160x86 preview are expanded.
 void* memory=ps_malloc(sizeof(PNG));if(!memory)return false;
 auto* png=new(memory) PNG();bool opened=png->openRAM(input,size,pngLine)==PNG_SUCCESS;
 unsigned width=opened?png->getWidth():0,height=opened?png->getHeight():0;
 bool ok=opened&&width&&height&&width<=4096&&height<=4096&&!png->isInterlaced()&&png->getBpp()<=8;
 auto* row=ok?static_cast<uint16_t*>(ps_malloc(width*2)):nullptr;ok=ok&&row;
 if(ok){
   unsigned dw=160,dh=86;
   if(width*86>height*160)dh=std::max(1u,height*160/width);else dw=std::max(1u,width*86/height);
   memset(target,0,160*86*2);PngPreview ctx{png,target,row,width,height,dw,dh};
   ok=png->decode(&ctx,PNG_CHECK_CRC)==PNG_SUCCESS&&ctx.nextRow==dh;
 }
 if(opened)png->close();free(row);png->~PNG();free(memory);return ok;
}
static bool decodePhoto(const char* path,bool crop,uint16_t* target,uint32_t& id){
 if(!target||!mp24::cardReady||!safeSdPath(path))return false;
 File f=SD.open(path);if(!f||f.isDirectory()||f.size()<4||f.size()>1024*1024){f.close();return false;}
 size_t size=f.size();auto* input=static_cast<uint8_t*>(ps_malloc(size));if(!input){f.close();return false;}
 bool ok=f.read(input,size)==int(size);f.close();id=ok?smsFingerprint(input,size):0;
 if(ok&&size>=8&&!memcmp(input,"\x89PNG\r\n\x1a\n",8)){
   ok=!crop&&decodePng(input,size,target);free(input);return ok;
 }
 esp_jpeg_image_cfg_t cfg{};cfg.indata=input;cfg.indata_size=size;cfg.out_format=JPEG_IMAGE_FORMAT_RGB565;esp_jpeg_image_output_t info{};
 if(ok)ok=esp_jpeg_get_image_info(&cfg,&info)==ESP_OK&&info.width&&info.height&&info.width<=4096&&info.height<=4096;
 for(unsigned scale=1;ok&&info.output_len>384*1024&&scale<=3;++scale){cfg.out_scale=esp_jpeg_image_scale_t(scale);ok=esp_jpeg_get_image_info(&cfg,&info)==ESP_OK;}
 auto* decoded=ok&&info.output_len<=384*1024?static_cast<uint8_t*>(ps_malloc(info.output_len)):nullptr;ok=ok&&decoded;
 if(ok){cfg.outbuf=decoded;cfg.outbuf_size=info.output_len;ok=esp_jpeg_decode(&cfg,&info)==ESP_OK&&info.width&&info.height&&size_t(info.width)*info.height*2<=cfg.outbuf_size;}
 free(input);
 if(ok){memset(target,0,160*86*2);unsigned sw=info.width,sh=info.height,dw=160,dh=86;
   if(crop){if(sw*86>sh*160)sw=sh*160/86;else sh=sw*86/160;}
   else if(sw*86>sh*160)dh=std::max(1u,sh*160/sw);else dw=std::max(1u,sw*86/sh);
   if(!sw||!sh)ok=false;else for(unsigned y=0;y<dh;++y)for(unsigned x=0;x<dw;++x){unsigned src=((info.height-sh)/2+y*sh/dh)*info.width+(info.width-sw)/2+x*sw/dw;target[((86-dh)/2+y)*160+(160-dw)/2+x]=reinterpret_cast<uint16_t*>(decoded)[src];}
 }free(decoded);return ok;
}
bool photoOpen(const char* path){
 auto* next=static_cast<uint16_t*>(ps_malloc(160*86*2));uint32_t id=0;
 if(!next||!decodePhoto(path,false,next,id)){free(next);return false;}
 free(photoPixels);photoPixels=next;openedPhoto=path;return true;
}
const char* photoPath(){return openedPhoto.c_str();}
void photoDraw(){if(photoPixels){mp24::frame.setSwapBytes(true);mp24::frame.pushImage(0,30,160,86,photoPixels);}}
bool messagePhotoPath(uint32_t id,char* path,size_t size){
 if(!mp24::cardReady||!path||size<80)return false;
 for(unsigned i=0;i<8;++i)for(const char* ext:{"jpg","png"}){snprintf(path,size,"/hackerphone/photos/mms-%08lx-%u.%s",(unsigned long)id,i,ext);if(SD.exists(path))return true;}
 *path=0;return false;
}
bool wallpaperFromJpeg(const char* path,Preferences& p){
 auto* converted=static_cast<uint16_t*>(ps_malloc(160*86*2));uint32_t id=0;bool ok=converted&&decodePhoto(path,true,converted,id);
 auto* output=ok?static_cast<uint8_t*>(ps_calloc(1,WallpaperBytes)):nullptr;ok=ok&&output;
 if(ok){memcpy(output,"HPW1",4);output[4]=160;output[6]=86;auto put=[&](unsigned at,uint32_t v){for(unsigned j=0;j<4;++j)output[at+j]=v>>(8*j);};put(8,WallpaperBytes-16);
   for(unsigned i=0;i<160*86;++i){output[16+i*2]=converted[i]>>8;output[17+i*2]=converted[i];}
   put(12,smsFingerprint(output+16,WallpaperBytes-16));SD.mkdir("/hackerphone");SD.mkdir("/hackerphone/wallpapers");char final[96],temp[104];snprintf(final,sizeof(final),"/hackerphone/wallpapers/photo-%08lx.hpw",(unsigned long)id);snprintf(temp,sizeof(temp),"%s.part",final);
   if(!SD.exists(final)){if(SD.exists(temp))ok=false;else{File file=SD.open(temp,FILE_WRITE);ok=file&&file.write(output,WallpaperBytes)==WallpaperBytes;file.flush();file.close();if(ok)ok=SD.rename(temp,final);if(!ok)SD.remove(temp);}}
   if(ok)ok=wallpaperApply(final,p);
 }free(converted);free(output);return ok;
}
bool wallpaperSelect(unsigned i,Preferences& p){if(i>=wallpaperCount())return false;if(i>=2)return wallpaperApply(paths[i-2].c_str(),p);mode=i;p.putUChar("wallpaper",mode);return true;}
void wallpaperBegin(Preferences& p){mode=p.getUChar("wallpaper",0);chosen=p.getString("wallpath","");if(mode>2||(mode==2&&!load(chosen.c_str())))mode=0;}
void wallpaperNudge(uint32_t now){touch=now;}
void wallpaperDraw(uint32_t now){
 auto& f=mp24::frame;if(mode==2&&pixels){f.setSwapBytes(true);f.pushImage(0,30,160,86,pixels);return;}if(mode!=0)return;
 f.fillRect(79,30,81,86,TFT_BLACK);
 const char* glyphs="0123456789ABCDEF:<>";uint32_t tick=now/130;
 for(unsigned column=0;column<13;++column){unsigned head=(tick*(1+column%3)+column*11)%20;for(unsigned row=0;row<10;++row){unsigned age=(head+20-row)%20;if(age>7)continue;uint16_t color=age==0?0xbff7:age<3?0x07e0:age<5?0x03e0:0x0180;if(touch&&uint32_t(now-touch)<600&&age<3)color=0xdfff;f.setTextColor(color,TFT_BLACK);char s[2]={glyphs[(tick/3+column*7+row*11)%18],0};f.drawString(s,80+column*6,31+row*8,1);}}
 // Pixel transparency leaves the rain visible around the existing VTS mark.
 unsigned h=56,w=vtsWidth*h/vtsHeight;int x0=79+(80-w)/2,y0=45;
 for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){uint16_t c=pgm_read_word(vtsPixels+(y*vtsHeight/h)*vtsWidth+x*vtsWidth/w);if(c&0xf79e)f.drawPixel(x0+x,y0+y,0xaff5);}
}
}

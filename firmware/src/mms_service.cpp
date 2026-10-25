#include "mms_service.h"
#include "mms_format.h"
#include "cellular_service.h"
#include "mp24_board.h"
#include "file_service.h"
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <net/if.h>
#include <atomic>
namespace hackerphone {
static MmsStatus status;
static SemaphoreHandle_t mutex=nullptr;
static std::atomic<bool> cancelled{false};
static char location[384];
struct ResponseHeaders {char range[96]{};};
static esp_err_t responseHeader(esp_http_client_event_t* event){
 if(event->event_id==HTTP_EVENT_ON_HEADER&&event->user_data&&event->header_key&&event->header_value&&!strcasecmp(event->header_key,"Content-Range"))snprintf(static_cast<ResponseHeaders*>(event->user_data)->range,96,"%s",event->header_value);
 return ESP_OK;
}
static void note(const char* s){xSemaphoreTake(mutex,portMAX_DELAY);snprintf(status.message,sizeof(status.message),"%s",s);xSemaphoreGive(mutex);}
static bool archiveMessage(const uint8_t* data,size_t size,uint32_t id){
 SD.mkdir("/hackerphone");SD.mkdir("/hackerphone/messages");char name[96],temp[104];snprintf(name,sizeof(name),"/hackerphone/messages/mms-%08lx.mms",(unsigned long)id);snprintf(temp,sizeof(temp),"%s.part",name);
 if(SD.exists(name))return true;if(SD.exists(temp))return false;File f=SD.open(temp,FILE_WRITE);bool ok=bool(f);
 for(size_t offset=0;ok&&offset<size;offset+=4096){size_t n=std::min<size_t>(4096,size-offset);ok=!cancelled&&f.write(data+offset,n)==n;vTaskDelay(1);}f.flush();f.close();
 if(ok)ok=!SD.exists(name)&&SD.rename(temp,name);if(!ok)SD.remove(temp);return ok;
}
MmsStatus mmsStatus(){if(mutex)xSemaphoreTake(mutex,portMAX_DELAY);auto s=status;if(mutex)xSemaphoreGive(mutex);return s;}
void mmsCancel(){cancelled=true;}
void mmsTick(const PhoneState& p){if(p.phonePriority())mmsCancel();}
static void worker(void*){
 uint8_t* data=nullptr;esp_http_client_handle_t client=nullptr;bool ok=false;unsigned photos=0;size_t size=0;char firstPath[112]{};uint32_t started=millis();
 do{
   while(!cellularStatus().connected&&!cancelled&&millis()-started<45000)vTaskDelay(pdMS_TO_TICKS(100));
   if(cancelled||!cellularStatus().connected){note("Cellular data unavailable / cancelled");break;}
   struct ifreq iface{};if(!cellularInterface(iface.ifr_name)){note("Cellular interface unavailable");break;}
   data=static_cast<uint8_t*>(ps_malloc(MmsMaxBytes));if(!data){note("Not enough memory for MMS");break;}
   bool complete=false,failed=false;size_t total=0;
   // A large MMS can outlast a carrier HTTP connection at the modem's UART rate.
   // Request bounded ranges; verify every offset and total before joining bytes.
   for(unsigned request=0;request<8&&!cancelled&&millis()-started<240000;++request){
     ResponseHeaders headers;esp_http_client_config_t cfg{};cfg.url=location;cfg.if_name=&iface;cfg.timeout_ms=15000;cfg.disable_auto_redirect=true;cfg.crt_bundle_attach=esp_crt_bundle_attach;cfg.buffer_size=1024;cfg.event_handler=responseHeader;cfg.user_data=&headers;
     client=esp_http_client_init(&cfg);if(!client){note("No HTTP client");failed=true;break;}
     esp_http_client_set_header(client,"Accept","application/vnd.wap.mms-message");esp_http_client_set_header(client,"User-Agent","HackerPhone/0.8");
     char range[64];snprintf(range,sizeof(range),"bytes=%lu-%lu",(unsigned long)size,(unsigned long)std::min<size_t>(MmsMaxBytes-1,size+256*1024-1));esp_http_client_set_header(client,"Range",range);
     if(esp_http_client_open(client,0)!=ESP_OK){note("MMS connection failed");failed=true;break;}
     int64_t expected=esp_http_client_fetch_headers(client);int http=esp_http_client_get_status_code(client);size_t first=0,last=0,full=0,begin=size;
     bool partial=http==206&&parseMmsRange(headers.range,first,last,full)&&first==size&&(!total||total==full);
     if((http!=200&&!partial)||(http==200&&size)||expected>MmsMaxBytes||(partial&&expected>0&&size_t(expected)!=last-first+1)){
       note(http==200&&size?"Download interrupted. Retry.":"MMS response rejected / over 1 MB");failed=true;break;
     }
     if(partial)total=full;else if(expected>0)total=expected;
     xSemaphoreTake(mutex,portMAX_DELAY);status.expected=total;status.http=http;xSemaphoreGive(mutex);note("Downloading photo message");
     size_t limit=partial?last+1:total?total:MmsMaxBytes;
     while(!cancelled&&size<limit&&millis()-started<240000){int n=esp_http_client_read(client,reinterpret_cast<char*>(data+size),std::min<size_t>(2048,limit-size));if(n<0)break;if(n==0){if(esp_http_client_is_complete_data_received(client))break;vTaskDelay(1);continue;}size+=n;xSemaphoreTake(mutex,portMAX_DELAY);status.bytes=size;xSemaphoreGive(mutex);}
     bool ended=esp_http_client_is_complete_data_received(client);esp_http_client_close(client);esp_http_client_cleanup(client);client=nullptr;
     if(ended&&(!expected||expected<0||size-begin==size_t(expected))&&(!partial||size==last+1)&&(!total||size==total)){complete=true;break;}
     if(size==begin||size>=MmsMaxBytes){failed=true;note("MMS connection incomplete");break;}
   }
   if(!complete||cancelled){if(!failed)note("MMS incomplete / cancelled");break;}
   if(!archiveMessage(data,size,status.id)){note("MMS archive SD write failed");break;}
   MmsPhoto parts[8];unsigned count=0;if(!parseMmsPhotos(data,size,parts,count)){note("Photo decoding failed");break;}
   SD.mkdir("/hackerphone");SD.mkdir("/hackerphone/photos");
   for(unsigned i=0;i<count&&!cancelled;++i){char final[112],temp[120];snprintf(final,sizeof(final),"/hackerphone/photos/mms-%08lx-%u.%s",(unsigned long)status.id,i,parts[i].jpeg?"jpg":"png");snprintf(temp,sizeof(temp),"%s.part",final);
     if(SD.exists(final)){File prior=SD.open(final);bool same=prior&&prior.size()==parts[i].size;uint8_t block[1024];for(size_t p=0;same&&p<parts[i].size;p+=sizeof(block)){size_t n=std::min<size_t>(sizeof(block),parts[i].size-p);same=!cancelled&&prior.read(block,n)==n&&!memcmp(block,data+parts[i].offset+p,n);vTaskDelay(1);}prior.close();if(!same)break;if(!photos)snprintf(firstPath,sizeof(firstPath),"%s",final);++photos;continue;}
     if(SD.exists(temp))break;File f=SD.open(temp,FILE_WRITE);bool saved=bool(f);
     for(size_t p=0;saved&&p<parts[i].size;p+=2048){size_t n=std::min<size_t>(2048,parts[i].size-p);saved=!cancelled&&f.write(data+parts[i].offset+p,n)==n;vTaskDelay(1);}f.flush();f.close();
     if(saved&&!SD.exists(final)&&SD.rename(temp,final)){if(!photos)snprintf(firstPath,sizeof(firstPath),"%s",final);++photos;}else{SD.remove(temp);break;}
   }ok=!cancelled&&photos==count;note(ok?"Photos saved to SD":"Partial save / cancelled; check SD");
 }while(false);
 if(client){esp_http_client_close(client);esp_http_client_cleanup(client);}free(data);
 xSemaphoreTake(mutex,portMAX_DELAY);status.success=ok;status.photos=photos;status.elapsedMs=millis()-started;snprintf(status.path,sizeof(status.path),"%s",firstPath);status.busy=false;xSemaphoreGive(mutex);vTaskDelete(nullptr);
}
bool mmsStart(PhoneCore& phone,uint32_t id,const char* url){
 if(!mintMmsUrl(url)||!mp24::cardReady||fileBusy()||phone.state().phonePriority()||mmsStatus().busy)return false;
 if(!mutex)mutex=xSemaphoreCreateMutex();if(!mutex)return false;
 if(!cellularStatus().connected&&!cellularStart(phone)){note("Start LTE data in Cellular settings");return false;}
 snprintf(location,sizeof(location),"%s",url);cancelled=false;xSemaphoreTake(mutex,portMAX_DELAY);status={};status.busy=true;status.id=id;snprintf(status.message,sizeof(status.message),"Waiting for LTE data");xSemaphoreGive(mutex);
 if(xTaskCreate(worker,"hp-mms",8192,nullptr,1,nullptr)==pdPASS)return true;
 xSemaphoreTake(mutex,portMAX_DELAY);status.busy=false;xSemaphoreGive(mutex);note("Photo worker unavailable");return false;
}
}

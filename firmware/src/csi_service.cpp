#include "csi_service.h"
#include "radio_service.h"
#include <Arduino.h>
#include <esp_wifi.h>
#include <atomic>
namespace hackerphone {
CsiMotion csiMotion;
namespace {
struct Sample {int8_t iq[128];uint8_t mac[6],channel,format;uint32_t at;};
QueueHandle_t queue=nullptr;
portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
bool active=false;uint8_t previousChannel=0;
std::atomic<uint32_t> drops{0};
void receive(void*,wifi_csi_info_t* info){
  if(!info||!info->buf||info->len!=128)return;
  Sample s{};memcpy(s.iq,info->buf,128);memcpy(s.mac,info->mac,6);s.channel=info->rx_ctrl.channel;s.format=info->rx_ctrl.sig_mode;s.at=millis();
  portENTER_CRITICAL(&guard);if(queue&&xQueueSend(queue,&s,0)!=pdTRUE)++drops;portEXIT_CRITICAL(&guard);
}
}
bool csiActive(){return active;}
uint32_t csiDropped(){return drops.load();}
void csiStop(){
  if(!active&&!queue)return;
  esp_wifi_set_csi(false);esp_wifi_set_csi_rx_cb(nullptr,nullptr);
  portENTER_CRITICAL(&guard);auto old=queue;queue=nullptr;portEXIT_CRITICAL(&guard);
  if(old)vQueueDelete(old);active=false;channelLock=previousChannel;
}
bool csiStart(uint8_t channel){
  if(channel<1||channel>11)return false;csiStop();previousChannel=channelLock;
  radioStop();radioMode=RadioMode::Wifi;channelLock=channel;
  if(!radioStart()){channelLock=previousChannel;return false;}
  esp_wifi_set_channel(channel,WIFI_SECOND_CHAN_NONE);radioChannel=channel;
  auto created=xQueueCreate(12,sizeof(Sample));if(!created){channelLock=previousChannel;radioStop();return false;}
  portENTER_CRITICAL(&guard);queue=created;portEXIT_CRITICAL(&guard);
  csiMotion.reset();drops=0;wifi_csi_config_t cfg{};cfg.lltf_en=true;cfg.channel_filter_en=false;
  if(esp_wifi_set_csi_config(&cfg)!=ESP_OK||esp_wifi_set_csi_rx_cb(receive,nullptr)!=ESP_OK||esp_wifi_set_csi(true)!=ESP_OK){csiStop();radioStop();return false;}
  active=true;return true;
}
void csiTick(uint32_t){if(!active||!queue)return;Sample s{};for(unsigned i=0;i<8&&xQueueReceive(queue,&s,0)==pdTRUE;++i)csiMotion.sample(s.iq,sizeof(s.iq),s.mac,s.channel,s.format,s.at);}
}

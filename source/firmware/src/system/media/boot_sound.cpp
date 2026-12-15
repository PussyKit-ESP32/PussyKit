#include "boot_sound.h"
#include "boot_sound_data.h"
#include "audio_ownership.h"
#ifdef PUSSYKIT_BOOT_HOST_TEST
#include "boot_sound_stubs.h"
#else
#include "../../bsp/devices.h"
#include "../settings_bridge.h"
#endif
#include <algorithm>
#include <atomic>
namespace {
uint8_t owner;
std::atomic<bool> cancelled{false},running{false};
// Boot playback is once-only and protected by audio ownership. Keep its PCM
// workspace outside the small task stack (the v052 dump had 4 bytes remaining).
int16_t stereo[512*2];
// RIFF-validated mono signed-16 PCM; no decoder state or guessed header offset.
bool play(DEVICES* dev){
 auto previous=dev->speaker.config();
 dev->io_exp.digitalWrite(HAL_IOEXP_PA_EN,LOW);
 auto& cfg=dev->speaker.config();cfg.sample_rate=pk_boot_rate;cfg.bits_per_sample=16;
 cfg.dma_buf_count=8;cfg.dma_buf_len=256;cfg.i2s_port=I2S_NUM_0;cfg.dedicated_mclk=true;
 bool ready=dev->speaker.begin(&In_I2C)&&dev->speaker.setAlarmDacAttenuation()&&dev->speaker.setMute(true);
 if(ready){ready=dev->io_exp.digitalWrite(HAL_IOEXP_PA_EN,HIGH);delay(12);ready=ready&&dev->speaker.setMute(false);}
 bool played=ready;
 const int volume=std::min(100,std::max(0,sys_get_volume()));
 for(size_t offset=0;ready&&!cancelled.load()&&offset<sizeof(pk_boot_pcm);){
  size_t frames=std::min(size_t(512),(sizeof(pk_boot_pcm)-offset)/2);
  for(size_t i=0;i<frames;++i){int16_t sample=int16_t(uint16_t(pk_boot_pcm[offset+i*2])|(uint16_t(pk_boot_pcm[offset+i*2+1])<<8));
   stereo[i*2]=stereo[i*2+1]=int16_t(int32_t(sample)*volume/100);}
  size_t bytes=0;ready=i2s_write(I2S_NUM_0,stereo,frames*4,&bytes,pdMS_TO_TICKS(100))==ESP_OK&&bytes==frames*4;
  played=played&&ready;offset+=frames*2;
 }
 // Drain the entire configured DMA before muting the tail of the spoken clip.
 if(ready&&!cancelled.load())delay((cfg.dma_buf_count*cfg.dma_buf_len*1000+pk_boot_rate-1)/pk_boot_rate+2);
 dev->speaker.setMute(true);dev->io_exp.digitalWrite(HAL_IOEXP_PA_EN,LOW);
 dev->speaker.end();dev->speaker.config()=previous;meow::audio::release(&owner);running=false;
 return played;
}
#ifndef PUSSYKIT_BOOT_HOST_TEST
void bootTask(void* arg){play(static_cast<DEVICES*>(arg));vTaskDelete(nullptr);}
#endif
}
bool pk_play_boot_sound(DEVICES* dev){
 static bool attempted=false;if(attempted)return false;attempted=true;
 if(!dev||sys_get_volume()==0||dev->speaker.isEnabled()||dev->mic.isRunning()||dev->mic.isRecording()||!meow::audio::acquire(&owner))return false;
 running=true;cancelled=false;
#ifdef PUSSYKIT_BOOT_HOST_TEST
 return play(dev);
#else
 // Play the complete original clip without blocking Home and input handling.
 if(xTaskCreatePinnedToCore(bootTask,"pk_boot",8192,dev,3,nullptr,1)!=pdPASS){meow::audio::release(&owner);running=false;return false;}
 return true;
#endif
}
void pk_stop_boot_sound(){cancelled=true;while(running.load())delay(1);}

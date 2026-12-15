#include "device_alarm_backend.h"
#include "alarm_pcm.h"
#include "../media/audio_ownership.h"
#ifdef PUSSYSENSE_DEVICE_AUDIO_HOST_TEST
#include "device_audio_stubs.h"
#else
#include "../../bsp/devices.h"
#include <atomic>
#include <freertos/semphr.h>
#include <freertos/task.h>
#endif
#include <new>
namespace PussySense {
namespace {
class DeviceSink final:public PcmSink {
 DEVICES* dev;bool held=false,initialized=false,failed=false;
 speaker_config_t previous{};
public:
 explicit DeviceSink(DEVICES*d):dev(d){}
 bool available()const override{return dev&&!failed;}
 bool occupied()const override{return dev&&(meow::audio::occupiedByOther(this)||dev->mic.isRunning()||dev->mic.isRecording()||(!held&&dev->speaker.isEnabled()));}
 bool begin()override{
  if(!available()||occupied()||!meow::audio::acquire(this))return false;held=true;previous=dev->speaker.config();
  if(!dev->io_exp.digitalWrite(HAL_IOEXP_PA_EN,LOW)){failed=true;end();return false;}
  auto&cfg=dev->speaker.config();cfg.sample_rate=PcmAlarm::Rate;cfg.bits_per_sample=16;cfg.dma_buf_count=PcmAlarm::DmaCount;cfg.dma_buf_len=PcmAlarm::DmaFrames;cfg.i2s_port=I2S_NUM_0;cfg.dedicated_mclk=true;
  initialized=true;
  if(!dev->speaker.begin(&In_I2C)||!dev->speaker.setAlarmDacAttenuation()||!dev->speaker.setMute(true)||!dev->io_exp.digitalWrite(HAL_IOEXP_PA_EN,HIGH)){failed=true;end();return false;}
  delay(12);
  if(!dev->speaker.setMute(false)){failed=true;end();return false;}return true;
 }
 int write(const int16_t*p,unsigned frames)override{if(!held||!initialized)return -1;size_t bytes=0;esp_err_t result=i2s_write(I2S_NUM_0,p,frames*4,&bytes,0);if((result!=ESP_OK&&result!=ESP_ERR_TIMEOUT)||bytes%4)return -1;return int(bytes/4);}
 void end()override{if(!held)return;dev->speaker.setMute(true);dev->io_exp.digitalWrite(HAL_IOEXP_PA_EN,LOW);if(initialized)dev->speaker.end();dev->speaker.config()=previous;initialized=held=false;meow::audio::release(this);}
};
class DeviceAlarm final:public AlarmBackend {
 DeviceSink sink;PcmAlarm player;
#ifndef PUSSYSENSE_DEVICE_AUDIO_HOST_TEST
 SemaphoreHandle_t mutex=nullptr,done=nullptr;TaskHandle_t worker=nullptr;std::atomic<bool> quitting{false};
 static void task(void* arg){auto*self=static_cast<DeviceAlarm*>(arg);while(!self->quitting.load()){
  xSemaphoreTake(self->mutex,portMAX_DELAY);self->player.tick(millis());xSemaphoreGive(self->mutex);vTaskDelay(1);
 }xSemaphoreGive(self->done);vTaskDelete(nullptr);}
 template<class F> auto locked(F fn)const -> decltype(fn()) {xSemaphoreTake(mutex,portMAX_DELAY);auto result=fn();xSemaphoreGive(mutex);return result;}
#endif
public:
 explicit DeviceAlarm(DEVICES*d):sink(d),player(sink){
#ifndef PUSSYSENSE_DEVICE_AUDIO_HOST_TEST
  mutex=xSemaphoreCreateMutex();done=xSemaphoreCreateBinary();
  if(mutex&&done)xTaskCreatePinnedToCore(task,"pk_alarm",4096,this,3,&worker,1);
#endif
 }
 ~DeviceAlarm(){
#ifndef PUSSYSENSE_DEVICE_AUDIO_HOST_TEST
  quitting=true;if(worker)xSemaphoreTake(done,portMAX_DELAY);player.suspend();
  if(done)vSemaphoreDelete(done);if(mutex)vSemaphoreDelete(mutex);
#endif
 }
#ifdef PUSSYSENSE_DEVICE_AUDIO_HOST_TEST
 bool available()const override{return player.available();}bool busy()const override{return player.busy();}
 bool start(uint8_t v,uint32_t g)override{return player.start(v,g);}
 void cancel(uint32_t g)override{player.cancel(g);}void tick(uint32_t now)override{player.tick(now);}void suspend()override{player.suspend();}uint32_t failures()const override{return player.failures();}
#else
 bool available()const override{return worker&&locked([&]{return player.available();});}
 bool busy()const override{return worker&&locked([&]{return player.busy();});}
 bool start(uint8_t v,uint32_t g)override{return worker&&locked([&]{return player.start(v,g);});}
 void cancel(uint32_t g)override{if(worker)locked([&]{player.cancel(g);return true;});}
 void tick(uint32_t)override{} // Worker feeds DMA even while LVGL/radio is busy.
 void suspend()override{if(worker)locked([&]{player.suspend();return true;});}
 uint32_t failures()const override{return worker?locked([&]{return player.failures();}):0;}
#endif
};
AlarmBackend* current=nullptr;
}
AlarmBackend* createDeviceAlarmBackend(DEVICES*d){auto*p=new(std::nothrow) DeviceAlarm(d);current=p;return p;}
// Caller clears the pointer before deleting the backend.
void clearDeviceAlarmBackend(AlarmBackend*p){if(current==p)current=nullptr;}
void suspendDeviceAlarm(){if(current)current->suspend();}
}
void pussysense_alarm_prepare_sleep(){PussySense::suspendDeviceAlarm();}

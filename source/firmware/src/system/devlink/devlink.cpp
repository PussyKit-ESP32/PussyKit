#include "../config_manager.h"
#include "devlink.h"
#include "control_runtime.h"
#include "../firmware_update.h"
#include <mbedtls/sha256.h>
#include "dev_tx.h"
#include "../pulse/pulse_service.h"
#include <tusb.h>
#include "../../bsp/config.h"
#include "../usb_msc.h"
#include "../recon/sd_ownership.h"
#include <Arduino.h>
#include <USB.h>
#include <SD_MMC.h>
#include <esp_heap_caps.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <mbedtls/base64.h>
#include <cstring>
#include <algorithm>
#include <atomic>
namespace {
constexpr unsigned FrameBytes=320*240*2,Block=768;
uint8_t *frame=nullptr,*frozen=nullptr;
bool enabled=false,full=false;
uint8_t capturedRows[240]{};lv_obj_t* capturedRoot=nullptr;
uint32_t flushAt=0,frameId=0;
String input,output,pendingPulse,appName="Home";unsigned tx=0;
bool downloadAckOutput=false;
unsigned long requestId=0;bool discard=false;
uint32_t txProgress=0;bool connectedLast=false;
unsigned logSeq=0;String logs[16];
std::atomic<bool> pulseWireBusy{false};
void log(const char*text){logs[logSeq++%16]=String(millis())+" "+text;}
void reply(const String& text){output="\nPKDEV "+String(requestId)+" "+text+"\n";tx=0;txProgress=millis();}
void error(const char*text){reply(String("ERR ")+text);}
bool pathOK(const String&p){if(!p.startsWith("/")||p.length()>160||p.indexOf("..")>=0||p.indexOf('\\')>=0)return false;for(unsigned i=0;i<p.length();++i)if((uint8_t)p[i]<32||(uint8_t)p[i]>126)return false;return true;}
void block(const uint8_t*p,size_t n){char b[1025];size_t got=0;if(mbedtls_base64_encode((unsigned char*)b,sizeof(b),&got,p,n)){error("encoding");return;}b[got]=0;reply(String("DATA ")+n+" "+b);}
bool number(const String&s,unsigned long&v){if(!s.length()||s.length()>9)return false;v=0;for(unsigned i=0;i<s.length();++i){if(s[i]<'0'||s[i]>'9')return false;v=v*10+s[i]-'0';}return true;}
void command(String cmd){
 if(cmd=="HELLO"){reply("HELLO 1 PussyKit "+String(PUSSYKIT_FW_VERSION)+" "+(enabled?"enabled":"disabled"));return;}
 if(cmd=="CAPS"){String response;pkcontrol::command(cmd,response);reply(response);return;}
 if(firmware_download_pending()&&cmd!="DOWNLOAD_STATUS"&&cmd!="STATUS"){error("download transition pending");return;}
 if(!enabled){error("enable USB Dev on device");return;}
 String controlResponse;if(pkcontrol::command(cmd,controlResponse)){reply(controlResponse);downloadAckOutput=(cmd.startsWith("DOWNLOAD_COMMIT ")||cmd.startsWith("BROWSER_COMMIT "))&&firmware_download_waiting_ack();return;}
 if(cmd=="FRAME2"){if(!pkcontrol::frameObservable()){error("CONTROL DIRECT_LCD_UNOBSERVABLE");return;}if(!full||!frame){error("CONTROL FRAME_NOT_READY");return;}memcpy(frozen,frame,FrameBytes);++frameId;uint8_t digest[32];mbedtls_sha256_ret(frozen,FrameBytes,digest,0);char hash[65];for(unsigned i=0;i<32;++i)snprintf(hash+i*2,3,"%02x",digest[i]);String raw="{\"frame_id\":"+String(frameId)+",\"width\":320,\"height\":240,\"bytes\":153600,\"format\":\"RGB565_LE\",\"flush_ms\":"+String(flushAt)+",\"sha256\":\""+hash+"\","+pkcontrol::frameIdentity()+"}";char encoded[1025];size_t n=0;if(mbedtls_base64_encode((unsigned char*)encoded,sizeof(encoded),&n,(const unsigned char*)raw.c_str(),raw.length())){error("encoding");return;}encoded[n]=0;reply(String("JSON2 ")+encoded);return;}
 if(cmd=="STATUS"){char b[240];snprintf(b,sizeof(b),"STATUS %s %lu %u %u %u %d %lu %lu",PUSSYKIT_FW_VERSION,(unsigned long)millis(),heap_caps_get_free_size(MALLOC_CAP_INTERNAL),heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),ESP.getFreePsram(),int(esp_reset_reason()),(unsigned long)flushAt,(unsigned long)frameId);reply(String(b)+" "+appName);return;}
 if(cmd=="LOGS"){String text="LOGS ";unsigned begin=logSeq>16?logSeq-16:0;for(unsigned i=begin;i<logSeq;++i){text+=logs[i%16];text+='|';}reply(text);return;}
 if((cmd=="FRAME"||cmd.startsWith("PIXELS "))&&!pkcontrol::frameObservable()){error("CONTROL PRIVATE_VIEW");return;}
 if(cmd=="FRAME"){if(!full||!frame){error("no LVGL frame yet");return;}memcpy(frozen,frame,FrameBytes);++frameId;reply("FRAME "+String(frameId)+" 320 240 "+String(FrameBytes)+" "+String(flushAt));return;}
 if(cmd.startsWith("PIXELS ")){unsigned long pos;if(!number(cmd.substring(7),pos)||pos>=FrameBytes||!frameId){error("frame offset");return;}block(frozen+pos,std::min(static_cast<unsigned long>(Block),FrameBytes-pos));return;}
 if(cmd.startsWith("CRASH ")){unsigned long pos;if(!number(cmd.substring(6),pos)||pos>=65536){error("crash offset");return;}auto*p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_COREDUMP,nullptr);if(!p||pos>=p->size){error("no crash partition");return;}uint8_t b[Block];size_t n=std::min(size_t(Block),size_t(p->size-pos));if(esp_partition_read(p,pos,b,n)!=ESP_OK){error("crash read");return;}block(b,n);return;}
 int sdOwner;PussyRecon::SDLease sdLease(&sdOwner);if(!sdLease){error("SD busy; stop recon recording first");return;}
 if(usb_msc_is_active()){error("SD owned by USB disk mode");return;}
 if(SD_MMC.cardType()==CARD_NONE){error("no SD card");return;}
 if(cmd.startsWith("LIST ")){int split=cmd.indexOf(' ',5);unsigned long skip;if(split<0||!number(cmd.substring(5,split),skip)){error("list offset");return;}String path=cmd.substring(split+1);if(!pathOK(path)){error("path");return;}File f=SD_MMC.open(path);if(!f||!f.isDirectory()){error("directory unavailable");return;}String out="LIST ";unsigned count=0,index=0;while(true){File e=f.openNextFile();if(!e)break;if(index++<skip){e.close();continue;}String name=e.name();if(!pathOK(String("/")+name)){e.close();continue;}String row=String(e.isDirectory()?"D":"F")+"\t"+e.size()+"\t"+name+"\n";if(out.length()+row.length()>1800||count>=32){e.close();out+="NEXT "+String(index-1)+"\n";break;}out+=row;++count;e.close();}f.close(); // Encode listing so response stays on one line.
 char b[2561];size_t n=0;if(mbedtls_base64_encode((unsigned char*)b,sizeof(b),&n,(const unsigned char*)out.c_str(),out.length())){error("listing encoding");return;}b[n]=0;reply(String("LIST ")+b);return;}
 if(cmd.startsWith("READ ")){int split=cmd.indexOf(' ',5);unsigned long pos;if(split<0||!number(cmd.substring(5,split),pos)){error("read offset");return;}String path=cmd.substring(split+1);if(!pathOK(path)){error("path");return;}if(PKConfig::privatePath(path.c_str())){error("private configuration");return;}File f=SD_MMC.open(path,FILE_READ);if(!f||f.isDirectory()||pos>f.size()||!f.seek(pos)){error("file unavailable");return;}uint8_t b[Block];size_t n=f.read(b,sizeof(b));f.close();block(b,n);return;}
 error("unknown command");
}
}
void pk_dev_usb_init(){Serial.enableReboot(false);pkcontrol::initialize();input.reserve(1280);pendingPulse.reserve(1280);}
bool pk_dev_pulse_active(){return PussyPulse::appOpen()||pulseWireBusy.load(std::memory_order_relaxed);}
bool pk_dev_enabled(){return enabled;}
bool pk_dev_enable(bool on){
 if(on&&!enabled){frame=(uint8_t*)heap_caps_calloc(1,FrameBytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);frozen=(uint8_t*)heap_caps_malloc(FrameBytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!frame||!frozen){free(frame);free(frozen);frame=frozen=nullptr;return false;}enabled=true;pkcontrol::deviceEnabled(true);full=false;memset(capturedRows,0,sizeof(capturedRows));log("Dev session enabled");lv_obj_invalidate(lv_scr_act());}
 if(!on&&enabled){enabled=false;pkcontrol::deviceEnabled(false);free(frame);free(frozen);frame=frozen=nullptr;full=false;frameId=0;log("Dev session disabled");}return true;
}
void pk_dev_flush(const lv_area_t*a,const lv_color_t*p){if(!enabled||!frame)return;if(!pkcontrol::frameObservable()){memset(frame,0,FrameBytes);memset(frozen,0,FrameBytes);full=false;frameId=0;memset(capturedRows,0,sizeof capturedRows);return;}int w=a->x2-a->x1+1;for(int y=a->y1;y<=a->y2;++y)for(int x=a->x1;x<=a->x2;++x)if(x>=0&&x<320&&y>=0&&y<240){lv_color32_t c;c.full=lv_color_to32(p[(y-a->y1)*w+x-a->x1]);uint16_t rgb=((c.ch.red>>3)<<11)|((c.ch.green>>2)<<5)|(c.ch.blue>>3);unsigned off=(y*320+x)*2;frame[off]=rgb;frame[off+1]=rgb>>8;}flushAt=millis();if(a->x1<=0&&a->x2>=319)for(int y=std::max(0,int(a->y1));y<=std::min(239,int(a->y2));++y)capturedRows[y]=1;full=true;for(auto row:capturedRows)if(!row){full=false;break;}}
void pk_dev_tick(const char*app){if(app&&appName!=app){appName=app;log("Active view changed");}
 // Use the CDC FIFO directly: Arduino's write() can spin indefinitely when
 // the FIFO fills between availableForWrite() and write(). Interface 0 is
 // Serial (the only CDC interface in this retained USB composition).
 bool connected=tud_cdc_n_connected(0);
 pkcontrol::link(tud_mounted(),connected);pkcontrol::tick();
 if(enabled&&capturedRoot!=lv_scr_act()){capturedRoot=lv_scr_act();full=false;memset(capturedRows,0,sizeof(capturedRows));if(pkcontrol::frameObservable())lv_obj_invalidate(capturedRoot);}
 PussyPulse::link(connected,millis());PussyPulse::tick(millis());
 if(!connected){if(downloadAckOutput){firmware_download_cancel_pending();downloadAckOutput=false;}output="";pendingPulse="";tx=0;input="";discard=false;connectedLast=false;pulseWireBusy.store(false,std::memory_order_relaxed);return;}
 if(!connectedLast){input="";discard=false;connectedLast=true;}
 if(output.length()){
  size_t sent=pkdev::pump((const uint8_t*)output.c_str()+tx,output.length()-tx,
   [](){return uint32_t(millis());},[](){return tud_cdc_n_connected(0);},
   [](const uint8_t*p,size_t n){size_t got=tud_cdc_n_write(0,p,n);tud_cdc_n_write_flush(0);return got;},
   [](){delay(1);});
  tx+=sent;if(sent)txProgress=millis();
  if(tx==output.length()){if(downloadAckOutput){firmware_download_ack_sent();downloadAckOutput=false;}output="";tx=0;}else if(pkdev::stalled(millis(),txProgress)){if(downloadAckOutput){firmware_download_cancel_pending();downloadAckOutput=false;}output=pulseWireBusy.load(std::memory_order_relaxed)?"\n":"";tx=0;txProgress=millis();}
 }
 if(!output.length()&&pendingPulse.length()){output=pendingPulse;pendingPulse="";tx=0;txProgress=millis();}
 if(!output.length()&&!pendingPulse.length())pulseWireBusy.store(false,std::memory_order_relaxed);
 const uint32_t rxBegin=millis();
 for(unsigned i=0;i<256&&Serial.available()&&uint32_t(millis()-rxBegin)<2;++i){char c=Serial.read();if(c=='\n'){
  if(input.endsWith("\r")&&!input.startsWith("PKPULSE "))input.remove(input.length()-1);
  if(!discard&&!firmware_download_pending()&&input.startsWith("PKPULSE ")){char response[PussyPulse::MaxLine]{};if(PussyPulse::receive(input.c_str(),input.length(),millis(),response,sizeof(response))){pulseWireBusy.store(true,std::memory_order_relaxed);if(!output.length()){output=response;tx=0;txProgress=millis();}else pendingPulse=response;}}
  else if(!discard&&input.length()<=240&&input.startsWith("PKDEV ")&&!output.length()&&!pendingPulse.length()){int split=input.indexOf(' ',6);if(split>6&&number(input.substring(6,split),requestId))command(input.substring(split+1));}
  input="";discard=false;
 }else if(!discard){unsigned limit=input.startsWith("PKPULSE ")?1278:240;if(input.length()<limit)input+=c;else{input="";discard=true;}}}

}

#include "ink_app.h"
#include "ink_core.h"
#include "ink_text.h"
#include "ink_ipp_device.h"
#include "ink_discovery.h"
#ifndef PUSSYINK_HOST_TEST
#include "../../system/devlink/control_runtime.h"
#endif
#include <memory>
#include "../app_lua/player_fonts.h"
#include <SD_MMC.h>
#include "../../system/recon/sd_ownership.h"
#include "../../system/usb_msc.h"
#include <algorithm>
#include "../../ui/pussykit/pk_style.h"
#include "../../system/input/screenlock_runtime.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <mdns.h>
#include <new>

namespace MOONCAKE::APPS {
using namespace PussyInk;
namespace {
constexpr unsigned MaxPrinters=16;
uint32_t number(IPAddress ip){return uint32_t(ip[0])<<24|uint32_t(ip[1])<<16|uint32_t(ip[2])<<8|ip[3];}
IPAddress address(uint32_t ip){return IPAddress(ip>>24,ip>>16,ip>>8,ip);}
void ipText(uint32_t ip,char*out,size_t n){snprintf(out,n,"%u.%u.%u.%u",unsigned(ip>>24),unsigned((ip>>16)&255),unsigned((ip>>8)&255),unsigned(ip&255));}
Binding current(){Binding b;wifi_ap_record_t ap{};if(WiFi.status()!=WL_CONNECTED||esp_wifi_sta_get_ap_info(&ap)!=ESP_OK)return b;b.ip=number(WiFi.localIP());b.mask=number(WiFi.subnetMask());memcpy(b.ssid,ap.ssid,32);memcpy(b.bssid,ap.bssid,6);b.connected=true;return b;}
size_t bounded(const char*p,size_t limit){if(!p)return 0;size_t n=0;while(n<limit&&p[n])++n;return n;}
void cleanText(char*out,size_t capacity,const char*in){if(!capacity)return;size_t n=0;if(in)for(;n+1<capacity&&in[n];++n){unsigned char c=in[n];out[n]=c>=32&&c<127?char(c):'?';}out[n]=0;}
}
struct InkApp::State {
 enum class Page {Home,Files,TextPreview,Scanning,Printers,Info,Quotes,Preview,Result,Preparing,Sending,Manual,Diagnostics};
 Page page=Page::Home,renderedPage=Page::Home;
 InkApp*app;lv_obj_t*previous=nullptr,*screen=nullptr,*title=nullptr,*body=nullptr,*status=nullptr;
 lv_obj_t*buttons[7]{},*labels[7]{};bool enabled[7]{},held[7]{};unsigned focus=4;
 uint32_t epoch=0,pressed[7]{},homeRefresh=0;int pending=-1;
 Binding binding{};Range hosts{};uint32_t next=0,scanHost=0;
 DiscoveryTable discovery;DiscoveryDiagnostics diagnostics;unsigned&count=discovery.count;
 enum ScanPhase{Dns,ChooseHost,Tcp,Ipp,Finished};ScanPhase scanPhase=Finished;
 unsigned mdnsIndex=0,probeIndex=0,probeCount=0;uint16_t probePorts[7]{};bool manualOnly=false,ippFallback=false;
 unsigned selected=0,listPage=0,quote=0;bool bound=false,ownedMdns=false;
 Pdl format=Pdl::Unknown;Gate gate;WiFiClient socket;
 IppCaps ippCaps;IppDiscoveryProbe ippProbe;InkGlyphAtlas glyphs;std::unique_ptr<PwgRows> raster;std::vector<uint8_t> nativeChunk;IppHttpReply nativeReply;size_t nativeOffset=0,nativeWritten=0;uint32_t nativeStart=0,nativeActivity=0,nativePaint=0;bool nativeReceiving=false;
 IppEndpoint ippEndpoint(unsigned at)const{IppEndpoint e;if(at<count&&!discovery.rows[at].ipp.secure){e.port=discovery.rows[at].ipp.port;e.path=discovery.rows[at].ipp.path;}return e;}
 unsigned printerPort()const{return format==Pdl::Pwg?ippEndpoint(selected).port:9100;}
 TextDocument document;std::vector<std::string> files;std::string fileName,textJob;unsigned filePage=0;bool textMode=false;lv_obj_t*textArea=nullptr,*textLabel=nullptr;lv_font_t previewFont=lv_font_montserrat_18;
 lv_obj_t*manualArea=nullptr,*keyboard=nullptr;
 const char*exportError="NONE";
 char model[64]{},notice[100]{},job[512]{};size_t jobSize=0;
 explicit State(InkApp*a):app(a){}
 ~State(){socket.stop();ippProbe.cancel();gate.clear();if(ownedMdns)mdns_free();if(screen){if(previous&&previous!=screen&&lv_obj_is_valid(previous))lv_scr_load(previous);lv_obj_del(screen);}}
 uint32_t printer()const{return selected<count?discovery.rows[selected].ip:0;}
 void message(const char*text){snprintf(notice,sizeof(notice),"%s",text);}
 void create(){previous=lv_scr_act();screen=lv_obj_create(nullptr);pk_surface(screen,0,0,320,240,PK_INK,0);
  title=pk_text(screen,"PussyInk",8,5,304,&lv_font_montserrat_18,PK_CORAL);
  body=pk_text(screen,"",8,31,304,&lv_font_montserrat_14,PK_CREAM);lv_label_set_long_mode(body,LV_LABEL_LONG_WRAP);lv_obj_set_height(body,131);
  previewFont.fallback=&player_font_18;previewFont.base_line=5;previewFont.line_height=23;
  textArea=lv_obj_create(screen);pk_surface(textArea,8,31,304,131,PK_INK,0);lv_obj_set_scroll_dir(textArea,LV_DIR_VER);textLabel=pk_text(textArea,"",0,0,280,&previewFont,PK_CREAM);lv_label_set_long_mode(textLabel,LV_LABEL_LONG_WRAP);lv_obj_add_flag(textArea,LV_OBJ_FLAG_HIDDEN);
  status=pk_text(screen,"",8,171,304,&lv_font_montserrat_12,PK_MUTED);lv_obj_set_height(status,16);
  manualArea=lv_textarea_create(screen);lv_obj_set_pos(manualArea,8,31);lv_obj_set_size(manualArea,304,42);lv_textarea_set_one_line(manualArea,true);lv_textarea_set_max_length(manualArea,15);lv_textarea_set_accepted_chars(manualArea,"0123456789.");lv_textarea_set_placeholder_text(manualArea,"Local printer IPv4");
  keyboard=lv_keyboard_create(screen);lv_obj_set_align(keyboard,LV_ALIGN_TOP_LEFT);lv_obj_set_pos(keyboard,8,77);lv_obj_set_size(keyboard,304,108);lv_keyboard_set_mode(keyboard,LV_KEYBOARD_MODE_NUMBER);lv_keyboard_set_textarea(keyboard,manualArea);
  for(unsigned i=0;i<7;++i){buttons[i]=lv_btn_create(screen);pk_surface(buttons[i],i<3?6:3+int(i-3)*80,i<3?33+int(i)*44:190,i<3?308:74,44,PK_PANEL,5);lv_obj_set_style_border_width(buttons[i],1,0);lv_obj_set_style_border_color(buttons[i],lv_color_hex(PK_MUTED),0);
   labels[i]=pk_text(buttons[i],"",3,5,i<3?296:68,&lv_font_montserrat_14,PK_CREAM);lv_label_set_long_mode(labels[i],LV_LABEL_LONG_WRAP);lv_obj_set_height(labels[i],34);lv_obj_add_event_cb(buttons[i],event,LV_EVENT_ALL,this);
  }lv_scr_load(screen);render();
 }
 void highlight(){for(unsigned i=0;i<7;++i){lv_obj_set_style_border_color(buttons[i],lv_color_hex(i==focus?PK_CORAL:PK_MUTED),0);lv_obj_set_style_border_width(buttons[i],i==focus?2:1,0);}}
 void button(unsigned i,const char*text,bool allow=true,bool visible=true){enabled[i]=allow&&visible;lv_label_set_text(labels[i],text);if(visible)lv_obj_clear_flag(buttons[i],LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(buttons[i],LV_OBJ_FLAG_HIDDEN);if(enabled[i])lv_obj_clear_state(buttons[i],LV_STATE_DISABLED);else lv_obj_add_state(buttons[i],LV_STATE_DISABLED);}
 bool touchHeld()const{for(bool value:held)if(value)return true;return false;}
 void render(){
  // Scan progress must not replace or disable a Stop button held by a finger.
  if(page==Page::Scanning&&renderedPage==Page::Scanning){char progress[256];snprintf(progress,sizeof(progress),"%s | %u / %u hosts\nTCP 9100 / 631 / 515\nHost: %s\nCandidates: %u / 16\nSTOP retains partial results.\nNo print data sent.",diagnostics.phase.c_str(),diagnostics.hosts,diagnostics.planned,ipv4(scanHost).c_str(),count);lv_label_set_text(body,progress);return;}
  renderedPage=page;++epoch;pending=-1;char text[512]{},ip[20]{},endpoint[20]{};ipText(binding.ip,ip,sizeof(ip));ipText(printer(),endpoint,sizeof(endpoint));
  for(unsigned i=0;i<7;++i)button(i,"",false,false);
  button(3,page==Page::Home?"Exit":"Back");lv_obj_add_flag(textArea,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(manualArea,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(keyboard,LV_OBJ_FLAG_HIDDEN);lv_obj_set_style_text_font(textLabel,&previewFont,0);
  switch(page){
   case Page::Preparing:case Page::Sending:{snprintf(text,sizeof(text),"%s IPP / PWG Raster\n%u / %u rows\nOne copy; no automatic retry.",page==Page::Preparing?"Preparing":"Sending",raster?raster->progress():0,raster?raster->totalRows():0);button(3,"Stop");break;}
   case Page::Home:{Binding now=current();Range r;snprintf(text,sizeof(text),"SCAN PRINTERS\nWi-Fi: %.32s\nIPv4: %s\nmDNS + TCP 9100 / 631 / 515\nLocal /24 slice only; no print during scan.",now.connected?now.ssid:"Not connected",now.connected?ipv4(now.ip).c_str():"Unavailable");button(4,"Scan\nprinters",range(now,r));button(5,"Add IP",range(now,r));button(6,"Scan log",diagnostics.started||diagnostics.planned);break;}
   case Page::Manual:lv_obj_clear_flag(manualArea,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(keyboard,LV_OBJ_FLAG_HIDDEN);button(4,"Check IP");break;
   case Page::Diagnostics:lv_obj_clear_flag(textArea,LV_OBJ_FLAG_HIDDEN);lv_obj_set_style_text_font(textLabel,&lv_font_montserrat_14,0);lv_label_set_text(textLabel,summaryText().c_str());break;
   case Page::Files:
    text[0]=0;for(unsigned row=0;row<3;++row){unsigned at=filePage*3+row;button(row,at<files.size()?files[at].c_str():"",at<files.size(),at<files.size());}button(5,"Prev",filePage>0);button(6,"Next",(filePage+1)*3<files.size());break;
   case Page::TextPreview:
    snprintf(text,sizeof(text),"%s | %u page(s)",fileName.c_str(),document.pages);lv_obj_clear_flag(textArea,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(textLabel,document.preview.c_str());button(4,"Review",valid()&&supported(format));button(6,"Methods");break;
   case Page::Scanning:{snprintf(text,sizeof(text),"%s | %u / %u hosts\nTCP 9100 / 631 / 515\nCandidates: %u / 16\nNo print data sent.",diagnostics.phase.c_str(),diagnostics.hosts,diagnostics.planned,count);button(3,"Stop");break;}
   case Page::Printers:
    text[0]=0;lv_obj_set_height(body,count?0:131);
    for(unsigned row=0;row<3;++row){unsigned index=listPage*3+row;char line[112]{};if(index<count){const auto&r=discovery.rows[index];snprintf(line,sizeof(line),"%.24s\n%s %s",r.name.empty()?"Network device":r.name.c_str(),ipv4(r.ip).c_str(),r.status());}button(row,line,index<count,index<count);lv_obj_set_y(buttons[row],34+int(row)*44);lv_obj_set_height(buttons[row],44);lv_obj_set_y(labels[row],2);}
    if(!count)snprintf(text,sizeof(text),"No candidates found.\nTCP open: %u / %u / %u\nmDNS answers: %u / %u / %u / %u\nBack > Diagnostics for reasons.",diagnostics.opened[0],diagnostics.opened[1],diagnostics.opened[2],diagnostics.mdnsAnswers[0],diagnostics.mdnsAnswers[1],diagnostics.mdnsAnswers[2],diagnostics.mdnsAnswers[3]);
    button(4,"Rescan");button(5,"Prev",listPage>0);button(6,"Next",(listPage+1)*3<count);break;
   case Page::Info:
    lv_obj_clear_flag(textArea,LV_OBJ_FLAG_HIDDEN);lv_obj_set_style_text_font(textLabel,&lv_font_montserrat_14,0);lv_label_set_text(textLabel,printerDetails().c_str());button(4,"Methods");button(5,"SD TXT",supported(format));button(6,textMode?"Review":"Quotes",supported(format)&&(textMode||format!=Pdl::Pwg));break;
   case Page::Quotes:
    snprintf(text,sizeof(text),"Quote %u / 20\n\n%s",quote+1,PussySnatcher::text(quote));button(4,"Preview",supported(format));button(5,"Prev",quote>0);button(6,"Next",quote<19);break;
   case Page::Preview:
    snprintf(text,sizeof(text),"%s:9100 | %s\n\"%s\"\n\nOne copy, one job.\nSend only to your authorized printer.",endpoint,format==Pdl::Pcl5?"PCL5":"PostScript",PussySnatcher::text(quote));if(textMode){snprintf(text,sizeof(text),"%s:%u | %u page(s)\n%s",endpoint,printerPort(),document.pages,pdlName(format));lv_obj_clear_flag(textArea,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(textLabel,document.preview.c_str());}button(4,textMode?"PRINT":"Send 1",gate.armed);break;
   case Page::Result:
    snprintf(text,sizeof(text),"%s:%u\n\n%s\n\nPaper output is NOT verified.",endpoint,printerPort(),notice);button(4,textMode?"TXT":bound?"Quotes":"Home");break;
  }
  if(page!=Page::Printers){lv_obj_set_pos(body,8,31);lv_obj_set_height(body,131);}lv_label_set_text(body,text);if((page==Page::Printers&&count)||page==Page::Files||page==Page::TextPreview||page==Page::Info||page==Page::Diagnostics||page==Page::Manual||(page==Page::Preview&&textMode))lv_obj_add_flag(body,LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(body,LV_OBJ_FLAG_HIDDEN);char heading[48];if(page==Page::Printers)snprintf(heading,sizeof(heading),"PussyInk / %u found",count);else snprintf(heading,sizeof(heading),"%s",page==Page::Preview?"PussyInk / Review":"PussyInk");if(page==Page::Preview&&textMode)snprintf(heading,sizeof(heading),"PussyInk / %s",endpoint);lv_label_set_text(title,heading);
  if(page==Page::TextPreview||(page==Page::Preview&&textMode)){snprintf(notice,sizeof(notice),"%.48s | %u page(s) | scroll to review",fileName.c_str(),document.pages);}
  lv_label_set_text(status,page==Page::Result?(bound?"No automatic retry or repeat.":"Network changed; scan again."):notice);
  if(!enabled[focus]){focus=3;for(unsigned i=4;i<7;++i)if(enabled[i]){focus=i;break;}}highlight();
 }
 static void event(lv_event_t*event){auto*s=static_cast<State*>(lv_event_get_user_data(event));if(!s||PussyKit::screenlock().blocked())return;
  for(unsigned i=0;i<7;++i)if(lv_event_get_target(event)==s->buttons[i]){auto code=lv_event_get_code(event);if(code==LV_EVENT_PRESSED){s->pressed[i]=s->epoch;s->held[i]=true;}if(code==LV_EVENT_RELEASED||code==LV_EVENT_PRESS_LOST)s->held[i]=false;if(code==LV_EVENT_CLICKED&&s->pressed[i]==s->epoch)s->choose(i);return;}}
 void choose(unsigned i){if(i<7&&enabled[i]&&pending<0){focus=i;pending=int(i);highlight();}}
 void move(int delta){int i=int(focus);for(unsigned k=0;k<7;++k){i=(i+delta+7)%7;if(enabled[i]){focus=unsigned(i);break;}}highlight();}
 bool valid(){return bound&&same(binding,current());}
 void invalidate(){socket.stop();ippProbe.clear();if(diagnostics.active){diagnostics.networkChanged=true;diagnostics.active=false;diagnostics.phase="NETWORK_CHANGED";diagnostics.elapsed=millis()-diagnostics.started;}gate.clear();bound=false;count=0;format=Pdl::Unknown;model[0]=0;jobSize=0;page=Page::Home;message("Network changed. Scan and review again.");render();}
 std::string appState()const{
  std::string out="{\"supported\":true,\"app\":\"PussyInk\",\"export_error\":"+jsonString(exportError)+",\"count\":"+std::to_string(count)+",\"diagnostics\":"+diagnosticJson(diagnostics);
  if(selected<count)out+=",\"selected\":"+printerJson(discovery.rows[selected]);return out+"}";
 }
 std::string summaryText()const{
  std::string text="IPv4 "+ipv4(diagnostics.ip)+" / "+ipv4(diagnostics.mask)+"\nRange "+ipv4(diagnostics.first)+" - "+ipv4(diagnostics.last)+"\nLocal /24 slice; max 254 hosts.\nHosts "+std::to_string(diagnostics.hosts)+" / "+std::to_string(diagnostics.planned)+"; results "+std::to_string(count)+"\n";
  for(unsigned p=0;p<3;++p)text+="TCP "+std::to_string(DiscoveryPorts[p])+": "+std::to_string(diagnostics.opened[p])+" open / "+std::to_string(diagnostics.attempts[p])+" tested\n";
  const char*names[]={"_ipp","_ipps","_printer","_pdl-datastream"};for(unsigned p=0;p<4;++p)text+=std::string(names[p])+(diagnostics.mdnsAttempted[p]?": rc="+std::to_string(diagnostics.mdnsError[p])+", answers="+std::to_string(diagnostics.mdnsAnswers[p]):": not run")+"\n";
  text+="IPP verified "+std::to_string(diagnostics.ippVerified)+"; error "+diagnostics.lastIppError+"\nHeap min "+std::to_string(diagnostics.heapMin)+"; largest "+std::to_string(diagnostics.largestMin)+"\n";
  if(!count)text+="No local TCP service or usable mDNS candidate found. This does not prove that no printer exists.\n";if(diagnostics.dropped)text+="Result/trace limit: "+std::to_string(diagnostics.dropped)+" entries omitted.\n";
  if(diagnostics.stopped)text+="Stopped: partial results retained.\n";if(diagnostics.deadline)text+="120-second deadline: partial results.\n";if(diagnostics.networkChanged)text+="Wi-Fi binding changed: results cannot authorize print.\n";return text;
 }
 std::string printerDetails()const{
  if(selected>=count)return "No selected printer.";const auto&r=discovery.rows[selected];
  std::string text=(r.name.empty()?"Unidentified network device":r.name)+"\n"+ipv4(r.ip)+"  "+r.status()+"\n";
  if(r.alias)text+="Same UUID also at "+ipv4(r.alias)+"; ports below belong to primary IP.\n";
  for(unsigned i=0;i<3;++i)text+="TCP "+std::to_string(DiscoveryPorts[i])+": "+(r.ports[i].open?"reachable":r.ports[i].tested?"not open / timed out":"not tested")+"\n";
  text+="mDNS: "+serviceNames(r.services)+"\n";
  for(unsigned i=0;i<4;++i)if(r.advertisedPorts[i])text+="Advertised port "+std::to_string(r.advertisedPorts[i])+"\n";
  text+=std::string("IPP: ")+(r.ippVerified?"VERIFIED":"not verified")+"\n"+r.rawEvidence()+"\n"+r.lprEvidence()+"\nFormats: "+(r.caps.formats.empty()?r.rawFormats:r.caps.formats)+"\n";
  if(r.services&ServiceIpps)text+="IPPS advertised; TLS print is not supported.\n";
  if(r.ippVerified&&r.caps.ready())text+="Compatible: IPP / PWG gray A4, "+std::to_string(r.caps.dpi)+" dpi.\n";
  else if(r.printable()!=Pdl::Unknown)text+=std::string("Compatible: ")+pdlName(r.printable())+"\n";else if(!r.ippVerified&&(r.ports[1].open||r.ipp.port))text+="IPP profile unavailable: "+diagnostics.lastIppError+". Format support is not established; PRINT blocked.\n";else text+="No compatible verified/advertised format: PRINT blocked.\n";
  return text+"Select SD TXT only after reviewing these methods.";
 }
 void finishScan(bool stopped=false){socket.stop();ippProbe.clear();if(ownedMdns){mdns_free();ownedMdns=false;}diagnostics.active=false;diagnostics.stopped|=stopped;diagnostics.elapsed=millis()-diagnostics.started;diagnostics.phase=stopped?"STOPPED":"COMPLETE";scanPhase=Finished;page=Page::Printers;message(stopped?"Stopped; partial results. See Diagnostics.":count?"Select a device; open port is not print support.":"No results. Back > Diagnostics explains the scan.");render();}
 void scan(uint32_t manualIp=0){socket.stop();ippProbe.clear();gate.clear();Binding now=current();Range r;if(!range(now,r)||manualIp&&!target(now,manualIp)){message("Use a private IPv4 in the active Wi-Fi subnet.");page=Page::Home;render();return;}
  binding=now;bound=true;hosts=r;next=r.first;selected=listPage=0;exportError="NONE";document=TextDocument{};files.clear();textJob.clear();raster.reset();discovery.reset();diagnostics.reset();mdnsIndex=probeIndex=probeCount=0;scanHost=0;manualOnly=manualIp!=0;ippFallback=false;
  diagnostics.ip=binding.ip;diagnostics.mask=binding.mask;diagnostics.first=manualIp?manualIp:r.first;diagnostics.last=manualIp?manualIp:r.last;diagnostics.planned=manualIp?1:unsigned(r.last-r.first+1)-(binding.ip>=r.first&&binding.ip<=r.last?1:0);
  diagnostics.started=millis();diagnostics.heapStart=diagnostics.heapMin=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);diagnostics.largestMin=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);diagnostics.active=true;diagnostics.phase=manualOnly?"TCP":"MDNS";
  if(manualOnly){int at=discovery.add(manualIp);discovery.rows[at].manual=true;}scanPhase=manualOnly?ChooseHost:Dns;format=Pdl::Unknown;ippCaps=IppCaps{};textMode=false;model[0]=notice[0]=0;page=Page::Scanning;render();
 }
 void discoverService(unsigned service){
  diagnostics.mdnsAttempted[service]=true;
  const char*names[]={"_ipp","_ipps","_printer","_pdl-datastream"};mdns_result_t*results=nullptr;
  esp_err_t error=mdns_query_ptr(names[service],"_tcp",200,MaxPrinters,&results);
  if(error==ESP_ERR_INVALID_STATE){if(results){mdns_query_results_free(results);results=nullptr;}esp_err_t init=mdns_init();if(init==ESP_OK){ownedMdns=true;error=mdns_query_ptr(names[service],"_tcp",200,MaxPrinters,&results);}else error=init;}
  diagnostics.mdnsError[service]=int(error);unsigned seen=0;
  if(error==ESP_OK)for(auto*r=results;r&&seen++<MaxPrinters;r=r->next){++diagnostics.mdnsAnswers[service];if(!r->port){++diagnostics.mdnsRejected;continue;}
   std::string path,name,pdl;char clean[64]{};cleanText(clean,sizeof(clean),r->instance_name);name=clean;
   for(size_t i=0;r->txt&&i<r->txt_count&&i<32;++i){auto&t=r->txt[i];if(!t.key||!t.value)continue;size_t key=bounded(t.key,16),n=r->txt_value_len?r->txt_value_len[i]:bounded(t.value,257);if(n>256)continue;
    if(key==2&&mime(t.key,key,"rp")&&n<=95)path.assign(t.value,n);
    if(key==2&&mime(t.key,key,"ty")&&n<=63){name.assign(t.value,n);for(char&c:name)if(uint8_t(c)<32||uint8_t(c)>=127)c='?';}
    if(key==3&&mime(t.key,key,"pdl"))pdl.assign(t.value,n);
   }
   if(!path.empty()&&path[0]!='/')path="/"+path;unsigned addresses=0;
   for(auto*a=r->addr;a&&addresses++<16;a=a->next)if(a->addr.type==ESP_IPADDR_TYPE_V4){uint32_t ip=number(IPAddress(a->addr.u_addr.ip4.addr));if(!target(binding,ip)){++diagnostics.mdnsRejected;continue;}int at=discovery.add(ip);if(at<0){++diagnostics.dropped;continue;}auto&row=discovery.rows[at];row.services|=uint8_t(1u<<service);row.advertisedPorts[service]=r->port;if(row.name.empty())row.name=name;
    if(service==0&&ippPath(path)){row.ipp.port=r->port;row.ipp.path=path;row.ipp.secure=false;}
    if(service==1&&!(row.services&ServiceIpp)){row.ipp.port=r->port;row.ipp.path=path;row.ipp.secure=true;}
    if(service==3){row.rawFormats=pdl;if(r->port==9100)row.rawPdl=parsePdl(pdl.data(),pdl.size());}
   }
  }
  if(results)mdns_query_results_free(results);
 }
 bool probedHost(uint32_t ip)const{for(unsigned i=0;i<diagnostics.traceCount;++i)if(diagnostics.trace[i].ip==ip)return true;return false;}
 void chooseHost(){scanHost=0;for(unsigned i=0;i<count;++i)if(!probedHost(discovery.rows[i].ip)){scanHost=discovery.rows[i].ip;break;}
  if(!scanHost&&!manualOnly){while(next<=hosts.last){uint32_t candidate=next++;if(candidate!=binding.ip&&!probedHost(candidate)){scanHost=candidate;break;}}}
  if(!scanHost){finishScan();return;}++diagnostics.hosts;probeIndex=0;probeCount=3;for(unsigned i=0;i<3;++i)probePorts[i]=DiscoveryPorts[i];int at=discovery.find(scanHost);
  if(at>=0)for(auto port:discovery.rows[at].advertisedPorts)if(port){bool duplicate=false;for(unsigned p=0;p<probeCount;++p)if(probePorts[p]==port)duplicate=true;if(!duplicate&&probeCount<7)probePorts[probeCount++]=port;}
  scanPhase=Tcp;diagnostics.phase="TCP";
 }
 void beginIpp(unsigned at,bool fallback=false){auto&row=discovery.rows[at];IppEndpoint endpoint=ippEndpoint(at);if(!endpoint.valid()){endpoint.port=631;endpoint.path="/ipp/print";}if(fallback)endpoint.path="/";
  row.ipp={endpoint.port,endpoint.path,false};++diagnostics.ippAttempts;ippProbe.begin(scanHost,endpoint);scanPhase=Ipp;diagnostics.phase="IPP";
 }
 void step(){if(page!=Page::Scanning)return;if(!valid()){diagnostics.networkChanged=true;finishScan(true);return;}diagnostics.elapsed=millis()-diagnostics.started;
  diagnostics.heapMin=std::min(diagnostics.heapMin,uint32_t(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));diagnostics.largestMin=std::min(diagnostics.largestMin,uint32_t(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
  if(diagnostics.elapsed>120000){diagnostics.deadline=true;finishScan();return;}
  if(scanPhase==Dns){discoverService(mdnsIndex++);if(mdnsIndex==4){if(ownedMdns){mdns_free();ownedMdns=false;}for(unsigned i=0;i<count;++i)if(discovery.rows[i].ip<hosts.first||discovery.rows[i].ip>hosts.last)++diagnostics.planned;scanPhase=ChooseHost;}render();return;}
  if(scanPhase==ChooseHost){chooseHost();render();return;}
  if(scanPhase==Tcp){if(probeIndex<probeCount){uint16_t port=probePorts[probeIndex++];uint32_t start=millis();bool open=connectTcp(socket,scanHost,port,80);socket.stop();unsigned elapsed=millis()-start;diagnostics.probe(scanHost,port,open,elapsed);int before=discovery.find(scanHost);discovery.port(scanHost,port,open,elapsed);if(open&&before<0&&discovery.find(scanHost)<0)++diagnostics.dropped;render();return;}
   int at=discovery.find(scanHost);if(at>=0){for(unsigned n=0;n<diagnostics.traceCount;++n){const auto&r=diagnostics.trace[n];if(r.ip==scanHost)discovery.port(r.ip,r.port,r.open,r.ms);}auto&row=discovery.rows[at];bool ippOpen=row.ports[1].open;if(row.ipp.port&&!row.ipp.secure)for(unsigned n=0;n<diagnostics.traceCount;++n)if(diagnostics.trace[n].ip==scanHost&&diagnostics.trace[n].port==row.ipp.port&&diagnostics.trace[n].open)ippOpen=true;
    if(ippOpen){ippFallback=false;beginIpp(unsigned(at));return;}}
   scanPhase=ChooseHost;return;
  }
  if(scanPhase==Ipp){ippProbe.tick();if(!ippProbe.done())return;int at=discovery.find(scanHost);diagnostics.lastIppStatus=ippProbe.ippStatus;
   if(ippProbe.ok&&at>=0){discovery.identify(unsigned(at),ippProbe.caps);++diagnostics.ippVerified;diagnostics.lastIppError="NONE";discovery.mergeIdentity(unsigned(at));}
   else{++diagnostics.ippFailures;diagnostics.lastIppError=ippProbe.error;if(at>=0&&!ippFallback&&!(discovery.rows[at].services&ServiceIpp)){ippFallback=true;beginIpp(unsigned(at),true);return;}}
   ippProbe.clear();scanPhase=ChooseHost;render();
  }
 }
 void metadata(){gate.clear();if(!valid()||selected>=count){invalidate();return;}const auto&row=discovery.rows[selected];format=row.printable();ippCaps=row.caps;cleanText(model,sizeof(model),row.name.c_str());if(supported(format))message("Compatible method selected; choose SD TXT.");else if(!row.ippVerified&&(row.ports[1].open||row.ipp.port))message("IPP profile unavailable. See Methods / Scan log; PRINT blocked.");else message("No compatible verified format. PRINT remains blocked.");render();}
 void showManual(){gate.clear();page=Page::Manual;lv_textarea_set_text(manualArea,"");render();}
 void checkManual(){uint32_t ip=0;if(!parseLocalIp(lv_textarea_get_text(manualArea),current(),ip)){message("Enter one IPv4 in the active Wi-Fi subnet.");render();return;}scan(ip);}
 void listText(){
  gate.clear();socket.stop();if(!valid()||selected>=count||!supported(format)){message("Select a compatible printer first.");render();return;}files.clear();filePage=0;textMode=false;document=TextDocument{};textJob.clear();fileName.clear();
  if(usb_msc_is_active()){message("SD is owned by USB. Exit USB storage first.");render();return;}
  PussyRecon::SDLease lease(this);if(!lease||SD_MMC.cardType()==CARD_NONE){message("SD card unavailable or busy.");render();return;}
  File dir=SD_MMC.open(TextDirectory);if(!dir||!dir.isDirectory()){message("Create /PussyInk and add a UTF-8 .txt file.");render();return;}
  unsigned inspected=0;for(File file=dir.openNextFile();file&&inspected<128;file=dir.openNextFile(),++inspected){
   if(!file.isDirectory()){std::string name=file.name();auto slash=name.find_last_of('/');if(slash!=name.npos)name=name.substr(slash+1);if(textName(name)&&files.size()<TextMaxFiles)files.push_back(name);}file.close();
  }dir.close();std::sort(files.begin(),files.end());page=Page::Files;message(files.empty()?"No TXT files in /PussyInk.":inspected>=128||files.size()==TextMaxFiles?"Bounded listing: up to 32 TXT / 128 entries.":"Select a TXT file to preview.");render();
 }
 void loadText(unsigned at){
  gate.clear();textJob.clear();jobSize=0;if(at>=files.size())return;
  if(usb_msc_is_active()){message("SD is owned by USB. Exit USB storage first.");render();return;}
  PussyRecon::SDLease lease(this);if(!lease||SD_MMC.cardType()==CARD_NONE){message("SD card unavailable or busy.");render();return;}
  std::string path=std::string(TextDirectory)+"/"+files[at];File file=SD_MMC.open(path.c_str());
  if(!file||file.isDirectory()||file.size()==0||file.size()>TextMaxBytes){message("TXT must contain 1 to 8192 bytes.");render();return;}
  size_t expected=file.size();std::string input;input.reserve(expected);char block[128];
  while(input.size()<expected){size_t got=file.readBytes(block,std::min(sizeof(block),expected-input.size()));if(!got)break;input.append(block,got);}bool complete=input.size()==expected&&file.size()==expected;file.close();
  if(!complete){message("SD read incomplete. Select the file again.");render();return;}
  if(!document.load(input)){message(document.error.c_str());render();return;}
  fileName=files[at];textMode=true;page=Page::TextPreview;message("Review stored text; select your printer next.");lv_obj_scroll_to_y(textArea,0,LV_ANIM_OFF);render();
 }
 void preview(){gate.clear();if(format==Pdl::Pwg){std::string().swap(textJob);if(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<24576){message("Insufficient internal heap for native job.");render();return;}if(!textMode||!valid()||!ippCaps.ready()||!glyphs.load(document,previewFont)){message("Native preview blocked: text, font, PSRAM or profile.");render();return;}raster.reset(new(std::nothrow)PwgRows(document,ippCaps.dpi,[this](uint8_t c,unsigned x,unsigned y){return glyphs.pixel(c,x,y);}));if(!raster||!raster->valid()){message("Native renderer unavailable.");render();return;}jobSize=0;nativeStart=millis();page=Page::Preparing;render();return;}if(textMode){textJob.clear();jobSize=document.job(format,textJob)?textJob.size():0;}else jobSize=makeJob(format,quote,job,sizeof(job));if(!jobSize||!valid()||!gate.arm(binding,printer(),quote,format)){message("Preview blocked. Check format and network.");render();return;}page=Page::Preview;notice[0]=0;render();}
 void finishNative(const char*result){socket.stop();gate.clear();jobSize=0;nativeChunk.clear();nativeOffset=0;page=Page::Result;message(result);render();}
 void nativeStep(){if(page!=Page::Preparing&&page!=Page::Sending)return;if(!valid()){finishNative("Network changed; job may be partial. No retry.");return;}
  if(millis()-nativeStart>(page==Page::Preparing?120000u:600000u)){finishNative("Native job deadline reached; no retry.");return;}
  if(page==Page::Preparing){for(unsigned n=0;n<4;++n){if(!raster->next(nativeChunk)){raster->reset();nativeChunk.clear();if(!jobSize||!gate.arm(binding,printer(),quote,format)){finishNative("Native review blocked.");return;}page=Page::Preview;render();return;}jobSize+=nativeChunk.size();if(jobSize>IppMaxJob){finishNative("Native job exceeds 16 MiB limit.");return;}}}
  else if(!nativeReceiving){if(nativeOffset==nativeChunk.size()){if(!raster->next(nativeChunk)){nativeReceiving=true;nativeReply=IppHttpReply{};nativeActivity=millis();return;}nativeOffset=0;}
   if(!socket.connected()){finishNative("Connection closed; partial job possible.");return;}size_t n=std::min(size_t(128),nativeChunk.size()-nativeOffset);if(n){int wrote=ippWriteSome(socket,nativeChunk.data()+nativeOffset,n);if(wrote<0){finishNative("Socket error; partial job possible.");return;}size_t written=size_t(wrote);if(written>n){finishNative("Invalid socket write result.");return;}nativeOffset+=written;nativeWritten+=written;if(written)nativeActivity=millis();}if(millis()-nativeActivity>5000){finishNative("Socket stalled; partial job possible.");return;}}
  else{unsigned n=0;while(socket.available()&&n++<512)nativeReply.feed(uint8_t(socket.read()));if(nativeReply.done()){IppCaps ignored;uint16_t status=0xffff;bool ok=ippAttributes(nativeReply.body,ignored,status);finishNative(ok?"IPP accepted job. Confirm paper output manually.":"IPP rejected / invalid reply. Do not retry blindly.");return;}if(nativeReply.error()||(!socket.connected()&&!socket.available())||millis()-nativeActivity>5000){finishNative("Incomplete IPP reply; job outcome unknown.");return;}}
  if(millis()-nativePaint>250&&!touchHeld()){nativePaint=millis();render();}
 }
 void send(){
  // Consume the user's one-shot authorization BEFORE opening a sending socket.
  if(!gate.consume(current(),printer(),quote,format)||!valid()||!jobSize){invalidate();return;}
  if(format==Pdl::Pwg){IppCaps refreshed;if(!fetchIpp(printer(),ippEndpoint(selected),refreshed)||refreshed.uuid!=ippCaps.uuid||refreshed.uri!=ippCaps.uri||refreshed.dpi!=ippCaps.dpi){finishNative("IPP profile changed; no print job sent.");return;}socket.stop();if(!raster||!ippEndpoint(selected).valid()||!connectTcp(socket,printer(),ippEndpoint(selected).port,500)||!valid()){finishNative("IPP connection failed before job.");return;}socket.setTimeout(1);auto prefix=ippRequest(ippCaps.uri,true);std::string header="POST "+ippEndpoint(selected).path+" HTTP/1.1\r\nHost: "+ippEndpoint(selected).authority(printer())+"\r\nContent-Type: application/ipp\r\nContent-Length: "+std::to_string(prefix.size()+jobSize)+"\r\nConnection: close\r\n\r\n";nativeChunk.assign(header.begin(),header.end());nativeChunk.insert(nativeChunk.end(),prefix.begin(),prefix.end());nativeOffset=nativeWritten=0;nativeReceiving=false;nativeStart=nativeActivity=millis();raster->reset();page=Page::Sending;render();return;}
  socket.stop();size_t written=0;bool connectionIntact=false;
  if(connectTcp(socket,printer(),9100,150)){
   socket.setTimeout(1);
   // Recheck after connect, immediately before the sole application write.
   if(valid())written=socket.write(reinterpret_cast<const uint8_t*>(textMode?textJob.data():job),jobSize);
   connectionIntact=valid()&&socket.connected();
  }
  socket.stop();const auto outcome=written&&!connectionIntact?Result::Unknown:receipt(written,jobSize);page=Page::Result;
  if(outcome==Result::Sent)message("Sent: all job bytes handed to socket.");else if(outcome==Result::Failed)message("Failed: no job bytes transferred.");else message("Unknown: partial job / connection lost.");
  jobSize=0;textJob.clear();memset(job,0,sizeof(job));render();
 }
 bool back(){if(page==Page::Scanning){finishScan(true);return false;}if(page==Page::Sending){finishNative("Stopped. Partial job may print; no retry.");return false;}if(page==Page::Preparing){page=Page::TextPreview;gate.clear();render();return false;}gate.clear();socket.stop();notice[0]=0;switch(page){case Page::Home:return true;case Page::Files:page=Page::Info;break;case Page::Manual:case Page::Diagnostics:page=Page::Home;break;case Page::TextPreview:page=Page::Files;break;case Page::Scanning:case Page::Printers:page=Page::Home;break;case Page::Info:page=Page::Printers;break;case Page::Quotes:page=Page::Info;break;case Page::Preview:page=textMode?Page::TextPreview:Page::Quotes;break;case Page::Result:page=textMode?Page::TextPreview:bound?Page::Quotes:Page::Home;break;}render();return false;}
 bool action(unsigned button){if(button==3)return back();gate.clear();
  switch(page){
   case Page::Home:if(button==4)scan();else if(button==5)showManual();else if(button==6){page=Page::Diagnostics;render();}break;
   case Page::Manual:if(button==4)checkManual();break;
   case Page::Diagnostics:break;
   case Page::Files:if(button<3&&filePage*3+button<files.size())loadText(filePage*3+button);else if(button==5&&filePage){--filePage;render();}else if(button==6&&(filePage+1)*3<files.size()){++filePage;render();}break;
   case Page::TextPreview:if(button==4)preview();else if(button==6){page=Page::Info;render();}break;
   case Page::Preparing:case Page::Sending:case Page::Scanning:break;
   case Page::Printers:if(button<3&&listPage*3+button<count){selected=listPage*3+button;format=Pdl::Unknown;model[0]=notice[0]=0;page=Page::Info;metadata();}else if(button==4)scan();else if(button==5&&listPage){--listPage;render();}else if(button==6&&(listPage+1)*3<count){++listPage;render();}break;
   case Page::Info:if(button==4)metadata();else if(button==5)listText();else if(button==6&&supported(format)){quote=0;if(textMode)preview();else{page=Page::Quotes;notice[0]=0;render();}}break;
   case Page::Quotes:if(button==4)preview();else if(button==5&&quote){--quote;render();}else if(button==6&&quote<19){++quote;render();}break;
   case Page::Preview:break;
   case Page::Result:if(button==4){page=textMode?Page::TextPreview:bound?Page::Quotes:Page::Home;notice[0]=0;render();}break;
  }return false;
 }
};
InkApp::~InkApp(){onClose();}
void InkApp::onOpen(){onClose();state=new(std::nothrow)State(this);if(state){state->create();
#ifndef PUSSYINK_HOST_TEST
 pkcontrol::observer([](void*owner){return String(static_cast<State*>(owner)->appState().c_str());},[](void*owner){auto*s=static_cast<State*>(owner);if(s->diagnostics.active)s->finishScan(true);},state,[](void*owner,const char*format){auto*s=static_cast<State*>(owner);if(s->diagnostics.active){s->exportError="SCAN_ACTIVE";return String();}char*buffer=static_cast<char*>(heap_caps_malloc(65537,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));if(!buffer){s->exportError="EXPORT_PSRAM_LIMIT";return String();}size_t used=0;bool ok=discoveryWrite(s->discovery,s->diagnostics,!strcmp(format,"csv"),[&](const std::string&chunk){if(chunk.size()>65536-used)return false;memcpy(buffer+used,chunk.data(),chunk.size());used+=chunk.size();return true;});buffer[used]=0;String result=ok?String(buffer):String();heap_caps_free(buffer);s->exportError=!ok?"EXPORT_SIZE_LIMIT":result.isEmpty()?"EXPORT_COPY_LIMIT":"NONE";return result;});
#endif
}}
void InkApp::onRunning(){if(!state){if(dev->button.B.pressed())close();lv_timer_handler();return;}
 if(state->bound&&!state->valid()){
  if(state->page==State::Page::Scanning){state->diagnostics.networkChanged=true;state->finishScan(true);state->bound=false;}
  else if(state->page==State::Page::Sending){state->finishNative("Network changed; partial job may print.");}
  else if(state->page==State::Page::Result){state->socket.stop();state->gate.clear();state->bound=false;state->render();}
  else state->invalidate();
 }
 if(state->page==State::Page::Home&&state->pending<0&&!state->touchHeld()&&millis()-state->homeRefresh>=1000){state->homeRefresh=millis();state->render();}
 if(dev->button.Up.pressed()||dev->button.Left.pressed())state->move(-1);
 if(dev->button.Down.pressed()||dev->button.Right.pressed())state->move(1);
 if(dev->button.B.pressed())state->choose(3);else if(dev->button.A.pressed())state->choose(state->focus);
 int pending=state->pending;state->pending=-1;
 if(pending>=0&&PussyKit::screenlock().actionsAllowed()){
  if(state->page==State::Page::Preview&&pending==4)state->send();else if(state->action(unsigned(pending))){close();return;}
 }
 state->step();state->nativeStep();lv_timer_handler();delay(2);
}
void InkApp::onClose(){
#ifndef PUSSYINK_HOST_TEST
 if(state)pkcontrol::observer(nullptr,nullptr,nullptr);
#endif
 delete state;state=nullptr;}
}

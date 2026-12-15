#include "wifi_inspector.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
namespace PussyRecon {
using namespace PussySense;
namespace {
const char* sections[]={"Identity","Security","WPS","Radio","PHY","Observations","Channel context","Legacy security","Evidence / limits","Raw metadata"};
unsigned frequency(unsigned ch){return ch>=1&&ch<=14?(ch==14?2484:2407+5*ch):0;}
void address(const uint8_t*p,char*out,size_t n){std::snprintf(out,n,"%02X:%02X:%02X:%02X:%02X:%02X",p[0],p[1],p[2],p[3],p[4],p[5]);}
void add(char*out,size_t n,const char*t){size_t used=std::strlen(out);if(used+1<n)std::snprintf(out+used,n-used,"%s%s",used?"/":"",t);}
void cipher(uint16_t mask,char*out,size_t n){out[0]=0;const char*names[]={"group","WEP40","TKIP","CCMP","WEP104","BIP-CMAC","GCMP","GCMP256","CCMP256","BIP-GMAC","BIP-GMAC256","BIP-CMAC256","none"};for(unsigned i=0;i<13;++i)if(mask&(1u<<i))add(out,n,names[i]);if(mask&CipherUnknown)add(out,n,"Unknown");if(!out[0])std::snprintf(out,n,"Unknown");}
void akm(uint16_t mask,char*out,size_t n){out[0]=0;const char*names[]={"802.1X","PSK","FT-802.1X","FT-PSK","802.1X-SHA256","PSK-SHA256","SAE","FT-SAE","SuiteB","SuiteB192","FT-SHA384","OWE","SAE-ext","FT-SAE-ext"};for(unsigned i=0;i<14;++i)if(mask&(1u<<i))add(out,n,names[i]);if(mask&AkmUnknown)add(out,n,"Unknown");if(!out[0])std::snprintf(out,n,"Unknown");}
const char* yes(bool v){return v?"Yes":"No";}
bool interval(const Entry&e,const WifiInspectorCache*c,int& low,int& high){auto*r=c?c->find(e.id):nullptr;if(!r||!(r->details.known&KHTOperation)||!r->details.widthMHz)return false;auto&d=r->details;unsigned f=frequency(d.htPrimary);if(!f)return false;int center=int(f);if(d.widthMHz==40){if(d.htSecondary==1)center+=10;else if(d.htSecondary==3)center-=10;else return false;}low=center-d.widthMHz/2;high=center+d.widthMHz/2;return true;}
}
const WifiInspectorRecord*WifiInspectorCache::find(uint32_t id)const{for(const auto&r:records)if(r.id&&r.id==id)return &r;return nullptr;}
void WifiInspectorCache::update(const Model&m,const Entry&e,const uint8_t*p,size_t n,const WifiRxMetadata&rx){WifiInspectorRecord*slot=nullptr;for(auto&r:records)if(r.id==e.id){slot=&r;break;}if(!slot)for(auto&r:records){bool active=false;for(unsigned i=0;i<m.count;++i)if(m.entries[i].id==r.id){active=true;break;}if(!r.id||!active){slot=&r;break;}}if(!slot)return;*slot=WifiInspectorRecord{};slot->id=e.id;slot->at=e.last;slot->rx=rx;if(!parseWifiDetails(p,n,slot->details))slot->details.issues=IMalformed;}
const char*wifiInspectorSection(unsigned s){return s<WifiInspectorSections?sections[s]:"Unknown";}
void wifiNetworkRow(const Entry&e,char*out,size_t cap){char mac[20],signal[24],channel[16];address(e.obs.address,mac,sizeof(mac));auto f=inspect(e.obs);if(f.rssiKnown)std::snprintf(signal,sizeof(signal),"%d dBm",f.rssi);else std::strcpy(signal,"RSSI UNKNOWN");if(f.channelKnown)std::snprintf(channel,sizeof(channel),"%u",f.channel);else std::strcpy(channel,"UNKNOWN");std::snprintf(out,cap,"%.16s %s\nCH %s %s | %.28s ADV",e.obs.name[0]?e.obs.name:"Hidden/unnamed",mac,channel,signal,securityName(e.obs.security));}
void wifiChannelRow(const Model&m,const WifiInspectorCache*,unsigned ch,uint32_t now,char*out,size_t cap){auto v=channelView(m,uint8_t(ch),now);std::snprintf(out,cap,"CH %u: %u APs / %u heard <=10s\nMEASURED RX %llums; load UNKNOWN",ch,v.retained,v.recent,(unsigned long long)v.listenedMs);}
void wifiInspectorPage(UiPage&p,const Model&m,const Entry&e,const WifiInspectorCache*cache,uint32_t now,unsigned section,bool paused){
 const auto*r=cache?cache->find(e.id):nullptr;const WifiDetails empty{};const auto&d=r?r->details:empty;
 const auto f=inspect(e.obs);char mac[20],a[62]{},b[62]{};address(e.obs.address,mac,sizeof(mac));section%=WifiInspectorSections;
 std::snprintf(p.title,sizeof(p.title),"WiFi %u/10: %s",section+1,wifiInspectorSection(section));p.paging=true;
 uint32_t age=uint32_t(now-e.last);const char*ageState=paused?"Paused":age>10000?"Stale":"Recent";
 std::snprintf(p.status,sizeof(p.status),"%s | seen %lus ago | AP-advertised data",ageState,(unsigned long)(age/1000));
 if(section==0){
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"SSID: %.32s\nMEASURED | IE: %s",e.obs.name[0]?e.obs.name:"Unnamed",r&&(d.known&KSSID)?ssidStateName(d.ssid):"UNKNOWN");
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"BSSID: %s\nMEASURED address; may be spoofed",mac);
  std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"OUI: %02X:%02X:%02X DERIVED\nVendor: UNKNOWN (no registry)",e.obs.address[0],e.obs.address[1],e.obs.address[2]);
 }else if(section==1){
  if(d.known&KRSN)akm(d.rsnAkm,a,sizeof(a));else std::strcpy(a,"UNKNOWN");
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Auth: %.40s (Advertised)\nRSN AKM: %s",securityName(e.obs.security),a);
  if(d.known&KRSN){cipher(d.rsnGroup,a,sizeof(a));cipher(d.rsnPairwise,b,sizeof(b));}else{std::strcpy(a,"UNKNOWN");std::strcpy(b,"UNKNOWN");}
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"RSN group: %s\nPairwise: %s",a,b);
  std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"PMF capable: %s | required: %s\n%s | not negotiated security",d.known&KPMF?yes(d.pmfCapable):"UNKNOWN",d.known&KPMF?yes(d.pmfRequired):"UNKNOWN",d.known&KPMF?"MEASURED advertised bits":"UNKNOWN capabilities");
 }else if(section==2){
  // A parsed WPS IE proves only its known attributes, not WPS2 support.
  const uint32_t wpsKnown=d.known&KWPS?d.known:0;
  if(wpsKnown&KWpsVersion)std::snprintf(a,sizeof(a),"%u.%u",d.wpsVersion>>4,d.wpsVersion&15);else std::strcpy(a,"UNKNOWN");
  const char*source=!wpsKnown?"UNKNOWN: no proven WPS IE":wpsKnown&KWpsVersion?"MEASURED version attr; WPS2 UNKNOWN":"MEASURED WPS IE; version UNKNOWN";
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"WPS: %s | Version attr %s\n%s",wpsKnown?"Seen":"UNKNOWN",a,source);
  const char*state=wpsKnown&KWpsState?(d.wpsState==2?"Configured":d.wpsState==1?"Unconfigured":"Unknown value"):"UNKNOWN";
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Setup state: %s\nAP setup locked: %s",state,wpsKnown&KWpsLocked?yes(d.wpsLocked):"UNKNOWN");
  if(wpsKnown&KWpsMethods)std::snprintf(a,sizeof(a),"0x%04X",d.wpsMethods);else std::strcpy(a,"UNKNOWN");
  std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Selected registrar: %s\nConfig methods: %s advertised",wpsKnown&KWpsSelected?yes(d.wpsSelectedRegistrar):"UNKNOWN",a);
 }else if(section==3){
  if(f.channelKnown)std::snprintf(a,sizeof(a),"CH %u / %u MHz DERIVED",f.channel,f.frequencyMhz);else std::strcpy(a,"UNKNOWN channel/frequency");
  if(f.rssiKnown)std::snprintf(b,sizeof(b),"%d dBm MEASURED",f.rssi);else std::strcpy(b,"UNKNOWN");
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"RX: %s\nRSSI: %s",a,b);
  if(d.known&KDS)std::snprintf(a,sizeof(a),"%u",d.dsPrimary);else std::strcpy(a,"UNKNOWN");
  if(d.known&KHTOperation)std::snprintf(b,sizeof(b),"%u / %s",d.htPrimary,secondaryChannelName(d.htSecondary));else std::strcpy(b,"UNKNOWN");
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"DS advertised primary: %s\nHT primary / secondary: %s",a,b);
  if(d.known&KHTOperation)std::snprintf(a,sizeof(a),"%u MHz",d.widthMHz);else std::strcpy(a,"UNKNOWN");
  if(d.known&KCountry)std::snprintf(b,sizeof(b),"%c%c%c",d.country[0],d.country[1],d.country[2]);else std::strcpy(b,"UNKNOWN");
  std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Width: %s | country: %s\nMEASURED AP advertisements",a,b);
 }else if(section==4){
  if(d.known&KHTCaps)std::snprintf(a,sizeof(a),"0x%04X / MCS first %02X%02X",d.htCapability,d.htMcs[0],d.htMcs[1]);else std::strcpy(a,"UNKNOWN");
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"HT advertised: %s\nLegacy rate bitmap: %s0x%04X",a,d.known&KRates?"MEASURED ":"UNKNOWN ",d.rates);
  if(r&&r->rx.valid&&r->rx.sigMode==0)std::snprintf(a,sizeof(a),"legacy code %u / MCS N/A",r->rx.rate);else if(r&&r->rx.valid&&r->rx.sigMode==1)std::snprintf(a,sizeof(a),"HT MCS %u / %uMHz",r->rx.mcs,r->rx.flags&1?40:20);else std::strcpy(a,"UNKNOWN / UNSUPPORTED mode");
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"RX packet PHY: %s\nDriver report; not all AP capabilities",a);
  if(r&&r->rx.valid&&r->rx.noiseFloor<0&&r->rx.noiseFloor>=-127)std::snprintf(a,sizeof(a),"%d dBm MEASURED",r->rx.noiseFloor);else std::strcpy(a,"UNKNOWN");
  std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"RX noise floor: %s\nSNR: UNKNOWN until hardware validation",a);
 }else if(section==5){
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"First %lus / last %lus uptime\nMEASURED retained-entry times",(unsigned long)(e.first/1000),(unsigned long)(e.last/1000));
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Observations: %lu | age %lus\nMEASURED ingests; limited retry dedup",(unsigned long)e.count,(unsigned long)(age/1000));
  int oldest=0,newest=0;unsigned valid=0;for(unsigned i=0;i<e.samples;++i){auto sample=e.history[(e.head+History-e.samples+i)%History];if(sample.rssi>=-127&&sample.rssi<0&&uint32_t(now-sample.at)<=10000){if(!valid)oldest=sample.rssi;newest=sample.rssi;++valid;}}
  const char*trend=paused||age>10000||valid<2?"UNKNOWN":newest-oldest>=4?"Stronger":newest-oldest<=-4?"Weaker":"Stable";
  std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Trend: %s %s / %u samples\nRSSI is not distance or direction",trend,std::strcmp(trend,"UNKNOWN")?"DERIVED":"",valid);
 }else if(section==6){
  auto cv=channelView(m,e.obs.channel,now);std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"RX CH %u: %u retained / %u recent\nMEASURED listen %llums",e.obs.channel,cv.retained,cv.recent,(unsigned long long)cv.listenedMs);
  int lo=0,hi=0;unsigned overlap=0,unknown=0;if(interval(e,cache,lo,hi))for(unsigned i=0;i<m.count;++i){auto&other=m.entries[i];if(other.id==e.id||other.obs.medium!=Medium::Wifi||other.obs.kind!=Kind::AP)continue;int l=0,h=0;if(!interval(other,cache,l,h))++unknown;else if(std::max(lo,l)<std::min(hi,h))++overlap;}else unknown=1;
  if(interval(e,cache,lo,hi))std::snprintf(a,sizeof(a),"%u / unknown width %u",overlap,unknown);else std::strcpy(a,"UNKNOWN widths");
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Potential overlap: %s\nDERIVED advertised spectrum, not load",a);
  if(d.known&KBSSLoad)std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"AP-reported load %.1f%% / stations %u\nDERIVED 255-scale; not our client list",double(d.bssUtilization)*100/255,d.bssStations);else std::strcpy(p.rows[2].text,"BSS Load: UNKNOWN (optional IE)\nActual utilization: UNKNOWN");
 }else if(section==7){
  if(d.known&KWPA){cipher(d.wpaGroup,a,sizeof(a));cipher(d.wpaPairwise,b,sizeof(b));}else{std::strcpy(a,"UNKNOWN");std::strcpy(b,"UNKNOWN");}
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"WPA group: %s\nWPA pairwise: %s",a,b);
  if(d.known&KWPA)akm(d.wpaAkm,a,sizeof(a));else std::strcpy(a,"UNKNOWN");std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"WPA AKM: %s\nMEASURED advertised suites only",a);
  if(d.known&KRSNManagement)cipher(d.rsnManagement,a,sizeof(a));else std::strcpy(a,"UNKNOWN");std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"RSN management cipher: %s\nUnknown suite selectors: %u",a,d.unknownSuiteCount);
 }else if(section==9){
  char bits[24]{};for(unsigned i=0;i<10;++i)std::snprintf(bits+2*i,sizeof(bits)-2*i,"%02X",d.htMcs[i]);
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"HT MCS bitmap: %s\n%s | 10 advertised bytes",bits,d.known&KHTCaps?"MEASURED":"UNKNOWN");
  std::snprintf(p.rows[1].text,sizeof(p.rows[1].text),"RSN %s %04X/%04X/%04X\nWPA %s %04X/%04X/%04X",d.known&KRSN?"MEASURED":"UNKNOWN",d.rsnGroup,d.rsnPairwise,d.rsnAkm,d.known&KWPA?"MEASURED":"UNKNOWN",d.wpaGroup,d.wpaPairwise,d.wpaAkm);
  if(r&&r->rx.valid)std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"RX rate-code %u / flags 0x%02X\nRX timestamp %luus; not wall time",r->rx.rate,r->rx.flags,(unsigned long)r->rx.timestampUs);else std::strcpy(p.rows[2].text,"RX metadata: UNKNOWN\nRaw rate codes are not AP throughput");
 }else{
  std::snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Known bits 0x%05lX / issues 0x%05lX\n%s",(unsigned long)d.known,(unsigned long)d.issues,d.issues?"Partial / conflicting evidence":"MEASURED latest received AP frame");
  std::strcpy(p.rows[1].text,"5/6GHz, 11ac/ax: UNSUPPORTED\nVendor / FTM distance: UNKNOWN");
  std::snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Retained %u /32 Wi-Fi; replaced %lu\nNo safety verdict or complete clients",m.count,(unsigned long)m.replaced);
 }
}
}

#include "wifi_view.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
namespace PussyRecon {
using namespace PussySense;
const char*filterName(WifiFilter f){const char*n[]={"All APs","Open advertised","Protected advertised","Hidden / unnamed","PMF unknown"};return unsigned(f)<5?n[unsigned(f)]:"Unknown";}
const char*sortName(WifiSort s){const char*n[]={"Received","Strongest first","Name","Recently heard"};return unsigned(s)<unsigned(WifiSort::Count)?n[unsigned(s)]:"Unknown";}
unsigned wifiList(const Model&m,WifiFilter f,WifiSort s,uint32_t*out,unsigned cap){if(!out||unsigned(f)>=5||unsigned(s)>=unsigned(WifiSort::Count))return 0;uint32_t ids[Capacity];unsigned n=0;for(unsigned i=0;i<m.count;++i){const auto&e=m.entries[i];const auto&o=e.obs;if(o.medium!=Medium::Wifi||o.kind!=Kind::AP)continue;auto fields=inspect(o);bool protectedAP=(o.security&(Privacy|WPA|RSN|SAE|OWE))!=0;if((f==WifiFilter::Open&&protectedAP)||(f==WifiFilter::Protected&&!protectedAP)||(f==WifiFilter::Hidden&&o.name[0])||(f==WifiFilter::PmfUnknown&&fields.pmfCapableKnown&&fields.pmfRequiredKnown))continue;ids[n++]=e.id;}
 std::sort(ids,ids+n,[&](uint32_t a,uint32_t b){const auto&x=*m.find(a);const auto&y=*m.find(b);if(s==WifiSort::Recent&&x.heardAt!=y.heardAt)return x.heardAt>y.heardAt;if(s==WifiSort::Strongest){auto fx=inspect(x.obs),fy=inspect(y.obs);if(fx.rssiKnown!=fy.rssiKnown)return fx.rssiKnown;if(fx.rssiKnown&&x.obs.rssi!=y.obs.rssi)return x.obs.rssi>y.obs.rssi;}if(s==WifiSort::Name){int cmp=std::strncmp(x.obs.name,y.obs.name,33);if(cmp)return cmp<0;}return a<b;});unsigned copy=n<cap?n:cap;for(unsigned i=0;i<copy;++i)out[i]=ids[i];return copy;}
ChannelView channelView(const Model&m,uint8_t channel,uint32_t now){ChannelView v;if(channel<1||channel>14)return v;v.listenedMs=m.channels[channel];for(unsigned i=0;i<m.count;++i){const auto&e=m.entries[i];if(e.obs.medium!=Medium::Wifi||e.obs.kind!=Kind::AP)continue;if(e.obs.channel<1||e.obs.channel>14){++v.unknownChannel;continue;}if(e.obs.channel==channel){++v.retained;if(uint32_t(now-e.last)<=10000)++v.recent;}}return v;}
void wifiMeasurements(const WifiFields&f,char*out,size_t cap){char ch[16],rssi[24];if(f.channelKnown)snprintf(ch,sizeof(ch),"%u",f.channel);else strcpy(ch,"Unknown");if(f.rssiKnown)snprintf(rssi,sizeof(rssi),"%d dBm",f.rssi);else strcpy(rssi,"RSSI Unknown");if(f.channelKnown)snprintf(out,cap,"CH %s / %s / %u MHz",ch,rssi,f.frequencyMhz);else snprintf(out,cap,"CH %s / %s",ch,rssi);}
}

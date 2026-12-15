#include "target_transfer.h"
#include <cstring>
namespace PussyRecon {
using namespace PussySense;
namespace {FoxTransfer transfer;bool pending=false;
bool valid(const Observation&o){bool address=false;for(auto b:o.address)address|=b!=0;return address&&((o.medium==Medium::Wifi&&o.kind==Kind::AP&&o.channel>=1&&o.channel<=14)||(o.medium==Medium::Ble&&o.kind==Kind::Advert&&o.addressType<=3));}}
void cancelFoxTransfer(){transfer={};pending=false;}
bool foxTransferPending(uint32_t now){if(pending&&uint32_t(now-transfer.requestedAt)>30000)cancelFoxTransfer();return pending;}
bool queueFoxTarget(uint32_t session,const Entry&e,uint32_t now){if(foxTransferPending(now)||!session||!e.id||!valid(e.obs)||!e.count||uint32_t(now-e.last)>10000)return false;transfer={};transfer.target=e.obs;transfer.target.rssi=0;transfer.target.flags=0;transfer.target.at=now;transfer.target.name[32]=0;transfer.sourceSession=session;transfer.sourceEntry=e.id;transfer.requestedAt=now;pending=true;return true;}
bool consumeFoxTarget(FoxTransfer&out,uint32_t now){out={};if(!foxTransferPending(now))return false;out=transfer;cancelFoxTransfer();return true;}
bool seedFoxTarget(Model&m,const FoxTransfer&t,uint32_t now,uint32_t&id){id=0;if(m.count||!t.sourceSession||!t.sourceEntry||!valid(t.target)||uint32_t(now-t.requestedAt)>30000)return false;auto&e=m.entries[0];e={};e.id=1;e.obs=t.target;e.obs.rssi=0;e.obs.at=now;e.obs.flags=0;e.first=e.last=now;e.heardAt=m.clock(e.obs);sanitize(e.obs.name,sizeof(e.obs.name),reinterpret_cast<const uint8_t*>(t.target.name),strnlen(t.target.name,32));m.count=1;m.nextId=2;m.pinnedId=m.focusedId=e.id;id=e.id;return true;}
}

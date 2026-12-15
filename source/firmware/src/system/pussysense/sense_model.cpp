#include "sense_model.h"
#include "../../app/snatcher/portal_model.h"
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <iterator>
namespace PussySense {
static uint16_t le16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
void sanitize(char* out,size_t cap,const uint8_t* in,size_t n){
    if(!cap)return; n=std::min(n,cap-1);
    for(size_t i=0;i<n;++i) out[i]=(in[i]>=32&&in[i]<=126)?char(in[i]):'?';
    out[n]=0;
}
// RSN uses bounded little-endian suite counts; never read past an IE.
static bool rsn(const uint8_t* p,size_t n,uint16_t& s){
    if(n<8||le16(p)!=1)return false;
    size_t at=6; unsigned pairs=le16(p+at);at+=2;
    if(pairs>(n-at)/4)return false; at+=4*pairs;
    if(n-at<2)return false;unsigned akms=le16(p+at);at+=2;
    if(akms>(n-at)/4)return false;
    for(unsigned i=0;i<akms;++i,at+=4)if(p[at]==0&&p[at+1]==0x0f&&p[at+2]==0xac){
        if(p[at+3]==8||p[at+3]==9)s|=SAE;
        if(p[at+3]==18)s|=OWE;
    }
    if(n-at==1)return false;
    if(n-at>=2){uint16_t c=le16(p+at);if(c&0x80)s|=PMFCapable;if(c&0x40)s|=PMFRequired;}
    return true;
}
static bool sameAddress(const uint8_t* a,const uint8_t* b){return std::memcmp(a,b,6)==0;}
static bool unicast(const uint8_t* a){
    static constexpr uint8_t zero[6]{};
    return !(a[0]&1)&&!sameAddress(a,zero);
}
static bool broadcast(const uint8_t* a){
    static constexpr uint8_t all[6]={255,255,255,255,255,255};
    return sameAddress(a,all);
}
static const uint8_t* disconnectGroup(const Observation& o){
    return unicast(o.bssid)?o.bssid:o.address;
}
// REA-001/002 and REA-011: PwnGrid sender and bounded 0xDE TLV text signature.
// The payload is self-reported. Keep neither its text nor its claimed identity.
static bool pwnGridHint(const uint8_t* p,size_t n){
    static constexpr uint8_t sender[]={0xde,0xad,0xbe,0xef,0xde,0xad};
    if(!sameAddress(p+10,sender))return false;
    char payload[769]{};
    size_t used=0;
    for(size_t pos=36;pos<n;){
        if(n-pos<2)return false;
        const uint8_t tag=p[pos++], len=p[pos++];
        if(len>n-pos)return false;
        if(tag==0xde){
            if(len>=sizeof(payload)-used||std::memchr(p+pos,0,len))return false;
            std::memcpy(payload+used,p+pos,len);
            used+=len;
        }
        pos+=len;
    }
    if(!used||payload[0]!='{'||payload[used-1]!='}')return false;
    // Read top-level fields only. Ignore strings and nested objects as evidence.
    unsigned depth=0;
    bool hasName=false,hasCount=false;
    for(size_t i=0;i<used;++i){
        const char c=payload[i];
        if(c=='{'||c=='['){++depth;continue;}
        if(c=='}'||c==']'){
            if(!depth||(--depth==0&&i!=used-1))return false;
            continue;
        }
        if(c!='"')continue;
        const size_t begin=++i;
        while(i<used&&payload[i]!='"'){
            if(uint8_t(payload[i])<32)return false;
            if(payload[i]=='\\')++i;
            ++i;
        }
        if(i>=used)return false;
        if(depth!=1)continue;
        size_t next=i+1;
        while(next<used&&payload[next]==' ')++next;
        if(next==used||payload[next++]!=':')continue;
        while(next<used&&payload[next]==' ')++next;
        if(i-begin==4&&!std::memcmp(payload+begin,"name",4))
            hasName=next+1<used&&payload[next]=='"'&&payload[next+1]!='"';
        if(i-begin==8&&!std::memcmp(payload+begin,"pwnd_tot",8)){
            const size_t first=next;
            while(next<used&&payload[next]>='0'&&payload[next]<='9')++next;
            const bool digits=next>first;
            while(next<used&&payload[next]==' ')++next;
            hasCount=digits&&next<used&&(payload[next]==','||payload[next]=='}');
        }
    }
    return depth==0&&hasName&&hasCount;
}
bool parseWifi(const uint8_t* p,size_t n,uint8_t ch,int8_t r,uint32_t at,Observation& o){
    if(!p||n<24||ch<1||ch>14||(p[0]&15)!=0)return false;
    const unsigned subtype=p[0]>>4;
    if(subtype!=8&&subtype!=5&&subtype!=12&&subtype!=10&&subtype!=4)return false;
    o=Observation{};o.medium=Medium::Wifi;o.at=at;o.channel=ch;o.rssi=r;
    std::memcpy(o.address,p+10,6);
    o.wifiFrame=true;o.subtype=subtype;o.sequence=le16(p+22);o.repeat=(p[1]&8)!=0;std::memcpy(o.receiver,p+4,6);
    std::memcpy(o.bssid,p+16,6);
    o.protectedFrame=(p[1]&0x40)!=0;
    if(subtype==12||subtype==10){
        if(n<26)return false;
        o.kind=Kind::Disconnect;
        if(!o.protectedFrame)o.reasonCode=le16(p+24);
        // REA-010/031: address roles are frame evidence and may be spoofed.
        if(unicast(o.bssid)&&unicast(o.address)){
            if(sameAddress(o.address,o.bssid))
                o.disconnectRole=broadcast(o.receiver)?DisconnectRole::Broadcast:
                    unicast(o.receiver)?DisconnectRole::FromAP:DisconnectRole::Unknown;
            else if(sameAddress(o.receiver,o.bssid))o.disconnectRole=DisconnectRole::FromClient;
        }
        return true;
    }
    if(p[1]&0x40)return false; // Do not interpret encrypted management payload as IEs.
    if(subtype==8&&n>=36&&pwnGridHint(p,n)){
        o.kind=Kind::PwnGrid;
        std::memcpy(o.address,p+10,6);
        o.flags=PwnGridHint;
        return true;
    }
    o.kind=subtype==4?Kind::Probe:Kind::AP;
    size_t pos=subtype==4?24:36;if(n<pos)return false;
    if(o.kind==Kind::AP){if(subtype==5&&sameAddress(o.address,o.bssid))o.responseFromBssid=true;std::memcpy(o.address,o.bssid,6);if(le16(p+34)&0x10)o.security|=Privacy;}
    bool ssid=false;
    while(pos<n){
        if(n-pos<2)return false;uint8_t tag=p[pos++],len=p[pos++];
        if(len>n-pos)return false;
        if(tag==0){if(ssid||len>32)return false;ssid=true;
            // Directed probe hashes live only in a bounded, expiring correlation cache.
            if(o.kind==Kind::Probe&&len){o.requestFingerprint=14695981039346656037ULL;for(unsigned i=0;i<len;++i){o.requestFingerprint^=p[pos+i];o.requestFingerprint*=1099511628211ULL;}}
            if(o.kind==Kind::AP&&len){sanitize(o.name,sizeof(o.name),p+pos,len);o.nameFingerprint=14695981039346656037ULL;for(unsigned i=0;i<len;++i){o.nameFingerprint^=p[pos+i];o.nameFingerprint*=1099511628211ULL;}}
        }
        if(tag==48&&o.kind==Kind::AP){o.security|=RSN;if(!rsn(p+pos,len,o.security))return false;}
        if(tag==221&&len>=4&&p[pos]==0&&p[pos+1]==0x50&&p[pos+2]==0xf2&&p[pos+3]==1)o.security|=WPA;
        pos+=len;
    }
    return true;
}
bool parseBle(const uint8_t* p,size_t n,const uint8_t* a,uint8_t type,int8_t r,uint32_t at,Observation& o){
    if(!p||!a||n>62)return false;
    o=Observation{};o.medium=Medium::Ble;o.kind=Kind::Advert;o.at=at;o.rssi=r;o.addressType=type;
    std::memcpy(o.address,a,6);size_t pos=0;
    while(pos<n){uint8_t len=p[pos++];if(!len)break;if(len>n-pos)return false;
        uint8_t tag=p[pos];const uint8_t* d=p+pos+1;size_t dn=len-1;
        if(tag==8||tag==9)sanitize(o.name,sizeof(o.name),d,dn);
        if(tag==0xff){if(dn<2)return false;o.manufacturer=le16(d);
            // PS-FP-1: bounded declarative payload hints, never device identity.
            struct Hint {uint16_t manufacturer;uint8_t type;};
            static constexpr Hint pairingHints[]={{0x4c,7},{0x4c,15},{6,3}};
            for(const auto&hint:pairingHints)if(dn>=3&&o.manufacturer==hint.manufacturer&&d[2]==hint.type)o.flags|=Pairing;
            if(dn>=4&&o.manufacturer==0x4c&&d[2]==0x12&&d[3]==0x19&&dn>=27)o.flags|=Tracker;
        }
        if(tag==0x16){if(dn<2)return false;o.service=le16(d);if(o.service==0xfe2c&&dn>=5)o.flags|=Pairing;}
        if(tag==2||tag==3){if(dn%2)return false;for(size_t i=0;i<dn;i+=2){if(!o.service)o.service=le16(d+i);}}
        pos+=len;
    }
    char folded[33];for(unsigned i=0;i<sizeof(folded);++i){char c=o.name[i];folded[i]=(c>='A'&&c<='Z')?char(c+'a'-'A'):c;}
    if(std::strstr(folded,"flipper"))o.flags|=FlipperName;
    return true;
}
void Model::reset(){
    for(auto&x:requests)x=Request{};for(auto&x:beacons)x=Traffic{};for(auto&x:seen)x=Seen{};requestHead=seenHead=0;
    for(auto& e:entries)e=Entry{};
    for(auto& b:baseline)b=Baseline{};
    std::fill(std::begin(entries),std::end(entries),Entry{});
    std::fill(std::begin(archived),std::end(archived),Entry{});
    for(auto&e:alertHistory)e=Entry{};alertCount=alertHead=alertHistoryOverwritten=0;
    count=baselineCount=archiveCount=archiveHead=0;replaced=archiveOverwritten=pinnedId=focusedId=0;nextId=1;discarded=malformed=alertRevision=0;
    enabledRules=AlertRules;
    std::memset(listening,0,sizeof(listening));std::memset(channels,0,sizeof(channels));std::memset(lastSample,0,sizeof(lastSample));
    std::memset(wifiWindow,0,sizeof(wifiWindow));
    for(auto& window:beaconWindows)window=BeaconWindow{};
    for(auto& rx:beaconRx)rx=BeaconRxTotal{};
    for(auto& entry:channelAlarms)entry=Entry{};
    bleWindow=pairCount=peerCount=pairRuns=0;
    warningChannel=0;confirmedEpisodes=0;
    std::memset(addressCount,0,sizeof(addressCount));
    std::memset(previousAddressCount,0,sizeof(previousAddressCount));
    std::memset(addressRuns,0,sizeof(addressRuns));
    std::memset(warmup,0,sizeof(warmup));
    std::memset(nameCount,0,sizeof(nameCount));std::memset(previousNameCount,0,sizeof(previousNameCount));std::memset(nameRuns,0,sizeof(nameRuns));
}
void Model::account(Medium m,uint8_t ch,uint32_t ms){
    unsigned index=unsigned(m);if(index<1||index>3)return;listening[index]+=ms;
    if(m==Medium::Wifi&&ch>0&&ch<15)channels[ch]+=ms;
}
static bool key(const Observation& a,const Observation& b){
    if(a.medium!=b.medium||a.kind!=b.kind)return false;
    if(a.medium==Medium::Ir)return a.protocol==b.protocol&&a.code==b.code&&a.bits==b.bits;
    if(a.medium==Medium::Wifi){
        if(a.kind==Kind::Disconnect)return a.channel==b.channel&&sameAddress(disconnectGroup(a),disconnectGroup(b));
        if(a.kind==Kind::Probe&&a.channel!=b.channel)return false;
    }
    return a.addressType==b.addressType&&!std::memcmp(a.address,b.address,6);
}
Entry* Model::ingest(const Observation& o){
    if(o.medium==Medium::All||unsigned(o.medium)>3)return nullptr;
    if(o.wifiFrame){
        const auto* sender=o.address;
        if(o.repeat)for(const auto&x:seen)
            if(x.used&&x.channel==o.channel&&x.sequence==o.sequence&&x.subtype==o.subtype
                &&sameAddress(x.address,sender)&&sameAddress(x.receiver,o.receiver)&&uint32_t(o.at-x.at)<3000)return nullptr;
        auto&x=seen[seenHead++%64];x.used=true;x.sequence=o.sequence;x.subtype=o.subtype;x.at=o.at;x.channel=o.channel;
        std::memcpy(x.address,sender,6);std::memcpy(x.receiver,o.receiver,6);
    }
    bool correlated=false;
    // REA-002/010: only a recent directed name match to this client and target
    // on the observed channel contributes to responsive AP evidence.
    for(auto&x:requests){
        if(x.hash&&uint32_t(o.at-x.at)>3000)x=Request{};
        if(o.wifiFrame&&o.subtype==5&&o.responseFromBssid&&unicast(o.address)&&o.nameFingerprint&&x.hash==o.nameFingerprint
            &&x.channel==o.channel&&sameAddress(x.client,o.receiver)
            &&(broadcast(x.target)||sameAddress(x.target,o.address)))correlated=true;
    }
    if(o.kind==Kind::Probe&&o.requestFingerprint&&unicast(o.address)&&(broadcast(o.receiver)||unicast(o.receiver))){
        auto&x=requests[requestHead++%16];x.hash=o.requestFingerprint;x.at=o.at;x.channel=o.channel;
        std::memcpy(x.client,o.address,6);std::memcpy(x.target,unicast(o.bssid)?o.bssid:o.receiver,6);
    }
    if(o.kind==Kind::AP&&o.wifiFrame&&o.subtype==8){Traffic*t=nullptr;for(auto&x:beacons)if(x.channel==o.channel&&!std::memcmp(x.address,o.address,6)){t=&x;break;}
        if(!t)for(auto&x:beacons)if(!x.channel){t=&x;t->channel=o.channel;std::memcpy(t->address,o.address,6);break;}
        if(t){
            if(!t->count)t->first=o.at;
            t->last=o.at;
            if(t->count!=UINT16_MAX)++t->count;
        }
        if(o.channel&&o.channel<15){
            auto& w=beaconWindows[o.channel];
            if(w.counted!=UINT32_MAX)++w.counted;
            if(!t&&w.untracked!=UINT32_MAX)++w.untracked;
        }
    }
    lastSample[unsigned(o.medium)]=o.at;
    if(o.flags&Pairing){if(pairCount!=65535)++pairCount;
        bool known=false;for(unsigned i=0;i<peerCount;++i)if(peers[i][6]==o.addressType&&!std::memcmp(peers[i],o.address,6))known=true;
        if(!known&&peerCount<32){std::memcpy(peers[peerCount],o.address,6);peers[peerCount++][6]=o.addressType;}
    }
    if(o.kind==Kind::AP&&o.wifiFrame&&o.subtype==8&&o.channel>0&&o.channel<15){
        auto& size=addressCount[o.channel];
        auto& list=addresses[o.channel];
        unsigned i=0;
        while(i<size&&!sameAddress(list[i],o.address))++i;
        if(i==size&&size<32)std::memcpy(list[size++],o.address,6);
    }
    if(o.kind==Kind::AP&&(!o.wifiFrame||o.subtype==8)&&o.name[0]&&o.channel>0&&o.channel<15){
        uint64_t hash=o.nameFingerprint;
        if(!hash){
            hash=14695981039346656037ULL;
            for(const char* c=o.name;*c;++c){hash^=uint8_t(*c);hash*=1099511628211ULL;}
        }
        const unsigned ch=o.channel;
        bool known=false;
        for(unsigned i=0;i<nameCount[ch];++i)if(names[ch][i].hash==hash)known=true;
        if(!known&&nameCount[ch]<32){
            auto& item=names[ch][nameCount[ch]++];
            item.hash=hash;std::memcpy(item.bssid,o.address,6);
        }
    }
    Entry* e=nullptr;for(unsigned i=0;i<count;++i)if(key(entries[i].obs,o)){e=&entries[i];break;}
    if(!e){
        unsigned perMedium=0;for(unsigned i=0;i<count;++i)if(entries[i].obs.medium==o.medium)++perMedium;
        const unsigned quota=o.medium==Medium::Wifi?32:o.medium==Medium::Ble?24:8;
        if(count>=Capacity||perMedium>=quota){
            uint32_t oldestAge=0;
            for(unsigned i=0;i<count;++i){auto& candidate=entries[i];
                if(candidate.obs.medium!=o.medium||candidate.id==pinnedId||candidate.id==focusedId||attention(candidate))continue;
                uint32_t age=o.at-candidate.last;
                if(!e||age>oldestAge){e=&candidate;oldestAge=age;}
            }
            if(!e){++discarded;return nullptr;}
            rememberAlerts();archive(*e);*e=Entry{};++replaced;
        }else {e=&entries[count++];*e=Entry{};}
        e->id=nextId++;e->first=o.at;
    }
    const uint16_t previous=e->flags;
    const bool pwnRepeat=o.kind==Kind::PwnGrid&&e->count&&recent(*e)&&e->obs.channel==o.channel
        &&uint32_t(o.at-e->last)<=3000&&o.sequence!=e->obs.sequence;
    const bool moved=e->count&&e->obs.channel!=o.channel;
    const bool responseExpired=uint32_t(o.at-e->responseAt)>3000;
    if(responseExpired&&e->responseNames&&!(e->flags&KarmaPattern)&&windowObserver){
        DetectionWindow w{};w.at=o.at;w.entry=e->id;w.channel=e->obs.channel;
        w.channelMs=clock(e->obs);
        w.rule=KarmaPattern;w.count=e->responseNames;w.peers=e->responseMultipleClients?2:1;
        w.event=WindowEvent::KarmaPartial;w.enabled=enabledRules&KarmaPattern;
        std::memcpy(w.bssid,e->obs.address,6);windowObserver(windowContext,w);
    }
    if(moved||responseExpired){
        e->responseNames=0;e->responseMultipleClients=false;
        for(auto&hash:e->responseHashes)hash=0;
    }
    const bool beacon=!o.wifiFrame||o.subtype==8;
    const bool beaconChurn=beacon&&!moved&&o.nameFingerprint&&e->beaconName
        &&e->beaconName!=o.nameFingerprint&&uint32_t(o.at-e->beaconAt)<=3000;
    if(beacon&&o.nameFingerprint){e->beaconName=o.nameFingerprint;e->beaconAt=o.at;}
    e->obs=o;e->obs.requestFingerprint=0;e->last=o.at;e->heardAt=clock(o);if(e->count!=UINT32_MAX)++e->count;
    e->flags=(e->flags&(DisconnectBurst|PairingBurst|ManyNames|ProbeBurst|Impersonation|BeaconBurst|KarmaPattern|PwnGridAlarm|RogueAP))|o.flags;
    if(moved){
        e->beaconName=beacon?o.nameFingerprint:0;e->churnAt=0;
        e->flags&=~uint16_t(BeaconBurst|ManyNames|Impersonation|KarmaPattern);
    }
    if(responseExpired){e->flags&=~KarmaPattern;e->warning&=~KarmaPattern;}
    if(o.kind==Kind::PwnGrid){
        if(moved)e->flags&=~PwnGridAlarm;
        if(pwnRepeat)e->flags|=PwnGridAlarm;
        else if(!(e->flags&PwnGridAlarm))e->warning|=PwnGridAlarm;
        if(e->flags&PwnGridAlarm)e->warning&=~PwnGridAlarm;
    }
    if(o.kind==Kind::Probe&&(!o.wifiFrame||unicast(o.address))){
        if(e->windowFrames!=UINT16_MAX)++e->windowFrames;
        if(o.requestFingerprint&&e->windowDirected!=UINT16_MAX)++e->windowDirected;
    }
    if(o.kind==Kind::Disconnect&&(!o.wifiFrame||o.disconnectRole!=DisconnectRole::Unknown)){
        if(e->windowFrames!=UINT16_MAX)++e->windowFrames;
        if(o.disconnectRole==DisconnectRole::Broadcast&&e->windowBroadcast!=UINT16_MAX)++e->windowBroadcast;
        if(o.subtype==12&&e->windowDeauth!=UINT16_MAX)++e->windowDeauth;
        if(o.subtype==10&&e->windowDisassoc!=UINT16_MAX)++e->windowDisassoc;
    }
    if(correlated){
        if(!e->responseNames){e->responseAt=o.at;std::memcpy(e->responseClient,o.receiver,6);}
        else if(!sameAddress(e->responseClient,o.receiver))e->responseMultipleClients=true;
        bool known=false;
        for(auto hash:e->responseHashes)if(hash==o.nameFingerprint)known=true;
        if(!known&&e->responseNames<3)e->responseHashes[e->responseNames++]=o.nameFingerprint;
        if(e->responseNames>=2)e->warning|=KarmaPattern;
        // Independent recipient evidence separates a repeated single-client exchange.
        if(e->responseNames>=3&&e->responseMultipleClients){
            e->flags|=KarmaPattern;e->measuredCount=e->responseNames;e->windowMs=3000;e->measuredPeers=2;
        }
    }
    if(beaconChurn)e->churnAt=o.at;
    if(beaconChurn&&!(e->flags&KarmaPattern)){e->flags|=Impersonation;e->measuredCount=2;e->windowMs=3000;}
    if(o.kind==Kind::AP){
        if(o.name[0])for(unsigned i=0;i<count;++i){auto& other=entries[i];
            if(&other!=e&&other.obs.kind==Kind::AP&&other.obs.name[0]&&!std::strcmp(other.obs.name,o.name)
                &&other.obs.nameFingerprint==o.nameFingerprint&&other.obs.security!=o.security&&recent(other)&&uint32_t(o.at-other.last)<60000){
                e->flags|=SecurityMismatch;e->referenceSecurity=other.obs.security;if(!(other.flags&SecurityMismatch)){other.acknowledged=false;if(!other.ignored&&(enabledRules&SecurityMismatch))++alertRevision;}other.flags|=SecurityMismatch;other.referenceSecurity=o.security;other.evidenceFlags|=SecurityMismatch;
            }
        }
        for(unsigned i=0;i<baselineCount;++i){const auto& b=baseline[i];
            if(!std::memcmp(b.address,o.address,6)&&(b.security!=o.security||b.nameFingerprint!=o.nameFingerprint||std::strcmp(b.name,o.name))){e->flags|=BaselineChanged;e->referenceSecurity=b.security;e->baselineNameChanged=b.nameFingerprint!=o.nameFingerprint||std::strcmp(b.name,o.name);}
        }
    }
    if(correlated&&windowObserver&&(e->responseNames<=2||!(previous&KarmaPattern))){
        DetectionWindow w{};w.at=o.at;w.entry=e->id;w.channel=o.channel;
        w.channelMs=clock(o);w.rule=KarmaPattern;w.count=e->responseNames;w.peers=e->responseMultipleClients?2:1;
        w.event=(e->flags&KarmaPattern)?WindowEvent::KarmaConfirmed:WindowEvent::KarmaPartial;
        w.active=e->flags&KarmaPattern;w.enabled=enabledRules&KarmaPattern;
        std::memcpy(w.bssid,o.address,6);windowObserver(windowContext,w);
    }
    if(e->flags&KarmaPattern)e->warning&=~KarmaPattern;
    const auto conflict=e->flags&(SecurityMismatch|BaselineChanged);
    const auto responsive=e->flags&(KarmaPattern|Impersonation);
    e->flags&=~RogueAP;
    e->warning&=~RogueAP;
    if((conflict&&(responsive&KarmaPattern))||((conflict&SecurityMismatch)&&(responsive&Impersonation)))e->flags|=RogueAP;
    else if(conflict||responsive)e->warning|=RogueAP;
    if((e->warning&enabledRules)&&!e->ignored)warningChannel=o.channel;
    if(!e->samples||uint32_t(o.at-e->history[(e->head+History-1)%History].at)>=500){
        e->history[e->head]={o.at,o.rssi};e->head=(e->head+1)%History;if(e->samples<History)++e->samples;
    }
    e->evidenceFlags|=e->flags&enabledRules;
    if((e->flags&enabledRules&~previous)&&!e->ignored){e->acknowledged=false;++alertRevision;}
    rememberAlerts(); // Record detector evidence before notification/audio suppression.
    return e;
}
void Model::noteFocus(uint8_t channel,uint32_t at,bool start){
    if(!windowObserver||channel<1||channel>14)return;
    DetectionWindow w{};w.at=at;w.channel=channel;w.channelMs=channels[channel];
    w.event=start?WindowEvent::FocusStart:WindowEvent::FocusEnd;
    windowObserver(windowContext,w);
}
static void addBounded(uint32_t& value,uint32_t amount){
    value+=std::min(amount,UINT32_MAX-value);
}
void Model::noteBeaconRx(uint8_t channel,uint32_t received,uint32_t dropped){
    if(!channel||channel>=15)return;
    auto& w=beaconWindows[channel];
    addBounded(w.received,received);
    addBounded(w.dropped,dropped);
    addBounded(beaconRx[channel].received,received);
    addBounded(beaconRx[channel].dropped,dropped);
}
void Model::noteBeaconDwell(uint8_t channel,uint32_t listening,uint32_t tickPause){
    if(!channel||channel>=15)return;
    auto& w=beaconWindows[channel];
    addBounded(w.listenMs,listening);
    w.maxTickMs=std::max(w.maxTickMs,tickPause);
}
void Model::noteBeaconChannel(uint8_t channel,uint32_t at,bool entering){
    if(!channel||channel>=15)return;
    auto& w=beaconWindows[channel];
    if(entering){if(!w.start)w.start=at;w.enteredAt=at;addBounded(w.visits,1);}
    else{w.exitedAt=at;addBounded(w.exits,1);}
}
void Model::evaluate(uint32_t now){
    for(unsigned i=0;i<count;++i){
        auto& e=entries[i];
        if(!recent(e)){e.flags&=~AlertRules;e.warning=0;e.burstRuns=0;}
        if(e.obs.medium==Medium::Wifi&&uint32_t(lastSample[1]-e.responseAt)>3000){e.flags&=~KarmaPattern;e.warning&=~KarmaPattern;}
        if(e.obs.medium==Medium::Wifi&&uint32_t(lastSample[1]-e.churnAt)>3000)e.flags&=~Impersonation;
        if(!(e.flags&(KarmaPattern|Impersonation)))e.flags&=~RogueAP;
    }
    // Rates use actual listening time on each channel, not wall-clock scan time.
    for(unsigned ch=1;ch<15;++ch)if(channels[ch]-wifiWindow[ch]>=400){
        uint64_t duration=channels[ch]-wifiWindow[ch];
        auto emit=[&](uint16_t rule,uint16_t frames,unsigned threshold,uint8_t runs,bool reached,
                      const Entry* e,const uint8_t* bssid,uint8_t peers=0,WindowEvent event=WindowEvent::Rate){
            if(!windowObserver)return;
            DetectionWindow w{};
            w.channelMs=channels[ch];w.at=now;w.listeningMs=uint32_t(duration);w.channel=ch;
            w.rule=rule;w.event=event;w.count=frames;w.threshold=uint8_t(threshold);w.runs=runs;w.peers=peers;
            w.reached=reached;w.enabled=enabledRules&rule;
            if(e){
                w.entry=e->id;w.active=e->flags&rule;w.expected=e->ignored;
                if(rule==DisconnectBurst){
                    w.deauth=e->windowDeauth;w.disassoc=e->windowDisassoc;w.broadcast=e->windowBroadcast;
                }
            }
            if(bssid)std::memcpy(w.bssid,bssid,6);
            windowObserver(windowContext,w);
        };
        auto& coverage=beaconWindows[ch];
        for(const auto& traffic:beacons){
            if(traffic.channel)++coverage.occupied;
            if(traffic.channel==ch&&traffic.count)++coverage.tracked;
        }
        if(windowObserver&&(coverage.listenMs||coverage.received||coverage.visits||coverage.exits)){
            DetectionWindow w{};
            w.at=now;w.channel=ch;w.channelMs=channels[ch];w.listeningMs=uint32_t(duration);
            w.rule=BeaconBurst;w.beacon=coverage;w.beacon.decision=BeaconDecision::Coverage;
            windowObserver(windowContext,w);
        }
        for(auto&t:beacons)if(t.channel==ch){
            // Track sustained rates per BSSID across two evaluated windows.
            const bool reached=uint64_t(t.count)*1000>=40*duration;
            const bool warn=uint64_t(t.count)*1000>=25*duration;
            const auto runsBefore=t.runs;
            t.runs=reached?uint8_t(std::min(2,int(t.runs)+1)):0;
            const Entry* observed=nullptr;
            WindowEvent transition=WindowEvent::Rate;
            bool warningChanged=false;
            for(unsigned i=0;i<count;++i){auto&e=entries[i];if(e.obs.kind!=Kind::AP||e.obs.channel!=ch||std::memcmp(e.obs.address,t.address,6))continue;
                observed=&e;
                const bool hadWarning=e.warning&BeaconBurst;
                e.warning&=~BeaconBurst;
                if(warn&&t.runs<2){e.warning|=BeaconBurst;if((enabledRules&BeaconBurst)&&!e.ignored)warningChannel=ch;}
                warningChanged=hadWarning!=bool(e.warning&BeaconBurst);
                bool was=e.flags&BeaconBurst;if(t.runs>=2){e.flags|=BeaconBurst;e.evidenceFlags|=BeaconBurst;if(!(e.flags&KarmaPattern)){e.measuredCount=t.count;e.windowMs=uint32_t(duration);}}else e.flags&=~BeaconBurst;
                if(was!=bool(e.flags&BeaconBurst))transition=was?WindowEvent::Cleared:WindowEvent::Activated;
                if(!was&&(e.flags&enabledRules&BeaconBurst)&&!e.ignored){e.acknowledged=false;++alertRevision;}}
            if(windowObserver&&(t.count||warningChanged||transition!=WindowEvent::Rate)){
                DetectionWindow w{};
                w.at=now;w.channel=ch;w.channelMs=channels[ch];w.listeningMs=uint32_t(duration);
                w.rule=BeaconBurst;w.event=transition;w.count=t.count;w.threshold=40;
                w.runs=t.runs;w.reached=reached;w.enabled=enabledRules&BeaconBurst;
                if(observed){w.entry=observed->id;w.active=observed->flags&BeaconBurst;w.expected=observed->ignored;}
                std::memcpy(w.bssid,t.address,6);
                w.beacon=coverage;w.beacon.first=t.first;w.beacon.last=t.last;w.beacon.runsBefore=runsBefore;
                w.beacon.warningChanged=warningChanged;
                w.beacon.decision=!observed?BeaconDecision::NoEntry:!w.enabled?BeaconDecision::Disabled:
                    w.expected?BeaconDecision::Expected:w.active?BeaconDecision::Alert:
                    reached?BeaconDecision::AwaitingSecond:warn?BeaconDecision::Warning:BeaconDecision::BelowWarning;
                windowObserver(windowContext,w);
            }
            t.count=0;t.first=t.last=0;if(!t.runs)t=Traffic{};
        }
        coverage=BeaconWindow{};
        coverage.start=now;
        for(unsigned i=0;i<count;++i){
            auto&e=entries[i];
            if(e.obs.channel!=ch||(e.obs.kind!=Kind::Disconnect&&e.obs.kind!=Kind::Probe))continue;
            const bool disconnect=e.obs.kind==Kind::Disconnect;
            const uint16_t rule=disconnect?DisconnectBurst:ProbeBurst;
            const bool was=e.flags&rule;
            const unsigned rate=disconnect?20:40;
            const bool burst=uint64_t(e.windowFrames)*1000>=rate*duration;
            if(burst)e.burstRuns=uint8_t(std::min(2,int(e.burstRuns)+1));
            // One subthreshold nonempty window keeps an active episode stable.
            else if(was&&e.burstRuns==2&&e.windowFrames)e.burstRuns=1;
            else e.burstRuns=0;
            if(e.burstRuns==2||(was&&e.burstRuns==1)){
                e.flags|=rule;e.evidenceFlags|=rule;
                if(burst){
                    e.measuredCount=e.windowFrames;e.windowMs=uint32_t(duration);
                    e.measuredDirected=e.windowDirected;e.measuredBroadcast=e.windowBroadcast;
                }
                if(!was&&(enabledRules&rule)&&!e.ignored){e.acknowledged=false;++alertRevision;}
            }else e.flags&=~rule;
            e.warning&=~rule;
            if(burst&&!(e.flags&rule)){e.warning|=rule;if((enabledRules&rule)&&!e.ignored)warningChannel=ch;}
            if(disconnect&&(e.windowFrames||was))
                emit(rule,e.windowFrames,20,e.burstRuns,burst,&e,disconnectGroup(e.obs),0,
                     was==bool(e.flags&rule)?WindowEvent::Rate:was?WindowEvent::Cleared:WindowEvent::Activated);
            e.windowFrames=e.windowDirected=e.windowBroadcast=e.windowDeauth=e.windowDisassoc=0;
        }
        // REA-001/003/010: a dense, stable AP inventory is ordinary. Compare
        // distinct names between successive channel windows for continued churn.
        unsigned novel=0,distinctBssids=0;
        for(unsigned i=0;i<nameCount[ch];++i){
            const auto& name=names[ch][i];
            bool alreadyPresent=false,knownBssid=false;
            for(unsigned j=0;j<previousNameCount[ch];++j)
                if(previousNames[ch][j]==name.hash)alreadyPresent=true;
            for(unsigned j=0;j<i;++j)if(sameAddress(names[ch][j].bssid,name.bssid))knownBssid=true;
            if(!alreadyPresent)++novel;
            if(!knownBssid)++distinctBssids;
        }
        unsigned newAddresses=0;
        for(unsigned i=0;i<addressCount[ch];++i){
            unsigned j=0;
            while(j<previousAddressCount[ch]&&!sameAddress(addresses[ch][i],previousAddresses[ch][j]))++j;
            if(j==previousAddressCount[ch])++newAddresses;
        }
        // Seed the first two observed windows before evaluating network churn.
        if((nameCount[ch]||addressCount[ch])&&warmup[ch]<3)++warmup[ch];
        const bool ready=warmup[ch]>=3;
        const bool many=ready&&uint64_t(novel)*1000>=25*duration;
        const bool manyAddresses=ready&&uint64_t(newAddresses)*1000>=20*duration;
        const bool warn=ready&&uint64_t(std::max(novel,newAddresses))*1000>=10*duration;
        addressRuns[ch]=manyAddresses?uint8_t(std::min(2,int(addressRuns[ch])+1)):0;
        nameRuns[ch]=many?uint8_t(std::min(2,int(nameRuns[ch])+1)):0;
        bool apAvailable=false;
        for(unsigned i=0;i<count;++i){
            const auto& e=entries[i];
            if(e.obs.kind==Kind::AP&&e.obs.channel==ch&&recent(e)){apAvailable=true;break;}
        }
        // A channel-wide event has one identity throughout an episode, even as AP entries rotate.
        auto& alert=channelAlarms[ch-1];
        const bool was=alert.flags&ManyNames, hadWarning=alert.warning&ManyNames;
        const bool confirmed=nameRuns[ch]>=2||addressRuns[ch]>=2;
        const bool warning=warn&&!confirmed;
        const bool addressEvidence=addressRuns[ch]>nameRuns[ch];
        if((confirmed||warning)&&!alert.id){
            alert.id=0x80000000u|ch;alert.first=now;
            alert.obs.medium=Medium::Wifi;alert.obs.kind=Kind::Channel;alert.obs.channel=ch;
            std::snprintf(alert.obs.name,sizeof(alert.obs.name),"Channel %u activity",ch);
        }
        alert.flags=confirmed?ManyNames:0;
        alert.warning=warning?ManyNames:0;
        if(confirmed||warning){
            alert.heardAt=channels[ch];alert.last=now;
            alert.measuredCount=addressEvidence?newAddresses:novel;
            alert.windowMs=uint32_t(duration);alert.measuredPeers=uint8_t(distinctBssids);
        }
        if(warning&&(enabledRules&ManyNames)&&!alert.ignored)warningChannel=ch;
        if(confirmed){
            alert.evidenceFlags|=ManyNames;
            if(!was&&(enabledRules&ManyNames)&&!alert.ignored){alert.acknowledged=false;++alertRevision;}
        }
        if(windowObserver&&(nameCount[ch]||addressCount[ch]||was||hadWarning)){
            DetectionWindow w{};
            w.at=now;w.channelMs=channels[ch];w.listeningMs=uint32_t(duration);w.channel=ch;
            w.rule=ManyNames;w.entry=alert.id;w.active=confirmed;w.enabled=enabledRules&ManyNames;
            w.expected=alert.ignored;w.apEntryMissing=!apAvailable;
            w.count=uint16_t(addressEvidence?newAddresses:novel);w.threshold=addressEvidence?20:25;
            w.runs=addressEvidence?addressRuns[ch]:nameRuns[ch];w.reached=addressEvidence?manyAddresses:many;
            w.peers=uint8_t(newAddresses);w.warning=warning;w.warningChanged=warning!=hadWarning;
            w.event=was!=confirmed?(was?WindowEvent::Cleared:WindowEvent::Activated):WindowEvent::Rate;
            windowObserver(windowContext,w);
        }
        previousAddressCount[ch]=addressCount[ch];
        std::memcpy(previousAddresses[ch],addresses[ch],addressCount[ch]*6);
        addressCount[ch]=0;
        previousNameCount[ch]=nameCount[ch];
        for(unsigned i=0;i<nameCount[ch];++i)previousNames[ch][i]=names[ch][i].hash;
        nameCount[ch]=0;wifiWindow[ch]=channels[ch];
    }
    if(listening[2]-bleWindow>=1000){uint64_t duration=listening[2]-bleWindow;
        bool burst=uint64_t(pairCount)*1000>=40*duration&&peerCount>=8;
        pairRuns=burst?uint8_t(std::min(2,int(pairRuns)+1)):0;
        for(unsigned i=0;i<count;++i)if(entries[i].flags&Pairing){bool was=entries[i].flags&PairingBurst;
            if(pairRuns>=2){entries[i].flags|=PairingBurst;entries[i].evidenceFlags|=PairingBurst;entries[i].measuredCount=pairCount;entries[i].windowMs=uint32_t(std::min(uint64_t(UINT32_MAX),duration));entries[i].measuredPeers=peerCount;}else entries[i].flags&=~PairingBurst;
            if(!was&&(entries[i].flags&enabledRules&PairingBurst)&&!entries[i].ignored){entries[i].acknowledged=false;++alertRevision;}
        }
        pairCount=0;peerCount=0;bleWindow=listening[2];
    }
    rememberAlerts();
}
void Model::rememberAlerts(){
    auto remember=[&](Entry& e){
        if(!(e.evidenceFlags&AlertRules))return;
        Entry* dest=nullptr;
        for(unsigned i=0;i<alertCount;++i)if(alertHistory[i].id==e.id){dest=&alertHistory[i];break;}
        if(!dest&&!(e.evidenceFlags&AlertRules&~e.rememberedRules))return;
        if(!dest){
            dest=&alertHistory[alertHead];alertHead=(alertHead+1)%AlertHistory;
            if(alertCount<AlertHistory)++alertCount;else ++alertHistoryOverwritten;
        }
        *dest=e;dest->flags&=~uint16_t(AlertRules);e.rememberedRules|=e.evidenceFlags&AlertRules;
    };
    for(unsigned i=0;i<count;++i)remember(entries[i]);
    for(auto& e:channelAlarms)remember(e);
}
const Entry& Model::alarmEntry(unsigned index)const{
    if(index<count)return entries[index];
    index-=count;
    return index<archiveCount?archived[index]:channelAlarms[index-archiveCount];
}
bool Model::liveAlarmIdentity(uint32_t id)const{
    if(!id)return false;
    for(unsigned i=0;i<count;++i)if(entries[i].id==id)return true;
    for(const auto& e:channelAlarms)if(e.id==id)return true;
    return false;
}
Entry* Model::find(uint32_t id){return const_cast<Entry*>(static_cast<const Model&>(*this).find(id));}
const Entry* Model::find(uint32_t id)const{
    if(!id)return nullptr;
    for(unsigned i=0;i<count;++i)if(entries[i].id==id)return &entries[i];
    for(const auto& e:channelAlarms)if(e.id==id)return &e;
    for(unsigned i=0;i<archiveCount;++i)if(archived[i].id==id)return &archived[i];
    for(unsigned i=0;i<alertCount;++i)if(alertHistory[i].id==id)return &alertHistory[i];
    return nullptr;
}
void Model::acknowledge(uint32_t id){if(auto* e=find(id))e->acknowledged=true;for(auto&e:archived)if(e.id==id)e.acknowledged=true;for(auto&e:alertHistory)if(e.id==id)e.acknowledged=true;}
void Model::expected(uint32_t id,bool value){if(auto* e=find(id))e->ignored=value;for(auto&e:archived)if(e.id==id)e.ignored=value;for(auto&e:alertHistory)if(e.id==id)e.ignored=value;}
unsigned Model::visible(Medium m,uint32_t* ids,unsigned max)const{unsigned n=0;for(unsigned i=0;i<count&&n<max;++i)if(m==Medium::All||entries[i].obs.medium==m)ids[n++]=entries[i].id;return n;}
unsigned Model::snapshot(uint32_t now){baselineCount=0;for(unsigned i=0;i<count&&baselineCount<Baselines;++i)if(entries[i].obs.kind==Kind::AP&&uint32_t(now-entries[i].last)<60000){
    auto& b=baseline[baselineCount++];std::memcpy(b.address,entries[i].obs.address,6);std::memcpy(b.name,entries[i].obs.name,33);b.security=entries[i].obs.security;b.nameFingerprint=entries[i].obs.nameFingerprint;
}return baselineCount;}
void Model::clearBaseline(){baselineCount=0;for(unsigned i=0;i<count;++i)entries[i].flags&=~BaselineChanged;}
uint64_t Model::clock(const Observation& o)const{return o.medium==Medium::Wifi&&o.channel>0&&o.channel<15?channels[o.channel]:listening[unsigned(o.medium)];}
bool Model::recent(const Entry& e)const{return clock(e.obs)-e.heardAt<(e.obs.medium==Medium::Wifi?3000u:10000u);}
void Model::archive(const Entry& entry){
 unsigned slot=archiveHead;
 for(unsigned i=0;i<Archive&&((pinnedId&&archived[slot].id==pinnedId)||(focusedId&&archived[slot].id==focusedId));++i)slot=(slot+1)%Archive;
 if(archiveCount<Archive)++archiveCount;else ++archiveOverwritten;
 archived[slot]=entry;archived[slot].flags&=~uint16_t(AlertRules);
 archiveHead=(slot+1)%Archive;
}
unsigned Model::listed(Medium m,uint32_t* ids,unsigned max,unsigned mode)const{
 unsigned n=0;
 if(mode==0){for(unsigned i=0;i<alertCount&&n<max;++i){const auto&e=alertHistory[i];if(m==Medium::All||e.obs.medium==m)ids[n++]=e.id;}
  for(unsigned i=0;i<alarmEntryCount()&&n<max;++i){
   const auto&e=alarmEntry(i);
   if(!(e.warning&enabledRules)||e.ignored||!recent(e)||(m!=Medium::All&&e.obs.medium!=m))continue;
   if(std::find(ids,ids+n,e.id)==ids+n)ids[n++]=e.id;
  }
  std::sort(ids,ids+n,[](uint32_t a,uint32_t b){return a>b;});return n;}
 for(unsigned i=0;i<count&&n<max;++i){const auto&e=entries[i];if(m!=Medium::All&&e.obs.medium!=m)continue;
  if(mode==0&&!attention(e))continue;if(mode==1&&!recent(e))continue;ids[n++]=e.id;
 }
 if(mode==2)for(unsigned i=0;i<archiveCount&&n<max;++i)if(m==Medium::All||archived[i].obs.medium==m)ids[n++]=archived[i].id;
 std::sort(ids,ids+n,[](uint32_t a,uint32_t b){return a>b;});return n;
}
unsigned Model::attention(const Entry& e)const{return !e.ignored&&recent(e)&&(e.flags&enabledRules)?1:0;}
const char* mediumName(Medium m){switch(m){case Medium::Wifi:return "Wi-Fi";case Medium::Ble:return "BLE";case Medium::Ir:return "IR";default:return "All";}}
const char* securityName(uint16_t s){if(s&SAE)return "WPA3 advertised";if(s&OWE)return "OWE advertised";if(s&RSN)return "RSN advertised";if(s&WPA)return "WPA advertised";return s&Privacy?"Privacy bit only":"Open advertised";}
const char* reason(const Entry& e){
    const uint16_t flags=(e.flags&AlertRules)?e.flags:uint16_t(e.flags|e.evidenceFlags);
    if(flags&RogueAP)return "Possible Rogue AP";
    if(flags&PwnGridAlarm)return "Repeated PwnGrid signature (spoofable)";
    if(flags&BaselineChanged)return "Changed since baseline";
    if(flags&SecurityMismatch)return "Same name, security differs";
    if(flags&KarmaPattern)return "AP answers changing requested names";
    if(flags&BeaconBurst)return "Sustained beacon burst";
    if(flags&DisconnectBurst)return "Repeated disconnect burst";
    if(flags&PairingBurst)return "Many pairing advertisers";
    if(flags&ManyNames)return "Many new SSIDs or BSSIDs";
    if(flags&ProbeBurst)return "Repeated probe burst";
    if(flags&Impersonation)return "One BSSID advertises changing names";
    if(e.warning&DisconnectBurst)return "Disconnect rate: first window";
    if(e.warning&BeaconBurst)return "Elevated beacon rate";
    if(e.warning&ManyNames)return "New SSIDs or BSSIDs arriving rapidly";
    if(e.warning&ProbeBurst)return "Probe rate: first window";
    if(e.warning&KarmaPattern)return "Early matched probe replies";
    if(e.warning&RogueAP)return "AP anomaly under review";
    if(flags&PwnGridHint)return "PwnGrid-like beacon";
    if(flags&Tracker)return "Find My-like payload";
    if(flags&FlipperName)return "Flipper-like name (low confidence)";
    if(flags&Pairing)return "Pairing advertisement";
    if(e.obs.kind==Kind::Disconnect)return "Disconnect frame observed";
    if(e.obs.kind==Kind::Probe)return "Probe activity (names not stored)";
    if(e.obs.kind==Kind::Infrared)return "IR signal received";
    return e.obs.kind==Kind::AP?"Portal UNKNOWN / AP observed":"BLE advertisement";
}
const char* explanation(const Entry& e){
    const uint16_t flags=(e.flags&AlertRules)?e.flags:uint16_t(e.flags|e.evidenceFlags);
    if(flags&RogueAP)return "Multiple AP anomalies coincide. Vendor and portal content are UNKNOWN.";
    if(flags&PwnGridAlarm)return "Repeated self-advertisements match a spoofable PwnGrid signature.";
    if(flags&(SecurityMismatch|BaselineChanged))return "Guest networks, mesh or a replaced router can explain this. Review before connecting.";
    if(flags&KarmaPattern)return "Directed responses match three names requested by at least two client addresses. Misconfigured APs can explain this; Karma intent and portal content are UNKNOWN.";
    if(flags&BeaconBurst)return "One BSSID sent at least 40 beacons/s in two listening windows. Fast beacon configuration can explain this; not proof of an attack.";
    if(flags&DisconnectBurst)return "Repeated disconnects grouped by BSSID and channel. Reconnects can explain this; AP/client address roles can be spoofed.";
    if(flags&PairingBurst)return "High pairing traffic from several addresses. A busy room can explain this; no device attribution.";
    if(flags&ManyNames)return "Many distinct beacon names changed between channel windows. Busy venues can explain this; it does not identify a Pineapple or Karma attack.";
    if(flags&ProbeBurst)return "Sustained probe traffic from one transmitter on this channel. Busy clients can explain this; requested names are not stored.";
    if(flags&Impersonation)return "Rapid name changes on one BSSID; misconfiguration can explain this. Not proof of Karma or a portal.";
    if(flags&PwnGridHint)return "Sender and advertisement fields match a spoofable PwnGrid signature. Device identity and deauth activity are UNKNOWN.";
    if(flags&Tracker)return "Payload resembles an Apple Find My beacon. Repeated sightings do not prove that someone follows you.";
    if(flags&FlipperName)return "Only an advertised name matches. Anyone can copy it; this is not proof of a Flipper or harmful activity.";
    if(e.obs.medium==Medium::Ir)return "An ordinary remote can send this code. IR does not identify its sender or intent.";
    if(e.obs.kind==Kind::AP)return PussySnatcher::passivePortalReason();
    return "Observed activity alone does not establish device identity or harmful intent. Silent devices may remain unseen.";
}
}

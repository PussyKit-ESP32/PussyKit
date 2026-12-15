#pragma once
#include <cstddef>
#include <cstdint>
namespace PussySense {
constexpr unsigned Capacity=64, History=20, Baselines=32, Archive=16, ViewCapacity=256;
constexpr const char* RulesVersion="PS-1.5";
enum class Medium:uint8_t { All, Wifi, Ble, Ir };
enum class Kind:uint8_t { AP, Disconnect, Probe, Advert, Infrared, PwnGrid, Channel };
enum Flag:uint16_t { SecurityMismatch=1, BaselineChanged=2, DisconnectBurst=4,
    PairingBurst=8, ManyNames=16, Tracker=32, FlipperName=64, Pairing=128, ProbeBurst=256, Impersonation=512, BeaconBurst=1024, KarmaPattern=2048, PwnGridHint=4096, RogueAP=8192, PwnGridAlarm=16384 };
enum Security:uint16_t { Privacy=1, WPA=2, RSN=4, SAE=8, OWE=16, PMFCapable=32, PMFRequired=64 };
constexpr uint16_t AlertRules=SecurityMismatch|BaselineChanged|DisconnectBurst|PairingBurst|ManyNames|ProbeBurst|Impersonation|BeaconBurst|KarmaPattern|RogueAP|PwnGridAlarm;
enum class DisconnectRole:uint8_t { Unknown, FromAP, FromClient, Broadcast };
struct Observation {
    Medium medium=Medium::All; Kind kind=Kind::AP;
    uint8_t address[6]{}; uint8_t addressType=0,channel=0;
    int8_t rssi=0; uint32_t at=0; char name[33]{};
    uint16_t security=0, flags=0, manufacturer=0xffff, service=0, protocol=0,bits=0;
    uint64_t code=0,nameFingerprint=0; bool repeat=false;
    uint64_t requestFingerprint=0; uint8_t receiver[6]{}; uint16_t sequence=0; uint8_t subtype=0; bool wifiFrame=false;
    uint8_t bssid[6]{}; DisconnectRole disconnectRole=DisconnectRole::Unknown;
    bool protectedFrame=false,responseFromBssid=false; uint16_t reasonCode=0;
};
struct Sample { uint32_t at=0; int8_t rssi=0; };
struct Entry {
    Observation obs{}; uint32_t id=0,first=0,last=0,count=0;
    uint16_t flags=0,rememberedRules=0,warning=0; bool ignored=false; uint8_t samples=0,head=0;
    uint32_t measuredCount=0,windowMs=0; uint16_t referenceSecurity=0; uint8_t measuredPeers=0; bool baselineNameChanged=false;
    uint64_t heardAt=0; uint16_t evidenceFlags=0; bool acknowledged=false;
    uint32_t responseAt=0,beaconAt=0,churnAt=0; uint64_t responseHashes[3]{}, beaconName=0;
    uint8_t responseClient[6]{}; uint8_t responseNames=0; bool responseMultipleClients=false;
    uint16_t windowFrames=0, windowDirected=0, windowBroadcast=0, windowDeauth=0, windowDisassoc=0;
    uint8_t burstRuns=0;
    uint16_t measuredDirected=0, measuredBroadcast=0;
    Sample history[History]{};
};
struct Baseline { uint8_t address[6]{}; char name[33]{}; uint16_t security=0; uint64_t nameFingerprint=0; };
enum class WindowEvent:uint8_t { Rate, Activated, Cleared, KarmaPartial, KarmaConfirmed, FocusStart, FocusEnd };
enum class BeaconDecision:uint8_t { None, BelowWarning, Warning, AwaitingSecond, Alert, NoEntry, Disabled, Expected, Coverage };
struct BeaconRxTotal { uint32_t received=0,dropped=0; };
struct BeaconWindow {
    uint32_t start=0, first=0, last=0, received=0, dropped=0, counted=0, untracked=0;
    uint32_t listenMs=0, maxTickMs=0, enteredAt=0, exitedAt=0, visits=0, exits=0;
    uint8_t tracked=0, occupied=0, runsBefore=0;
    BeaconDecision decision=BeaconDecision::None;
    bool warningChanged=false;
};
struct DetectionWindow {
    uint64_t channelMs;
    uint32_t at, listeningMs, entry;
    uint16_t rule, count, deauth, disassoc, broadcast;
    uint8_t channel, threshold, runs, peers;
    bool reached, active, enabled, expected;
    uint8_t bssid[6];
    WindowEvent event;
    BeaconWindow beacon{};
    bool apEntryMissing=false, warningChanged=false, warning=false;
};
struct Model {
    Entry entries[Capacity]{}, archived[Archive]{}; unsigned archiveCount=0,archiveHead=0;
    uint32_t replaced=0,archiveOverwritten=0,pinnedId=0,focusedId=0; unsigned count=0; uint32_t nextId=1,discarded=0,malformed=0;
    uint64_t listening[4]{}, channels[15]{}; uint32_t lastSample[4]{};
    Baseline baseline[Baselines]{}; unsigned baselineCount=0;
    uint16_t enabledRules=AlertRules;
    static constexpr unsigned AlertHistory=256;Entry alertHistory[AlertHistory]{};unsigned alertCount=0,alertHead=0;uint32_t alertHistoryOverwritten=0;
    uint32_t alertRevision=0;
    uint8_t warningChannel=0;
    uint32_t confirmedEpisodes=0;
    BeaconRxTotal beaconRx[15]{};
    unsigned alarmEntryCount() const { return count+archiveCount+14; }
    const Entry& alarmEntry(unsigned index) const;
    const Entry& channelAlarm(uint8_t channel) const { return channelAlarms[channel-1]; }
    bool liveAlarmIdentity(uint32_t id) const;
    void rememberAlerts();
    void acknowledge(uint32_t id);
    void expected(uint32_t id,bool value);
    void reset();
    void account(Medium m,uint8_t channel,uint32_t ms);
    Entry* ingest(const Observation& o);
    Entry* find(uint32_t id);
    const Entry* find(uint32_t id) const;
    unsigned visible(Medium m,uint32_t* ids,unsigned max) const;
    unsigned listed(Medium m,uint32_t* ids,unsigned max,unsigned mode) const;
    bool recent(const Entry& e) const;
    uint64_t clock(const Observation& o) const;
    void archive(const Entry& e);
    unsigned snapshot(uint32_t now);
    void clearBaseline();
    void evaluate(uint32_t now=0);
    void noteFocus(uint8_t channel,uint32_t at,bool start);
    void noteBeaconRx(uint8_t channel,uint32_t received,uint32_t dropped);
    void noteBeaconDwell(uint8_t channel,uint32_t listening,uint32_t tickPause);
    void noteBeaconChannel(uint8_t channel,uint32_t at,bool entering);
    using WindowObserver=void(*)(void*,const DetectionWindow&);
    void observeWindows(WindowObserver cb,void* context){windowObserver=cb;windowContext=context;}
    unsigned attention(const Entry& e) const;
private:
    WindowObserver windowObserver=nullptr;void* windowContext=nullptr;
    uint64_t wifiWindow[15]{},bleWindow=0;
    Entry channelAlarms[14]{};
    uint16_t pairCount=0;
    uint8_t peers[32][7]{}; unsigned peerCount=0;
    uint8_t pairRuns=0;
    struct BeaconName { uint64_t hash=0; uint8_t bssid[6]{}; };
    BeaconName names[15][32]{};
    uint64_t previousNames[15][32]{};
    uint8_t nameCount[15]{},previousNameCount[15]{},nameRuns[15]{},addressRuns[15]{};
    uint8_t addresses[15][32][6]{},previousAddresses[15][32][6]{};
    uint8_t addressCount[15]{},previousAddressCount[15]{},warmup[15]{};
    struct Request { uint64_t hash=0; uint32_t at=0; uint8_t client[6]{},target[6]{}; uint8_t channel=0; } requests[16]{};
    unsigned requestHead=0;
    struct Traffic {
        uint8_t address[6]{}; uint8_t channel=0,runs=0; uint16_t count=0;
        uint32_t first=0,last=0;
    } beacons[32]{};
    BeaconWindow beaconWindows[15]{};
    struct Seen { uint8_t address[6]{},receiver[6]{}; uint16_t sequence=0; uint8_t subtype=0,channel=0; uint32_t at=0; bool used=false; } seen[64]{};
    unsigned seenHead=0;
};
bool parseWifi(const uint8_t* p,size_t n,uint8_t channel,int8_t rssi,uint32_t at,Observation& o);
bool parseBle(const uint8_t* p,size_t n,const uint8_t* address,uint8_t addressType,int8_t rssi,uint32_t at,Observation& o);
const char* mediumName(Medium m);
const char* reason(const Entry& e);
const char* explanation(const Entry& e);
const char* securityName(uint16_t s);
void sanitize(char* out,size_t capacity,const uint8_t* in,size_t length);
}

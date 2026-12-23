#pragma once
#include <string>
#include <algorithm>
#include <cstdint>
namespace PussyPot { namespace Discord {
// Dispatched means the complete request was accepted by the TLS write API.
// It does not confirm HTTP success, server processing or message delivery.
template<class Client,class Clock,class Cancel>
bool sendRequest(Client& client,Clock& clock,Cancel cancelled,const std::string& request){
 size_t pos=0;uint32_t started=clock.now();
 while(pos<request.size()&&!cancelled()&&uint32_t(clock.now()-started)<5000){size_t offered=std::min(size_t(256),request.size()-pos);int n=client.write(reinterpret_cast<const uint8_t*>(request.data())+pos,offered);if(n<=0||size_t(n)>offered)break;pos+=size_t(n);clock.pause();}
 if(pos!=request.size()||cancelled()){client.stop();return false;}
 // Preserve the proven .72 receive lifecycle before closing TLS. Discard bytes;
 // do not parse, store or claim an HTTP acknowledgement or confirmed delivery.
 size_t received=0;uint32_t begin=clock.now();
 while(!cancelled()&&uint32_t(clock.now()-begin)<5000&&received<2048){while(client.available()&&received<2048&&!cancelled()&&uint32_t(clock.now()-begin)<5000){int c=client.read();if(c<0)break;++received;}if(!client.connected()&&!client.available())break;clock.pause();}
 client.stop();return !cancelled();
}
template<class Client,class Cancel>
bool connect(Client& client,const uint8_t* ca,bool validTime,Cancel cancelled){if(!validTime||!ca||cancelled())return false;client.setCACertBundle(ca);client.setHandshakeTimeout(5);client.setTimeout(3000);if(!client.connect("discord.com",443,3000))return false;if(cancelled()){client.stop();return false;}return true;}
inline bool canStart(bool enabled,bool validHook,bool queueExists,bool workerExists){return enabled&&validHook&&!queueExists&&!workerExists;}
inline bool canReap(bool workerExists,bool done){return workerExists&&done;}
inline bool canEnqueue(bool stopping,bool queueExists){return !stopping&&queueExists;}
inline unsigned pendingOnStop(bool alreadyStopping,unsigned pending){return alreadyStopping?0:pending;}
inline bool canDeliver(bool stopping,uint32_t now,uint32_t expires){return !stopping&&int32_t(now-expires)<0;}
inline int enqueueState(bool accepted){return accepted?1:4;}
}}

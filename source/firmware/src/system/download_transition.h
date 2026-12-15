#pragma once
#include <cstdint>
#include <cstring>
namespace pkdownload {
enum class Stage {Idle,Prepared,AwaitAck,Ready,Entering,Failed};
// RAM-only, one-shot intent. Authentication/readiness belong to existing owners.
class Transition {
 Stage stage_=Stage::Idle;uint32_t session_=0,at_=0;char nonce_[33]{};
public:
 Stage stage()const{return stage_;}
 bool terminal()const{return stage_==Stage::AwaitAck||stage_==Stage::Ready||stage_==Stage::Entering;}
 bool prepare(uint32_t now,uint32_t session,const char* nonce){if(terminal()||!session||!nonce||std::strlen(nonce)!=32)return false;session_=session;at_=now;std::memcpy(nonce_,nonce,33);stage_=Stage::Prepared;return true;}
 bool canCommit(uint32_t now,uint32_t session,const char* nonce)const{if(stage_!=Stage::Prepared||uint32_t(now-at_)>=15000||!session||session!=session_||!nonce||std::strlen(nonce)!=32)return false;unsigned diff=0;for(unsigned i=0;i<32;++i)diff|=unsigned(nonce_[i]^nonce[i]);return diff==0;}
 bool commit(uint32_t now,uint32_t session,const char* nonce){if(!canCommit(now,session,nonce))return false;std::memset(nonce_,0,sizeof(nonce_));session_=0;at_=now;stage_=Stage::AwaitAck;return true;}
 bool ack(uint32_t now){if(stage_!=Stage::AwaitAck)return false;if(uint32_t(now-at_)>=1000){cancel();return false;}stage_=Stage::Ready;return true;}
 void expire(uint32_t now){if((stage_==Stage::Prepared&&uint32_t(now-at_)>=15000)||(stage_==Stage::AwaitAck&&uint32_t(now-at_)>=1000))cancel();}
 void cancel(){stage_=Stage::Idle;session_=0;std::memset(nonce_,0,sizeof(nonce_));}
 void revoke(){if(stage_==Stage::Prepared||stage_==Stage::AwaitAck)cancel();}
 bool enter(){if(stage_!=Stage::Ready)return false;stage_=Stage::Entering;return true;}
 bool manual(){if(terminal())return false;cancel();stage_=Stage::Ready;return true;}
 void failed(){cancel();stage_=Stage::Failed;}
};
}

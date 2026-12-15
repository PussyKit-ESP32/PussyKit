#pragma once
#include <cstdint>
#include <cstring>
namespace pkbrowser {
enum class Stage {Idle,Code,Bound,Confirm,Authorized,Prepared};
// RAM only. Crypto and physical input are supplied by the existing USB Dev owner.
class Authorization {
 Stage stage_=Stage::Idle; uint32_t at_=0,sequence_=0; unsigned attempts_=0;
 uint8_t key_[32]{};
 static void wipe(void* p,unsigned n){auto* b=static_cast<volatile uint8_t*>(p);while(n--)*b++=0;}
public:
 Stage stage()const{return stage_;}
 bool active()const{return stage_!=Stage::Idle;}
 const uint8_t* key()const{return key_;}
 bool replaceKey(const uint8_t* key){if(stage_!=Stage::Bound||!key)return false;std::memcpy(key_,key,32);return true;}
 uint32_t sequence()const{return sequence_;}
 void cancel(){wipe(key_,sizeof key_);stage_=Stage::Idle;at_=sequence_=attempts_=0;}
 bool valid(uint32_t now){if(active()&&uint32_t(now-at_)>=(stage_==Stage::Authorized||stage_==Stage::Prepared?30000u:60000u))cancel();return active();}
 bool open(uint32_t now,const uint8_t* random){if(active()||!random)return false;std::memcpy(key_,random,16);stage_=Stage::Code;at_=now;return true;}
 bool bind(uint32_t now){if(!valid(now)||stage_!=Stage::Code)return false;stage_=Stage::Bound;return true;}
 bool prove(uint32_t now,bool correct){if(!valid(now)||stage_!=Stage::Bound)return false;if(!correct){if(++attempts_>=3)cancel();return false;}stage_=Stage::Confirm;return true;}
 bool confirm(uint32_t now){if(!valid(now)||stage_!=Stage::Confirm)return false;stage_=Stage::Authorized;at_=now;return true;}
 bool message(uint32_t now,uint32_t seq,bool correct){if(!valid(now)||seq!=sequence_+1||!correct||stage_==Stage::Code||stage_==Stage::Bound)return false;sequence_=seq;return true;}
 bool prepare(uint32_t now){if(!valid(now)||stage_!=Stage::Authorized)return false;stage_=Stage::Prepared;return true;}
 bool prepared(uint32_t now){return valid(now)&&stage_==Stage::Prepared;}
};
}

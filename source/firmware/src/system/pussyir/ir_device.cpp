// Reuses the existing IRremoteESP8266 LGPL driver and MeowKit pin assignments.
// RAW carrier uses ESP32-S3 LEDC channel 0/timer 0, separate from PWM GPIO demo (4)
// and the display backlight. Protocol encoders retain the established IRsend path.
#include "ir_device.h"
#include "../../bsp/config.h"
#include <Arduino.h>
#include <IRsend.h>
#include <IRrecv.h>
#include <IRutils.h>
#include <new>
namespace PussyIR {
namespace {
decode_type_t parsedType(std::string p){p=lower(p);if(p=="necext")p="nec";if(p=="samsung32")p="samsung";if(p=="sirc"||p=="sirc15"||p=="sirc20")p="sony";if(p=="kaseikyo")p="panasonic";if(p=="lg32")p="lg";return strToDecodeType(p.c_str());}
bool parsedSupported(std::string p){p=lower(p);return p=="nec"||p=="necext"||p=="samsung32"||p=="samsung"||p=="rc5"||p=="rc5x"||p=="rc6"||p=="sony"||p=="sirc"||p=="sirc15"||p=="sirc20"||p=="lg"||p=="lg32"||p=="jvc";}
}
Device::Device()=default;Device::~Device(){stop();}
bool Device::begin(){if(!tx){tx.reset(new(std::nothrow) IRsend(HAL_PIN_IR_TX));if(!tx){why="IR allocation failed";return false;}tx->begin();}return true;}
void Device::stopRx(){if(rx){rx->disableIRIn();rx.reset();}}
void Device::stop(){stopRx();if(tx)tx.reset();pinMode(HAL_PIN_IR_TX,OUTPUT);digitalWrite(HAL_PIN_IR_TX,LOW);}
bool Device::listen(bool raw){forceRaw=raw;stopRx();why.clear();rx.reset(new(std::nothrow) IRrecv(HAL_PIN_IR_RX,1024,50,true));if(!rx){why="Receiver allocation failed";return false;}rx->enableIRIn();return true;}
bool Device::receive(Signal&s){if(!rx)return false;decode_results result;if(!rx->decode(&result))return false;if(result.overflow||result.rawlen<2){rx->resume();why="Receive overflow; press briefly and retry";return false;}
 Signal next;next.name="New button";next.frequency=38000;next.duty=33;
 if(!forceRaw&&result.decode_type!=UNKNOWN&&result.decode_type!=UNUSED){next.native=true;next.protocol=typeToString(result.decode_type).c_str();next.bits=result.bits;next.value=result.value;next.address=result.address;next.command=result.command;if(hasACState(result.decode_type)){auto n=(result.bits+7)/8;if(n>sizeof(result.state)||n>MaxState){rx->resume();why="AC state too large";return false;}next.state.assign(result.state,result.state+n);}}
 else {next.raw=true;for(unsigned i=1;i<result.rawlen&&i<=MaxRaw;++i)next.timings.push_back(uint32_t(result.rawbuf[i])*kRawTick);}
 auto error=validate(next);if(!error.empty()){rx->resume();why=error;return false;}s=std::move(next);stopRx();return true;
}
bool Device::supports(const ButtonRef&r)const{if(r.raw)return true;if(!r.native)return parsedSupported(r.protocol);auto type=parsedType(r.protocol);return type!=UNKNOWN&&type!=UNUSED;}
bool Device::send(const Signal&s){stopRx();why=validate(s);if(!why.empty()||!begin())return false;
 if(s.raw){if(!ledcSetup(0,s.frequency,8)){why="Hardware carrier unavailable";return false;}ledcAttachPin(HAL_PIN_IR_TX,0);
  for(unsigned i=0;i<s.timings.size();++i){ledcWrite(0,i%2?0:(s.duty*255/100));delayMicroseconds(s.timings[i]);}ledcWrite(0,0);ledcDetachPin(HAL_PIN_IR_TX);pinMode(HAL_PIN_IR_TX,OUTPUT);digitalWrite(HAL_PIN_IR_TX,LOW);return true;}
 auto type=parsedType(s.protocol);if(type==UNKNOWN||type==UNUSED){why="Unsupported IR protocol";return false;}toggle=!toggle;bool ok=false;
 if(s.native){if(!s.state.empty())ok=tx->send(type,s.state.data(),s.state.size());else ok=tx->send(type,s.value,s.bits,IRsend::minRepeats(type));}
 else {
  auto p=lower(s.protocol);uint64_t value=0;unsigned bits=0;
  if(p=="nec"&&s.address<=255&&s.command<=255){value=tx->encodeNEC(s.address,s.command);bits=32;}
  else if(p=="necext"&&s.address<=65535&&s.command<=65535){value=necExtended(s.address,s.command);bits=32;}
  else if((p=="samsung32"||p=="samsung")&&s.address<=255&&s.command<=255){value=tx->encodeSAMSUNG(s.address,s.command);bits=32;}
  else if((p=="sirc"||p=="sony"||p=="sirc15"||p=="sirc20")&&s.command<=127){bits=p=="sirc20"?20:p=="sirc15"?15:12;if(s.address>(bits==20?8191u:bits==15?255u:31u)){why="Sony address outside protocol range";return false;}value=tx->encodeSony(bits,s.command,s.address,s.address>>5);}
  else if((p=="rc5"||p=="rc5x")&&s.address<=31&&s.command<=127){bits=p=="rc5x"?13:12;value=p=="rc5x"?tx->encodeRC5X(s.address,s.command,toggle):tx->encodeRC5(s.address,s.command,toggle);}
  else if(p=="rc6"&&s.address<=255&&s.command<=255){bits=20;value=tx->encodeRC6(s.address,s.command,bits);if(toggle)value|=uint64_t(1)<<16;}
  else if((p=="lg"||p=="lg32")&&s.address<=255&&s.command<=65535){bits=p=="lg32"?32:28;value=tx->encodeLG(s.address,s.command);}
  else if(p=="jvc"&&s.address<=255&&s.command<=255){bits=16;value=tx->encodeJVC(s.address,s.command);}
  // Panasonic/Kaseikyo has manufacturer/subdevice/parity semantics which cannot
  // be inferred safely from arbitrary Flipper address/command pairs. Preserve and
  // replay learned native/RAW frames; do not emit a guessed parsed waveform.
  if(bits)ok=tx->send(type,value,bits,IRsend::minRepeats(type));
 }
 digitalWrite(HAL_PIN_IR_TX,LOW);if(!ok)why="Unsupported parsed fields; learn native or RAW";return ok;
}
}

#pragma once
#include "ir_model.h"
#include <memory>
class IRrecv;class IRsend;
namespace PussyIR {
class Device {
 std::unique_ptr<IRrecv> rx;std::unique_ptr<IRsend> tx;bool toggle=false,forceRaw=false;std::string why;
public:Device();~Device();bool begin();void stop();bool listen(bool raw=false);void stopRx();bool receive(Signal&);
 bool supports(const ButtonRef&)const;bool send(const Signal&);const std::string&error()const{return why;}
};
}

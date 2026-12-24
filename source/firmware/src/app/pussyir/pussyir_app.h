#pragma once
#include <mooncake.h>
#include "../../bsp/devices.h"
namespace MOONCAKE::APPS {
class PussyIRApp:public mooncake::AppAbility {
 DEVICES*dev;struct State;State*s=nullptr;
public:explicit PussyIRApp(DEVICES*d):dev(d){setAppInfo().name="PussyIR";}~PussyIRApp(){onClose();}
 void onOpen()override;void onRunning()override;void onClose()override;
};
}

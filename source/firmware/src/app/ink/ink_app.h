#pragma once
#ifdef PUSSYINK_HOST_TEST
#include "ink_app_stubs.h"
#else
#include <mooncake.h>
#include "../../bsp/devices.h"
#endif
namespace MOONCAKE::APPS {
class InkApp:public mooncake::AppAbility {
public:
 explicit InkApp(DEVICES*device):dev(device){setAppInfo().name="PussyInk";}
 ~InkApp();
 void onOpen()override;void onRunning()override;void onClose()override;
private:
 struct State;State*state=nullptr;DEVICES*dev;
};
}

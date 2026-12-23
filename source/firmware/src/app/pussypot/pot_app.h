#pragma once
#include <mooncake.h>
#include "../../bsp/devices.h"
namespace MOONCAKE::APPS {class PotApp:public mooncake::AppAbility {
 DEVICES*dev;struct View;View*view=nullptr;
 public:explicit PotApp(DEVICES*d):dev(d){setAppInfo().name="PussyPot";}~PotApp(){onClose();}void onOpen()override;void onRunning()override;void onClose()override;
};}

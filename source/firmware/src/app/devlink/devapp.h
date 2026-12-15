#pragma once
#include <mooncake.h>
#include <lvgl.h>
#include "../../bsp/devices.h"
namespace MOONCAKE::APPS {
class DevApp:public mooncake::AppAbility {
public:explicit DevApp(DEVICES*d):dev(d){setAppInfo().name="USB Dev";}
void onOpen()override;void onRunning()override;void onClose()override;
private:DEVICES*dev;lv_obj_t*previous=nullptr;
};
}

#pragma once
#ifdef PUSSYRECON_HOST_TEST
#include "recon_app_stubs.h"
#else
#include <mooncake.h>
#include "../../bsp/devices.h"
#endif
#include "../../ui/pussykit/recon_ui.h"
#include "../../ui/pussykit/fox_ui.h"
namespace MOONCAKE::APPS {
enum class ReconMode {Fox,Wifi,Loot,Capture};
class ReconApp:public mooncake::AppAbility {
public:
 ReconApp(DEVICES*d,ReconMode mode,const char*name):dev(d),mode(mode),name(name){setAppInfo().name=name;}
 void onOpen()override;void onRunning()override;void onClose()override;
private:
 struct State;State*state=nullptr;DEVICES*dev;ReconMode mode;const char*name;
 PussyRecon::ReconUI ui;PussyRecon::FoxUI*fox=nullptr;lv_obj_t*previous=nullptr;uint32_t rendered=0;
 bool alarmWindow(unsigned index);
 void render();void renderFox();void action(PussyRecon::UiEvent);void scan();void browse();void finish();bool record(bool raw);void message(const char*);
};
}

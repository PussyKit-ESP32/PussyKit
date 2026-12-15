#pragma once
#ifdef PUSSYSNATCHER_HOST_TEST
#include "snatcher_app_stubs.h"
#else
#include <mooncake.h>
#include "../../bsp/devices.h"
#endif
#include "snatcher_ui.h"
#include "snatcher_ledger.h"
namespace MOONCAKE::APPS {
class SnatcherApp:public mooncake::AppAbility {
public:explicit SnatcherApp(DEVICES*d):dev(d){setAppInfo().name="PussySnatcher";}
 // Executor-only completion hook. Scan/proposal/simulation never invokes it.
 bool recordActionReceipt(uint64_t,PussySnatcher::Attempt);
#ifdef PUSSYSNATCHER_HOST_TEST
 bool fixtureInspectedForm(const char* html,const char* gateway);
 void fixtureActionResult(bool response);
 bool fixtureEndpoint(const char* value);
 void fixtureResponse(const std::string& raw);
 std::string fixtureExport()const;
#endif
 void onOpen()override;void onRunning()override;void onClose()override;
private:struct State;State*s=nullptr;DEVICES*dev;lv_obj_t*previous=nullptr;PussySnatcher::SnatcherUI ui;
 void render();void stop(bool failed=false);
};
}

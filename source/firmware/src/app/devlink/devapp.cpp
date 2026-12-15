#include "devapp.h"
#include "../../system/devlink/control_runtime.h"
#include "../../system/devlink/devlink.h"
#include "../../ui/pussykit/dev_ui.h"
#include <Arduino.h>
namespace MOONCAKE::APPS {
void DevApp::onOpen(){previous=lv_scr_act();lv_scr_load(pk_dev_ui_create());}
void DevApp::onRunning(){if(dev->button.A.pressed()||pk_dev_ui_action()){if(!pk_dev_enable(!pk_dev_enabled())){pk_dev_ui_update(false,"Not enough PSRAM. Retry after closing other apps.");return;}}
if(dev->button.Right.pressed()||pk_dev_ui_browser_action())pkcontrol::physicalBrowser();
if(dev->button.B.pressed()&&pkcontrol::browserActive())pkcontrol::browserCancel();
if(dev->button.Down.pressed()||pk_dev_ui_pair_action())pkcontrol::physicalPair();
String browserText=pkcontrol::browserActive()?pkcontrol::browserInfo():String();
pk_dev_ui_browser_confirm(browserText.indexOf("Restart once")>=0);
pk_dev_ui_update(pk_dev_enabled(),browserText.length()?browserText.c_str():!pk_dev_enabled()?"Enable to inspect the device.":pkcontrol::pairWindow()?"Pairing window open (60 seconds).\nRun pk_control.py pair on your PC.":pkcontrol::paired()?"Trusted computer paired.\nLocal control uses a bounded lease.\nNo flash, erase or reset commands.":"Read-only inspection enabled.\nPress Down to pair this computer.\nPair only on a trusted USB cable.");lv_timer_handler();delay(5);}
void DevApp::onClose(){pkcontrol::browserCancel();pk_dev_ui_destroy(previous);previous=nullptr;}
}

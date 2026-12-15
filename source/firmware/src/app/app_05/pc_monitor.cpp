/** Existing PCMonitor app/dispatch identity, PussyPulse product UI. */
#include "pc_monitor.h"
#include "pulse_ui.h"
#include "../../system/pulse/pulse_service.h"
#include <new>
namespace MOONCAKE::APPS {
PCMonitor::PCMonitor(DEVICES*device):_device(device){setAppInfo().name="PCMonitor";}
void PCMonitor::onOpen(){
    PussyPulse::open(millis());
    _pulseScreen=new(std::nothrow) PussyPulse::Screen;
    if(_pulseScreen){_pulseScreen->create();_pulseScreen->update(PussyPulse::engine(),millis());}
}
void PCMonitor::onRunning(){
    // CDC bytes belong exclusively to devlink, which Launcher ticks first.
    if(_pulseScreen){
        if(_device->button.Up.pressed()||_device->button.Left.pressed())_pulseScreen->move(-1);
        if(_device->button.Down.pressed()||_device->button.Right.pressed())_pulseScreen->move(1);
        if(_device->button.A.pressed())_pulseScreen->activate();
        if(_device->button.B.pressed())_pulseScreen->back();
        _pulseScreen->update(PussyPulse::engine(),millis());
    }else lv_timer_handler();
    delay(2);
}
void PCMonitor::onClose(){
    PussyPulse::close();
    if(_pulseScreen){_pulseScreen->destroy();delete _pulseScreen;_pulseScreen=nullptr;}
}
}

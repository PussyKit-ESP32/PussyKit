#pragma once
#include <lvgl.h>
#include "../../system/pussysense/sense_model.h"
#include "../../system/pussysense/alarm_policy.h"
namespace PussySense {
enum class Action { None, StartPause, Stop, Focus, Baseline, ClearBaseline, Export, Alerts, Profile, Rules, Ignore, Acknowledge, Reset, Silent, Volume, Preview, CancelPreview, RecordAlarms, SendFox, Snooze, ExportDetails };
struct Status {
    bool running=false,opened=false,focused=false,ir=false,quiet=false;
    uint8_t channel=0,alerts=0; int battery=-1;
    uint32_t now=0,drops=0,truncated=0; bool moving=false,imu=false,clockValid=false;
    char clock[24]{},message[96]{}; const char* listening="Ready";
    AlarmSettings alarm{};bool previewing=false,audioAvailable=false,recording=false,snoozing=false;uint32_t alarmDrops=0;
};
class SenseUI {
public:
    void create(Model* m);
    void destroy(lv_obj_t* returnTo);
    void update(const Status& s);
    void move(int delta);
    void horizontal(int delta);
    void activate();
    void back();
    Action takeAction(uint32_t& id);
    lv_obj_t* screen()const{return root;}
private:
    enum class View { Overview, Observations, Details, Options, Coverage, History, AlarmOptions };
    View view=View::Overview;
    Model* model=nullptr;Status status{};Medium filter=Medium::All;
    lv_obj_t *root=nullptr,*title=nullptr,*state=nullptr,*tabs[4]{},*rows[3]{},*rowTitle[3]{},*rowSub[3]{},*body=nullptr,*footer[3]{},*footerLabel[3]{},*note=nullptr,*graph=nullptr;
    lv_point_t graphPoints[History]{};
    int cursor=0,detailPage=0;uint32_t selected=0,rowIds[3]{},pressedId=0;
    Action pending=Action::None;uint32_t actionId=0;
    View pressedView=View::Overview;
    static void event(lv_event_t* e);
    void click(lv_obj_t* target,lv_event_code_t code);
    void render();
    void fire(Action a,uint32_t id=0);
    unsigned itemCount()const;
    unsigned listIds(uint32_t* ids)const;
    void footerAction(int which);
};
}

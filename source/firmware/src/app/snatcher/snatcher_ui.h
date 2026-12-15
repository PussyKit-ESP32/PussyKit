#pragma once
#include <lvgl.h>
#include <cstdint>
#include <string>

namespace PussySnatcher {
enum class PortalStatus { Unknown, Suspicious, Detected, None };
struct Target {
    uint8_t address[6]{};
    char name[33]{};
    uint32_t last=0;
    uint8_t channel=0;
    int8_t rssi=0;
    bool open=false;
    PortalStatus portal=PortalStatus::Unknown;
    const char* reason=nullptr;
};
struct Screen {
 bool scanning=false,error=false;uint64_t targets=0,attempts=0;
 char status[80]{},inspection[3000]{};
 bool inspecting=false,confirmInspect=false,actionReady=false,confirmAction=false,executing=false;
 bool repeated=false,repeatPreview=false,live=false;
 unsigned count=10,interval=1000;unsigned completed=0,total=1;uint32_t startedAt=0,elapsed=0;uint64_t receipt=0;
 char actionState[12]="READY",lastResult[160]{},assessment[1400]{},destination[220]{};
 unsigned inspectionTarget=UINT32_MAX;char activity[3][160]{};
};
enum class LabUIAction { None, Inspect, Single, Repeat, Configure, Saved, SaveEndpoint, Back, Count, Rate, Targets };
class SnatcherUI {
public:
    void create();
    void showError(const char* message);
    void render(const Screen&,const Target* list=nullptr,unsigned count=0,uint32_t now=0);
    void destroy(lv_obj_t* previous);
    bool takeStop();
    LabUIAction takeAction(){auto a=action;action=LabUIAction::None;return a;}
    void forceDetails(bool value=true){details=value;}
    bool isDetails()const{return details;}
    bool editing()const{return editor!=nullptr;}
    void edit(const char* value);
    void editMove(int delta);
    void editActivate();
    void editCancel();
    std::string edited()const{return editValue;}
    void focusMove(int delta);
    void focusActivate();
    bool takeInspect();
    bool takeRepeat();
    unsigned selectedTarget()const{return selected;}
    void move(int delta){selectionDelta=delta;}
    void toggleDetails(){details=!details;}
private:
    static constexpr unsigned PageRows=3;
    lv_obj_t *root=nullptr,*state=nullptr,*summary=nullptr,*listPanel=nullptr,*detailPanel=nullptr,
             *repeat=nullptr,*detail=nullptr,*inspect=nullptr,*inspectLabel=nullptr,*portalLabel=nullptr,*reasonLabel=nullptr,*page=nullptr,*stop=nullptr,*rows[PageRows]{},*labels[PageRows]{};
    lv_obj_t *single=nullptr,*singleLabel=nullptr,*countLabel=nullptr,*rateLabel=nullptr,*saved=nullptr,*setup=nullptr,*editor=nullptr,*input=nullptr,*keyboard=nullptr,*editHint=nullptr;
    LabUIAction action=LabUIAction::None;std::string editValue;int focus=0,editIndex=0;
    unsigned rowIds[PageRows]{},selected=0,offset=0,pressed=0;
    bool repeatRequested=false,requested=false,inspectRequested=false,details=false;
    int pageDelta=0,selectionDelta=0;
    static void event(lv_event_t*);
};
}

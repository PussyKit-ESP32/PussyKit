#include "../../system/input/screenlock_runtime.h"
#include "sense_ui.h"
#include "pk_style.h"
#include "../../system/pussysense/rule_evidence.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
namespace PussySense {
static constexpr int OptionCount=20;
static lv_obj_t* button(lv_obj_t* parent,int x,int y,int w,int h){auto* b=lv_btn_create(parent);pk_surface(b,x,y,w,h,PK_PANEL,7);lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);return b;}
void SenseUI::create(Model* m){
    model=m;view=View::Overview;cursor=detailPage=0;selected=0;filter=Medium::All;pending=Action::None;status=Status{};
    root=lv_obj_create(nullptr);pk_surface(root,0,0,320,240,PK_INK,0);pk_mark(root);
    title=pk_text(root,"PussySense",49,9,175,&lv_font_montserrat_14,PK_CREAM);
    state=pk_text(root,"READY",232,12,80,&lv_font_montserrat_12,PK_CORAL);
    lv_obj_add_event_cb(state,event,LV_EVENT_CLICKED,this);
    for(int i=0;i<4;++i){tabs[i]=button(root,8+77*i,35,73,25);auto*l=pk_text(tabs[i],mediumName(Medium(i)),0,5,73,&lv_font_montserrat_12,PK_CREAM);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_add_event_cb(tabs[i],event,LV_EVENT_ALL,this);}
    for(int i=0;i<3;++i){rows[i]=button(root,8,65+42*i,304,39);rowTitle[i]=pk_text(rows[i],"",8,3,288,&lv_font_montserrat_14,PK_CREAM);rowSub[i]=pk_text(rows[i],"",8,21,288,&lv_font_montserrat_12,PK_MUTED);lv_obj_add_event_cb(rows[i],event,LV_EVENT_ALL,this);}
    for(int i=0;i<3;++i){lv_label_set_long_mode(rowTitle[i],LV_LABEL_LONG_DOT);lv_obj_set_height(rowTitle[i],18);lv_label_set_long_mode(rowSub[i],LV_LABEL_LONG_DOT);lv_obj_set_height(rowSub[i],15);}
    body=pk_text(root,"",12,65,296,&lv_font_montserrat_12,PK_CREAM);lv_label_set_long_mode(body,LV_LABEL_LONG_WRAP);lv_obj_set_height(body,126);
    graph=lv_line_create(root);lv_obj_set_pos(graph,14,111);lv_obj_set_style_line_color(graph,lv_color_hex(PK_CORAL),0);lv_obj_set_style_line_width(graph,2,0);
    note=pk_text(root,"",10,192,302,&lv_font_montserrat_12,PK_MUTED);
    lv_obj_add_flag(note,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(note,event,LV_EVENT_CLICKED,this);
    for(int i=0;i<3;++i){footer[i]=button(root,8+i*103,210,98,28);footerLabel[i]=pk_text(footer[i],"",0,6,98,&lv_font_montserrat_12,PK_CREAM);lv_obj_set_style_text_align(footerLabel[i],LV_TEXT_ALIGN_CENTER,0);lv_obj_add_event_cb(footer[i],event,LV_EVENT_ALL,this);}
    lv_scr_load(root);render();
}
void SenseUI::destroy(lv_obj_t* returnTo){if(!root)return;if(returnTo)lv_scr_load(returnTo);lv_obj_del(root);root=nullptr;model=nullptr;}
void SenseUI::event(lv_event_t* e){auto*self=static_cast<SenseUI*>(lv_event_get_user_data(e));self->click(lv_event_get_target(e),lv_event_get_code(e));}
void SenseUI::click(lv_obj_t* t,lv_event_code_t code){
    if(PussyKit::screenlock().blocked()){pressedId=0;return;}
    if(code==LV_EVENT_PRESSED){for(int i=0;i<3;++i)if(t==rows[i]){pressedId=rowIds[i];pressedView=view;}return;}
    if(code!=LV_EVENT_CLICKED)return;
    if(t==state&&view!=View::AlarmOptions){
        view=View::Overview;filter=Medium::All;cursor=0;render();return;
    }
    if(t==note&&(view==View::Details||view==View::Coverage)){horizontal(1);return;}
    if(t==note&&(view==View::Overview||view==View::Observations||view==View::History)){move(3);return;}
    for(int i=0;i<4;++i)if(t==tabs[i]){if(view==View::AlarmOptions)return;filter=Medium(i);if(view!=View::Observations&&view!=View::History)view=View::Overview;cursor=0;render();return;}
    for(int i=0;i<3;++i){
        if(t==footer[i]){footerAction(i);render();return;}
        if(t==rows[i]){
            if(view==View::Options||view==View::AlarmOptions){if(pressedView!=view||rowIds[i]!=pressedId)return;cursor=int(pressedId)-1;activate();}
            else if(model->find(pressedId)){selected=pressedId;model->acknowledge(selected);view=View::Details;detailPage=0;cursor=0;render();}
            return;
        }
    }
}
void SenseUI::update(const Status& s){status=s;model->pinnedId=view==View::Details?selected:0;if(root)render();}
void SenseUI::fire(Action a,uint32_t id){if(pending==Action::None){pending=a;actionId=id;}}
Action SenseUI::takeAction(uint32_t& id){Action a=pending;id=actionId;pending=Action::None;return !PussyKit::screenlock().actionsAllowed()?Action::None:a;}
unsigned SenseUI::listIds(uint32_t*ids)const{return model->listed(filter,ids,ViewCapacity,view==View::Overview?0:view==View::Observations?1:2);}
unsigned SenseUI::itemCount()const{if(view==View::Options)return OptionCount;if(view==View::AlarmOptions)return 3;if(view!=View::Overview&&view!=View::Observations&&view!=View::History)return 0;uint32_t ids[ViewCapacity];return listIds(ids);}
void SenseUI::move(int d){int n=int(itemCount())+(view==View::AlarmOptions?1:3);cursor=(cursor+d+n)%n;render();}
void SenseUI::horizontal(int d){if(view==View::Details){detailPage=(detailPage+d+6)%6;render();return;}if(view==View::Coverage){detailPage=(detailPage+d+3)%3;render();return;}if(view==View::Options||view==View::AlarmOptions){move(d*3);return;}filter=Medium((int(filter)+d+4)%4);cursor=0;render();}
void SenseUI::activate(){
    unsigned n=itemCount();if(cursor>=int(n)){footerAction(cursor-int(n));render();return;}
    if(view==View::AlarmOptions){switch(cursor){case 0:fire(Action::Silent);break;case 1:fire(Action::Volume);break;case 2:fire(status.previewing?Action::CancelPreview:Action::Preview);break;}}
    else if(view==View::Options){switch(cursor){
        case 0:fire(Action::Stop);break;
        case 1:view=View::History;cursor=0;break;
        case 2:fire(Action::Baseline);break;case 3:fire(Action::ClearBaseline);break;
        case 17:fire(Action::ExportDetails);break;case 18:fire(Action::Rules,ProbeBurst);break;case 19:fire(Action::Rules,Impersonation);break;case 4:fire(Action::Export);break;case 5:fire(Action::Alerts);break;
        case 6:fire(Action::Profile);break;
        case 7:fire(Action::Rules,SecurityMismatch);break;case 8:fire(Action::Rules,BaselineChanged);break;
        case 9:fire(Action::Rules,DisconnectBurst);break;case 10:fire(Action::Rules,PairingBurst);break;
        case 11:fire(Action::Rules,ManyNames);break;
        case 12:fire(Action::Reset);break;case 13:view=View::Coverage;detailPage=cursor=0;break;case 14:view=View::AlarmOptions;cursor=0;break;case 15:fire(Action::RecordAlarms);break;case 16:fire(Action::Snooze);break;
    }}else{uint32_t ids[ViewCapacity];listIds(ids);selected=ids[cursor];model->acknowledge(selected);view=View::Details;detailPage=cursor=0;}
    render();
}
void SenseUI::back(){if(view==View::AlarmOptions){fire(Action::CancelPreview);view=View::Options;cursor=14;render();return;}if(view==View::Overview||view==View::Observations||view==View::History){view=View::Options;}else{view=View::Overview;}cursor=0;render();}
void SenseUI::footerAction(int n){
    if(view==View::AlarmOptions){fire(Action::CancelPreview);view=View::Options;cursor=14;return;}
    if(view==View::Options){if(n==2){view=View::Overview;cursor=0;}else{int pages=(OptionCount+2)/3;cursor=((cursor/3+(n==0?pages-1:1))%pages)*3;}return;}
    if(view==View::Details){if(n==0){view=View::Overview;cursor=0;}else if(n==1){auto*e=model->find(selected);if(detailPage==5&&e&&e->obs.kind!=Kind::Channel&&(e->obs.medium==Medium::Wifi||e->obs.medium==Medium::Ble))fire(Action::SendFox,selected);else fire(Action::Focus,selected);}else fire(Action::Ignore,selected);return;}
    if(view==View::Coverage){if(n==0){view=View::Options;cursor=0;}else detailPage=(detailPage+(n==1?2:1))%3;return;}
    if(n==0)fire(Action::StartPause);
    else if(n==1){if(view==View::Options){view=View::Overview;cursor=0;}else {view=view==View::Overview?View::Observations:view==View::Observations?View::History:View::Overview;if(view==View::Overview)filter=Medium::All;cursor=0;}}
    else {view=view==View::Options?View::Overview:View::Options;cursor=0;}
}
void SenseUI::render(){
    if(!root||!model)return;
    model->pinnedId=view==View::Details?selected:0;
    if(cursor>=int(itemCount())+3)cursor=0;
    char text[1200],a[120],b[120];
    lv_label_set_text(state,status.running?(status.focused?"TARGET":"SCAN"):(status.opened?"PAUSED":"READY"));
    uint32_t alertIds[ViewCapacity];unsigned alertCount=model->listed(Medium::All,alertIds,ViewCapacity,0);
    unsigned warnings=0;
    for(unsigned i=0;i<model->alarmEntryCount();++i){
        const auto& e=model->alarmEntry(i);
        if((e.warning&model->enabledRules)&&!e.ignored&&model->recent(e)&&!model->attention(e))++warnings;
    }
    if(alertCount){
        if(view!=View::AlarmOptions)lv_obj_add_flag(state,LV_OBJ_FLAG_CLICKABLE);
        else lv_obj_clear_flag(state,LV_OBJ_FLAG_CLICKABLE);
    }else lv_obj_clear_flag(state,LV_OBJ_FLAG_CLICKABLE);
    for(int i=0;i<4;++i){lv_obj_set_style_bg_color(tabs[i],lv_color_hex(int(filter)==i?PK_CORAL:PK_PANEL),0);lv_obj_set_style_text_color(lv_obj_get_child(tabs[i],0),lv_color_hex(int(filter)==i?PK_INK:PK_CREAM),0);}
    for(int i=0;i<3;++i)lv_obj_add_flag(rows[i],LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(body,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(graph,LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(title,view==View::Details?"Details":view==View::AlarmOptions?"Cat Alarm":view==View::Options?"PussySense / More":view==View::Coverage?"Listening":view==View::History?"Session (bounded)":view==View::Observations?"Observations / Now":"PussySense");
    const char* labels[3]={status.running?"Pause":status.opened?"Resume":"Start",view==View::Overview?"Now":view==View::Observations?"Session":"Alerts","Controls"};
    if(view==View::Overview||view==View::Observations||view==View::History){
        uint32_t ids[ViewCapacity];unsigned n=listIds(ids);
        int first=cursor<int(n)?(cursor/3)*3:0;
        for(int row=0;row<3&&first+row<int(n);++row){auto* e=model->find(ids[first+row]);rowIds[row]=e->id;lv_obj_clear_flag(rows[row],LV_OBJ_FLAG_HIDDEN);
            snprintf(a,sizeof(a),"%s %s",e->ignored?"Expected":model->attention(*e)?(e->acknowledged?"Active":"NEW"):(e->warning&model->enabledRules)?"Warning":e->evidenceFlags?"Earlier":"Info",e->obs.name[0]?e->obs.name:mediumName(e->obs.medium));lv_label_set_text(rowTitle[row],a);
            snprintf(b,sizeof(b),"%lus ago | %s",(unsigned long)((status.now-e->last)/1000),reason(*e));lv_label_set_text(rowSub[row],b);
            lv_obj_set_style_text_color(rowTitle[row],lv_color_hex(model->attention(*e)?PK_CORAL:PK_CREAM),0);
            lv_obj_set_style_border_width(rows[row],cursor==first+row?1:0,0);lv_obj_set_style_border_color(rows[row],lv_color_hex(PK_CORAL),0);
        }
        if(!n){lv_obj_clear_flag(body,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(body,(status.running||status.opened)?(view==View::Overview?"No alerts in this filter.\n\nOpen Now to see observations.\nNo alerts do not mean safe.":"Listening for observations...\n\nWi-Fi 2.4 GHz / BLE / IR\nNo observations do not mean safe.\nSilent devices can remain unseen.") :"Wi-Fi 2.4 GHz / BLE / infrared\n\nStart suspends the Wi-Fi connection.\nStop restores the previous connection.\n\nHold B to exit.");}
        snprintf(text,sizeof(text),"%u %s | %lu %s | tap: next",n,view==View::Overview?(n==1?"alert":"alerts"):view==View::Observations?"now":"stored",(unsigned long)(model->discarded?model->discarded:view==View::Overview?model->alertHistoryOverwritten:view==View::History?model->archiveOverwritten:model->replaced),model->discarded?"blocked":view==View::Overview||view==View::History?"older lost":"replaced");
    }else if(view==View::AlarmOptions){
        const char*names[]={"Silent","Volume",status.previewing?"Cancel preview":"Preview"};
        for(int row=0;row<3;++row){int i=row;rowIds[row]=i+1;lv_obj_clear_flag(rows[row],LV_OBJ_FLAG_HIDDEN);lv_label_set_text(rowTitle[row],names[i]);
            if(i==0)snprintf(b,sizeof(b),"%s | visual alerts stay active",status.alarm.silent?"On":"Off");
            if(i==1)snprintf(b,sizeof(b),"%u%%",status.alarm.volume);
            if(i==2)snprintf(b,sizeof(b),"%s",status.previewing?"Playing kitty.wav":status.audioAvailable?"Play kitty.wav":"Audio unavailable; visual alerts active");
            lv_label_set_text(rowSub[row],b);lv_obj_set_style_border_width(rows[row],cursor==i?1:0,0);lv_obj_set_style_border_color(rows[row],lv_color_hex(PK_CORAL),0);
        }
        labels[0]=labels[1]=nullptr;labels[2]="Back";text[0]=0;
    }else if(view==View::Options){
        const char* names[]={"Stop & restore Wi-Fi","Session (bounded)","Save baseline to SD","Clear baseline","Export session to SD","Notifications","Scan profile","Rule: security mismatch","Rule: baseline change","Rule: disconnect bursts","Rule: pairing bursts","Rule: beacon spam / names","New session (clears history)","Listening & capabilities","Cat Alarm settings",status.recording?"Finish alarm history":"Record alarm history",status.snoozing?"Cancel Smart Snooze":"Smart Snooze 60s","Export local details to SD","Rule: probe bursts","Rule: AP names / probe replies"};
        const char* subtitles[]={"Release receivers; keep results","Live + 16 retained older entries","Current APs; previously seen is not safe","Remove saved comparison","Summary only; anonymous IDs","Silent / LED / LED + sound","Balanced / Quiet","PS-1.5","PS-1.5","PS-1.5","PS-1.5","PS-1.5","Baseline retained; scan must be stopped","Coverage, limits, sensor status","Silent, Volume, Preview","Alarm outcomes and sampled local BSSIDs","Known evidence only; new rules still alert","Private MAC/SSID data; do not share","Sustained rate; no requested names","Rapid BSSID name changes; review only"};
        int first=cursor<OptionCount?(cursor/3)*3:0;
        for(int row=0;row<3&&first+row<OptionCount;++row){int i=first+row;rowIds[row]=i+1;lv_obj_clear_flag(rows[row],LV_OBJ_FLAG_HIDDEN);lv_label_set_text(rowTitle[row],names[i]);
            const char* sub=subtitles[i];if(i==5)sub=status.alerts==0?"Silent":status.alerts==1?"LED":"LED | Cat Alarm sound preference";
            if(i==15){snprintf(b,sizeof(b),"%s | dropped %lu",status.recording?"Recording alarm history":"SD / USB Dev history",(unsigned long)status.alarmDrops);sub=b;}
            if(i==6)sub=status.quiet?"Quiet: extra radio rest":"Balanced: alternating reception";
            if(i==18)sub=(model->enabledRules&ProbeBurst)?"Enabled":"Disabled";if(i==19)sub=(model->enabledRules&Impersonation)?"Enabled":"Disabled";
            if(i>=7&&i<=11)sub=(model->enabledRules&(1u<<(i-7)))?"PS-1.5 | Enabled":"PS-1.5 | Disabled";
            lv_label_set_text(rowSub[row],sub);lv_obj_set_style_border_width(rows[row],cursor==i?1:0,0);lv_obj_set_style_border_color(rows[row],lv_color_hex(PK_CORAL),0);
        }
        labels[0]="Previous";labels[1]="Next";labels[2]="Back";snprintf(text,sizeof(text),"A: open | Hold B: exit | A+B 1.5s: lock");
    }else if(view==View::Details){
        lv_obj_clear_flag(body,LV_OBJ_FLAG_HIDDEN);auto* e=model->find(selected);
        if(!e){lv_label_set_text(body,"Observation unavailable");text[0]=0;}
        else {
            if(detailPage==5){auto ev=evidence(*model,*e);snprintf(text,sizeof(text),"EVIDENCE / PRIORITY\nConfidence: %s\nSeverity: %s\nRules: %s / flags %u\nFP: PS-FP-1 (hints only)\nTime: uptime (not UTC)\nSource: %s\nIdentity remains unverified",confidenceName(ev.confidence),severityName(ev.severity),ev.ruleVersion,ev.rules,ev.medium==Medium::Ir?"IR receiver":ev.medium==Medium::Wifi?"Wi-Fi RX":"BLE adverts");}
            else if(detailPage==0)snprintf(text,sizeof(text),"WHAT WAS OBSERVED\n%s\n\n%s\nLast seen: %lus ago | %lu times\n\nNext page: why and evidence",reason(*e),e->ignored?"Expected (activity retained)":model->attention(*e)?(e->acknowledged?"Active alert":"New alert"):"Earlier / information",(unsigned long)((status.now-e->last)/1000),(unsigned long)e->count);
            else if(detailPage==1)snprintf(text,sizeof(text),"WHY THIS NEEDS REVIEW\n\n%s\n\nIdentity remains unverified.",explanation(*e));
            else if(detailPage==2){
                uint16_t flags=(e->flags&AlertRules)?e->flags:uint16_t(e->flags|e->evidenceFlags);
                if(flags&KarmaPattern)snprintf(text,sizeof(text),"RULE EVIDENCE\n%s\n%lu matched names / %lu ms elapsed\nAt least %u distinct client addresses\n%s",reason(*e),(unsigned long)e->measuredCount,(unsigned long)e->windowMs,e->measuredPeers,explanation(*e));
                else if(flags&DisconnectBurst)snprintf(text,sizeof(text),"RULE EVIDENCE\n%lu disconnects / %lu ms listening\nBSSID group, channel %u\nBroadcast: %u\n%s",(unsigned long)e->measuredCount,(unsigned long)e->windowMs,e->obs.channel,e->measuredBroadcast,explanation(*e));
                else if(flags&ProbeBurst)snprintf(text,sizeof(text),"RULE EVIDENCE\n%lu probes / %lu ms listening\nNamed requests: %u | Channel %u\n%s",(unsigned long)e->measuredCount,(unsigned long)e->windowMs,e->measuredDirected,e->obs.channel,explanation(*e));
                else if(flags&ManyNames)snprintf(text,sizeof(text),"RULE EVIDENCE\n%lu new names / %lu ms listening\n%u BSSIDs in the name sample | Channel %u\n%s",(unsigned long)e->measuredCount,(unsigned long)e->windowMs,e->measuredPeers,e->obs.channel,explanation(*e));
                else if(flags&BaselineChanged)snprintf(text,sizeof(text),"RULE EVIDENCE\nSaved AP changed name/security.\nName changed: %s\nBefore: %s\nNow: %s\n\nComparison is not device identity.",e->baselineNameChanged?"yes":"no",securityName(e->referenceSecurity),securityName(e->obs.security));
                else if(flags&SecurityMismatch)snprintf(text,sizeof(text),"RULE EVIDENCE\nSame name, different addresses.\nHere: %s\nOther: %s\n\nAdvertised security differs.\nMesh/guest networks may explain it.",securityName(e->obs.security),securityName(e->referenceSecurity));
                else if(flags&BeaconBurst)snprintf(text,sizeof(text),"RULE EVIDENCE\n%s\n%lu frames / %lu ms listening\n%s",reason(*e),(unsigned long)e->measuredCount,(unsigned long)e->windowMs,explanation(*e));
                else if(flags&PairingBurst)snprintf(text,sizeof(text),"RULE EVIDENCE\n%lu %s / %lu ms listening\nThreshold: >= %u per second\nRequired: 2 consecutive windows\n%s\n\nListening time, not elapsed time.",(unsigned long)e->measuredCount,"pairing adverts",(unsigned long)e->windowMs,40u,"At least 8 addresses required");
                else snprintf(text,sizeof(text),"OBSERVATION ONLY\nNo enabled alarm rule matched.\n\n%s",reason(*e));
            }
            else if(detailPage==3){
                if(e->obs.kind==Kind::Channel)snprintf(a,sizeof(a),"Channel %u | No source address",e->obs.channel);
                else if(e->obs.medium==Medium::Ir)snprintf(a,sizeof(a),"%s | %u bits | repeats: %s\nCode %016llX",e->obs.name,e->obs.bits,e->obs.repeat?"yes":"no",(unsigned long long)e->obs.code);
                else snprintf(a,sizeof(a),"%02X:%02X:%02X:%02X:%02X:%02X | %d dBm\n%s %u",e->obs.address[0],e->obs.address[1],e->obs.address[2],e->obs.address[3],e->obs.address[4],e->obs.address[5],e->obs.rssi,e->obs.medium==Medium::Wifi?"Channel":"Address type",e->obs.medium==Medium::Wifi?e->obs.channel:e->obs.addressType);
                if(e->obs.kind==Kind::Disconnect){
                    const auto&o=e->obs;
                    const char*roles[]={"Unknown roles","AP to client","Client to AP","AP broadcast"};
                    char reasonField[24];
                    if(o.protectedFrame)snprintf(reasonField,sizeof(reasonField),"Protected body");
                    else snprintf(reasonField,sizeof(reasonField),"Reason code: %u",o.reasonCode);
                    snprintf(b,sizeof(b),"%s | %s\nBSSID %02X:%02X:%02X:%02X:%02X:%02X\nTo %02X:%02X:%02X:%02X:%02X:%02X",
                        o.subtype==12?"Deauthentication":"Disassociation",roles[unsigned(o.disconnectRole)],
                        o.bssid[0],o.bssid[1],o.bssid[2],o.bssid[3],o.bssid[4],o.bssid[5],
                        o.receiver[0],o.receiver[1],o.receiver[2],o.receiver[3],o.receiver[4],o.receiver[5]);
                    const size_t used=strlen(b);
                    snprintf(b+used,sizeof(b)-used,"\n%s",reasonField);
                }
                else if(e->obs.kind==Kind::Channel)snprintf(b,sizeof(b),"Aggregate observation");
                else if(e->obs.medium==Medium::Wifi)snprintf(b,sizeof(b),"%s\nPMF advertised: %s",securityName(e->obs.security),(e->obs.security&PMFRequired)?"required":(e->obs.security&PMFCapable)?"capable":"not seen");
                else if(e->obs.medium==Medium::Ble)snprintf(b,sizeof(b),"Manufacturer: %04X | service: %04X",e->obs.manufacturer,e->obs.service);
                else snprintf(b,sizeof(b),"Ordinary remotes can send this code");
                snprintf(text,sizeof(text),"Observed: %s\n%s\nCount: %lu | last seen %lus ago\n%s\nRules: %s | identity: unverified",mediumName(e->obs.medium),a,(unsigned long)e->count,(unsigned long)((status.now-e->last)/1000),b,RulesVersion);
            }else{
                snprintf(text,sizeof(text),"Recent samples (oldest first)\n%s\n\n\n\n\n%u samples | last seen %lus ago",e->obs.medium==Medium::Ir?"Event sequence; graph = gaps in seconds":"RSSI: top -20 / bottom -100 dBm",e->samples,(unsigned long)((status.now-e->last)/1000));
                if(e->samples>1){for(unsigned i=0;i<e->samples;++i){auto& sample=e->history[(e->head+History-e->samples+i)%History];
                    int value=std::max(-100,std::min(-20,int(sample.rssi)));
                    int height=(value+100)*60/80;
                    if(e->obs.medium==Medium::Ir){const auto& prev=e->history[(e->head+History-e->samples+(i?i-1:0))%History];height=int(std::min(uint32_t(10000),uint32_t(sample.at-prev.at)))*60/10000;}
                    graphPoints[i]={(lv_coord_t)(i*288/(e->samples-1)),(lv_coord_t)(60-height)};
                }lv_line_set_points(graph,graphPoints,e->samples);lv_obj_clear_flag(graph,LV_OBJ_FLAG_HIDDEN);}

            }
            lv_label_set_text(body,text);snprintf(text,sizeof(text),"Page %d/6 | tap / left-right: next",detailPage+1);
        }
        labels[0]="Back";labels[1]=detailPage==5&&e&&e->obs.kind!=Kind::Channel&&(e->obs.medium==Medium::Wifi||e->obs.medium==Medium::Ble)?"PussyFox":status.focused?"All bands":"Listen";labels[2]=e&&e->ignored?"Unmark":"Expected";
    }else{
        lv_obj_clear_flag(body,LV_OBJ_FLAG_HIDDEN);
        if(detailPage==0)snprintf(text,sizeof(text),"%s | channel %u\nListening: Wi-Fi %llus / BLE %llus / IR %llus\nQueue drops %lu | oversized %lu\nMalformed %lu | storage full %lu\n\nWi-Fi and BLE alternate. Short events\ncan be missed between listening windows.",status.listening,status.channel,(unsigned long long)(model->listening[1]/1000),(unsigned long long)(model->listening[2]/1000),(unsigned long long)(model->listening[3]/1000),(unsigned long)status.drops,(unsigned long)status.truncated,(unsigned long)model->malformed,(unsigned long)model->discarded);
        else if(detailPage==1)snprintf(text,sizeof(text),"Battery: %d%% | %s\nMotion: %s\nClock: %s\nIR receiver: %s\nBaseline: %u APs | rules %s\nNo device identity or safety guarantee.",status.battery,status.quiet?"Quiet":"Balanced",status.imu?(status.moving?"Moving":"Still / low motion"):"Unavailable",status.clockValid?status.clock:"Not validated",status.ir?"Enabled (hardware test pending)":"Stopped / unavailable",model->baselineCount,RulesVersion);
        else snprintf(text,sizeof(text),"Native: Wi-Fi 2.4 GHz, BLE, IR\n\n5/6 GHz: requires external receiver\nSub-GHz / NFC: requires receiver\nBluetooth Classic: unsupported\nSilent / wired devices: may be invisible\nMagnetic direction: not calibrated");
        lv_label_set_text(body,text);snprintf(text,sizeof(text),"Page %d/3 | Actual listening time, not scan guarantee",detailPage+1);labels[0]="Back";labels[1]="Previous";labels[2]="Next";
    }
    if(view==View::Overview||view==View::Observations||view==View::History)
        snprintf(text,sizeof(text),"Log %s / lost %lu | Snooze %s",status.recording?"ON":"OFF",(unsigned long)status.alarmDrops,status.snoozing?"ON":"OFF");
    if(view==View::Overview){
        snprintf(a,sizeof(a),"WARNINGS %u | ALERTS %lu",warnings,(unsigned long)model->confirmedEpisodes);
        lv_label_set_text(title,a);
    }
    lv_label_set_text(note,status.message[0]?status.message:text);
    int n=int(itemCount());for(int i=0;i<3;++i){if(!labels[i]){lv_obj_add_flag(footer[i],LV_OBJ_FLAG_HIDDEN);continue;}lv_obj_clear_flag(footer[i],LV_OBJ_FLAG_HIDDEN);lv_label_set_text(footerLabel[i],labels[i]);lv_obj_set_style_border_width(footer[i],cursor==n+(view==View::AlarmOptions?0:i)?1:0,0);lv_obj_set_style_border_color(footer[i],lv_color_hex(PK_CORAL),0);}
}
}

#pragma once
#ifdef PUSSYSENSE_APP_HOST_TEST
#include "recon_app_stubs.h"
#else
#include <mooncake.h>
#include "../../bsp/devices.h"
#endif
#include "../../system/pussysense/sense_coordinator.h"
#include "../../ui/pussykit/sense_ui.h"
#include "../../system/recon/session_writer.h"
// Uses the launcher's existing low-battery/charging LED priority arbitration.
void pussysense_status_led(bool pulse);
namespace MOONCAKE::APPS {
class PussySenseApp:public mooncake::AppAbility {
public:
    explicit PussySenseApp(DEVICES* device,PussySense::AlarmBackend* backend=nullptr):dev(device),audio(backend){setAppInfo().name="PussySense";}
    void onOpen()override;
    void onRunning()override;
    void onClose()override;
private:
    DEVICES* dev;
    PussySense::Model* model=nullptr;
    PussySense::Coordinator* scanner=nullptr;
    PussySense::SenseUI ui;
    PussySense::Status status;
    lv_obj_t* previous=nullptr;
    lv_obj_t* failureScreen=nullptr;
    uint32_t lastUI=0,lastSensor=0,messageAt=0,lastAlert=0,alertSeen=0,focusId=0,ledUntil=0;
    bool visualAlertSent=false;
    bool speakerOwned=false;uint32_t audioFailures=0;
    PussySense::AlarmBackend* audio=nullptr;
    PussySense::NotificationPolicy notifications;PussySense::AttentionEpisodes episodes;
    PussyRecon::StorageBackend* card=nullptr;PussyRecon::SessionWriter* writer=nullptr;
    uint32_t alarmSession=0,alarmGeneration=0,alarmSequence=0;
    struct Logged {uint32_t id=0,episode=0;uint16_t rules=0;bool active=false,expected=false,acknowledged=false;};
    Logged logged[PussySense::ViewCapacity]{};
    struct DeferredAlarm {PussySense::PlayRequest request;};
    static constexpr unsigned AudioQueueSize=3;
    DeferredAlarm audioQueue[AudioQueueSize]{};
    unsigned audioQueued=0;
    bool ownAlarmPlaying=false,autoRecord=true,seedRecording=false;
    uint32_t previousTick=0,previousEnd=0,previousDrops[15]{};
    bool tickMeasured=false;
    PussyRecon::SessionWriter::TickPause previousPhases{};
    void recordWindow(const PussySense::DetectionWindow&);
    void persistAlarm(const PussySense::RuleEvidence&,uint32_t episode,uint32_t now,PussySense::Outcome);
    void serviceAudioQueue(uint32_t now);
    void alarmTick(uint32_t now);void finishAlarms();bool startAlarms();void cancelPreview();
    void message(const char* text);
    void action(PussySense::Action a,uint32_t id);
    bool baselineIO(bool write);
    bool exportSession(bool details=false);
    void preferences(bool write);
};
}

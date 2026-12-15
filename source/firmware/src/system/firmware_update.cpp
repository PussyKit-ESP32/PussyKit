/** PussyKit update policy: no unverified network or SD firmware installation. */
#include "firmware_update.h"
#include "update_channel.h"
#include "download_transition.h"
#ifdef PUSSYKIT_UPDATE_HOST_TEST
#include "update_stubs.h"
#else
#include <Arduino.h>
#include "esp_system.h"
#include "esp32-hal-tinyusb.h"
#include "../bsp/devices.h"
#include "../bsp/config.h"
#include "usb_manager.h"
#include "usb_msc.h"
#include "settings_bridge.h"
#include "recon/sd_ownership.h"
#include "devlink/devlink.h"
#include "devlink/control_runtime.h"
#endif

static volatile bool s_pending = false;

namespace {
pkdownload::Transition downloadTransition;
const char* downloadStatus="IDLE";bool downloadSD=false;
void releaseDownloadSD(){
#ifndef PUSSYKIT_UPDATE_HOST_TEST
 if(downloadSD)PussyRecon::releaseSD(&downloadTransition);
#endif
 downloadSD=false;
}
bool downloadReady(bool flush){
#ifdef PUSSYKIT_UPDATE_HOST_TEST
 if(downloadBusy){downloadStatus="BUSY_ACTIVITY";return false;}return true;
#else
 if(usb_msc_is_active()||usb_manager_get_active()!=USB_MODE_NONE){downloadStatus="BUSY_USB";return false;}
 if(pk_dev_pulse_active()){downloadStatus="BUSY_PULSE";return false;}
 if(!pkcontrol::downloadIdle()){downloadStatus="BUSY_ACTIVITY";return false;}
 const bool heldBefore=downloadSD;
 if(!downloadSD){if(!PussyRecon::acquireSD(&downloadTransition)){downloadStatus="BUSY_SD";return false;}downloadSD=true;}
 if(flush&&!settings_flush_checked()){downloadStatus="SETTINGS_FLUSH_FAILED";releaseDownloadSD();return false;}
 if(!flush&&!heldBefore)releaseDownloadSD();
 return true;
#endif
}
void enterDownload(){
 if(!downloadTransition.enter())return;
#ifndef PUSSYKIT_UPDATE_HOST_TEST
 pkcontrol::revoke();
#endif
 usb_persist_restart(RESTART_BOOTLOADER);
 // The primitive includes esp_restart(). Returning is failure, never reset again.
 downloadTransition.failed();downloadStatus="BOOTLOADER_ENTRY_FAILED";releaseDownloadSD();
}
}
extern "C" int firmware_download_prepare(unsigned session,const char* nonce){downloadTransition.expire(millis());if(!downloadReady(false))return 0;if(!downloadTransition.prepare(millis(),session,nonce)){downloadStatus="DOWNLOAD_BUSY";return 0;}downloadStatus="PREPARED";return 1;}
extern "C" int firmware_download_commit(unsigned session,const char* nonce){if(!downloadTransition.canCommit(millis(),session,nonce)){downloadStatus="INVALID_DOWNLOAD_INTENT";return 0;}if(!downloadReady(true)){downloadTransition.cancel();return 0;}if(!downloadTransition.commit(millis(),session,nonce)){downloadStatus="INVALID_DOWNLOAD_INTENT";releaseDownloadSD();return 0;}downloadStatus="ACK_PENDING";return 1;}
extern "C" int firmware_download_pending(){return downloadTransition.terminal()?1:0;}
extern "C" int firmware_download_waiting_ack(){return downloadTransition.stage()==pkdownload::Stage::AwaitAck?1:0;}
extern "C" void firmware_download_ack_sent(){if(downloadTransition.ack(millis()))downloadStatus="SCHEDULED";else {downloadStatus="ACK_EXPIRED";releaseDownloadSD();}}
extern "C" void firmware_download_cancel_pending(){downloadTransition.revoke();if(!downloadTransition.terminal()){releaseDownloadSD();downloadStatus="CANCELLED";}}
extern "C" void firmware_download_cancel(){downloadTransition.cancel();releaseDownloadSD();downloadStatus="CANCELLED";}
extern "C" const char* firmware_download_status(){return downloadStatus;}
extern "C" int firmware_download_tick(){auto before=downloadTransition.stage();downloadTransition.expire(millis());if(before!=downloadTransition.stage()){releaseDownloadSD();downloadStatus="EXPIRED";}if(downloadTransition.stage()==pkdownload::Stage::Ready){if(downloadReady(false))enterDownload();else{downloadTransition.failed();releaseDownloadSD();}return 1;}return downloadTransition.terminal()?1:0;}

static constexpr unsigned INK=0x1B101A, CREAM=0xFFF2E8, CORAL=0xFF887D;
static void line(DEVICES* d, int y, const char* text) {
    d->Lcd.setCursor(12,y); d->Lcd.print(text);
}
static void screen(DEVICES* d, const char* title) {
    d->Lcd.fillScreen(INK); d->Lcd.setFont(&fonts::efontCN_16);
    d->Lcd.setTextColor(CORAL,INK); line(d,12,title);
    d->Lcd.setTextColor(CREAM,INK); line(d,36,PUSSYKIT_FW_VERSION);
}
static void sample(DEVICES* d) { d->button.update(); d->button.tick(); delay(20); }
// Active-low state; drain the selection edge and require a fresh press.
static void release(DEVICES* d) {
    do { sample(d); d->button.A.pressed(); d->button.B.pressed(); }
    while (!d->button.A.state() || !d->button.B.state());
}
static bool dialog(DEVICES* d, int choice) {
    screen(d,choice==2 ? "USB download mode" : "PussyKit Updates");
    if(choice==0) {
        line(d,80,pkupdate::OnlineUnavailable);
        line(d,108,"Online updates unavailable.");
    } else if(choice==1) {
        line(d,80,"Verified packages pending.");
        line(d,108,"SD updates unavailable.");
    } else {
        line(d,80,"Current app will restart.");
        line(d,108,"Install from your computer.");
    }
    line(d,214,choice==2 ? "A Continue   B Cancel" : "A / B Back");
    release(d);
    for (;;) {
        sample(d);
        if(d->button.B.pressed() || d->button.B.isLongPress()) return false;
        if(d->button.A.pressed()) return choice==2;
    }
}
static void menu(DEVICES* d,int selected) {
    screen(d,"PussyKit Updates");
    const char* titles[]={"Online updates","SD updates","USB download mode"};
    const char* notes[]={"Channel not configured","Verified packages pending","Manual install via computer"};
    for(int i=0;i<3;++i) {
        d->Lcd.setTextColor(i==selected ? CORAL : CREAM,INK);
        line(d,66+i*46,titles[i]); line(d,86+i*46,notes[i]);
    }
    d->Lcd.setTextColor(CREAM,INK); line(d,214,"A Select   B Back");
}
extern "C" void firmware_update_request(void) { s_pending=true; }
extern "C" int firmware_update_take_pending(void) {
    if(!s_pending) return 0;
    s_pending=false; return 1;
}
void firmware_update_run(DEVICES* d) {
    if(!d) return;
    int selected=0; menu(d,selected);
    for (;;) {
        sample(d);
        if(d->button.B.pressed() || d->button.B.isLongPress()) return;
        if(d->button.Up.pressed()) { selected=(selected+2)%3; menu(d,selected); }
        if(d->button.Down.pressed()) { selected=(selected+1)%3; menu(d,selected); }
        if(d->button.A.pressed()) {
            if(dialog(d,selected)) {
                if(!downloadReady(true)||!downloadTransition.manual()){releaseDownloadSD();screen(d,"Download mode blocked");line(d,80,downloadStatus);return;}
                enterDownload();
                screen(d,"Download mode failed");line(d,80,downloadStatus);
                return;
            }
            release(d); menu(d,selected);
        }
    }
}

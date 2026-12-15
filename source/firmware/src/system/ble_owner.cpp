#include "ble_owner.h"
#ifdef PK_BLE_OWNER_HOST_TEST
#include "ble_owner_stubs.h"
#else
#include <BLEDevice.h>
#include <esp_gap_ble_api.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#endif
#include <atomic>
namespace pkble {
namespace { std::atomic<Lease> active{0}; Lease serial=0; const void* holder=nullptr; }
Lease begin(const void* owner,const char* name) {
 if(!owner || busy() || BLEDevice::getInitialized() || esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE || esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_UNINITIALIZED) return 0;
 if(!++serial) ++serial;
 holder=owner; active=serial;
 BLEDevice::init(name ? name : "PussyKit");
 // Arduino sets its flag before SDK initialization; the flag alone can report
 // success after btStart()/Bluedroid has failed. Verify the actual SDK state.
 if(!BLEDevice::getInitialized() || esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_ENABLED || esp_bluedroid_get_status()!=ESP_BLUEDROID_STATUS_ENABLED){BLEDevice::deinit(false);active=0;holder=nullptr;return 0;}
 return serial;
}
bool owns(Lease lease){return lease && active.load()==lease;}
bool busy(){return active.load()!=0;}
void end(Lease lease){
 if(!owns(lease)) return; // A late/stale close must never stop another app.
 // Gate late callbacks before the controller teardown; no permanent app task.
 active=0;
 esp_ble_gap_stop_advertising(); esp_ble_gap_stop_scanning();
 BLEDevice::setCustomGapHandler(nullptr);BLEDevice::setCustomGattsHandler(nullptr);
 BLEDevice::deinit(false); // Preserve controller memory and bond storage for reuse.
 holder=nullptr;
}
}

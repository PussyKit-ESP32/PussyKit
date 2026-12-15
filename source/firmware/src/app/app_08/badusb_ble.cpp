// PussyKit keyboard adapter; existing script API, bounded shared BLE ownership.
#include "badusb_ble.h"
#include "../../system/ble_hid.h"
#include <Arduino.h>
bool bu_ble_begin(){return pkble::hidBegin(pkble::HidKind::Keyboard);}
void bu_ble_end(){pkble::hidEnd(pkble::HidKind::Keyboard);}
bool bu_ble_connected(){return pkble::hidReady(pkble::HidKind::Keyboard);}
void bu_ble_press(uint8_t c){pkble::keyPress(c);}
void bu_ble_release(uint8_t c){pkble::keyRelease(c);}
void bu_ble_release_all(){pkble::keysClear();}
void bu_ble_write(uint8_t c){if(!bu_ble_connected())return;bu_ble_press(c);delay(8);bu_ble_release(c);delay(4);}
void bu_ble_print(const char* s){while(s&&*s&&bu_ble_connected())bu_ble_write(uint8_t(*s++));}

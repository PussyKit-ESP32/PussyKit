#pragma once
#include "alarm_policy.h"
class DEVICES;
namespace PussySense {
AlarmBackend* createDeviceAlarmBackend(DEVICES*);
void clearDeviceAlarmBackend(AlarmBackend*);
}
void pussysense_alarm_prepare_sleep();

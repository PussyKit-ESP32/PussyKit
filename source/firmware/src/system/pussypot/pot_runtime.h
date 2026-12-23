#pragma once
#include "pot_core.h"
#include "../config_manager.h"
#include <string>
class DEVICES;
namespace PussyPot {
Core*core();void initialize(DEVICES*);bool start();void stop();void tick();bool busy();bool keeping();bool keepRequested();void keep(bool);
bool configure(const char*,const std::string&);PKConfig::Hook webhook();const char*configStatus();std::string config(const char*);const char*delivery();unsigned notificationDrops();void sendTest();
bool setProfile(Profile,const std::string& custom="Lab device");Profile selectedProfile();const char*label();bool services(bool telnet,bool http);bool telnetEnabled();bool httpEnabled();
const char*notice();const char*storage();void sound(bool);bool audible();unsigned volume();void volume(unsigned);unsigned cooldown();void cooldown(unsigned);
std::string stateJson();std::string exportRam(const char*);std::string savedRuns();std::string savedPreview(const std::string&);bool safeRun(const std::string&);bool exportSaved(const std::string&,const char*);const char*exportStatus();
}

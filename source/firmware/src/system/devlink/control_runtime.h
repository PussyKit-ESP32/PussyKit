#pragma once
#include <Arduino.h>
namespace pkcontrol {
using Navigator=bool(*)(const char* operation,int id,const char** error);
using Catalog=String(*)();
void initialize();
void backgroundBusy(bool(*fn)());
void deviceEnabled(bool enabled);
void link(bool mounted,bool connected);
void tick();
bool command(const String& request,String& response);
void bind(Navigator navigator,Catalog catalog);
void context(const char* app,int appId,bool lvgl,bool inputAllowed);
bool paired();
bool pairWindow();
bool physicalPair();
void revoke();
bool downloadIdle();
bool active();
bool inputAllowed();
bool targetAllowed(const uint8_t* bssid,const char* origin);
using AppObserver=String(*)(void*);
using AppCancel=void(*)(void*);
using AppExport=String(*)(void*,const char*);
void observer(AppObserver fn,AppCancel cancel,void* owner,AppExport exportFn=nullptr);
bool browserActive();
bool physicalBrowser();
void browserCancel();
String browserInfo();
bool frameObservable();
String frameIdentity();
}

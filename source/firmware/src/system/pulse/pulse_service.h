#pragma once
#include "pulse_model.h"
namespace PussyPulse {
bool open(uint32_t now);
void close();
Engine* engine();
bool appOpen();
void link(bool connected,uint32_t now);
bool receive(const char*line,size_t size,uint32_t now,char*out,size_t cap);
void tick(uint32_t now);
}

#pragma once
#include <cstdint>
namespace pkble {
using Lease=uint32_t;
// App/launcher task only. Callbacks may inspect ownership, never start/stop it.
Lease begin(const void* owner,const char* name);
bool owns(Lease lease);
bool busy();
void end(Lease lease);
}

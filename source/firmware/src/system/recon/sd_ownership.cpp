#include "sd_ownership.h"
#include <atomic>
namespace PussyRecon {
static std::atomic<const void*> owner{nullptr};
bool acquireSD(const void* value){if(!value)return false;const void*empty=nullptr;return owner.compare_exchange_strong(empty,value);}
void releaseSD(const void* value){if(!value)return;const void* expected=value;owner.compare_exchange_strong(expected,nullptr);}
}

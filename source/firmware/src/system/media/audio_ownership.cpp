#include "audio_ownership.h"
#include <atomic>
namespace meow::audio {
namespace {std::atomic<const void*> owner{nullptr};}
bool acquire(const void* next){if(!next)return false;const void* empty=nullptr;return owner.compare_exchange_strong(empty,next);}
void release(const void* current){if(!current)return;const void* expected=current;owner.compare_exchange_strong(expected,nullptr);}
bool occupiedByOther(const void* current){const void* value=owner.load();return value&&value!=current;}
}

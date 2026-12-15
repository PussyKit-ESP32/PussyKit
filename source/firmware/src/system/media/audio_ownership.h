#pragma once
namespace meow::audio {
bool acquire(const void* owner);
void release(const void* owner);
bool occupiedByOther(const void* owner);
}

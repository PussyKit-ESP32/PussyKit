#pragma once
#include <cstdint>
#include <cstddef>
namespace PussyRecon {
struct SessionMetadata {uint32_t session=0,records=0,bytes=0,drops=0,eventDrops=0,receiverDrops=0;bool raw=false,alarm=false,complete=false;};
// Bounded flat schema-1 JSON. Unsupported values, duplicate known keys, nested data or truncation fail closed.
bool readMetadata(const char*input,size_t size,SessionMetadata& output);
}

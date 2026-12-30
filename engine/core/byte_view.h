// Bounds-checked little-endian reads of anvil. Every format reader goes through this: a broken or hostile file ends
// in an exception (std::out_of_range), never in a read outside the buffer.
#pragma once
#include "re/bytes.h"

namespace fl {

using re::ByteReader;
using re::ByteView;

}  // namespace fl

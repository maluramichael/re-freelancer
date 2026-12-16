// Scene scripts (.thn): tables of entities and events, shipped as compiled Lua 3.2 and, for a few, as Lua text.
// Only what the game's own scripts use is understood (docs/formate.md); anything else ends in an exception.
#pragma once
#include <string>
#include <vector>

#include "core/files.h"

namespace fl {

struct ScriptValue {
    std::string key;    // name inside a table, "" for a list entry
    std::string text;   // a string, or the name of an engine constant ("CAMERA"; "A+B" for joined flags)
    double number = 0;  // when text is empty and this is no table
    bool table = false;
    std::vector<ScriptValue> items;

    // Entry of a table by name, ignoring case. nullptr if there is none.
    const ScriptValue* find(const char* name) const;
};

// The globals a script sets (duration, entities, events) as one table. Throws std::runtime_error.
ScriptValue parse_script(const Bytes& bytes);

}  // namespace fl

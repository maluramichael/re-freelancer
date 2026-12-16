// What the launcher shows: one row per setting of freelancer.ini and per switch of the program (playbook section 11).
// A test keeps the table complete.
#pragma once
#include <string>
#include <vector>

namespace fl {

enum class FieldKind { Check, Choice, Number, Text };

struct LauncherField {
    const char* group;
    const char* label;
    FieldKind kind;
    const char* section;  // of freelancer.ini; nullptr: only a switch, not remembered
    const char* key;
    const char* flag;     // switch of freelancer.exe, nullptr if there is none
    const char* choices;  // "a|b" for Choice
    const char* fallback;
};

const std::vector<LauncherField>& launcher_fields();

// One argument, quoted by the rules of CommandLineToArgvW.
std::string quote_argument(const std::string& value);

// The switches for the fields that are not in the ini. `values` has one entry per field.
std::string engine_arguments(const std::vector<std::string>& values);

}  // namespace fl

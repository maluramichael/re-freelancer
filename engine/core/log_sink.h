// The lines of a start, for freelancer.log (app/main.cpp) or for a test. Empty: nobody listens.
#pragma once
#include <functional>
#include <string>

namespace fl {

using LogSink = std::function<void(const std::string&)>;

inline void tell(const LogSink& log, const std::string& line) {
    if (log) log(line);
}

}  // namespace fl

// What a save point of a mission is made of: copies of members, put back by one call.
#pragma once
#include <functional>
#include <tuple>

namespace fl {

// Copies the members as they are now; the call puts them back, as often as asked. They must outlive it.
template <class... T>
std::function<void()> keeper(T&... members) {
    return [to = std::tie(members...), then = std::make_tuple(members...)]() mutable { to = then; };
}

}  // namespace fl

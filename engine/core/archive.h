// State as bytes and back: one list of members per type, used both ways, so what is written and what is read cannot
// drift apart. A type names its members in `void io(Archive&, T&)` or in a member `void io(Archive&)`.
#pragma once
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/byte_view.h"
#include "core/files.h"
#include "core/math.h"

namespace fl {

class Archive {
public:
    Archive() = default;  // writes into bytes
    // Reads; `from` must outlive this. Reading past its end throws std::runtime_error.
    explicit Archive(ByteView from) : from_(from), loading_(true) {}

    bool loading() const { return loading_; }
    bool at_end() const { return pos_ == from_.size; }
    Bytes& bytes() { return out_; }

    template <class... T>
    void operator()(T&... values) {
        const int order[] = {0, (one(values), 0)...};
        static_cast<void>(order);
    }

    // Plain data without pointers, as it lies in memory.
    template <class T>
    void raw(T& value) {
        static_assert(std::is_trivially_copyable<T>::value && !std::is_pointer<T>::value, "plain data only");
        if (loading_) {
            std::memcpy(&value, from_.slice(pos_, sizeof(T)).data, sizeof(T));
            pos_ += sizeof(T);
        } else {
            const auto* data = reinterpret_cast<const std::uint8_t*>(&value);
            out_.insert(out_.end(), data, data + sizeof(T));
        }
    }

    // Of a list: the count, which when read cannot be more than the bytes left.
    std::uint32_t count(size_t size) {
        auto n = static_cast<std::uint32_t>(size);
        raw(n);
        if (loading_ && n > from_.size - pos_) throw std::runtime_error("state: a list is longer than the data");
        return n;
    }

private:
    template <class T>
    typename std::enable_if<std::is_arithmetic<T>::value || std::is_enum<T>::value>::type one(T& value) {
        raw(value);
    }
    template <class T>
    auto one(T& value) -> decltype(value.io(*this), void()) {
        value.io(*this);
    }
    template <class T>
    auto one(T& value) -> decltype(io(*this, value), void()) {
        io(*this, value);
    }

    // As 32 bits: a state is the same on Windows (32 bit) and macOS (64 bit).
    void one(size_t& value) {
        auto narrow = static_cast<std::uint32_t>(value);
        raw(narrow);
        value = narrow;
    }
    void one(std::string& text) {
        const std::uint32_t n = count(text.size());
        if (loading_) text.assign(n, '\0');
        for (char& c : text) raw(c);
    }
    template <class A, class B>
    void one(std::pair<A, B>& value) {
        (*this)(value.first, value.second);
    }
    template <class T>
    void one(std::vector<T>& list) {
        resize(list);
        for (T& each : list) one(each);
    }
    template <class T>
    void one(std::deque<T>& list) {
        resize(list);
        for (T& each : list) one(each);
    }
    template <class T>
    void one(std::set<T>& set) {
        const std::uint32_t n = count(set.size());
        if (!loading_) {
            for (T each : set) one(each);
            return;
        }
        set.clear();
        for (std::uint32_t i = 0; i < n; ++i) {
            T each{};
            one(each);
            set.insert(std::move(each));
        }
    }
    template <class K, class V>
    void one(std::map<K, V>& map) {
        const std::uint32_t n = count(map.size());
        if (!loading_) {
            for (auto& entry : map) {
                K key = entry.first;
                (*this)(key, entry.second);
            }
            return;
        }
        map.clear();
        for (std::uint32_t i = 0; i < n; ++i) {
            K key{};
            V value{};
            (*this)(key, value);
            map.emplace(std::move(key), std::move(value));
        }
    }
    template <class List>
    void resize(List& list) {
        const std::uint32_t n = count(list.size());
        if (loading_) {
            list.clear();
            list.resize(n);
        }
    }

    ByteView from_;
    size_t pos_ = 0;
    bool loading_ = false;
    Bytes out_;
};

// vector<bool> has no references to hand out; nothing here uses one.
inline void io(Archive& a, Vec3& v) {
    a.raw(v);
}
inline void io(Archive& a, Mat4& v) {
    a.raw(v);
}

// FNV-1a, to tell a damaged or hand-edited state from a whole one. Not against somebody who means it.
inline std::uint32_t checksum(const std::uint8_t* data, size_t size) {
    std::uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

}  // namespace fl

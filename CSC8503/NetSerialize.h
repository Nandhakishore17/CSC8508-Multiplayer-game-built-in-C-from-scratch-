#pragma once
#include <cstdint>
#include <vector>
#include <cstring>

namespace NCL::CSC8503::Net {

struct ByteWriter {
    std::vector<uint8_t> data;

    template <typename T>
    void Write(const T& v) {
        static_assert(std::is_trivially_copyable_v<T>);
        size_t old = data.size();
        data.resize(old + sizeof(T));
        std::memcpy(data.data() + old, &v, sizeof(T));
    }

    void WriteBytes(const void* src, size_t n) {
        size_t old = data.size();
        data.resize(old + n);
        std::memcpy(data.data() + old, src, n);
    }
};

struct ByteReader {
    const uint8_t* p = nullptr;
    size_t len = 0;
    size_t off = 0;

    ByteReader(const uint8_t* data, size_t size) : p(data), len(size) {}

    template <typename T>
    bool Read(T& out) {
        static_assert(std::is_trivially_copyable_v<T>);
        if (off + sizeof(T) > len) return false;
        std::memcpy(&out, p + off, sizeof(T));
        off += sizeof(T);
        return true;
    }
};

}

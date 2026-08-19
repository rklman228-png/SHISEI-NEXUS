#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace shisei {

class TextCodec {
public:
    TextCodec(std::uint32_t sensory_begin, std::uint32_t sensory_count)
        : begin_(sensory_begin), count_(sensory_count) {}

    [[nodiscard]] std::vector<std::uint32_t> encode_byte(unsigned char byte, std::uint64_t phase) const {
        std::vector<std::uint32_t> spikes;
        if (count_ == 0) return spikes;
        constexpr std::uint32_t kPattern = 12;
        spikes.reserve(kPattern);
        std::uint64_t x = (static_cast<std::uint64_t>(byte) + 1) * 0x9E3779B185EBCA87ULL ^ (phase * 0xC2B2AE3D27D4EB4FULL);
        for (std::uint32_t i = 0; i < kPattern; ++i) {
            x ^= x >> 12;
            x ^= x << 25;
            x ^= x >> 27;
            spikes.push_back(begin_ + static_cast<std::uint32_t>(x % count_));
        }
        return spikes;
    }

    template <class Fn>
    void for_each_frame(std::string_view utf8, Fn&& fn) const {
        std::uint64_t phase = 0;
        for (unsigned char b : utf8) {
            fn(encode_byte(b, phase++));
        }
    }

private:
    std::uint32_t begin_ = 0;
    std::uint32_t count_ = 0;
};

} // namespace shisei

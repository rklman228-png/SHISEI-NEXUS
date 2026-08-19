#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace shisei {

// A deliberately dumb sensory organ. A byte always produces the same sparse
// receptor pattern. There is no phase/position input, tokenizer, delimiter or
// linguistic metadata. Temporal position must be represented by the recurrent
// nervous system, not smuggled in by the codec.
class TextCodec {
public:
    TextCodec(std::uint32_t sensory_begin, std::uint32_t sensory_count)
        : begin_(sensory_begin), count_(sensory_count) {}

    [[nodiscard]] std::vector<std::uint32_t> encode_byte(unsigned char byte) const {
        std::vector<std::uint32_t> spikes;
        if (count_ == 0) return spikes;
        constexpr std::uint32_t kPattern = 12;
        spikes.reserve(kPattern);

        std::uint64_t x = (static_cast<std::uint64_t>(byte) + 1ULL) *
                          0x9E3779B185EBCA87ULL ^ 0x534849534549ULL;
        for (std::uint32_t i = 0; i < kPattern; ++i) {
            x ^= x >> 12;
            x ^= x << 25;
            x ^= x >> 27;
            const auto n = begin_ + static_cast<std::uint32_t>(x % count_);
            if (spikes.empty() || spikes.back() != n) spikes.push_back(n);
        }
        return spikes;
    }

    template <class Fn>
    void for_each_frame(std::string_view utf8, Fn&& fn) const {
        for (unsigned char b : utf8) fn(encode_byte(b));
    }

private:
    std::uint32_t begin_ = 0;
    std::uint32_t count_ = 0;
};

} // namespace shisei

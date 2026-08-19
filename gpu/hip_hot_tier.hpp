#pragma once

#include "shisei/packed_synapse.hpp"

#include <cstddef>
#include <cstdint>

namespace shisei::gpu {

class HipHotTier {
public:
    explicit HipHotTier(std::size_t capacity_edges);
    ~HipHotTier();
    HipHotTier(const HipHotTier&) = delete;
    HipHotTier& operator=(const HipHotTier&) = delete;

    void upload(const PackedSynapse* edges, std::size_t count);
    [[nodiscard]] std::size_t capacity() const noexcept;

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

} // namespace shisei::gpu

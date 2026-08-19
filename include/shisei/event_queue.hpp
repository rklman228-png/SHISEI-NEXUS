#pragma once

#include <cstdint>
#include <vector>

namespace shisei {

struct SynapticEvent {
    std::uint32_t target = 0;
    std::uint64_t edge_index = 0; // 64-bit: future graphs may exceed 2^32 synapses.
    float amplitude = 0.0F;
    std::uint8_t compartment = 0;
};

class EventQueue {
public:
    explicit EventQueue(std::uint32_t slots = 64) : ring_(slots ? slots : 1) {}

    void schedule(std::uint64_t now_ms, std::uint8_t delay_ms, SynapticEvent ev) {
        ring_[(now_ms + delay_ms) % ring_.size()].push_back(ev);
    }

    std::vector<SynapticEvent> take(std::uint64_t now_ms) {
        auto& slot = ring_[now_ms % ring_.size()];
        std::vector<SynapticEvent> out;
        out.swap(slot);
        return out;
    }

    void clear() {
        for (auto& slot : ring_) slot.clear();
    }

    [[nodiscard]] const std::vector<std::vector<SynapticEvent>>& slots() const noexcept { return ring_; }
    void restore_slots(std::vector<std::vector<SynapticEvent>> slots) {
        ring_ = std::move(slots);
        if (ring_.empty()) ring_.resize(1);
    }

private:
    std::vector<std::vector<SynapticEvent>> ring_;
};

} // namespace shisei

#pragma once

#include <algorithm>
#include <cstdint>

namespace shisei {

// 8-byte cold/warm representation. Dynamic traces live only for active synapses.
struct PackedSynapse {
    std::uint32_t target = 0;
    std::int16_t weight_q = 0; // fixed point, 1.0 == 4096
    std::uint8_t delay_ms = 1;
    std::uint8_t meta = 0;

    static constexpr std::uint8_t kCompartmentMask = 0x1F;
    static constexpr std::uint8_t kInhibitory = 0x20;
    static constexpr std::uint8_t kPlastic = 0x40;

    [[nodiscard]] std::uint8_t compartment() const noexcept { return meta & kCompartmentMask; }
    [[nodiscard]] bool inhibitory() const noexcept { return (meta & kInhibitory) != 0; }
    [[nodiscard]] bool plastic() const noexcept { return (meta & kPlastic) != 0; }
    [[nodiscard]] float weight() const noexcept { return static_cast<float>(weight_q) / 4096.0F; }

    void add_weight(float delta) noexcept {
        const auto raw = static_cast<int>(weight_q) + static_cast<int>(delta * 4096.0F);
        weight_q = static_cast<std::int16_t>(std::clamp(raw, -32767, 32767));
    }
};

static_assert(sizeof(PackedSynapse) == 8, "Synapse must stay compact");

} // namespace shisei

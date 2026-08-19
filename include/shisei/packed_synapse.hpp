#pragma once
#include <algorithm>
#include <cstdint>
namespace shisei {
struct PackedSynapse {
    std::uint32_t target=0; std::int16_t weight_q=0; std::uint8_t delay_ms=1; std::uint8_t meta=0;
    static constexpr std::uint8_t kCompartmentMask=0x1F, kInhibitory=0x20, kPlastic=0x40, kDormant=0x80;
    [[nodiscard]] std::uint8_t compartment() const noexcept { return meta & kCompartmentMask; }
    [[nodiscard]] bool inhibitory() const noexcept { return (meta & kInhibitory)!=0; }
    [[nodiscard]] bool plastic() const noexcept { return (meta & kPlastic)!=0; }
    [[nodiscard]] bool dormant() const noexcept { return (meta & kDormant)!=0; }
    [[nodiscard]] float weight() const noexcept { return static_cast<float>(weight_q)/4096.0F; }
    void add_weight(float delta) noexcept { const auto raw=static_cast<int>(weight_q)+static_cast<int>(delta*4096.0F); weight_q=static_cast<std::int16_t>(std::clamp(raw,-32767,32767)); }
    void set_dormant(bool v) noexcept { if(v) meta|=kDormant; else meta&=static_cast<std::uint8_t>(~kDormant); }
};
static_assert(sizeof(PackedSynapse)==8);
}

#pragma once

#include "shisei/config.hpp"
#include "shisei/packed_synapse.hpp"

#include <cstdint>
#include <stdexcept>
#include <vector>

namespace shisei {

class XorShift64 {
public:
    explicit XorShift64(std::uint64_t seed) : state_(seed ? seed : 1) {}
    std::uint64_t next() noexcept {
        auto x = state_;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        state_ = x;
        return x;
    }
private:
    std::uint64_t state_;
};

class Network {
public:
    void initialize(const BrainConfig& cfg) {
        if (cfg.neurons == 0 || cfg.fanout == 0) {
            throw std::invalid_argument("neurons/fanout must be non-zero");
        }
        cfg_ = cfg;
        offsets_.resize(static_cast<std::size_t>(cfg.neurons) + 1);
        edges_.resize(static_cast<std::size_t>(cfg.synapse_count()));

        XorShift64 rng(cfg.seed);
        std::uint64_t edge = 0;
        for (std::uint32_t src = 0; src < cfg.neurons; ++src) {
            offsets_[src] = edge;
            const bool src_inhibitory = (rng.next() % 100) < 20;
            for (std::uint32_t j = 0; j < cfg.fanout; ++j, ++edge) {
                auto& s = edges_[static_cast<std::size_t>(edge)];
                s.target = static_cast<std::uint32_t>(rng.next() % cfg.neurons);
                const int magnitude = 256 + static_cast<int>(rng.next() % 769);
                s.weight_q = static_cast<std::int16_t>(src_inhibitory ? -magnitude : magnitude);
                s.delay_ms = static_cast<std::uint8_t>(1 + (rng.next() % cfg.max_delay_ms));
                const auto branch = static_cast<std::uint8_t>(rng.next() % cfg.dendrites_per_neuron);
                s.meta = static_cast<std::uint8_t>(branch & PackedSynapse::kCompartmentMask);
                if (src_inhibitory) s.meta |= PackedSynapse::kInhibitory;
                if ((rng.next() % 100) < 85) s.meta |= PackedSynapse::kPlastic;
            }
        }
        offsets_[cfg.neurons] = edge;
    }

    [[nodiscard]] const BrainConfig& config() const noexcept { return cfg_; }
    [[nodiscard]] std::uint64_t edge_begin(std::uint32_t neuron) const noexcept { return offsets_[neuron]; }
    [[nodiscard]] std::uint64_t edge_end(std::uint32_t neuron) const noexcept { return offsets_[neuron + 1]; }
    [[nodiscard]] const std::vector<std::uint64_t>& offsets() const noexcept { return offsets_; }
    [[nodiscard]] const std::vector<PackedSynapse>& edges() const noexcept { return edges_; }
    [[nodiscard]] std::vector<PackedSynapse>& edges_mut() noexcept { return edges_; }

private:
    BrainConfig cfg_{};
    std::vector<std::uint64_t> offsets_;
    std::vector<PackedSynapse> edges_;
};

} // namespace shisei

#pragma once

#include "shisei/config.hpp"
#include "shisei/packed_synapse.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>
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

    [[nodiscard]] std::uint64_t state() const noexcept { return state_; }
    void restore(std::uint64_t state) noexcept { state_ = state ? state : 1; }

private:
    std::uint64_t state_;
};

class Network {
public:
    void initialize(const BrainConfig& cfg) {
        if (cfg.neurons == 0 || cfg.fanout == 0 || cfg.dendrites_per_neuron == 0 || cfg.max_delay_ms == 0) {
            throw std::invalid_argument("invalid zero-valued network dimension");
        }
        cfg_ = cfg;
        offsets_.resize(static_cast<std::size_t>(cfg.neurons) + 1);
        edges_.resize(static_cast<std::size_t>(cfg.synapse_count()));

        XorShift64 rng(cfg.seed);
        std::uint64_t edge = 0;
        const auto motor_begin = cfg.neurons - std::min(cfg.motor_neurons, cfg.neurons);
        for (std::uint32_t src = 0; src < cfg.neurons; ++src) {
            offsets_[src] = edge;
            // Motor output populations model excitatory projection neurons.
            const bool src_inhibitory = src < motor_begin && (rng.next() % 100) < 20;
            for (std::uint32_t j = 0; j < cfg.fanout; ++j, ++edge) {
                auto& s = edges_[static_cast<std::size_t>(edge)];
                s.target = sample_target(src, rng);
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

    void grow_to(const BrainConfig& stage_cfg, std::uint64_t stage_seed) {
        if (stage_cfg.neurons <= cfg_.neurons) return;
        if (stage_cfg.fanout != cfg_.fanout ||
            stage_cfg.dendrites_per_neuron != cfg_.dendrites_per_neuron ||
            stage_cfg.max_delay_ms != cfg_.max_delay_ms) {
            throw std::invalid_argument("growth cannot rewrite existing network dimensions");
        }

        const auto old_neurons = cfg_.neurons;
        const auto old_edges = static_cast<std::uint64_t>(edges_.size());
        cfg_ = stage_cfg;
        offsets_.resize(static_cast<std::size_t>(cfg_.neurons) + 1U);
        edges_.resize(static_cast<std::size_t>(cfg_.synapse_count()));

        // A growth stage has its own saved seed. Only appended neurons consume
        // it; no RNG call or edge of the lived core is replayed or rewritten.
        XorShift64 rng(stage_seed);
        std::uint64_t edge = old_edges;
        for (std::uint32_t src = old_neurons; src < cfg_.neurons; ++src) {
            offsets_[src] = edge;
            const bool src_inhibitory = (rng.next() % 100U) < 20U;
            for (std::uint32_t j = 0; j < cfg_.fanout; ++j, ++edge) {
                auto& syn = edges_[static_cast<std::size_t>(edge)];
                syn.target = sample_target(src, rng);
                const int magnitude = 192 + static_cast<int>(rng.next() % 641U);
                syn.weight_q = static_cast<std::int16_t>(src_inhibitory ? -magnitude : magnitude);
                syn.delay_ms = static_cast<std::uint8_t>(1U + (rng.next() % cfg_.max_delay_ms));
                const auto branch = static_cast<std::uint8_t>(rng.next() % cfg_.dendrites_per_neuron);
                syn.meta = static_cast<std::uint8_t>(branch & PackedSynapse::kCompartmentMask);
                if (src_inhibitory) syn.meta |= PackedSynapse::kInhibitory;
                if ((rng.next() % 100U) < 88U) syn.meta |= PackedSynapse::kPlastic;
            }
        }
        offsets_[cfg_.neurons] = edge;
    }

    [[nodiscard]] std::uint32_t sample_target(std::uint32_t src, XorShift64& rng) const noexcept {
        if (cfg_.neurons <= 1) return 0;
        std::uint32_t target = 0;
        if ((rng.next() % 100) < cfg_.local_connectivity_percent) {
            const auto radius = std::max<std::uint32_t>(1, std::min(cfg_.local_radius_neurons, cfg_.neurons - 1));
            const std::int64_t width = static_cast<std::int64_t>(radius) * 2 + 1;
            const auto offset = static_cast<std::int64_t>(rng.next() % static_cast<std::uint64_t>(width)) - radius;
            auto wrapped = (static_cast<std::int64_t>(src) + offset) % static_cast<std::int64_t>(cfg_.neurons);
            if (wrapped < 0) wrapped += cfg_.neurons;
            target = static_cast<std::uint32_t>(wrapped);
        } else {
            target = static_cast<std::uint32_t>(rng.next() % cfg_.neurons);
        }
        if (target == src) target = (target + 1U) % cfg_.neurons;
        return target;
    }

    void regrow(std::uint64_t edge_index, XorShift64& rng) noexcept {
        if (edge_index >= edges_.size() || cfg_.fanout == 0) return;
        auto& s = edges_[static_cast<std::size_t>(edge_index)];
        const auto src = static_cast<std::uint32_t>(edge_index / cfg_.fanout);
        const bool inhibitory = s.inhibitory();
        s.target = sample_target(src, rng);
        const int magnitude = 96 + static_cast<int>(rng.next() % 257);
        s.weight_q = static_cast<std::int16_t>(inhibitory ? -magnitude : magnitude);
        s.delay_ms = static_cast<std::uint8_t>(1 + (rng.next() % cfg_.max_delay_ms));
        const auto branch = static_cast<std::uint8_t>(rng.next() % cfg_.dendrites_per_neuron);
        s.meta = static_cast<std::uint8_t>(branch & PackedSynapse::kCompartmentMask);
        if (inhibitory) s.meta |= PackedSynapse::kInhibitory;
        s.meta |= PackedSynapse::kPlastic;
        s.set_dormant(false);
    }

    void restore(const BrainConfig& cfg,
                 std::vector<std::uint64_t> offsets,
                 std::vector<PackedSynapse> edges) {
        if (offsets.size() != static_cast<std::size_t>(cfg.neurons) + 1 || edges.size() != cfg.synapse_count()) {
            throw std::runtime_error("checkpoint network dimensions do not match config");
        }
        cfg_ = cfg;
        offsets_ = std::move(offsets);
        edges_ = std::move(edges);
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

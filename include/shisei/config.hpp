#pragma once

#include <cstddef>
#include <cstdint>

namespace shisei {

struct BrainConfig {
    std::uint32_t neurons = 100'000;
    std::uint32_t fanout = 1'000;
    std::uint16_t dendrites_per_neuron = 32;
    std::uint32_t sensory_neurons = 4'096;
    std::uint32_t motor_neurons = 4'096;
    std::uint8_t max_delay_ms = 31;
    std::uint64_t seed = 0x534849534549ULL; // "SHISEI"

    // Unlabelled cortical-like topology: mostly local wiring with a minority of long-range projections.
    std::uint8_t local_connectivity_percent = 92;
    std::uint32_t local_radius_neurons = 2'048;

    // Sparse autobiographical memory. Semantic knowledge is expected to consolidate into synapses.
    std::uint32_t memory_max_episodes = 65'536;
    std::uint16_t memory_engram_neurons = 192;
    std::uint16_t sleep_replay_batch = 8;

    // Structural maintenance samples a tiny fraction of the 100M pool each pass.
    std::uint32_t structural_maintenance_samples = 4'096;
    std::uint32_t structural_regrowth_attempts = 1'024;

    [[nodiscard]] std::uint64_t synapse_count() const noexcept {
        return static_cast<std::uint64_t>(neurons) * fanout;
    }

    static BrainConfig smoke() {
        BrainConfig c;
        c.neurons = 4'096;
        c.fanout = 64;
        c.dendrites_per_neuron = 16;
        c.sensory_neurons = 512;
        c.motor_neurons = 512;
        c.max_delay_ms = 15;
        c.local_radius_neurons = 256;
        c.memory_max_episodes = 512;
        c.memory_engram_neurons = 64;
        c.sleep_replay_batch = 4;
        c.structural_maintenance_samples = 256;
        c.structural_regrowth_attempts = 64;
        return c;
    }
};

} // namespace shisei

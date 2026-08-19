#pragma once

#include <cstddef>
#include <cstdint>

namespace shisei {

struct BrainConfig {
    std::uint32_t neurons = 100'000;
    std::uint32_t fanout = 1'000;
    std::uint16_t dendrites_per_neuron = 32;

    // Sensory anatomy. Text owns only the first sub-range; other synthetic
    // senses live in the remaining sensory neurons. The brain is never told
    // that either range represents words, objects, colors, etc.
    std::uint32_t sensory_neurons = 4'096;
    std::uint32_t text_sensory_neurons = 2'048;
    std::uint32_t motor_neurons = 4'096;

    std::uint8_t max_delay_ms = 31;
    std::uint64_t seed = 0x534849534549ULL;

    std::uint8_t local_connectivity_percent = 92;
    std::uint32_t local_radius_neurons = 2'048;

    std::uint32_t memory_max_episodes = 65'536;
    std::uint16_t memory_engram_neurons = 192;
    std::uint16_t sleep_replay_batch = 8;

    std::uint32_t structural_maintenance_samples = 4'096;
    std::uint32_t structural_regrowth_attempts = 1'024;

    // Generic temporal Hebbian growth. This mechanism sees only spike timing;
    // it has no token, word, grammar, cue or answer concept.
    std::uint16_t coactivity_window_ms = 40;
    std::uint16_t coactivity_capacity = 4'096;
    std::uint16_t association_samples_per_pass = 96;
    std::uint16_t association_period_ms = 25;

    // Low-rate spontaneous motor exploration. It is the digital analogue of
    // babbling: actions happen without a target string, and their sensory
    // consequences can later be learned by ordinary plasticity.
    std::uint16_t motor_exploration_permille = 1;

    [[nodiscard]] std::uint64_t synapse_count() const noexcept {
        return static_cast<std::uint64_t>(neurons) * fanout;
    }

    static BrainConfig smoke() {
        BrainConfig c;
        c.neurons = 4'096;
        c.fanout = 64;
        c.dendrites_per_neuron = 16;
        c.sensory_neurons = 512;
        c.text_sensory_neurons = 256;
        c.motor_neurons = 512;
        c.max_delay_ms = 31;
        c.local_radius_neurons = 256;
        c.memory_max_episodes = 512;
        c.memory_engram_neurons = 64;
        c.sleep_replay_batch = 4;
        c.structural_maintenance_samples = 256;
        c.structural_regrowth_attempts = 64;
        c.coactivity_window_ms = 40;
        c.coactivity_capacity = 1'024;
        c.association_samples_per_pass = 32;
        c.association_period_ms = 20;
        c.motor_exploration_permille = 2;
        return c;
    }
};

} // namespace shisei

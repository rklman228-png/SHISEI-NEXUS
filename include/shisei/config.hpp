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
        return c;
    }
};

} // namespace shisei

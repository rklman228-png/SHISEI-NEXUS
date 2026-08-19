#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>

namespace {

std::array<std::uint32_t, 256> histogram(const std::string& s) {
    std::array<std::uint32_t, 256> h{};
    for (const unsigned char b : s) ++h[b];
    return h;
}

} // namespace

int main() {
    auto cfg = shisei::BrainConfig::smoke();
    // Keep this regression cheap while matching the production actuator width:
    // 4096 motor cells / 256 channels = 16 cells per action ensemble.
    cfg.neurons = 8'192;
    cfg.fanout = 96;
    cfg.sensory_neurons = 1'024;
    cfg.text_sensory_neurons = 512;
    cfg.motor_neurons = 4'096;
    cfg.local_radius_neurons = 512;
    cfg.memory_max_episodes = 512;
    cfg.motor_exploration_permille = 100;

    shisei::Brain brain(cfg);
    brain.initialize();

    brain.think(12'000);
    const auto babble = brain.take_text_output();
    assert(!babble.empty());

    const auto h = histogram(babble);
    const auto best_it = std::max_element(h.begin(), h.end());
    const auto byte = static_cast<unsigned char>(std::distance(h.begin(), best_it));

    brain.think(1'500);
    const auto baseline = histogram(brain.take_text_output())[byte];

    const std::string cue(1, static_cast<char>(byte));
    for (int i = 0; i < 24; ++i) {
        brain.present_text(cue, 1);
        brain.think(16);
    }
    brain.think(1'500);
    const auto cued = histogram(brain.take_text_output())[byte];

    std::cout << "motor_scale byte=" << static_cast<unsigned>(byte)
              << " baseline=" << baseline
              << " cued=" << cued
              << " babble=" << babble.size() << '\n';

    // Same self-supervised criterion as the tiny echo probe, but with the
    // production 16-neuron motor cohort width. No target action is injected.
    assert(cued > baseline);
}

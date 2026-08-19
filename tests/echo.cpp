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
    cfg.motor_exploration_permille = 100;

    shisei::Brain brain(cfg);
    brain.initialize();

    // Calibrate only from self-generated action and its sensory consequence.
    brain.think(10'000);
    const auto babble = brain.take_text_output();
    assert(!babble.empty());

    const auto h = histogram(babble);
    const auto best_it = std::max_element(h.begin(), h.end());
    const auto byte = static_cast<unsigned char>(std::distance(h.begin(), best_it));

    // Measure spontaneous recurrence of that channel with no sensory cue.
    brain.think(1'000);
    const auto baseline_out = brain.take_text_output();
    const auto baseline = histogram(baseline_out)[byte];

    // Re-present a sensory consequence that this same brain previously caused
    // itself. There is no target motor instruction in this probe.
    const std::string cue(1, static_cast<char>(byte));
    for (int i = 0; i < 24; ++i) {
        brain.present_text(cue, 1);
        brain.think(16);
    }
    brain.think(1'000);
    const auto cued_out = brain.take_text_output();
    const auto cued = histogram(cued_out)[byte];

    std::cout << "echo_probe byte=" << static_cast<unsigned>(byte)
              << " baseline=" << baseline
              << " cued=" << cued
              << " babble_bytes=" << babble.size() << '\n';

    // This is intentionally a behavioral test. It does not ask for perfect
    // imitation, only evidence that the self-learned sensory cue raises the
    // probability of the corresponding action above its spontaneous baseline.
    assert(cued > baseline);
}

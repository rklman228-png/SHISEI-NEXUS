#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    auto cfg = shisei::BrainConfig::smoke();
    // Accelerate only the test clock. The production brain keeps its ordinary
    // low spontaneous exploration rate; this test asks whether exploration is
    // diverse when it occurs, not whether it occurs more often.
    cfg.motor_exploration_permille = 20;

    shisei::Brain brain(cfg);
    brain.initialize();
    brain.think(15'000);

    const auto out = brain.take_text_output();
    std::array<bool, 256> seen{};
    std::uint32_t unique = 0;
    for (const unsigned char b : out) {
        if (!seen[b]) {
            seen[b] = true;
            ++unique;
        }
    }

    std::cout << "motor_repertoire explorations=" << brain.stats().motor_explorations
              << " outputs=" << out.size()
              << " unique=" << unique << '\n';

    assert(brain.stats().motor_explorations > 100);
    assert(out.size() > 80);
    assert(unique > 96);
    // Spontaneous output should predominantly cover new motor territory rather
    // than loop over a small easy subset. This does not care which bytes occur.
    assert(static_cast<std::uint64_t>(unique) * 5ULL >=
           static_cast<std::uint64_t>(out.size()) * 4ULL);
}

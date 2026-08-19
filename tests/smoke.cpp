#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cassert>
#include <iostream>

int main() {
    auto cfg = shisei::BrainConfig::smoke();
    shisei::Brain brain(cfg);
    brain.initialize();
    assert(brain.network().edges().size() == cfg.synapse_count());

    brain.present_text("red красный", 2);
    assert(brain.memory().size() == 1);
    const auto active_after_input = brain.stats().active_neurons;
    assert(active_after_input > 0);

    brain.think(500);
    const auto active_after_delay = brain.stats().active_neurons;
    assert(active_after_delay > 0);

    brain.present_text("red красный", 2);
    assert(brain.memory().size() == 1); // repeated experience reinforces one trace
    assert(brain.stats().memory_replays > 0);

    std::cout << "ok: active=" << active_after_input
              << " -> " << active_after_delay
              << ", memories=" << brain.memory().size() << "\n";
}

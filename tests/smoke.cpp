#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cassert>
#include <iostream>

int main() {
    auto cfg = shisei::BrainConfig::smoke();
    shisei::Brain brain(cfg);
    brain.initialize();
    assert(brain.network().edges().size() == cfg.synapse_count());
    brain.present_text("test тест", 2);
    for (int i = 0; i < 100; ++i) brain.tick();
    assert(brain.stats().subjective_ms > 0);
    assert(brain.stats().total_spikes > 0);
    std::cout << "ok: " << brain.stats().total_spikes << " spikes\n";
}

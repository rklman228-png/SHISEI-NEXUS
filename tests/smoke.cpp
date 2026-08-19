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
    const auto first_memories = brain.memory().size();
    assert(first_memories == 1);

    brain.present_text("red красный", 2);
    assert(brain.memory().size() == first_memories); // repetition reinforces instead of duplicating
    assert(brain.stats().memory_replays > 0);

    const auto before_sleep = brain.stats().memory_replays;
    brain.sleep(600);
    assert(brain.stats().memory_replays > before_sleep);
    assert(brain.stats().subjective_ms > 0);
    assert(brain.stats().total_spikes > 0);

    std::cout << "ok: " << brain.stats().total_spikes << " spikes, "
              << brain.memory().size() << " memories, "
              << brain.stats().memory_replays << " replays\n";
}

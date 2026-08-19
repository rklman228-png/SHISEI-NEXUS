#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include "shisei/text_codec.hpp"

#include <cassert>
#include <iostream>

int main() {
    // Sensory identity is stable and contains no hidden position counter.
    shisei::TextCodec codec(0, 256);
    assert(codec.encode_byte(static_cast<unsigned char>('a')) ==
           codec.encode_byte(static_cast<unsigned char>('a')));
    assert(codec.encode_byte(static_cast<unsigned char>('a')) !=
           codec.encode_byte(static_cast<unsigned char>('b')));

    auto cfg = shisei::BrainConfig::smoke();
    cfg.motor_exploration_permille = 0;
    shisei::Brain brain(cfg);
    brain.initialize();
    assert(brain.network().edges().size() == cfg.synapse_count());

    brain.present_text("abababab", 2);
    assert(brain.memory().size() == 1);
    const auto active_after_input = brain.stats().active_neurons;
    assert(active_after_input > 0);

    brain.think(300);
    brain.present_text("abababab", 2);
    assert(brain.memory().size() == 1);
    brain.think(200);

    // Learning is generic temporal plasticity: no target answer is supplied.
    assert(brain.stats().temporal_associations > 0);
    assert(brain.take_text_output().empty());

    std::cout << "ok: active=" << active_after_input
              << " associations=" << brain.stats().temporal_associations
              << " memories=" << brain.memory().size() << "\n";
}

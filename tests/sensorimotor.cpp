#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include "shisei/text_codec.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    auto cfg = shisei::BrainConfig::smoke();
    cfg.motor_exploration_permille = 1000;

    shisei::Brain brain(cfg);
    brain.initialize();

    std::string produced;
    for (int pass = 0; pass < 20 && produced.empty(); ++pass) {
        brain.think(24);
        produced += brain.take_text_output();
    }
    assert(!produced.empty());

    const auto byte = static_cast<unsigned char>(produced.front());
    shisei::TextCodec codec(0, std::min({cfg.text_sensory_neurons, cfg.sensory_neurons, cfg.neurons}));
    const auto receptors = codec.encode_byte(byte);

    const auto motor_count = std::min(cfg.motor_neurons, cfg.neurons);
    const auto motor_begin = cfg.neurons - motor_count;
    std::uint32_t first = motor_begin;
    std::uint32_t last = motor_begin;
    if (motor_count < 256U) {
        first = motor_begin + (static_cast<std::uint32_t>(byte) % motor_count);
        last = first + 1U;
    } else {
        first = motor_begin + (static_cast<std::uint32_t>(byte) * motor_count) / 256U;
        last = motor_begin + ((static_cast<std::uint32_t>(byte) + 1U) * motor_count) / 256U;
    }

    std::uint32_t inverse_edges = 0;
    const auto& net = brain.network();
    const auto& edges = net.edges();
    for (const auto receptor : receptors) {
        for (auto idx = net.edge_begin(receptor); idx < net.edge_end(receptor); ++idx) {
            const auto target = edges[static_cast<std::size_t>(idx)].target;
            if (target >= first && target < last && !edges[static_cast<std::size_t>(idx)].dormant()) {
                ++inverse_edges;
            }
        }
    }

    // The test never tells the brain what byte to produce. It only verifies
    // that an actually self-produced action built an inverse sensory→motor path.
    assert(inverse_edges >= 2U);
    assert(brain.modified_synapse_count() > 0U);

    std::cout << "ok: self-produced byte=" << static_cast<unsigned>(byte)
              << " inverse_edges=" << inverse_edges << '\n';
}

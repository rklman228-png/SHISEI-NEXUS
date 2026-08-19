#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <vector>

namespace {

bool same_synapse(const shisei::PackedSynapse& a, const shisei::PackedSynapse& b) {
    return a.target == b.target &&
           a.weight_q == b.weight_q &&
           a.delay_ms == b.delay_ms &&
           a.meta == b.meta;
}

} // namespace

int main() {
    auto cfg = shisei::BrainConfig::smoke();
    cfg.motor_exploration_permille = 8;
    shisei::Brain brain(cfg);
    brain.initialize();

    const std::vector<std::uint32_t> object_a{
        cfg.text_sensory_neurons + 3U,
        cfg.text_sensory_neurons + 17U,
        cfg.text_sensory_neurons + 31U,
        cfg.text_sensory_neurons + 77U
    };
    const std::vector<std::uint32_t> moving{
        cfg.text_sensory_neurons + 9U,
        cfg.text_sensory_neurons + 41U,
        cfg.text_sensory_neurons + 83U
    };

    for (int i = 0; i < 4; ++i) {
        brain.present_sensory_pattern(object_a, 20.0F, 6);
        brain.present_text("Мяч.", 2);
        brain.think(80);
        brain.present_sensory_pattern(object_a, 20.0F, 6);
        brain.present_text("Ball.", 2);
        brain.think(100);
        brain.present_sensory_pattern(moving, 20.0F, 6);
        brain.present_text("Движется. Moves.", 2);
        brain.think(120);
    }

    assert(brain.memory().size() >= 3);
    assert(brain.stats().temporal_associations > 0);
    assert(brain.stats().motor_explorations > 0);
    assert(brain.modified_synapse_count() > 0);

    const auto before_sleep = brain.clock().now_ms();
    brain.sleep(600);
    assert(brain.clock().now_ms() > before_sleep);
    assert(brain.stats().memory_replays > 0);

    const auto path = std::filesystem::temp_directory_path() / "shisei-v8-development.chk";
    brain.save_checkpoint(path);

    const auto full_edge_bytes = brain.network().edges().size() * sizeof(shisei::PackedSynapse);
    const auto checkpoint_bytes = std::filesystem::file_size(path);
    assert(checkpoint_bytes < full_edge_bytes);

    shisei::Brain restored(shisei::BrainConfig::smoke());
    restored.load_checkpoint(path);

    assert(restored.clock().now_ms() == brain.clock().now_ms());
    assert(restored.memory().size() == brain.memory().size());
    assert(restored.stats().temporal_associations == brain.stats().temporal_associations);
    assert(restored.modified_synapse_count() == brain.modified_synapse_count());
    assert(restored.network().edges().size() == brain.network().edges().size());

    const auto& original_edges = brain.network().edges();
    const auto& restored_edges = restored.network().edges();
    for (std::size_t i = 0; i < original_edges.size(); ++i) {
        assert(same_synapse(original_edges[i], restored_edges[i]));
    }

    restored.think(50);
    assert(restored.clock().now_ms() > brain.clock().now_ms());
    std::filesystem::remove(path);

    std::cout << "ok: delta checkpoint bytes=" << checkpoint_bytes
              << " vs full_edges=" << full_edge_bytes
              << " dirty=" << brain.modified_synapse_count() << "\n";
}

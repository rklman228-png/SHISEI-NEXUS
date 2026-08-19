#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <vector>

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

    // Natural exposure only: stable non-text sensations occur near caregiver
    // speech. There is no requested output and no correct-answer string.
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

    const auto before_sleep = brain.clock().now_ms();
    brain.sleep(600);
    assert(brain.clock().now_ms() > before_sleep);
    assert(brain.stats().memory_replays > 0);

    const auto path = std::filesystem::temp_directory_path() / "shisei-v7-development.chk";
    brain.save_checkpoint(path);

    shisei::Brain restored(shisei::BrainConfig::smoke());
    restored.load_checkpoint(path);
    assert(restored.clock().now_ms() == brain.clock().now_ms());
    assert(restored.memory().size() == brain.memory().size());
    assert(restored.stats().temporal_associations == brain.stats().temporal_associations);

    restored.think(50);
    assert(restored.clock().now_ms() > brain.clock().now_ms());
    std::filesystem::remove(path);

    std::cout << "ok: unsupervised developmental exposure + checkpoint\n";
}

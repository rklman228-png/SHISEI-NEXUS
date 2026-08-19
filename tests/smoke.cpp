#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cassert>
#include <filesystem>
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
    assert(brain.memory().size() == first_memories);
    assert(brain.stats().memory_replays > 0);

    auto& edges = brain.network_mut().edges_mut();
    for (std::size_t i = 0; i < edges.size(); i += 2) edges[i].set_dormant(true);
    const auto before_sleep_replays = brain.stats().memory_replays;
    brain.sleep(2'000);
    assert(brain.stats().memory_replays > before_sleep_replays);
    assert(brain.stats().regrown_synapses > 0);
    assert(brain.stats().subjective_ms > 0);
    assert(brain.stats().total_spikes > 0);

    const auto path = std::filesystem::temp_directory_path() / "shisei-smoke-v2.chk";
    brain.save_checkpoint(path);
    const auto saved_time = brain.stats().subjective_ms;
    const auto saved_spikes = brain.stats().total_spikes;
    const auto saved_memories = brain.memory().size();
    const auto saved_target = brain.network().edges().front().target;
    const auto saved_weight = brain.network().edges().front().weight_q;

    shisei::Brain restored(shisei::BrainConfig::smoke());
    restored.load_checkpoint(path);
    assert(restored.stats().subjective_ms == saved_time);
    assert(restored.stats().total_spikes == saved_spikes);
    assert(restored.memory().size() == saved_memories);
    assert(restored.network().edges().size() == cfg.synapse_count());
    assert(restored.network().edges().front().target == saved_target);
    assert(restored.network().edges().front().weight_q == saved_weight);
    restored.tick();
    assert(restored.stats().subjective_ms == saved_time + 1);
    std::filesystem::remove(path);

    std::cout << "ok: " << brain.stats().total_spikes << " spikes, "
              << brain.memory().size() << " memories, " << brain.stats().memory_replays << " replays, "
              << brain.stats().regrown_synapses << " regrown\n";
}

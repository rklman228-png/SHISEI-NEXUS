#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

int main() {
    auto cfg = shisei::BrainConfig::smoke();
    shisei::Brain brain(cfg);
    brain.initialize();
    assert(brain.network().edges().size() == cfg.synapse_count());

    brain.present_text("red красный", 2);
    const auto first_memories = brain.memory().size();
    assert(first_memories == 1);
    const auto active_after_input = brain.stats().active_neurons;
    assert(active_after_input > 0);

    brain.think(500);
    assert(brain.stats().active_neurons > 0);

    brain.present_text("red красный", 2);
    assert(brain.memory().size() == first_memories);
    assert(brain.stats().memory_replays > 0);

    const unsigned char motor_byte = static_cast<unsigned char>('A');
    const auto motor_count = std::min(cfg.motor_neurons, cfg.neurons);
    const auto motor_begin = cfg.neurons - motor_count;
    const auto first = motor_begin + (static_cast<std::uint32_t>(motor_byte) * motor_count) / 256U;
    const auto last = motor_begin + ((static_cast<std::uint32_t>(motor_byte) + 1U) * motor_count) / 256U;
    for (auto n = first; n < last; ++n) brain.stimulate(n, 24.0F);
    brain.think(24);
    const auto motor_output = brain.take_text_output();
    assert(motor_output.find('A') != std::string::npos);

    brain.teach_response("пр", "ивет", 2);
    assert(brain.take_text_output().empty());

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
              << brain.stats().regrown_synapses << " regrown, motor=" << motor_output << "\n";
}

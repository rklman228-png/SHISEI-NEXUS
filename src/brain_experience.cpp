#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>

namespace shisei {

void Brain::replay_episode(const Episode& episode, float amplitude) {
    if (episode.engram.empty()) return;
    for (const auto neuron : episode.engram) {
        if (neuron < cfg_.neurons) stimulate(neuron, amplitude);
    }
    ++stats_.memory_replays;
}

void Brain::remember_experience(const std::vector<std::uint32_t>& cue) {
    const float salience =
        std::clamp(0.20F + 0.65F * std::abs(modulator_) +
                       0.15F * std::min(1.0F,
                           static_cast<float>(experience_spikes_.size()) / 256.0F),
                   0.0F, 1.0F);
    memory_.record(clock_.now_ms(), cue, experience_spikes_, salience);
    stats_.episodic_memories = static_cast<std::uint32_t>(memory_.size());
}

void Brain::present_text(std::string_view utf8, std::uint32_t frame_ms) {
    std::vector<std::uint32_t> cue;
    cue.reserve(utf8.size() * 12U);
    begin_experience();

    text_.for_each_frame(utf8, [&](const std::vector<std::uint32_t>& pattern) {
        cue.insert(cue.end(), pattern.begin(), pattern.end());
        for (const auto n : pattern) stimulate(n, 20.0F);
        for (std::uint32_t t = 0; t < std::max<std::uint32_t>(1U, frame_ms); ++t) tick();
    });

    const auto recalled = memory_.recall(clock_.now_ms(), cue);
    if (recalled.episode) {
        replay_episode(*recalled.episode, 3.0F);
        think(8);
    }

    remember_experience(cue);
    recording_experience_ = false;
}

void Brain::present_sensory_pattern(std::span<const std::uint32_t> sensory_neurons,
                                    float amplitude,
                                    std::uint32_t settle_ms) {
    std::vector<std::uint32_t> cue;
    cue.reserve(sensory_neurons.size());
    begin_experience();

    for (const auto n : sensory_neurons) {
        if (n >= cfg_.sensory_neurons || n >= cfg_.neurons) continue;
        cue.push_back(n);
        stimulate(n, amplitude);
    }
    think(std::max<std::uint32_t>(1U, settle_ms));

    const auto recalled = memory_.recall(clock_.now_ms(), cue);
    if (recalled.episode) {
        replay_episode(*recalled.episode, 3.0F);
        think(8);
    }

    remember_experience(cue);
    recording_experience_ = false;
}

void Brain::sleep_maintenance() {
    auto& edges = network_.edges_mut();
    if (edges.empty()) return;

    for (std::uint32_t i = 0; i < cfg_.structural_maintenance_samples; ++i) {
        const auto edge_index = maintenance_rng_.next() % edges.size();
        auto& syn = edges[static_cast<std::size_t>(edge_index)];
        if (!syn.plastic() || syn.dormant()) continue;
        const float w = std::abs(syn.weight());
        if (w > 2.5F) {
            syn.add_weight(syn.weight() > 0 ? -0.002F : 0.002F);
            mark_edge_dirty(edge_index);
        }
        if (w < 0.010F) {
            syn.set_dormant(true);
            mark_edge_dirty(edge_index);
            ++stats_.pruned_synapses;
        }
    }

    for (std::uint32_t i = 0; i < cfg_.structural_regrowth_attempts; ++i) {
        const auto edge_index = maintenance_rng_.next() % edges.size();
        if (!edges[static_cast<std::size_t>(edge_index)].dormant()) continue;
        network_.regrow(edge_index, maintenance_rng_);
        mark_edge_dirty(edge_index);
        ++stats_.regrown_synapses;
    }

    memory_.decay_and_forget(clock_.now_ms());
}

void Brain::sleep(std::uint32_t subjective_ms) {
    sleeping_ = true;
    recording_experience_ = false;
    motor_votes_.fill(0);

    const auto end = clock_.now_ms() + subjective_ms;
    std::uint64_t next_replay = clock_.now_ms();
    std::uint64_t next_maintenance = clock_.now_ms();

    while (clock_.now_ms() < end) {
        if (clock_.now_ms() >= next_replay) {
            for (const auto* episode :
                 memory_.replay_batch(clock_.now_ms(), cfg_.sleep_replay_batch)) {
                if (episode) replay_episode(*episode, 2.25F);
            }
            next_replay += 250U;
        }

        if (clock_.now_ms() >= next_maintenance) {
            sleep_maintenance();
            next_maintenance += 1000U;
        }

        tick();
    }

    sleeping_ = false;
    motor_votes_.fill(0);

    // Waking is a state transition, not an externally imposed period of motor
    // paralysis. The old +24 ms blanket mute discarded perfectly coherent
    // learned actions if sensory input arrived immediately after a checkpoint
    // that ended in sleep. Sleep already clears motor votes and changes the
    // neural state through ordinary adaptation/replay, so no hard blackout is
    // needed here.
    motor_suppress_until_ms_ = clock_.now_ms();
    next_association_ms_ = clock_.now_ms() + cfg_.association_period_ms;
}

} // namespace shisei

#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace shisei {

void Brain::replay_episode(const Episode& episode,
                           float amplitude,
                           std::uint16_t start_offset_ms) {
    if (episode.engram.empty() && episode.trace.empty()) return;

    // Legacy episodes did not preserve within-scene time. Keep their old weak
    // completion behavior rather than inventing an order that was never stored.
    if (episode.trace.empty()) {
        for (const auto neuron : episode.engram) {
            if (neuron < cfg_.neurons) stimulate(neuron, amplitude);
        }
        ++stats_.memory_replays;
        return;
    }

    // A remembered scene is a trajectory, not a bag of simultaneously active
    // cells. When retrieval matched a later sensory phase, continue from that
    // lived point instead of replaying the already-observed prefix again.
    const auto max_offset = static_cast<std::uint32_t>(episode.trace.back().offset_ms);
    const auto start = std::min<std::uint32_t>(start_offset_ms, max_offset);
    const auto remaining = max_offset - start;
    const auto playback_span = std::max<std::uint32_t>(
        1U, std::min<std::uint32_t>(96U, remaining == 0 ? 1U : remaining));
    const float branch_amplitude = std::max(1.30F, amplitude * 0.50F);
    const auto branch_count = std::min<std::uint16_t>(4U, cfg_.dendrites_per_neuron);

    std::size_t cursor = 0;
    while (cursor < episode.trace.size() && episode.trace[cursor].offset_ms < start) ++cursor;
    if (cursor >= episode.trace.size()) return;

    for (std::uint32_t playback_ms = 0; playback_ms <= playback_span; ++playback_ms) {
        while (cursor < episode.trace.size()) {
            const auto& point = episode.trace[cursor];
            const auto relative = static_cast<std::uint32_t>(point.offset_ms) - start;
            const auto mapped = remaining > playback_span
                ? static_cast<std::uint32_t>(
                    (static_cast<std::uint64_t>(relative) * playback_span) /
                    std::max<std::uint32_t>(1U, remaining))
                : relative;
            if (mapped > playback_ms) break;

            if (point.neuron < cfg_.neurons) {
                const auto base = static_cast<std::size_t>(point.neuron) * cfg_.dendrites_per_neuron;
                for (std::uint16_t k = 0; k < branch_count; ++k) {
                    const auto branch = static_cast<std::uint16_t>(
                        (point.neuron + static_cast<std::uint32_t>(k) * 7U) %
                        cfg_.dendrites_per_neuron);
                    dendrite_v_[base + branch] += branch_amplitude;
                }
                activate(point.neuron);
            }
            ++cursor;
        }
        tick();
    }

    ++stats_.memory_replays;
}

void Brain::remember_experience(const std::vector<std::uint32_t>& cue) {
    const float salience =
        std::clamp(0.20F + 0.65F * std::abs(modulator_) +
                       0.15F * std::min(1.0F,
                           static_cast<float>(experience_spikes_.size()) / 256.0F),
                   0.0F, 1.0F);
    memory_.record(clock_.now_ms(), experience_started_ms_, cue, experience_spikes_,
                   experience_offsets_ms_, salience);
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
        replay_episode(*recalled.episode, 3.0F, recalled.matched_offset_ms);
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
        replay_episode(*recalled.episode, 3.0F, recalled.matched_offset_ms);
        think(8);
    }

    remember_experience(cue);
    recording_experience_ = false;
}

VisionResult Brain::present_visual_frame(const RgbFrame& frame,
                                         std::uint32_t frame_ms,
                                         bool collect_debug) {
    return present_visual_stereo_frame(frame, frame, frame_ms, collect_debug);
}

VisionResult Brain::present_visual_stereo_frame(const RgbFrame& left,
                                                const RgbFrame& right,
                                                std::uint32_t frame_ms,
                                                bool collect_debug) {
    if (!vision_.enabled()) configure_vision_anatomy();
    frame_ms = std::max<std::uint32_t>(1U, frame_ms);
    reset_early_vision_telemetry();
    const bool high_res = high_res_vision_enabled() &&
                          VisionSystem::is_high_res_afferent(vision_.sensory_begin());
    VisionResult legacy;
    if (high_res) {
        legacy_vision_.set_gaze(vision_.gaze_x(), vision_.gaze_y());
        legacy = legacy_vision_.process_stereo(left, right, frame_ms, false);
    }
    auto result = vision_.process_stereo(left, right, frame_ms, collect_debug);
    begin_experience();
    std::size_t cursor = 0;
    for (std::uint32_t t = 0; t < frame_ms; ++t) {
        while (cursor < result.spikes.size() && result.spikes[cursor].offset_ms == t) {
            project_visual_afferent(result.spikes[cursor++]);
        }
        tick();
    }

    // A grown cortex gets a short post-retinal settling phase. These are real
    // subjective milliseconds in which gaze-stable feature and mismatch cells
    // can spike and become part of the ongoing experience trace.
    if (finalize_visual_detail_frame()) think(2);

    // Prefer the gaze-stable multi-fixation cortical cue for new visual
    // memories. Legacy retinal cues remain a compatibility fallback so Shisei
    // can still retrieve experiences lived before Active Vision v1 existed.
    const auto& scan_cue = early_vision_telemetry_.scan_cue_cells;
    Recall recalled;
    if (!scan_cue.empty()) recalled = memory_.recall(clock_.now_ms(), scan_cue);
    if (!recalled.episode) recalled = memory_.recall(clock_.now_ms(), result.active_afferents);
    if (!recalled.episode && high_res && !legacy.active_afferents.empty()) {
        recalled = memory_.recall(clock_.now_ms(), legacy.active_afferents);
    }
    early_vision_telemetry_.visual_recall_hit = recalled.episode != nullptr;
    early_vision_telemetry_.visual_recall_similarity = recalled.similarity;
    if (recalled.episode) {
        replay_episode(*recalled.episode, 3.0F, recalled.matched_offset_ms);
        think(8);
    }
    if (!scan_cue.empty()) remember_experience(scan_cue);
    else remember_experience(result.active_afferents);
    recording_experience_ = false;
    return result;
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
    motor_suppress_until_ms_ = clock_.now_ms();
    next_association_ms_ = clock_.now_ms() + cfg_.association_period_ms;
}

} // namespace shisei

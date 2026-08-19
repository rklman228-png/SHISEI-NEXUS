#include "shisei/brain.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace shisei {

std::vector<std::uint32_t> Brain::sensory_signature(std::string_view utf8) const {
    std::vector<std::uint32_t> trace;
    trace.reserve(utf8.size() * 12U);
    text_.for_each_frame(utf8, [&](const std::vector<std::uint32_t>& pattern) {
        trace.insert(trace.end(), pattern.begin(), pattern.end());
    });
    std::sort(trace.begin(), trace.end());
    trace.erase(std::unique(trace.begin(), trace.end()), trace.end());

    const auto limit = static_cast<std::size_t>(
        std::max<std::uint16_t>(16U, cfg_.memory_engram_neurons));
    if (trace.size() <= limit) return trace;

    std::vector<std::uint32_t> sampled;
    sampled.reserve(limit);
    const double stride = static_cast<double>(trace.size()) / static_cast<double>(limit);
    for (std::size_t i = 0; i < limit; ++i) {
        const auto index = std::min(trace.size() - 1U,
                                    static_cast<std::size_t>(i * stride));
        sampled.push_back(trace[index]);
    }
    return sampled;
}

float Brain::procedural_overlap(const std::vector<std::uint32_t>& a,
                                const std::vector<std::uint32_t>& b) const noexcept {
    if (a.empty() || b.empty()) return 0.0F;
    std::size_t i = 0, j = 0, common = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] == b[j]) {
            ++common;
            ++i;
            ++j;
        } else if (a[i] < b[j]) {
            ++i;
        } else {
            ++j;
        }
    }
    return static_cast<float>(2.0 * static_cast<double>(common) /
                              static_cast<double>(a.size() + b.size()));
}

std::size_t Brain::find_procedural_chunk(
    const std::vector<std::uint32_t>& cue) const noexcept {
    std::size_t best_index = procedural_chunks_.size();
    float best = 0.0F;
    for (std::size_t i = 0; i < procedural_chunks_.size(); ++i) {
        const float score = procedural_overlap(cue, procedural_chunks_[i].cue) *
                            std::min(1.25F, procedural_chunks_[i].strength);
        if (score > best) {
            best = score;
            best_index = i;
        }
    }
    return best >= 0.72F ? best_index : procedural_chunks_.size();
}

void Brain::ignite_sequence_assembly(const std::vector<std::uint32_t>& neurons) {
    const auto branches = std::min<std::uint16_t>(4U, cfg_.dendrites_per_neuron);
    for (const auto neuron : neurons) {
        if (neuron >= cfg_.neurons) continue;
        const auto base = static_cast<std::size_t>(neuron) * cfg_.dendrites_per_neuron;
        for (std::uint16_t k = 0; k < branches; ++k) {
            const auto branch = static_cast<std::uint16_t>(
                (neuron + k) % cfg_.dendrites_per_neuron);
            dendrite_v_[base + branch] += 6.0F;
        }
        activate(neuron);
    }
}

void Brain::teach_chunk(std::string_view cue,
                        std::string_view utterance,
                        std::uint32_t repetitions) {
    if (cue.empty() || utterance.empty() || repetitions == 0) return;

    auto signature = sensory_signature(cue);
    if (signature.empty()) return;

    const auto existing = find_procedural_chunk(signature);
    if (existing < procedural_chunks_.size() &&
        procedural_overlap(signature, procedural_chunks_[existing].cue) >= 0.95F) {
        auto& chunk = procedural_chunks_[existing];
        chunk.strength = std::min(2.0F, chunk.strength + 0.05F * repetitions);
        chunk.rehearsals += repetitions;
        for (std::uint32_t i = 0; i < std::min<std::uint32_t>(repetitions, 8U); ++i) {
            bind_ensembles_sparse(signature, chunk.entry, 1.05F, 8U, 6U);
        }
        return;
    }

    const auto motor_count = std::min(cfg_.motor_neurons, cfg_.neurons);
    const auto cohort = motor_count >= 256U
        ? std::max<std::uint32_t>(1U, motor_count / 256U)
        : 1U;
    const auto context_size = std::clamp<std::uint32_t>(
        cohort * 4U,
        8U,
        std::max<std::uint32_t>(8U, cfg_.memory_engram_neurons));

    std::vector<std::vector<std::uint32_t>> contexts;
    std::vector<std::uint8_t> context_reserved(cfg_.neurons, 0);
    contexts.reserve(utterance.size());
    for (std::size_t i = 0; i < utterance.size(); ++i) {
        contexts.push_back(recruit_sequence_context(context_size, context_reserved));
    }
    if (contexts.empty() || contexts.front().empty() || contexts.back().empty()) return;

    if (teacher_clamped_neurons_.size() != cfg_.neurons) {
        teacher_clamped_neurons_.assign(cfg_.neurons, 0);
    }
    if (sequence_context_neurons_.size() != cfg_.neurons) {
        sequence_context_neurons_.assign(cfg_.neurons, 0);
    }
    for (const auto& context : contexts) {
        for (const auto n : context) {
            teacher_clamped_neurons_[n] = 1;
            sequence_context_neurons_[n] = 1;
        }
    }

    const auto previous_modulator = modulator_;
    for (std::uint32_t rep = 0; rep < repetitions; ++rep) {
        motor_teacher_forcing_ = true;
        motor_votes_.fill(0);
        present_text(cue, 2);
        const std::vector<std::uint32_t> prompt_ensemble = experience_spikes_;
        think(10);
        set_modulatory_signal(0.70F);

        bind_ensembles_sparse(prompt_ensemble, contexts.front(), 0.90F, 6U, 6U);

        std::uint64_t phase = 0;
        for (std::size_t step = 0; step < utterance.size(); ++step) {
            const auto byte = static_cast<unsigned char>(utterance[step]);
            auto& context = contexts[step];
            if (context.empty()) continue;

            const auto [first, last] = motor_channel(byte);
            std::vector<std::uint32_t> motor_targets;
            motor_targets.reserve(last - first);
            for (auto n = first; n < last; ++n) motor_targets.push_back(n);

            bind_ensembles_sparse(context, motor_targets, 1.15F, 6U, 7U);
            if (step + 1U < contexts.size() && !contexts[step + 1U].empty()) {
                bind_ensembles_sparse(context, contexts[step + 1U], 1.35F, 8U, 22U);
            }

            for (const auto n : context) stimulate(n, 10.5F);
            think(5);
            force_motor_byte(byte, phase);
            think(18);
            for (const auto n : context) {
                adaptation_[n] += 3.5F;
                calcium_[n] *= 0.35F;
            }
            ++phase;
        }

        motor_teacher_forcing_ = false;
        motor_votes_.fill(0);
        motor_suppress_until_ms_ = clock_.now_ms() + 150U;
        set_modulatory_signal(0.12F);
        think(150);
    }

    set_modulatory_signal(previous_modulator);
    for (const auto& context : contexts) {
        for (const auto n : context) teacher_clamped_neurons_[n] = 0;
    }
    motor_output_.clear();

    for (std::uint32_t i = 0; i < std::min<std::uint32_t>(repetitions, 8U); ++i) {
        bind_ensembles_sparse(signature, contexts.front(), 1.05F, 8U, 6U);
    }
    procedural_chunks_.push_back(ProceduralChunk{
        std::move(signature), contexts.front(), contexts.back(), 1.0F, repetitions
    });
}

void Brain::reset_composition_working_state() {
    composition_bindings_.clear();
    composition_recent_bytes_.clear();
    composition_last_match_end_.assign(
        procedural_chunks_.size(), std::numeric_limits<std::uint64_t>::max());
    composition_root_entry_.clear();
    composition_previous_tail_.clear();
    composition_stream_position_ = 0;
}

void Brain::observe_composition_byte(unsigned char byte) {
    if (!composition_listening_ || procedural_chunks_.empty()) return;

    constexpr std::size_t kSensoryWorkingWindowBytes = 128;
    composition_recent_bytes_.push_back(static_cast<char>(byte));
    if (composition_recent_bytes_.size() > kSensoryWorkingWindowBytes) {
        composition_recent_bytes_.erase(
            0, composition_recent_bytes_.size() - kSensoryWorkingWindowBytes);
    }
    ++composition_stream_position_;

    if (composition_last_match_end_.size() != procedural_chunks_.size()) {
        composition_last_match_end_.assign(
            procedural_chunks_.size(), std::numeric_limits<std::uint64_t>::max());
    }

    std::size_t best_chunk = procedural_chunks_.size();
    std::size_t best_span = 0;
    float best_score = 0.0F;

    // No delimiter is special. Every recent suffix competes as a possible
    // familiar sensory trajectory. This is deliberately expensive for now; the
    // point of v0.6 is to remove hidden linguistic rules before optimizing it.
    for (std::size_t span = 1; span <= composition_recent_bytes_.size(); ++span) {
        const auto suffix = std::string_view(composition_recent_bytes_).substr(
            composition_recent_bytes_.size() - span, span);
        const auto signature = sensory_signature(suffix);
        if (signature.empty()) continue;

        for (std::size_t i = 0; i < procedural_chunks_.size(); ++i) {
            const float score = procedural_overlap(signature, procedural_chunks_[i].cue);
            if (score > best_score + 0.0001F ||
                (std::abs(score - best_score) <= 0.0001F && span > best_span)) {
                best_score = score;
                best_chunk = i;
                best_span = span;
            }
        }
    }

    // Exact learned sensory traces are deterministic, so a very high threshold
    // prevents partial substrings from becoming fake lexical boundaries.
    if (best_chunk == procedural_chunks_.size() || best_score < 0.995F) return;

    const auto last_end = composition_last_match_end_[best_chunk];
    if (last_end != std::numeric_limits<std::uint64_t>::max() &&
        composition_stream_position_ - last_end < best_span) {
        return;
    }
    composition_last_match_end_[best_chunk] = composition_stream_position_;

    const auto& chunk = procedural_chunks_[best_chunk];
    if (composition_root_entry_.empty()) {
        composition_root_entry_ = chunk.entry;
    } else if (!composition_previous_tail_.empty() && !chunk.entry.empty()) {
        CompositionBinding binding;
        binding.source = composition_previous_tail_;
        binding.target = chunk.entry;
        binding.threshold = std::max<std::uint32_t>(
            2U, static_cast<std::uint32_t>((binding.source.size() + 3U) / 4U));
        binding.expires_at_ms = clock_.now_ms() + 8'000U;
        composition_bindings_.push_back(std::move(binding));
    }
    composition_previous_tail_ = chunk.tail;
}

void Brain::process_composition_bindings() {
    if (composition_bindings_.empty()) return;

    const auto now = clock_.now_ms();
    const auto spike_time = static_cast<std::uint32_t>(now == 0 ? 0 : now - 1U);

    for (auto& binding : composition_bindings_) {
        if (binding.delivered || now >= binding.expires_at_ms) continue;

        if (binding.release_at_ms == 0) {
            for (const auto neuron : binding.source) {
                if (neuron < last_spike_ms_.size() && last_spike_ms_[neuron] == spike_time) {
                    ++binding.votes;
                }
            }
            if (binding.votes >= binding.threshold) {
                // A short conduction/facilitation delay keeps the previous motor
                // act ahead of the next premotor assembly without a scheduler.
                binding.release_at_ms = now + 18U;
            }
        }

        if (binding.release_at_ms != 0 && now >= binding.release_at_ms) {
            ignite_sequence_assembly(binding.target);
            binding.delivered = true;
        }
    }
}

std::string Brain::compose_from_sensory_stream(std::string_view sensory_stream,
                                               std::uint32_t frame_ms,
                                               std::uint32_t max_think_ms) {
    if (sensory_stream.empty() || procedural_chunks_.empty()) return {};

    reset_composition_working_state();
    composition_listening_ = true;

    if (teacher_clamped_neurons_.size() != cfg_.neurons) {
        teacher_clamped_neurons_.assign(cfg_.neurons, 0);
    }

    std::vector<std::uint32_t> temporarily_clamped;
    temporarily_clamped.reserve(cfg_.memory_engram_neurons * procedural_chunks_.size());
    for (std::uint32_t n = 0; n < sequence_context_neurons_.size(); ++n) {
        if (sequence_context_neurons_[n] != 0 && teacher_clamped_neurons_[n] == 0) {
            teacher_clamped_neurons_[n] = 1;
            temporarily_clamped.push_back(n);
        }
    }

    const bool previous_teacher_forcing = motor_teacher_forcing_;
    motor_teacher_forcing_ = true;
    motor_votes_.fill(0);
    motor_output_.clear();

    // Present one uninterrupted sensory episode while the already learned
    // premotor assemblies are clamped from auto-running underneath perception.
    std::vector<std::uint32_t> cue;
    cue.reserve(sensory_stream.size() * 12U);
    begin_experience();
    std::uint64_t phase = 0;
    for (const unsigned char byte : sensory_stream) {
        observe_composition_byte(byte);
        const auto pattern = text_.encode_byte(byte, phase++);
        cue.insert(cue.end(), pattern.begin(), pattern.end());
        for (const auto n : pattern) stimulate(n, 20.0F);
        for (std::uint32_t t = 0; t < frame_ms; ++t) tick();
    }

    const auto recalled = memory_.recall(clock_.now_ms(), cue);
    if (recalled.episode) {
        replay_episode(*recalled.episode, 3.0F);
        think(8);
    }
    remember_experience(cue);
    recording_experience_ = false;

    // Let any sensory-triggered premotor residue pass its one-shot refractory
    // while it is still clamped. This is a generic listen->act transition, not
    // a word or grammar boundary.
    think(100);
    composition_listening_ = false;
    for (const auto n : temporarily_clamped) teacher_clamped_neurons_[n] = 0;
    motor_teacher_forcing_ = previous_teacher_forcing;
    motor_votes_.fill(0);
    motor_output_.clear();
    motor_suppress_until_ms_ = clock_.now_ms();

    if (composition_root_entry_.empty() || previous_teacher_forcing) {
        reset_composition_working_state();
        return {};
    }

    // Only the first recognized assembly is deliberately ignited. Every later
    // assembly must be released by tail spikes through transient bindings.
    ignite_sequence_assembly(composition_root_entry_);

    bool emitted = false;
    std::size_t last_output_size = 0;
    std::uint32_t quiet_ms = 0;
    for (std::uint32_t t = 0; t < max_think_ms; ++t) {
        tick();
        process_composition_bindings();

        if (motor_output_.size() != last_output_size) {
            emitted = true;
            quiet_ms = 0;
            last_output_size = motor_output_.size();
        } else if (emitted) {
            ++quiet_ms;
        }

        const bool pending_bridge = std::any_of(
            composition_bindings_.begin(), composition_bindings_.end(),
            [&](const CompositionBinding& b) {
                return !b.delivered && clock_.now_ms() < b.expires_at_ms;
            });
        if (emitted && quiet_ms >= 240U && !pending_bridge) break;
    }

    auto output = take_text_output();
    reset_composition_working_state();
    return output;
}

} // namespace shisei

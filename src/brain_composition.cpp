#include "shisei/brain.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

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
            ++common; ++i; ++j;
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
    // A synchronized top-down volley reaches several dendritic branches at once.
    // This is stronger than one sensory synapse but still enters through the same
    // dendritic dynamics and does not write a character directly to the output.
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
        ? std::max<std::uint32_t>(1U, motor_count / 256U) : 1U;
    const auto context_size = std::clamp<std::uint32_t>(
        cohort * 4U, 8U,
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

    // Reinforce a direct sensory route to the reusable entry. The procedural
    // index stores only neural endpoints; the utterance string dies here.
    for (std::uint32_t i = 0; i < std::min<std::uint32_t>(repetitions, 8U); ++i) {
        bind_ensembles_sparse(signature, contexts.front(), 1.05F, 8U, 6U);
    }
    procedural_chunks_.push_back(ProceduralChunk{
        std::move(signature), contexts.front(), contexts.back(), 1.0F, repetitions
    });
}

std::string Brain::compose_segmented_text(std::string_view cues) {
    std::vector<std::size_t> selected;
    std::size_t begin = 0;
    for (std::size_t i = 0; i <= cues.size(); ++i) {
        const bool end = i == cues.size();
        const bool boundary = !end &&
            (cues[i] == ' ' || cues[i] == '\t' || cues[i] == '\n' || cues[i] == '\r');
        if (!end && !boundary) continue;
        if (i > begin) {
            const auto signature = sensory_signature(cues.substr(begin, i - begin));
            const auto index = find_procedural_chunk(signature);
            if (index == procedural_chunks_.size()) return {};
            selected.push_back(index);
        }
        begin = i + 1U;
    }
    if (selected.empty()) return {};

    motor_output_.clear();
    motor_votes_.fill(0);
    motor_suppress_until_ms_ = clock_.now_ms();

    // Early executive scaffold: release one learned motor chunk, wait for the
    // motor cortex to become quiet, then release the next. The output bytes are
    // never concatenated by C++; the same motor cortex writes one continuous
    // stream. Later this gate will be replaced by learned grammatical planning.
    for (const auto index : selected) {
        const auto before = motor_output_.size();
        ignite_sequence_assembly(procedural_chunks_[index].entry);

        std::uint32_t quiet_ms = 0;
        std::size_t last_size = motor_output_.size();
        bool emitted = false;
        for (std::uint32_t t = 0; t < 2'500U; ++t) {
            tick();
            if (motor_output_.size() != last_size) {
                emitted = true;
                quiet_ms = 0;
                last_size = motor_output_.size();
            } else if (emitted) {
                ++quiet_ms;
            }
            if (emitted && quiet_ms >= 180U) break;
        }
        if (!emitted || motor_output_.size() == before) return {};

        // Give residual motor commands a brief refractory tail before another
        // reusable chunk is released into the same actuator.
        think(40);
    }

    return take_text_output();
}

} // namespace shisei

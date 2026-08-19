#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace shisei {

std::uint32_t Brain::motor_begin() const noexcept {
    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);
    return cfg_.neurons - count;
}

std::pair<std::uint32_t, std::uint32_t> Brain::motor_channel(unsigned char byte) const noexcept {
    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);
    const auto begin = motor_begin();
    if (count == 0) return {begin, begin};

    if (count < 256U) {
        const auto first = begin + (static_cast<std::uint32_t>(byte) % count);
        return {first, first + 1U};
    }

    auto first = begin + (static_cast<std::uint32_t>(byte) * count) / 256U;
    auto last = begin + ((static_cast<std::uint32_t>(byte) + 1U) * count) / 256U;
    if (last <= first) last = std::min(cfg_.neurons, first + 1U);
    return {first, last};
}

void Brain::observe_motor_spike(std::uint32_t neuron) {
    if (motor_teacher_forcing_) return;
    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);
    if (count == 0) return;
    const auto begin = motor_begin();
    if (neuron < begin || neuron >= cfg_.neurons) return;

    const auto relative = neuron - begin;
    std::uint32_t byte = 0;
    if (count < 256U) {
        byte = relative & 0xFFU;
    } else {
        byte = std::min<std::uint32_t>(255U, (relative * 256U) / count);
    }
    if (clock_.now_ms() < motor_channel_suppress_until_ms_[byte]) return;
    auto& vote = motor_votes_[byte];
    if (vote != std::numeric_limits<std::uint16_t>::max()) ++vote;
}

void Brain::decode_motor_window() {
    constexpr std::uint64_t kWindowMs = 12;
    const auto now = clock_.now_ms();
    if (now < next_motor_decode_ms_) return;
    next_motor_decode_ms_ = now + kWindowMs;

    if (motor_teacher_forcing_ || now < motor_suppress_until_ms_) {
        motor_votes_.fill(0);
        return;
    }

    std::uint32_t winner = 0;
    std::uint16_t best = 0;
    std::uint16_t second = 0;
    for (std::uint32_t b = 0; b < 256U; ++b) {
        const auto v = motor_votes_[b];
        if (v > best) {
            second = best;
            best = v;
            winner = b;
        } else if (v > second) {
            second = v;
        }
    }

    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);
    const auto cohort = count >= 256U ? std::max<std::uint32_t>(1U, count / 256U) : 1U;
    const auto threshold = static_cast<std::uint16_t>(std::max<std::uint32_t>(2U, (cohort + 1U) / 2U));

    // A channel must become quiet for a full decoder window before it may fire
    // as the same byte again. This prevents one motor attractor from stuttering forever.
    for (std::uint32_t b = 0; b < 256U; ++b) {
        if (motor_votes_[b] == 0) motor_armed_[b] = true;
    }

    const bool fresh_command = now <= motor_channel_command_until_ms_[winner] &&
                               motor_channel_command_until_ms_[winner] != 0;
    if (fresh_command && best >= threshold &&
        best >= static_cast<std::uint16_t>(second + 1U)) {
        const auto same_too_soon =
            have_last_motor_byte_ &&
            last_motor_byte_ == static_cast<std::uint8_t>(winner) &&
            (now - last_motor_emit_ms_) < 8U;
        if (!same_too_soon) {
            motor_output_.push_back(static_cast<char>(winner));
            last_motor_byte_ = static_cast<std::uint8_t>(winner);
            last_motor_emit_ms_ = now;
            motor_last_channel_emit_ms_[winner] = now;
            motor_channel_suppress_until_ms_[winner] = now + 12U;
            motor_channel_command_until_ms_[winner] = 0;
            have_last_motor_byte_ = true;
            motor_armed_[winner] = false;

            // Reafference: Shisei can "see" the character she just produced.
            // This is sensory feedback from her own action, not a hidden decoder.
            const auto phase = static_cast<std::uint64_t>(motor_output_.size() - 1U);
            for (const auto n : text_.encode_byte(static_cast<unsigned char>(winner), phase)) {
                stimulate(n, 1.5F);
            }

            // Motor refractory inhibition: after an output channel wins, briefly
            // reduce its excitability so the next learned assembly can take over.
            const auto [first, last] = motor_channel(static_cast<unsigned char>(winner));
            for (auto n = first; n < last; ++n) {
                // A completed motor act resets its actuator population to a
                // real quiet phase. That lets the same channel be recruited
                // again later by a new temporal context without stuttering.
                soma_v_[n] = -72.0F;
                adaptation_[n] += 3.0F;
                calcium_[n] = 0.0F;
                const auto base = static_cast<std::size_t>(n) * cfg_.dendrites_per_neuron;
                for (std::uint16_t b = 0; b < cfg_.dendrites_per_neuron; ++b) {
                    dendrite_v_[base + b] = 0.0F;
                }
            }
        }
    }

    motor_votes_.fill(0);
}

void Brain::force_motor_byte(unsigned char byte, std::uint64_t phase) {
    const auto sensory = text_.encode_byte(byte, phase);
    for (const auto n : sensory) stimulate(n, 5.0F);

    const auto [first, last] = motor_channel(byte);
    for (auto n = first; n < last; ++n) stimulate(n, 22.0F);
}

void Brain::bind_ensembles_sparse(const std::vector<std::uint32_t>& presynaptic,
                                  const std::vector<std::uint32_t>& postsynaptic,
                                  float target_weight,
                                  std::uint32_t edges_per_source,
                                  std::uint8_t preferred_delay_ms) {
    if (presynaptic.empty() || postsynaptic.empty() || edges_per_source == 0) return;
    auto& edges = network_.edges_mut();
    const auto source_limit = std::min<std::size_t>(presynaptic.size(), cfg_.memory_engram_neurons);
    const auto desired = static_cast<int>(target_weight * 4096.0F);
    const auto association_key = static_cast<std::uint64_t>(postsynaptic.front()) * 0x9E3779B185EBCA87ULL +
                                 static_cast<std::uint64_t>(postsynaptic.back()) * 0xC2B2AE3D27D4EB4FULL;

    for (std::size_t i = 0; i < source_limit; ++i) {
        const auto src = presynaptic[i];
        if (src >= cfg_.neurons) continue;
        const auto begin = network_.edge_begin(src);
        const auto end = network_.edge_end(src);
        if (begin >= end || edges[static_cast<std::size_t>(begin)].inhibitory()) continue;

        for (std::uint32_t k = 0; k < edges_per_source; ++k) {
            // Stable hashing means another exposure reinforces the same physical
            // axons instead of spraying new connections across the graph.
            std::uint64_t h = static_cast<std::uint64_t>(src + 1U) * 0xD6E8FEB86659FD93ULL;
            h ^= association_key + static_cast<std::uint64_t>(k + 1U) * 0xA5A35625AA5A3563ULL;
            h ^= h >> 29U; h *= 0x94D049BB133111EBULL; h ^= h >> 31U;
            const auto slot = begin + (h % (end - begin));
            auto& syn = edges[static_cast<std::size_t>(slot)];
            if (!syn.plastic()) continue;
            const auto target = postsynaptic[(h >> 17U) % postsynaptic.size()];
            const bool same_association = !syn.dormant() && syn.target == target;
            syn.target = target;
            if (same_association) {
                syn.add_weight(0.012F + 0.010F * std::max(0.0F, modulator_));
            } else if (syn.weight_q < desired) {
                syn.weight_q = static_cast<std::int16_t>(std::min(desired, 32767));
            }
            syn.delay_ms = static_cast<std::uint8_t>(
                std::clamp<std::uint32_t>(preferred_delay_ms, 1U, cfg_.max_delay_ms));
            syn.set_dormant(false);
        }
    }
}


std::vector<std::uint32_t> Brain::recruit_sequence_context(
    std::uint32_t count, std::vector<std::uint8_t>& reserved) {
    std::vector<std::uint32_t> out;
    if (cfg_.neurons == 0 || count == 0) return out;

    const auto cortical_begin = std::min(cfg_.sensory_neurons, cfg_.neurons);
    const auto cortical_end = motor_begin();
    if (cortical_begin >= cortical_end) return out;

    count = std::min<std::uint32_t>(count, cortical_end - cortical_begin);
    if (reserved.size() != cfg_.neurons) reserved.assign(cfg_.neurons, 0);
    out.reserve(count);
    const auto span = cortical_end - cortical_begin;
    std::uint32_t attempts = 0;
    while (out.size() < count && attempts < count * 64U) {
        ++attempts;
        const auto n = cortical_begin + static_cast<std::uint32_t>(maintenance_rng_.next() % span);
        if (reserved[n] != 0 || std::find(out.begin(), out.end(), n) != out.end()) continue;
        const auto begin = network_.edge_begin(n);
        if (begin >= network_.edge_end(n)) continue;
        if (network_.edges()[static_cast<std::size_t>(begin)].inhibitory()) continue;
        out.push_back(n);
        reserved[n] = 1;
    }
    return out;
}

void Brain::teach_response(std::string_view prompt,
                           std::string_view response,
                           std::uint32_t repetitions) {
    if (repetitions == 0 || response.empty()) return;

    // A learning episode recruits one unique premotor context per response byte.
    // The temporary vectors vanish after teaching; temporal order survives only
    // as a synfire-like chain in the physical network.
    const auto motor_count = std::min(cfg_.motor_neurons, cfg_.neurons);
    const auto cohort = motor_count >= 256U ? std::max<std::uint32_t>(1U, motor_count / 256U) : 1U;
    const auto context_size = std::clamp<std::uint32_t>(cohort * 4U, 8U,
                                                        std::max<std::uint32_t>(8U, cfg_.memory_engram_neurons));
    std::vector<std::vector<std::uint32_t>> contexts;
    std::vector<std::uint8_t> context_reserved(cfg_.neurons, 0);
    contexts.reserve(response.size());
    for (std::size_t i = 0; i < response.size(); ++i) {
        contexts.push_back(recruit_sequence_context(context_size, context_reserved));
    }
    if (teacher_clamped_neurons_.size() != cfg_.neurons) {
        teacher_clamped_neurons_.assign(cfg_.neurons, 0);
    }
    if (sequence_context_neurons_.size() != cfg_.neurons) {
        sequence_context_neurons_.assign(cfg_.neurons, 0);
    }
    for (const auto& context : contexts) {
        for (const auto n : context) {
            if (n < teacher_clamped_neurons_.size()) teacher_clamped_neurons_[n] = 1;
            if (n < sequence_context_neurons_.size()) sequence_context_neurons_[n] = 1;
        }
    }

    const auto previous_modulator = modulator_;
    for (std::uint32_t rep = 0; rep < repetitions; ++rep) {
        motor_teacher_forcing_ = true;
        motor_votes_.fill(0);
        present_text(prompt, 2);
        const std::vector<std::uint32_t> prompt_ensemble = experience_spikes_;
        think(10);
        set_modulatory_signal(0.70F);

        if (!contexts.empty() && !contexts.front().empty()) {
            // Prompt only starts the chain. It does not directly encode all
            // response bytes, so repeated characters remain position-specific.
            bind_ensembles_sparse(prompt_ensemble, contexts.front(), 0.90F, 6U, 6U);
        }

        std::uint64_t phase = 0;
        for (std::size_t step = 0; step < response.size(); ++step) {
            const auto byte = static_cast<unsigned char>(response[step]);
            auto& context = contexts[step];
            if (context.empty()) continue;

            const auto [first, last] = motor_channel(byte);
            std::vector<std::uint32_t> motor_targets;
            motor_targets.reserve(last - first);
            for (auto n = first; n < last; ++n) motor_targets.push_back(n);

            // Current temporal context selects the current motor act.
            bind_ensembles_sparse(context, motor_targets, 1.15F, 6U, 7U);

            // Crucially, context_i (not the byte identity) advances to
            // context_{i+1}. This disambiguates sequences such as UTF-8 where
            // the same leading byte occurs many times. The longer delay lets
            // the current motor act happen before the next context ignites.
            if (step + 1U < contexts.size() && !contexts[step + 1U].empty()) {
                bind_ensembles_sparse(context, contexts[step + 1U], 1.35F, 8U, 22U);
            }

            // Guided co-activation reinforces the exact circuit.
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
        for (const auto n : context) {
            if (n < teacher_clamped_neurons_.size()) teacher_clamped_neurons_[n] = 0;
        }
    }
    motor_output_.clear();
}

std::string Brain::take_text_output() {
    std::string out;
    out.swap(motor_output_);
    return out;
}

} // namespace shisei

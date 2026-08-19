#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace shisei {
namespace {

// Early motor exploration should build a repertoire instead of repeatedly
// sampling the same easy gesture. This is an intrinsic recency horizon, not a
// language target: every one of the 256 actuator populations is treated alike.
constexpr std::uint64_t kMotorNoveltyCooldownMs = 300'000ULL;
constexpr std::uint32_t kMotorNoveltyCandidates = 32U;

} // namespace

std::uint32_t Brain::motor_begin() const noexcept {
    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);
    return cfg_.neurons - count;
}

std::pair<std::uint32_t, std::uint32_t>
Brain::motor_channel(unsigned char byte) const noexcept {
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
    if (sleeping_) return;
    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);
    if (count == 0) return;
    const auto begin = motor_begin();
    if (neuron < begin || neuron >= cfg_.neurons) return;

    const auto relative = neuron - begin;
    const auto byte = count < 256U
        ? (relative & 0xFFU)
        : std::min<std::uint32_t>(255U, (relative * 256U) / count);

    if (clock_.now_ms() < motor_channel_suppress_until_ms_[byte]) return;
    auto& vote = motor_votes_[byte];
    if (vote != std::numeric_limits<std::uint16_t>::max()) ++vote;
}

void Brain::maybe_motor_explore() {
    if (sleeping_ || cfg_.motor_exploration_permille == 0 || cfg_.motor_neurons == 0) return;
    if (clock_.now_ms() < motor_suppress_until_ms_) return;
    if ((maintenance_rng_.next() % 1000ULL) >= cfg_.motor_exploration_permille) return;

    const auto now = clock_.now_ms();
    std::uint32_t chosen = static_cast<std::uint32_t>(maintenance_rng_.next() & 0xFFULL);
    auto earliest_ready = motor_channel_command_until_ms_[chosen];

    // Sample several equally valid motor primitives and prefer one outside its
    // recency window. There is no privileged byte, phoneme or target string.
    // With many unexplored gestures this very strongly favors new territory;
    // after the repertoire fills, the oldest gesture naturally becomes
    // available again.
    for (std::uint32_t i = 0; i < kMotorNoveltyCandidates; ++i) {
        const auto candidate = static_cast<std::uint32_t>(maintenance_rng_.next() & 0xFFULL);
        const auto ready = motor_channel_command_until_ms_[candidate];
        if (ready <= now) {
            chosen = candidate;
            earliest_ready = ready;
            break;
        }
        if (ready < earliest_ready) {
            chosen = candidate;
            earliest_ready = ready;
        }
    }

    const auto byte = static_cast<unsigned char>(chosen);
    const auto [first, last] = motor_channel(byte);
    if (first >= last) return;

    // Babbling is an action, not a desired symbol. A spontaneously selected
    // actuator population is excited and only its actual neural activity may
    // produce an output and therefore a learned reafferent inverse model.
    for (auto n = first; n < last; ++n) stimulate(n, 22.0F);
    motor_channel_command_until_ms_[chosen] = now + kMotorNoveltyCooldownMs;
    ++stats_.motor_explorations;
}

void Brain::bind_reafferent_inverse(std::span<const std::uint32_t> sensory,
                                    std::uint32_t motor_first,
                                    std::uint32_t motor_last) {
    if (sensory.empty() || motor_first >= motor_last || cfg_.fanout == 0 ||
        cfg_.dendrites_per_neuron == 0) return;

    // An inverse model must be able to drive a motor population at the real
    // scale. Independent weak synapses scattered over 32 dendrites worked in
    // tiny smoke brains but vanished below dendritic threshold with 16-cell
    // motor cohorts. Correlated afferents therefore consolidate into a handful
    // of dendritic branches: a learned sensorimotor contingency becomes a local
    // dendritic motif, not merely a bag of unrelated weights.
    //
    // The rule knows only that these receptors were the sensory consequence of
    // an action that this motor ensemble actually produced. It has no byte,
    // word, language, desired answer or teacher signal.
    auto& edges = network_.edges_mut();
    const auto usable_branches = std::max<std::uint16_t>(
        1U, std::min<std::uint16_t>(cfg_.dendrites_per_neuron, 32U));
    constexpr std::uint32_t kInputsPerBranch = 2U;
    constexpr float kMotifWeight = 0.54F;
    const auto motif_weight_q = static_cast<std::int16_t>(kMotifWeight * 4096.0F);

    std::uint32_t receptor_rank = 0;
    for (const auto receptor : sensory) {
        if (receptor >= cfg_.neurons) continue;
        const auto begin = network_.edge_begin(receptor);
        const auto end = network_.edge_end(receptor);
        if (begin >= end) continue;

        const auto motif_group = receptor_rank / kInputsPerBranch;
        ++receptor_rank;

        for (auto motor = motor_first; motor < motor_last; ++motor) {
            const auto branch = static_cast<std::uint8_t>(
                ((motor - motor_first) + motif_group) % usable_branches);

            std::uint64_t existing = end;
            std::uint64_t candidate = end;
            float weakest = std::numeric_limits<float>::max();

            for (std::uint64_t idx = begin; idx < end; ++idx) {
                const auto& syn = edges[static_cast<std::size_t>(idx)];
                if (!syn.plastic()) continue;
                if (!syn.dormant() && syn.target == motor) {
                    existing = idx;
                    break;
                }
                if (syn.dormant()) {
                    candidate = idx;
                    weakest = -1.0F;
                    continue;
                }
                if (weakest >= 0.0F) {
                    const auto w = std::abs(syn.weight());
                    if (w < weakest) {
                        weakest = w;
                        candidate = idx;
                    }
                }
            }

            const auto chosen = existing != end ? existing : candidate;
            if (chosen == end) continue;
            auto& syn = edges[static_cast<std::size_t>(chosen)];

            if (existing == end && !syn.dormant() && std::abs(syn.weight()) > 0.20F) {
                continue;
            }

            // The v8 birth graph gave every non-motor cell a coarse random
            // excitatory/inhibitory identity, including raw sensory receptors.
            // Rewriting the untouched graph would invalidate Shisei's delta
            // checkpoint. A synapse that is *newly recruited by actual
            // reafference*, however, is part of new plastic structure, so its
            // sign is determined by this learned afferent pathway rather than
            // the accidental legacy flag on the recycled edge slot.
            syn.target = motor;
            syn.weight_q = std::max(syn.weight_q, motif_weight_q);
            syn.delay_ms = 1U;
            syn.meta = static_cast<std::uint8_t>(
                (syn.meta & static_cast<std::uint8_t>(~PackedSynapse::kCompartmentMask)) |
                (branch & PackedSynapse::kCompartmentMask));
            syn.meta &= static_cast<std::uint8_t>(~PackedSynapse::kInhibitory);
            syn.meta |= PackedSynapse::kPlastic;
            syn.set_dormant(false);
            mark_edge_dirty(chosen);
            ++stats_.temporal_associations;
        }
    }
}

void Brain::decode_motor_window() {
    constexpr std::uint64_t kWindowMs = 12;
    const auto now = clock_.now_ms();
    if (now < next_motor_decode_ms_) return;
    next_motor_decode_ms_ = now + kWindowMs;

    motor_telemetry_.decoded_at_ms = now;
    motor_telemetry_.votes = motor_votes_;
    motor_telemetry_.best_votes = 0;
    motor_telemetry_.runner_up_votes = 0;
    motor_telemetry_.threshold = 0;
    motor_telemetry_.winner = 0;
    motor_telemetry_.emitted = false;

    if (sleeping_ || now < motor_suppress_until_ms_) {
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
    const auto threshold = static_cast<std::uint16_t>(
        std::max<std::uint32_t>(1U, (cohort + 1U) / 2U));

    motor_telemetry_.best_votes = best;
    motor_telemetry_.runner_up_votes = second;
    motor_telemetry_.threshold = threshold;
    motor_telemetry_.winner = static_cast<std::uint8_t>(winner);

    // There is deliberately no external "fresh command" bit. If a coherent
    // motor population spikes strongly enough, it is an action. This is what
    // lets learned sensory/cortical paths eventually drive speech by themselves.
    if (best >= threshold && best >= static_cast<std::uint16_t>(second + 1U) &&
        now >= motor_channel_suppress_until_ms_[winner]) {
        const bool same_too_soon =
            have_last_motor_byte_ &&
            last_motor_byte_ == static_cast<std::uint8_t>(winner) &&
            (now - last_motor_emit_ms_) < 10U;

        if (!same_too_soon) {
            motor_output_.push_back(static_cast<char>(winner));
            motor_telemetry_.emitted = true;
            last_motor_byte_ = static_cast<std::uint8_t>(winner);
            last_motor_emit_ms_ = now;
            have_last_motor_byte_ = true;
            motor_channel_suppress_until_ms_[winner] = now + 18U;
            motor_channel_command_until_ms_[winner] = std::max(
                motor_channel_command_until_ms_[winner],
                now + kMotorNoveltyCooldownMs);

            const auto sensory = text_.encode_byte(static_cast<unsigned char>(winner));
            const auto [first, last] = motor_channel(static_cast<unsigned char>(winner));

            // The action is heard through the ordinary sensory organ. The
            // inverse model is learned from this experienced action→sensation
            // contingency, not from a teacher supplying the answer.
            for (const auto n : sensory) stimulate(n, 4.0F);
            bind_reafferent_inverse(sensory, first, last);

            for (auto n = first; n < last; ++n) {
                soma_v_[n] = -72.0F;
                adaptation_[n] += 2.5F;
                calcium_[n] *= 0.25F;
                const auto base = static_cast<std::size_t>(n) * cfg_.dendrites_per_neuron;
                for (std::uint16_t branch = 0; branch < cfg_.dendrites_per_neuron; ++branch) {
                    dendrite_v_[base + branch] *= 0.20F;
                }
            }
        }
    }

    motor_votes_.fill(0);
}

std::string Brain::take_text_output() {
    std::string out;
    out.swap(motor_output_);
    return out;
}

} // namespace shisei

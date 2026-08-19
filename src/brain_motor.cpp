#include "shisei/brain.hpp"

#include <algorithm>
#include <limits>

namespace shisei {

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

    const auto byte = static_cast<unsigned char>(maintenance_rng_.next() & 0xFFULL);
    const auto [first, last] = motor_channel(byte);
    if (first >= last) return;

    // Babbling is an action, not a desired symbol. A random actuator population
    // is excited and only its actual neural activity may produce an output.
    for (auto n = first; n < last; ++n) stimulate(n, 22.0F);
    ++stats_.motor_explorations;
}

void Brain::bind_reafferent_inverse(std::span<const std::uint32_t> sensory,
                                    std::uint32_t motor_first,
                                    std::uint32_t motor_last) {
    if (sensory.empty() || motor_first >= motor_last) return;

    // Generic inverse-model learning: after an action produces a sensation,
    // plasticity links that *experienced consequence* back to the motor ensemble
    // that actually caused it. There is no desired byte, word, label or target
    // response here. The same rule can later be used by other embodied motors.
    for (const auto receptor : sensory) {
        for (auto motor = motor_first; motor < motor_last; ++motor) {
            if (associate_temporal_pair(receptor, motor, 1U, 9.0F)) {
                ++stats_.temporal_associations;
            }
        }
    }
}

void Brain::decode_motor_window() {
    constexpr std::uint64_t kWindowMs = 12;
    const auto now = clock_.now_ms();
    if (now < next_motor_decode_ms_) return;
    next_motor_decode_ms_ = now + kWindowMs;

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
            last_motor_byte_ = static_cast<std::uint8_t>(winner);
            last_motor_emit_ms_ = now;
            have_last_motor_byte_ = true;
            motor_channel_suppress_until_ms_[winner] = now + 18U;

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

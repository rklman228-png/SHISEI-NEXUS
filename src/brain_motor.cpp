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

    // Exploration has no desired symbol. A random actuator population is fired;
    // the resulting byte is then sensed through the ordinary reafferent path.
    motor_channel_command_until_ms_[byte] = clock_.now_ms() + 24U;
    for (auto n = first; n < last; ++n) stimulate(n, 22.0F);
    ++stats_.motor_explorations;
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

    const bool fresh_command =
        motor_channel_command_until_ms_[winner] != 0 &&
        now <= motor_channel_command_until_ms_[winner];

    if (fresh_command && best >= threshold &&
        best >= static_cast<std::uint16_t>(second + 1U)) {
        const bool same_too_soon =
            have_last_motor_byte_ &&
            last_motor_byte_ == static_cast<std::uint8_t>(winner) &&
            (now - last_motor_emit_ms_) < 8U;

        if (!same_too_soon) {
            motor_output_.push_back(static_cast<char>(winner));
            last_motor_byte_ = static_cast<std::uint8_t>(winner);
            last_motor_emit_ms_ = now;
            have_last_motor_byte_ = true;
            motor_channel_suppress_until_ms_[winner] = now + 12U;
            motor_channel_command_until_ms_[winner] = 0;

            // Reafference is the only built-in sensorimotor fact: when the text
            // actuator produces a byte, the text sensor observes the same byte.
            // Ordinary coactivity/STDP must discover every useful inverse link.
            for (const auto n : text_.encode_byte(static_cast<unsigned char>(winner))) {
                stimulate(n, 3.0F);
            }

            const auto [first, last] = motor_channel(static_cast<unsigned char>(winner));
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

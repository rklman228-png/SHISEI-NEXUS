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

    for (std::uint32_t b = 0; b < 256U; ++b) {
        if (motor_votes_[b] == 0) motor_armed_[b] = true;
    }

    if (best >= threshold && best >= static_cast<std::uint16_t>(second + 1U) &&
        motor_armed_[winner]) {
        const auto same_too_soon =
            have_last_motor_byte_ &&
            last_motor_byte_ == static_cast<std::uint8_t>(winner) &&
            (now - last_motor_emit_ms_) < 24U;
        if (!same_too_soon) {
            motor_output_.push_back(static_cast<char>(winner));
            last_motor_byte_ = static_cast<std::uint8_t>(winner);
            last_motor_emit_ms_ = now;
            have_last_motor_byte_ = true;
            motor_armed_[winner] = false;

            const auto phase = static_cast<std::uint64_t>(motor_output_.size() - 1U);
            for (const auto n : text_.encode_byte(static_cast<unsigned char>(winner), phase)) {
                stimulate(n, 8.0F);
            }

            const auto [first, last] = motor_channel(static_cast<unsigned char>(winner));
            for (auto n = first; n < last; ++n) {
                adaptation_[n] += 3.5F;
                calcium_[n] *= 0.45F;
                const auto base = static_cast<std::size_t>(n) * cfg_.dendrites_per_neuron;
                for (std::uint16_t b = 0; b < cfg_.dendrites_per_neuron; ++b) {
                    dendrite_v_[base + b] *= 0.35F;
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

void Brain::bind_ensembles(const std::vector<std::uint32_t>& presynaptic,
                           std::uint32_t post_begin,
                           std::uint32_t post_end,
                           float target_weight,
                           std::uint32_t edges_per_source) {
    if (post_begin >= post_end || post_end > cfg_.neurons || edges_per_source == 0) return;
    auto& edges = network_.edges_mut();
    const auto post_count = post_end - post_begin;
    const auto source_limit = std::min<std::size_t>(presynaptic.size(), cfg_.memory_engram_neurons);

    for (std::size_t i = 0; i < source_limit; ++i) {
        const auto src = presynaptic[i];
        if (src >= cfg_.neurons) continue;
        const auto begin = network_.edge_begin(src);
        const auto end = network_.edge_end(src);
        if (begin >= end) continue;

        if (edges[static_cast<std::size_t>(begin)].inhibitory()) continue;

        for (std::uint32_t k = 0; k < edges_per_source; ++k) {
            const auto slot = begin + ((static_cast<std::uint64_t>(i + 1U) * 0x9E3779B1ULL +
                                        static_cast<std::uint64_t>(k + 1U) * 0x85EBCA77ULL +
                                        clock_.now_ms()) %
                                       (end - begin));
            auto& syn = edges[static_cast<std::size_t>(slot)];
            if (!syn.plastic()) continue;

            syn.target = post_begin +
                         static_cast<std::uint32_t>((static_cast<std::uint64_t>(i) * 7U + k * 13U) %
                                                    post_count);
            const auto desired = static_cast<int>(target_weight * 4096.0F);
            if (syn.weight_q < desired) syn.weight_q = static_cast<std::int16_t>(std::min(desired, 32767));
            syn.set_dormant(false);
        }
    }
}

void Brain::teach_response(std::string_view prompt,
                           std::string_view response,
                           std::uint32_t repetitions) {
    if (repetitions == 0 || response.empty()) return;

    const auto previous_modulator = modulator_;
    for (std::uint32_t rep = 0; rep < repetitions; ++rep) {
        present_text(prompt, 2);

        std::vector<std::uint32_t> previous_ensemble = experience_spikes_;
        think(18);

        motor_teacher_forcing_ = true;
        set_modulatory_signal(0.75F);

        std::uint64_t phase = 0;
        for (unsigned char byte : response) {
            const auto [first, last] = motor_channel(byte);
            bind_ensembles(previous_ensemble, first, last, 0.55F, 3U);

            const auto sensory = text_.encode_byte(byte, phase);
            force_motor_byte(byte, phase);
            think(7);

            previous_ensemble.assign(sensory.begin(), sensory.end());
            for (auto n = first; n < last; ++n) previous_ensemble.push_back(n);
            ++phase;
        }

        motor_teacher_forcing_ = false;
        motor_votes_.fill(0);
        motor_suppress_until_ms_ = clock_.now_ms() + 220U;
        set_modulatory_signal(0.25F);
        think(220);
    }

    set_modulatory_signal(previous_modulator);
    motor_output_.clear();
}

std::string Brain::take_text_output() {
    std::string out;
    out.swap(motor_output_);
    return out;
}

} // namespace shisei

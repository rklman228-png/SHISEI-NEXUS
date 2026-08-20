#include "shisei/brain.hpp"
#include "shisei/memory.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <span>
#include <vector>

namespace {

constexpr std::size_t kCueLimit = 192;

std::vector<std::uint32_t> canonicalize(std::span<const std::uint32_t> values) {
    std::vector<std::uint32_t> out(values.begin(), values.end());
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    if (out.size() <= kCueLimit) return out;

    std::vector<std::uint32_t> sampled;
    sampled.reserve(kCueLimit);
    const double stride = static_cast<double>(out.size()) / static_cast<double>(kCueLimit);
    for (std::size_t i = 0; i < kCueLimit; ++i) {
        const auto idx = std::min(out.size() - 1, static_cast<std::size_t>(i * stride));
        sampled.push_back(out[idx]);
    }
    return sampled;
}

float overlap(std::span<const std::uint32_t> a_values,
              std::span<const std::uint32_t> b_values) {
    const auto a = canonicalize(a_values);
    const auto b = canonicalize(b_values);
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

struct Phase {
    std::uint16_t offset_ms = 0;
    std::vector<std::uint32_t> neurons;
};

std::vector<Phase> phases(const shisei::Episode& episode) {
    std::vector<Phase> out;
    std::size_t begin = 0;
    while (begin < episode.cue_trace.size()) {
        const auto offset = episode.cue_trace[begin].offset_ms;
        std::size_t end = begin + 1;
        while (end < episode.cue_trace.size() &&
               episode.cue_trace[end].offset_ms == offset) {
            ++end;
        }
        std::vector<std::uint32_t> neurons;
        neurons.reserve(end - begin);
        for (std::size_t i = begin; i < end; ++i) neurons.push_back(episode.cue_trace[i].neuron);
        out.push_back(Phase{offset, canonicalize(neurons)});
        begin = end;
    }
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: shisei_exact_visual_phase_probe <checkpoint>\n";
        return 2;
    }

    shisei::Brain brain(shisei::BrainConfig::smoke());
    brain.load_checkpoint(std::filesystem::path(argv[1]));
    const auto original = brain.memory();
    const auto& episodes = original.episodes();

    std::size_t target_index = episodes.size();
    std::vector<Phase> target_phases;
    for (std::size_t reverse = 0; reverse < episodes.size(); ++reverse) {
        const auto index = episodes.size() - 1U - reverse;
        auto ps = phases(episodes[index]);
        if (ps.size() >= 3U) {
            target_index = index;
            target_phases = std::move(ps);
            break;
        }
    }
    if (target_index == episodes.size()) {
        std::cout << "exact_phase_probe target=none\n";
        return 1;
    }

    const auto& query_phase = target_phases[target_phases.size() - 2U];
    const auto& next_phase = target_phases.back();
    const auto& previous_phase = target_phases[target_phases.size() - 3U];

    auto memory = original;
    const auto recalled = memory.recall(brain.clock().now_ms(), query_phase.neurons);

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "exact_phase_probe"
              << " target_episode=" << target_index
              << " target_offset=" << query_phase.offset_ms
              << " expected_next_offset=" << next_phase.offset_ms
              << " query_cells=" << query_phase.neurons.size()
              << '\n';

    if (!recalled.episode) {
        std::cout << "exact_recall=none\n";
        return 0;
    }

    const auto recalled_index = static_cast<std::size_t>(
        recalled.episode - memory.episodes().data());
    const auto recalled_phases = phases(*recalled.episode);

    const Phase* immediate = nullptr;
    for (const auto& phase : recalled_phases) {
        if (phase.offset_ms > recalled.matched_offset_ms) {
            immediate = &phase;
            break;
        }
    }

    std::size_t future_trace_points = 0;
    for (const auto& point : recalled.episode->trace) {
        if (point.offset_ms > recalled.matched_offset_ms) ++future_trace_points;
    }

    std::cout << "exact_recall=hit"
              << " episode=" << recalled_index
              << " similarity=" << recalled.similarity
              << " matched_offset=" << recalled.matched_offset_ms
              << " future_trace_points=" << future_trace_points
              << '\n';

    if (!immediate) {
        std::cout << "exact_future_phase=none\n";
        return 0;
    }

    std::cout << "exact_future_phase=present"
              << " offset=" << immediate->offset_ms
              << " overlap_expected_next=" << overlap(immediate->neurons, next_phase.neurons)
              << " overlap_current=" << overlap(immediate->neurons, query_phase.neurons)
              << " overlap_previous=" << overlap(immediate->neurons, previous_phase.neurons)
              << '\n';

    std::size_t singleton_after = 0;
    for (std::size_t i = target_index + 1U; i < episodes.size(); ++i) {
        if (phases(episodes[i]).size() == 1U) ++singleton_after;
    }
    std::cout << "post_target_single_phase_episodes=" << singleton_after << '\n';
    return 0;
}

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
        if (a[i] == b[j]) { ++common; ++i; ++j; }
        else if (a[i] < b[j]) ++i;
        else ++j;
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
        while (end < episode.cue_trace.size() && episode.cue_trace[end].offset_ms == offset) ++end;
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
        std::cerr << "usage: shisei_compact_return_probe <checkpoint>\n";
        return 2;
    }

    shisei::Brain brain(shisei::BrainConfig::smoke());
    brain.load_checkpoint(std::filesystem::path(argv[1]));
    const auto original = brain.memory();
    const auto& episodes = original.episodes();
    if (episodes.empty()) {
        std::cout << "compact_return_probe target=none\n";
        return 1;
    }

    const std::size_t target_index = episodes.size() - 1U;
    const auto target_phases = phases(episodes[target_index]);
    std::cout << std::fixed << std::setprecision(4);
    std::cout << "compact_return_probe target_episode=" << target_index
              << " phases=" << target_phases.size()
              << " born=" << episodes[target_index].born_ms
              << " ended=" << episodes[target_index].ended_ms
              << " duration=" << (episodes[target_index].ended_ms - episodes[target_index].born_ms)
              << '\n';

    for (std::size_t i = 0; i < target_phases.size(); ++i) {
        std::cout << "compact_phase index=" << i
                  << " offset=" << target_phases[i].offset_ms
                  << " cells=" << target_phases[i].neurons.size() << '\n';
    }

    if (target_phases.size() < 2U) {
        std::cout << "compact_recall=insufficient_phases\n";
        return 0;
    }

    // The caregiver scene is externally known to end with brief disappearance
    // followed by return of the same visual pattern. The probe does not inject
    // either meaning into the brain: it simply uses the penultimate lived
    // retinal phase as a cue and asks the existing temporal memory what follows.
    const auto& query_phase = target_phases[target_phases.size() - 2U];
    const auto& expected_return = target_phases.back();

    auto memory = original;
    const auto recalled = memory.recall(brain.clock().now_ms(), query_phase.neurons);
    if (!recalled.episode) {
        std::cout << "compact_recall=none\n";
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

    std::cout << "compact_recall=hit episode=" << recalled_index
              << " similarity=" << recalled.similarity
              << " matched_offset=" << recalled.matched_offset_ms
              << " query_offset=" << query_phase.offset_ms
              << " expected_return_offset=" << expected_return.offset_ms
              << '\n';

    if (!immediate) {
        std::cout << "compact_future=none\n";
        return 0;
    }

    const auto previous = target_phases.size() >= 3U
        ? overlap(immediate->neurons, target_phases[target_phases.size() - 3U].neurons)
        : 0.0F;
    std::cout << "compact_future=present offset=" << immediate->offset_ms
              << " overlap_expected_return=" << overlap(immediate->neurons, expected_return.neurons)
              << " overlap_occluded=" << overlap(immediate->neurons, query_phase.neurons)
              << " overlap_pre_occlusion=" << previous
              << '\n';
    return 0;
}

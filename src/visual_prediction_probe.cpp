#include "shisei/brain.hpp"
#include "shisei/memory.hpp"
#include "shisei/vision.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t kCueLimit = 192;

std::vector<std::uint32_t> canonicalize(std::span<const std::uint32_t> values,
                                        std::size_t limit = kCueLimit) {
    std::vector<std::uint32_t> out(values.begin(), values.end());
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    if (out.size() <= limit) return out;

    std::vector<std::uint32_t> sampled;
    sampled.reserve(limit);
    const double stride = static_cast<double>(out.size()) / static_cast<double>(limit);
    for (std::size_t i = 0; i < limit; ++i) {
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
        for (std::size_t i = begin; i < end; ++i) {
            neurons.push_back(episode.cue_trace[i].neuron);
        }
        out.push_back(Phase{offset, canonicalize(neurons)});
        begin = end;
    }
    return out;
}

shisei::RgbFrame novel_frame(const shisei::RgbFrame& blank) {
    auto out = blank;
    if (out.width < 5 || out.height < 8) return out;
    const shisei::Rgb8 patch{35, 120, 235};
    for (std::uint32_t y = out.height - 3; y < out.height; ++y) {
        for (std::uint32_t x = 2; x < 5; ++x) {
            out.pixels[static_cast<std::size_t>(y) * out.width + x] = patch;
        }
    }
    return out;
}

struct Candidate {
    std::string name;
    std::vector<std::uint32_t> cue;
};

void print_recent_episode_shapes(const shisei::MemorySystem& memory) {
    const auto& episodes = memory.episodes();
    const std::size_t take = std::min<std::size_t>(10, episodes.size());
    std::cout << "recent_episode_shapes count=" << take << '\n';
    for (std::size_t k = 0; k < take; ++k) {
        const auto index = episodes.size() - take + k;
        const auto& e = episodes[index];
        const auto ps = phases(e);
        const auto first = ps.empty() ? 0U : ps.front().offset_ms;
        const auto last = ps.empty() ? 0U : ps.back().offset_ms;
        std::cout << "episode=" << index
                  << " born=" << e.born_ms
                  << " ended=" << e.ended_ms
                  << " duration=" << (e.ended_ms >= e.born_ms ? e.ended_ms - e.born_ms : 0ULL)
                  << " cue_phases=" << ps.size()
                  << " cue_first=" << first
                  << " cue_last=" << last
                  << " trace_points=" << e.trace.size()
                  << '\n';
    }
}

void print_top_raw_phase_matches(const shisei::MemorySystem& memory,
                                 std::span<const std::uint32_t> query,
                                 std::size_t count = 6) {
    struct Row {
        float score = 0.0F;
        std::size_t episode = 0;
        std::uint16_t offset_ms = 0;
    };
    std::vector<Row> rows;
    const auto& episodes = memory.episodes();
    for (std::size_t i = 0; i < episodes.size(); ++i) {
        for (const auto& p : phases(episodes[i])) {
            const auto score = overlap(query, p.neurons);
            if (score > 0.0F) rows.push_back(Row{score, i, p.offset_ms});
        }
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.score != b.score) return a.score > b.score;
        return a.episode > b.episode;
    });
    const auto take = std::min(count, rows.size());
    for (std::size_t i = 0; i < take; ++i) {
        std::cout << "raw_phase_rank=" << i
                  << " episode=" << rows[i].episode
                  << " offset=" << rows[i].offset_ms
                  << " overlap=" << rows[i].score << '\n';
    }
}

void analyze_recall(const std::string& label,
                    const shisei::MemorySystem& original_memory,
                    std::uint64_t now_ms,
                    std::span<const std::uint32_t> query,
                    const std::vector<Candidate>& candidates) {
    std::cout << "probe=" << label
              << " query_afferents=" << canonicalize(query).size() << '\n';
    print_top_raw_phase_matches(original_memory, query);

    auto memory = original_memory;
    const auto recalled = memory.recall(now_ms, query);
    if (!recalled.episode) {
        std::cout << "recall=none\n";
        return;
    }

    const auto& episodes = memory.episodes();
    const auto* base = episodes.data();
    const auto index = static_cast<std::size_t>(recalled.episode - base);
    const auto& e = *recalled.episode;
    const auto ps = phases(e);

    std::cout << "recall=hit"
              << " episode=" << index
              << " similarity=" << recalled.similarity
              << " matched_offset=" << recalled.matched_offset_ms
              << " born=" << e.born_ms
              << " ended=" << e.ended_ms
              << " phases=" << ps.size()
              << '\n';

    std::size_t future_trace_points = 0;
    for (const auto& point : e.trace) {
        if (point.offset_ms > recalled.matched_offset_ms) ++future_trace_points;
    }
    std::cout << "future_trace_points=" << future_trace_points << '\n';

    const Phase* immediate = nullptr;
    for (const auto& p : ps) {
        if (p.offset_ms > recalled.matched_offset_ms) {
            immediate = &p;
            break;
        }
    }

    if (!immediate) {
        std::cout << "future_visual_phase=none\n";
        return;
    }

    std::cout << "future_visual_phase=present offset=" << immediate->offset_ms << '\n';
    float best_score = -1.0F;
    std::string best_name = "none";
    for (const auto& candidate : candidates) {
        const auto immediate_score = overlap(immediate->neurons, candidate.cue);
        float best_future = 0.0F;
        std::uint16_t best_offset = 0;
        for (const auto& p : ps) {
            if (p.offset_ms <= recalled.matched_offset_ms) continue;
            const auto score = overlap(p.neurons, candidate.cue);
            if (score > best_future) {
                best_future = score;
                best_offset = p.offset_ms;
            }
        }
        std::cout << "candidate=" << candidate.name
                  << " immediate_overlap=" << immediate_score
                  << " best_future_overlap=" << best_future
                  << " best_future_offset=" << best_offset
                  << '\n';
        if (immediate_score > best_score) {
            best_score = immediate_score;
            best_name = candidate.name;
        }
    }
    std::cout << "immediate_prediction=" << best_name
              << " score=" << best_score << '\n';
}

std::vector<std::uint32_t> process(shisei::VisionSystem& vision,
                                   const shisei::RgbFrame& frame,
                                   std::uint32_t frame_ms) {
    return vision.process(frame, frame_ms, false).active_afferents;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: shisei_visual_prediction_probe <checkpoint> <visual-dir>\n";
        return 2;
    }

    const std::filesystem::path checkpoint = argv[1];
    const std::filesystem::path dir = argv[2];

    shisei::Brain brain(shisei::BrainConfig::smoke());
    brain.load_checkpoint(checkpoint);
    const auto original_memory = brain.memory();

    std::vector<shisei::RgbFrame> movement;
    movement.reserve(6);
    for (int i = 0; i < 6; ++i) {
        movement.push_back(shisei::VisionSystem::load_ppm(
            dir / ("first_0" + std::to_string(i) + ".ppm")));
    }
    const auto blank = shisei::VisionSystem::load_ppm(dir / "first_blank.ppm");
    const auto novel = novel_frame(blank);

    for (const auto& frame : movement) {
        if (!frame.valid()) throw std::runtime_error("invalid movement frame");
    }
    if (!blank.valid() || !novel.valid()) throw std::runtime_error("invalid control frame");

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "checkpoint_subjective_ms=" << brain.clock().now_ms()
              << " memories=" << original_memory.size()
              << " gaze=" << brain.vision().gaze_x() << ',' << brain.vision().gaze_y()
              << " receptor_side=" << brain.vision().receptor_side()
              << " ganglion_side=" << brain.vision().ganglion_side()
              << '\n';

    print_recent_episode_shapes(original_memory);

    // Movement completion: expose only retinal physiology to frames 00..04 in a
    // detached VisionSystem copy. The brain/memory never receives these probe
    // frames. Ask a copied MemorySystem what lived phase frame 04 retrieves,
    // then compare its next stored visual phase with frame 05, blank, and a
    // never-lived same-color patch at an orthogonal location.
    auto movement_vision = brain.vision();
    std::vector<std::uint32_t> movement_query;
    for (int i = 0; i < 5; ++i) {
        movement_query = process(movement_vision, movement[static_cast<std::size_t>(i)], 90U);
    }

    auto movement_next = movement_vision;
    const auto expected_05 = process(movement_next, movement[5], 120U);
    auto movement_blank = movement_vision;
    const auto blank_after_04 = process(movement_blank, blank, 120U);
    auto movement_novel = movement_vision;
    const auto novel_after_04 = process(movement_novel, novel, 120U);

    analyze_recall(
        "movement",
        original_memory,
        brain.clock().now_ms(),
        movement_query,
        {{"frame05", expected_05}, {"blank", blank_after_04}, {"novel", novel_after_04}});

    // Return completion: reproduce retinal history through frame 05 and two
    // blank presentations, but again only inside a detached retina copy. The
    // second blank is the query. This specifically reveals whether the 1.2 s
    // disappearance/return interval was actually stored in one retrievable
    // temporal episode or split by the current scene-binding window.
    auto return_vision = brain.vision();
    for (int i = 0; i < 5; ++i) {
        (void)process(return_vision, movement[static_cast<std::size_t>(i)], 90U);
    }
    (void)process(return_vision, movement[5], 120U);
    (void)process(return_vision, blank, 120U);
    const auto return_query = process(return_vision, blank, 120U);

    auto return_frame = return_vision;
    const auto return_05 = process(return_frame, movement[5], 120U);
    auto stay_blank = return_vision;
    const auto blank_again = process(stay_blank, blank, 120U);
    auto return_novel = return_vision;
    const auto novel_return = process(return_novel, novel, 120U);

    analyze_recall(
        "return",
        original_memory,
        brain.clock().now_ms(),
        return_query,
        {{"frame05", return_05}, {"blank", blank_again}, {"novel", novel_return}});

    // Novel control: use a retinal pattern that never occurred in the archived
    // scene. A strong hit here would weaken any claim that movement completion
    // is specific rather than generic visual overlap.
    auto control_memory = original_memory;
    const auto control = control_memory.recall(brain.clock().now_ms(), novel_after_04);
    std::cout << "control=novel";
    if (control.episode) {
        const auto index = static_cast<std::size_t>(control.episode - control_memory.episodes().data());
        std::cout << " recall=hit episode=" << index
                  << " similarity=" << control.similarity
                  << " matched_offset=" << control.matched_offset_ms;
    } else {
        std::cout << " recall=none";
    }
    std::cout << '\n';

    return 0;
}

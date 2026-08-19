#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::vector<std::uint32_t> world_pattern(const shisei::Brain& brain,
                                         std::uint64_t seed,
                                         std::uint32_t width = 24) {
    const auto& cfg = brain.config();
    const auto begin = std::min(cfg.text_sensory_neurons, cfg.sensory_neurons);
    const auto end = std::min(cfg.sensory_neurons, cfg.neurons);
    std::vector<std::uint32_t> out;
    if (begin >= end) return out;

    const auto count = end - begin;
    out.reserve(std::min(width, count));
    std::uint64_t x = seed ? seed : 1ULL;
    while (out.size() < std::min<std::size_t>(width, count)) {
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        const auto n = begin + static_cast<std::uint32_t>(x % count);
        if (std::find(out.begin(), out.end(), n) == out.end()) out.push_back(n);
    }
    std::sort(out.begin(), out.end());
    return out;
}

float overlap(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    b.erase(std::unique(b.begin(), b.end()), b.end());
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

float retention(const shisei::Episode& e, std::uint64_t now_ms) {
    const auto anchor = std::max(e.born_ms, e.last_recalled_ms);
    const double age_days = static_cast<double>(now_ms - anchor) / 86'400'000.0;
    const double repetition = 1.0 + std::log1p(static_cast<double>(e.recalls));
    const double salience = 0.20 + static_cast<double>(std::clamp(e.salience, 0.0F, 1.0F));
    const double half_life_days = 1.5 + 18.0 * repetition * salience *
                                  std::max(0.25, static_cast<double>(e.strength));
    return static_cast<float>(e.strength * std::exp2(-age_days / half_life_days));
}

std::pair<std::uint32_t, std::uint32_t> motor_channel(const shisei::BrainConfig& cfg,
                                                       unsigned char byte) {
    const auto count = std::min(cfg.motor_neurons, cfg.neurons);
    const auto begin = cfg.neurons - count;
    if (count < 256U) {
        const auto first = begin + (static_cast<std::uint32_t>(byte) % count);
        return {first, first + 1U};
    }
    auto first = begin + (static_cast<std::uint32_t>(byte) * count) / 256U;
    auto last = begin + ((static_cast<std::uint32_t>(byte) + 1U) * count) / 256U;
    if (last <= first) last = std::min(cfg.neurons, first + 1U);
    return {first, last};
}

std::uint32_t count_range(const std::vector<std::uint32_t>& values,
                          std::uint32_t first,
                          std::uint32_t last) {
    return static_cast<std::uint32_t>(std::count_if(values.begin(), values.end(), [&](auto n) {
        return n >= first && n < last;
    }));
}

std::string hex_bytes(const std::string& bytes) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (const unsigned char b : bytes) out << std::setw(2) << static_cast<unsigned>(b) << ' ';
    return out.str();
}

void print_motor_window(const shisei::MotorWindowTelemetry& t,
                        unsigned char first_byte,
                        unsigned char second_byte) {
    std::cout << "window_ms=" << t.decoded_at_ms
              << " first_votes=" << t.votes[first_byte]
              << " second_votes=" << t.votes[second_byte]
              << " winner=" << static_cast<unsigned>(t.winner)
              << " best=" << t.best_votes
              << " runner=" << t.runner_up_votes
              << " threshold=" << t.threshold
              << " emitted=" << t.emitted << '\n';
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: shisei_episode_probe <checkpoint> <byte-a> <byte-b>\n";
        return 2;
    }

    const std::filesystem::path checkpoint = argv[1];
    const auto a = std::strtoul(argv[2], nullptr, 10);
    const auto b = std::strtoul(argv[3], nullptr, 10);
    if (a > 255U || b > 255U) throw std::invalid_argument("bytes must be 0..255");
    const auto first_byte = static_cast<unsigned char>(a);
    const auto second_byte = static_cast<unsigned char>(b);

    shisei::Brain brain(shisei::BrainConfig::smoke());
    brain.load_checkpoint(checkpoint);
    (void)brain.take_text_output();

    const auto cue = world_pattern(brain, 0xF47A3EULL);
    const auto now = brain.clock().now_ms();
    const auto [a_first, a_last] = motor_channel(brain.config(), first_byte);
    const auto [b_first, b_last] = motor_channel(brain.config(), second_byte);

    struct Row {
        std::size_t index = 0;
        float cue_overlap = 0.0F;
        float estimated_score = 0.0F;
        std::uint32_t a_count = 0;
        std::uint32_t b_count = 0;
    };
    std::vector<Row> rows;
    const auto& episodes = brain.memory().episodes();
    rows.reserve(episodes.size());
    for (std::size_t i = 0; i < episodes.size(); ++i) {
        const auto& e = episodes[i];
        const auto sim = overlap(cue, e.cue);
        if (sim < 0.05F) continue;
        const auto age_ms = now >= e.born_ms ? now - e.born_ms : 0ULL;
        const auto recent = 1.0F + 0.90F * std::exp(-static_cast<float>(age_ms) / 5000.0F);
        const auto score = sim * std::clamp(retention(e, now), 0.0F, 1.50F) * recent;
        rows.push_back(Row{i, sim, score,
                           count_range(e.engram, a_first, a_last),
                           count_range(e.engram, b_first, b_last)});
    }
    std::sort(rows.begin(), rows.end(), [](const Row& x, const Row& y) {
        return x.estimated_score > y.estimated_score;
    });

    std::cout << "subjective_ms=" << now
              << " episodes=" << episodes.size()
              << " matching=" << rows.size()
              << " first_channel=[" << a_first << ',' << a_last << ')'
              << " second_channel=[" << b_first << ',' << b_last << ")\n";

    const auto take = std::min<std::size_t>(12, rows.size());
    for (std::size_t rank = 0; rank < take; ++rank) {
        const auto& r = rows[rank];
        const auto& e = episodes[r.index];
        std::cout << "rank=" << rank
                  << " episode=" << r.index
                  << " born=" << e.born_ms
                  << " last=" << e.last_recalled_ms
                  << " recalls=" << e.recalls
                  << " strength=" << e.strength
                  << " salience=" << e.salience
                  << " cue=" << e.cue.size()
                  << " engram=" << e.engram.size()
                  << " overlap=" << r.cue_overlap
                  << " score=" << r.estimated_score
                  << " first_cells=" << r.a_count
                  << " second_cells=" << r.b_count << '\n';
    }

    // Disposable physiology check: present only the same stable sensory anchor
    // and observe actual motor competition. This process never saves the copy.
    brain.present_sensory_pattern(cue, 16.0F, 3U);
    std::cout << "after_anchor_output_hex=" << hex_bytes(brain.take_text_output()) << '\n';
    std::uint64_t last_window = brain.motor_telemetry().decoded_at_ms;
    for (std::uint32_t ms = 0; ms < 600U; ++ms) {
        brain.tick();
        const auto& t = brain.motor_telemetry();
        if (t.decoded_at_ms != last_window) {
            print_motor_window(t, first_byte, second_byte);
            last_window = t.decoded_at_ms;
        }
    }
    std::cout << "settled_output_hex=" << hex_bytes(brain.take_text_output()) << '\n';
    return 0;
}

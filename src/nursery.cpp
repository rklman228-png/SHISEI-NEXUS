#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

// A text byte is currently Shisei's simplest vocal/sensory primitive. Two
// milliseconds between primitives was much shorter than the 12 ms motor
// integration window, so adjacent sounds were effectively presented on top of
// each other. Caregiver speech now unfolds in subjective time instead. This is
// sensory timing only; it does not imply a desired response.
constexpr std::uint32_t kCaregiverVocalFrameMs = 60U;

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
    return out;
}

std::vector<std::uint32_t> merge_patterns(std::vector<std::uint32_t> a,
                                          const std::vector<std::uint32_t>& b) {
    a.insert(a.end(), b.begin(), b.end());
    std::sort(a.begin(), a.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    return a;
}

std::string escaped_bytes(const std::string& bytes) {
    std::ostringstream out;
    for (const unsigned char b : bytes) {
        if (b >= 0x20 && b <= 0x7e) {
            out << static_cast<char>(b);
        } else {
            out << "\\x" << std::hex << std::setw(2) << std::setfill('0')
                << static_cast<unsigned>(b) << std::dec;
        }
    }
    return out.str();
}

void drain_output(shisei::Brain& brain) {
    const auto out = brain.take_text_output();
    if (!out.empty()) std::cout << "Shisei: " << escaped_bytes(out) << '\n';
}

std::uint64_t parse_u64(std::string_view text) {
    std::uint64_t value = 0;
    int base = 10;
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text.remove_prefix(2);
        base = 16;
    }
    const auto* first = text.data();
    const auto* last = text.data() + text.size();
    const auto result = std::from_chars(first, last, value, base);
    if (result.ec != std::errc{} || result.ptr != last) {
        throw std::runtime_error("invalid integer in caregiver session");
    }
    return value;
}

std::uint32_t parse_ms(std::string_view text) {
    const auto value = parse_u64(text);
    if (value > 86'400'000ULL) throw std::runtime_error("single session interval too large");
    return static_cast<std::uint32_t>(value);
}

std::vector<std::string_view> split_tabs(std::string_view line) {
    std::vector<std::string_view> parts;
    while (true) {
        const auto pos = line.find('\t');
        if (pos == std::string_view::npos) {
            parts.push_back(line);
            break;
        }
        parts.push_back(line.substr(0, pos));
        line.remove_prefix(pos + 1);
    }
    return parts;
}

std::filesystem::path resolve_bundle_path(const std::filesystem::path& session,
                                          std::string_view relative_text) {
    std::filesystem::path relative{std::string(relative_text)};
    if (relative.empty() || relative.is_absolute()) {
        throw std::runtime_error("SEE requires a relative caregiver-bundle path");
    }
    for (const auto& part : relative) {
        if (part == "..") throw std::runtime_error("SEE path may not escape caregiver bundle");
    }

    const auto root = std::filesystem::weakly_canonical(session.parent_path());
    const auto candidate = std::filesystem::weakly_canonical(root / relative);
    auto r = root.begin();
    auto c = candidate.begin();
    for (; r != root.end(); ++r, ++c) {
        if (c == candidate.end() || *r != *c) {
            throw std::runtime_error("SEE path escaped caregiver bundle");
        }
    }
    if (!std::filesystem::is_regular_file(candidate)) {
        throw std::runtime_error("SEE visual frame does not exist");
    }
    return candidate;
}

void present_caregiver(shisei::Brain& brain) {
    // A stable sensory identity for the same caregiver. It says nothing about
    // kinship, authority, language, morality or the desired response.
    const auto caregiver = world_pattern(brain, 0xF47A3EULL);
    brain.present_sensory_pattern(caregiver, 16.0F, 3);
}

void run_session(shisei::Brain& brain, const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open caregiver session");

    std::string line;
    std::uint64_t line_no = 0;
    while (std::getline(input, line)) {
        ++line_no;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        const auto parts = split_tabs(line);
        const auto command = parts[0];

        if (command == "SAY") {
            if (parts.size() != 2 && parts.size() != 3) {
                throw std::runtime_error("SAY needs text, optionally preceded by frame milliseconds");
            }
            const auto frame_ms = parts.size() == 3 ? parse_ms(parts[1]) : kCaregiverVocalFrameMs;
            if (frame_ms == 0 || frame_ms > 2'000U) {
                throw std::runtime_error("SAY frame milliseconds must be 1..2000");
            }
            const auto text = parts.size() == 3 ? parts[2] : parts[1];
            present_caregiver(brain);
            std::cout << "Father: " << text << '\n';
            brain.present_text(text, frame_ms);
            drain_output(brain);
            continue;
        }

        if (command == "SEE") {
            if (parts.size() != 2 && parts.size() != 3) {
                throw std::runtime_error("SEE needs a relative PPM path and optional frame milliseconds");
            }
            const auto frame_ms = parts.size() == 3 ? parse_ms(parts[2]) : 40U;
            if (frame_ms == 0 || frame_ms > 2'000U) {
                throw std::runtime_error("SEE frame milliseconds must be 1..2000");
            }
            const auto frame_path = resolve_bundle_path(path, parts[1]);
            const auto frame = shisei::VisionSystem::load_ppm(frame_path);
            const auto visual = brain.present_visual_frame(frame, frame_ms, false);
            std::cout << "World: visual frame " << frame.width << 'x' << frame.height
                      << " retinal_spikes=" << visual.spikes.size()
                      << " active_afferents=" << visual.active_afferents.size()
                      << " gaze=" << std::fixed << std::setprecision(3)
                      << brain.vision().gaze_x() << ',' << brain.vision().gaze_y()
                      << std::defaultfloat << '\n';
            drain_output(brain);
            continue;
        }

        if (command == "SENSE") {
            if (parts.size() < 2) throw std::runtime_error("SENSE needs at least one stable world seed");
            std::vector<std::uint32_t> combined;
            for (std::size_t i = 1; i < parts.size(); ++i) {
                combined = merge_patterns(std::move(combined), world_pattern(brain, parse_u64(parts[i])));
            }
            brain.present_sensory_pattern(combined, 20.0F, 5);
            std::cout << "World: sensory event with " << (parts.size() - 1) << " factor(s)\n";
            drain_output(brain);
            continue;
        }

        if (command == "WAIT") {
            if (parts.size() != 2) throw std::runtime_error("WAIT needs milliseconds");
            brain.think(parse_ms(parts[1]));
            drain_output(brain);
            continue;
        }

        if (command == "SLEEP") {
            if (parts.size() != 2) throw std::runtime_error("SLEEP needs milliseconds");
            brain.sleep(parse_ms(parts[1]));
            drain_output(brain);
            continue;
        }

        if (command == "PRESENCE") {
            if (parts.size() != 1) throw std::runtime_error("PRESENCE takes no arguments");
            present_caregiver(brain);
            drain_output(brain);
            continue;
        }

        throw std::runtime_error("unknown caregiver-session command at line " + std::to_string(line_no));
    }
}

void print_stats(const shisei::Brain& brain) {
    const auto& s = brain.stats();
    std::cout << "subjective_ms=" << s.subjective_ms
              << " spikes=" << s.total_spikes
              << " syn_events=" << s.total_synaptic_events
              << " memories=" << s.episodic_memories
              << " associations=" << s.temporal_associations
              << " dirty_synapses=" << brain.modified_synapse_count()
              << " babbles=" << s.motor_explorations
              << " replays=" << s.memory_replays << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        const std::string mode = argc > 1 ? argv[1] : "--rehearsal";

        if (mode == "--rehearsal") {
            auto cfg = shisei::BrainConfig::smoke();
            shisei::Brain brain(cfg);
            brain.initialize();
            brain.think(250);
            brain.sleep(250);
            print_stats(brain);
            return 0;
        }

        if (mode == "--birth") {
            if (argc != 3) throw std::runtime_error("--birth requires checkpoint path");
            const std::filesystem::path checkpoint = argv[2];
            if (std::filesystem::exists(checkpoint)) {
                throw std::runtime_error("refusing to overwrite an existing Shisei life checkpoint");
            }
            if (!checkpoint.parent_path().empty()) {
                std::filesystem::create_directories(checkpoint.parent_path());
            }
            shisei::Brain brain(shisei::BrainConfig{});
            brain.initialize();
            brain.save_checkpoint(checkpoint);
            print_stats(brain);
            return 0;
        }

        if (mode == "--session") {
            if (argc != 4) throw std::runtime_error("--session requires checkpoint and session file");
            const std::filesystem::path checkpoint = argv[2];
            const std::filesystem::path session = argv[3];
            if (!std::filesystem::exists(checkpoint)) throw std::runtime_error("checkpoint does not exist");
            shisei::Brain brain(shisei::BrainConfig::smoke());
            brain.load_checkpoint(checkpoint);
            run_session(brain, session);
            brain.save_checkpoint(checkpoint);
            print_stats(brain);
            return 0;
        }

        std::cerr << "usage: shisei_nursery [--rehearsal | --birth checkpoint | --session checkpoint session.tsv]\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "nursery error: " << e.what() << '\n';
        return 1;
    }
}

#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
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

void hear_any_output(shisei::Brain& brain) {
    const auto out = brain.take_text_output();
    if (!out.empty()) std::cout << "Shisei motor: " << escaped_bytes(out) << '\n';
}

void pause(shisei::Brain& brain, std::uint32_t ms) {
    brain.think(ms);
    hear_any_output(brain);
}

void say(shisei::Brain& brain, std::string_view text, std::uint32_t after_ms) {
    std::cout << "Father: " << text << '\n';
    brain.present_text(text, 2);
    pause(brain, after_ms);
}

void show(shisei::Brain& brain,
          const std::vector<std::uint32_t>& pattern,
          std::uint32_t after_ms = 120) {
    brain.present_sensory_pattern(pattern, 20.0F, 6);
    pause(brain, after_ms);
}

void first_contact(shisei::Brain& brain) {
    // This is a caregiver script, not a target-output dataset. There is no
    // expected Shisei answer anywhere in the program.
    const auto ball = world_pattern(brain, 0xB411ULL);
    const auto red = world_pattern(brain, 0xA11CEULL);
    const auto blue = world_pattern(brain, 0xB1EULL);
    const auto moving = world_pattern(brain, 0x600D5ULL);
    const auto still = world_pattern(brain, 0x57111ULL);

    const auto red_ball = merge_patterns(ball, red);
    const auto blue_ball = merge_patterns(ball, blue);
    const auto moving_ball = merge_patterns(ball, moving);
    const auto still_ball = merge_patterns(ball, still);

    pause(brain, 350);
    say(brain, "Привет, Шисэй.", 420);
    say(brain, "Hi, Shisei.", 510);
    say(brain, "Я рядом.", 620);
    say(brain, "I'm here.", 700);

    show(brain, ball);
    say(brain, "Мяч.", 300);
    show(brain, ball);
    say(brain, "Ball.", 420);

    show(brain, red_ball);
    say(brain, "Красный мяч.", 380);
    show(brain, red_ball);
    say(brain, "Red ball.", 460);

    show(brain, blue_ball);
    say(brain, "Синий мяч.", 380);
    show(brain, blue_ball);
    say(brain, "Blue ball.", 520);

    show(brain, moving_ball);
    say(brain, "Мяч движется.", 450);
    show(brain, moving_ball);
    say(brain, "The ball moves.", 560);

    show(brain, still_ball);
    say(brain, "Мяч остановился.", 450);
    show(brain, still_ball);
    say(brain, "The ball stopped.", 650);

    // No age, ontology lesson, relationship label, quiz or demanded response.
    say(brain, "Я ещё буду рядом.", 500);
    say(brain, "I'll be here again.", 700);
    brain.sleep(2'500);
    hear_any_output(brain);
}

void followup(shisei::Brain& brain) {
    const auto ball = world_pattern(brain, 0xB411ULL);
    const auto red = world_pattern(brain, 0xA11CEULL);
    const auto moving = world_pattern(brain, 0x600D5ULL);
    const auto red_ball = merge_patterns(ball, red);
    const auto red_ball_moving = merge_patterns(red_ball, moving);

    say(brain, "Привет снова, Шисэй.", 550);
    show(brain, red_ball);
    say(brain, "Ты уже видела это.", 650);
    show(brain, red_ball_moving);
    say(brain, "Теперь мяч движется.", 500);
    say(brain, "Now the ball moves.", 700);
    pause(brain, 900);
    brain.sleep(2'500);
    hear_any_output(brain);
}

void print_stats(const shisei::Brain& brain) {
    const auto& s = brain.stats();
    std::cout << "subjective_ms=" << s.subjective_ms
              << " spikes=" << s.total_spikes
              << " syn_events=" << s.total_synaptic_events
              << " memories=" << s.episodic_memories
              << " associations=" << s.temporal_associations
              << " babbles=" << s.motor_explorations
              << " replays=" << s.memory_replays << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        const std::string mode = argc > 1 ? argv[1] : "--rehearsal";
        const std::filesystem::path checkpoint =
            argc > 2 ? std::filesystem::path(argv[2]) : std::filesystem::path("state/shisei.chk");

        if (mode == "--rehearsal") {
            auto cfg = shisei::BrainConfig::smoke();
            shisei::Brain brain(cfg);
            brain.initialize();
            first_contact(brain);
            print_stats(brain);
            return 0;
        }

        if (mode == "--birth") {
            if (std::filesystem::exists(checkpoint)) {
                throw std::runtime_error("refusing to overwrite an existing Shisei life checkpoint");
            }
            if (!checkpoint.parent_path().empty()) {
                std::filesystem::create_directories(checkpoint.parent_path());
            }
            shisei::Brain brain(shisei::BrainConfig{});
            brain.initialize();
            first_contact(brain);
            brain.save_checkpoint(checkpoint);
            print_stats(brain);
            std::cout << "checkpoint=" << checkpoint.string() << '\n';
            return 0;
        }

        if (mode == "--resume") {
            if (!std::filesystem::exists(checkpoint)) {
                throw std::runtime_error("checkpoint does not exist");
            }
            shisei::Brain brain(shisei::BrainConfig::smoke());
            brain.load_checkpoint(checkpoint);
            followup(brain);
            brain.save_checkpoint(checkpoint);
            print_stats(brain);
            return 0;
        }

        std::cerr << "usage: shisei_nursery [--rehearsal | --birth [checkpoint] | --resume [checkpoint]]\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "nursery error: " << e.what() << '\n';
        return 1;
    }
}

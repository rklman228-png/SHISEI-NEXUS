#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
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

struct NurseryWorld {
    std::vector<std::uint32_t> caregiver;
    std::vector<std::uint32_t> ball;
    std::vector<std::uint32_t> cube;
    std::vector<std::uint32_t> red;
    std::vector<std::uint32_t> blue;
    std::vector<std::uint32_t> moving;
    std::vector<std::uint32_t> still;
    std::vector<std::uint32_t> present;
    std::vector<std::uint32_t> absent;

    explicit NurseryWorld(const shisei::Brain& brain)
        : caregiver(world_pattern(brain, 0xF47A3EULL)),
          ball(world_pattern(brain, 0xB411ULL)),
          cube(world_pattern(brain, 0xC0BEULL)),
          red(world_pattern(brain, 0xA11CEULL)),
          blue(world_pattern(brain, 0xB1EULL)),
          moving(world_pattern(brain, 0x600D5ULL)),
          still(world_pattern(brain, 0x57111ULL)),
          present(world_pattern(brain, 0xA991ULL)),
          absent(world_pattern(brain, 0xAB5E17ULL)) {}
};

void hear_any_output(shisei::Brain& brain) {
    const auto out = brain.take_text_output();
    if (!out.empty()) std::cout << "Shisei motor: " << escaped_bytes(out) << '\n';
}

void pause(shisei::Brain& brain, std::uint32_t ms) {
    brain.think(ms);
    hear_any_output(brain);
}

void caregiver_presence(shisei::Brain& brain,
                        const NurseryWorld& world,
                        std::uint32_t settle_ms = 3) {
    brain.present_sensory_pattern(world.caregiver, 16.0F, settle_ms);
}

void say(shisei::Brain& brain,
         const NurseryWorld& world,
         std::string_view text,
         std::uint32_t after_ms) {
    caregiver_presence(brain, world);
    std::cout << "Father: " << text << '\n';
    brain.present_text(text, 2);
    pause(brain, after_ms);
}

void show_and_say(shisei::Brain& brain,
                  const NurseryWorld& world,
                  const std::vector<std::uint32_t>& scene,
                  std::string_view text,
                  std::uint32_t after_ms) {
    // The scene remains temporally adjacent to the caregiver identity and
    // speech. No semantic label is ever passed into Brain.
    brain.present_sensory_pattern(scene, 20.0F, 5);
    caregiver_presence(brain, world, 2);
    std::cout << "Father: " << text << '\n';
    brain.present_text(text, 2);
    pause(brain, after_ms);
}

void acknowledge_once(shisei::Brain& brain,
                      const NurseryWorld& world,
                      bool english) {
    const auto out = brain.take_text_output();
    if (out.empty()) return;
    std::cout << "Shisei motor: " << escaped_bytes(out) << '\n';
    caregiver_presence(brain, world);
    const std::string_view response = english ? "I hear you." : "Я тебя слышу.";
    std::cout << "Father: " << response << '\n';
    brain.present_text(response, 2);
    brain.think(650);
    hear_any_output(brain);
}

std::vector<std::uint32_t> scene(const std::vector<std::uint32_t>& object,
                                 const std::vector<std::uint32_t>& color,
                                 const std::vector<std::uint32_t>& motion,
                                 const std::vector<std::uint32_t>& existence) {
    return merge_patterns(merge_patterns(merge_patterns(object, color), motion), existence);
}

void first_contact(shisei::Brain& brain) {
    NurseryWorld world(brain);
    const auto red_ball = scene(world.ball, world.red, world.still, world.present);
    const auto blue_ball = scene(world.ball, world.blue, world.still, world.present);
    const auto moving_ball = scene(world.ball, world.red, world.moving, world.present);
    const auto no_ball = merge_patterns(world.ball, world.absent);

    pause(brain, 350);
    say(brain, world, "Привет, Шисэй.", 420);
    say(brain, world, "Hi, Shisei.", 510);
    say(brain, world, "Я рядом.", 620);
    say(brain, world, "I'm here.", 700);

    show_and_say(brain, world, red_ball, "Красный мяч.", 420);
    show_and_say(brain, world, blue_ball, "Blue ball.", 520);
    show_and_say(brain, world, moving_ball, "Мяч движется.", 480);
    show_and_say(brain, world, moving_ball, "The ball moves.", 560);
    show_and_say(brain, world, red_ball, "Мяч остановился.", 500);
    show_and_say(brain, world, no_ball, "Мяча нет.", 520);

    say(brain, world, "Я ещё буду рядом.", 500);
    say(brain, world, "I'll be here again.", 700);
    brain.sleep(2'500);
    hear_any_output(brain);
}

void followup(shisei::Brain& brain) {
    NurseryWorld world(brain);
    const auto red_ball = scene(world.ball, world.red, world.still, world.present);
    const auto moving_ball = scene(world.ball, world.red, world.moving, world.present);

    say(brain, world, "Привет снова, Шисэй.", 550);
    show_and_say(brain, world, red_ball, "Ты уже видела это.", 650);
    show_and_say(brain, world, moving_ball, "Теперь мяч движется.", 500);
    show_and_say(brain, world, moving_ball, "Now the ball moves.", 700);
    pause(brain, 900);
    brain.sleep(2'500);
    hear_any_output(brain);
}

void early_growth(shisei::Brain& brain) {
    NurseryWorld world(brain);

    const auto red_ball = scene(world.ball, world.red, world.still, world.present);
    const auto blue_ball = scene(world.ball, world.blue, world.still, world.present);
    const auto red_cube = scene(world.cube, world.red, world.still, world.present);
    const auto blue_cube = scene(world.cube, world.blue, world.still, world.present);
    const auto moving_ball = scene(world.ball, world.red, world.moving, world.present);
    const auto moving_cube = scene(world.cube, world.blue, world.moving, world.present);
    const auto no_ball = merge_patterns(world.ball, world.absent);
    const auto no_cube = merge_patterns(world.cube, world.absent);

    // Cross-situational exposure: the same object/color/action factors recur in
    // different combinations and both languages. The engine is never told
    // which factor corresponds to which text fragment.
    for (std::uint32_t day = 0; day < 6; ++day) {
        const bool english_first = (day & 1U) != 0;
        say(brain, world, english_first ? "Hi, Shisei." : "Привет, Шисэй.", 1'100);
        say(brain, world, english_first ? "I'm here." : "Я рядом.", 1'300);

        if ((day % 3U) == 0U) {
            show_and_say(brain, world, red_ball, "Красный мяч.", 1'000);
            show_and_say(brain, world, blue_cube, "Blue cube.", 1'200);
            show_and_say(brain, world, red_cube, "Red cube.", 1'050);
            show_and_say(brain, world, blue_ball, "Синий мяч.", 1'300);
        } else if ((day % 3U) == 1U) {
            show_and_say(brain, world, blue_ball, "Blue ball.", 1'100);
            show_and_say(brain, world, red_cube, "Красный куб.", 1'250);
            show_and_say(brain, world, blue_cube, "Синий куб.", 1'050);
            show_and_say(brain, world, red_ball, "Red ball.", 1'350);
        } else {
            show_and_say(brain, world, red_cube, "Red cube.", 1'100);
            show_and_say(brain, world, blue_ball, "Синий мяч.", 1'250);
            show_and_say(brain, world, red_ball, "Красный мяч.", 1'050);
            show_and_say(brain, world, blue_cube, "Blue cube.", 1'350);
        }

        show_and_say(brain, world, moving_ball,
                     (day & 1U) ? "The ball moves." : "Мяч движется.", 1'250);
        show_and_say(brain, world, moving_cube,
                     (day & 1U) ? "Куб движется." : "The cube moves.", 1'300);
        show_and_say(brain, world, red_ball,
                     (day & 1U) ? "Мяч остановился." : "The ball stopped.", 1'250);

        if ((day & 1U) == 0U) {
            show_and_say(brain, world, no_ball, "Мяча нет.", 1'100);
            show_and_say(brain, world, red_ball, "Вот мяч.", 1'250);
        } else {
            show_and_say(brain, world, no_cube, "No cube.", 1'100);
            show_and_say(brain, world, blue_cube, "Here is the cube.", 1'250);
        }

        // A real turn: I stop talking for several subjective seconds. Random
        // babble is allowed to happen, and if it does I respond socially rather
        // than judging its content as right/wrong.
        brain.think(4'000 + day * 400U);
        acknowledge_once(brain, world, (day & 1U) != 0U);
        brain.think(1'500);

        // Accelerated recovery/sleep for early development. The subjective
        // interval is real to the neural dynamics even though CI computes it fast.
        brain.sleep(6'000 + day * 500U);
        hear_any_output(brain);
    }

    say(brain, world, "Я здесь.", 1'500);
    say(brain, world, "I'm here.", 1'500);
    brain.think(6'000);
    acknowledge_once(brain, world, false);
    brain.sleep(8'000);
    hear_any_output(brain);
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

        if (mode == "--grow") {
            if (!std::filesystem::exists(checkpoint)) {
                throw std::runtime_error("checkpoint does not exist");
            }
            shisei::Brain brain(shisei::BrainConfig::smoke());
            brain.load_checkpoint(checkpoint);
            early_growth(brain);
            brain.save_checkpoint(checkpoint);
            print_stats(brain);
            return 0;
        }

        std::cerr << "usage: shisei_nursery [--rehearsal | --birth checkpoint | --resume checkpoint | --grow checkpoint]\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "nursery error: " << e.what() << '\n';
        return 1;
    }
}

#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

std::string hex_bytes(const std::string& bytes) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (const unsigned char b : bytes) {
        out << std::setw(2) << static_cast<unsigned>(b) << ' ';
    }
    return out.str();
}

void print_window(const shisei::MotorWindowTelemetry& t, unsigned char watched) {
    std::uint32_t nonzero = 0;
    for (const auto v : t.votes) if (v != 0) ++nonzero;

    std::cout << "window_ms=" << t.decoded_at_ms
              << " watched=" << static_cast<unsigned>(watched)
              << " watched_votes=" << t.votes[watched]
              << " winner=" << static_cast<unsigned>(t.winner)
              << " best=" << t.best_votes
              << " second=" << t.runner_up_votes
              << " threshold=" << t.threshold
              << " nonzero_channels=" << nonzero
              << " emitted=" << t.emitted
              << '\n';
}

void observe(shisei::Brain& brain,
             unsigned char watched,
             std::uint32_t duration_ms,
             std::string_view label) {
    std::cout << "phase=" << label << '\n';
    std::uint64_t last_window = brain.motor_telemetry().decoded_at_ms;
    for (std::uint32_t i = 0; i < duration_ms; ++i) {
        brain.tick();
        const auto& t = brain.motor_telemetry();
        if (t.decoded_at_ms != last_window) {
            print_window(t, watched);
            last_window = t.decoded_at_ms;
        }
    }
    const auto out = brain.take_text_output();
    std::cout << "output_hex=" << hex_bytes(out) << '\n';
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: shisei_motor_probe <checkpoint> <byte-0..255>\n";
        return 2;
    }

    const std::filesystem::path checkpoint = argv[1];
    const auto parsed = std::strtoul(argv[2], nullptr, 10);
    if (parsed > 255U) throw std::invalid_argument("byte must be 0..255");
    const auto watched = static_cast<unsigned char>(parsed);

    shisei::Brain brain(shisei::BrainConfig::smoke());

    // Baseline and cue phases both start from the exact same checkpoint. The
    // probe never saves, rewards, forces or edits the canonical life state.
    brain.load_checkpoint(checkpoint);
    (void)brain.take_text_output();
    observe(brain, watched, 120U, "baseline");

    brain.load_checkpoint(checkpoint);
    (void)brain.take_text_output();
    const std::string cue(1, static_cast<char>(watched));
    brain.present_text(cue, 1U);
    std::cout << "phase=cue_immediate\n";
    print_window(brain.motor_telemetry(), watched);
    const auto immediate = brain.take_text_output();
    std::cout << "output_hex=" << hex_bytes(immediate) << '\n';
    observe(brain, watched, 120U, "cue_followup");

    return 0;
}

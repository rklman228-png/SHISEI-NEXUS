#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include "shisei/vision.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {

shisei::RgbFrame scene() {
    shisei::RgbFrame frame;
    frame.width = 96;
    frame.height = 72;
    frame.pixels.resize(static_cast<std::size_t>(frame.width) * frame.height);
    for (std::uint32_t y = 0; y < frame.height; ++y) {
        for (std::uint32_t x = 0; x < frame.width; ++x) {
            auto& p = frame.pixels[static_cast<std::size_t>(y) * frame.width + x];
            p = x < frame.width / 2U ? shisei::Rgb8{225, 40, 35}
                                     : shisei::Rgb8{35, 80, 225};
            const auto dx = static_cast<int>(x) - 48;
            const auto dy = static_cast<int>(y) - 36;
            if (dx * dx + dy * dy < 11 * 11) p = {40, 215, 55};
        }
    }
    return frame;
}

bool near(float a, float b) {
    return std::abs(a - b) < 1.0e-6F;
}

} // namespace

int main() {
    // Oculomotor effectors live immediately before the existing speech motor
    // range, so the old 256 vocal channels keep exactly the same neuron IDs.
    {
        auto cfg = shisei::BrainConfig::smoke();
        cfg.motor_exploration_permille = 0;
        shisei::Brain brain(cfg);
        brain.initialize();
        brain.set_gaze(0.50F, 0.50F);

        const auto speech_begin = cfg.neurons - cfg.motor_neurons;
        constexpr std::uint32_t eye_cells = 16U; // smoke anatomy: 4 cells x 4 directions
        const auto eye_begin = speech_begin - eye_cells;
        for (std::uint32_t n = eye_begin; n < eye_begin + 4U; ++n) {
            brain.stimulate(n, 22.0F); // elementary left-muscle population
        }
        brain.think(15);
        assert(brain.vision().gaze_x() < 0.50F);
        assert(near(brain.vision().gaze_y(), 0.50F));
        assert(brain.eye_motor_telemetry().moved);
        assert(brain.eye_motor_telemetry().winner == 0U);
    }

    // Retinal adaptation and gaze are physiological state, so they must survive
    // power-off with the same checkpoint instead of resetting at every session.
    {
        auto cfg = shisei::BrainConfig::smoke();
        cfg.motor_exploration_permille = 0;
        shisei::Brain brain(cfg);
        brain.initialize();
        brain.set_gaze(0.23F, 0.71F);
        const auto image = scene();
        const auto result = brain.present_visual_frame(image, 40, false);
        assert(!result.active_afferents.empty());
        assert(!brain.vision().adaptation().empty());

        const auto gaze_x = brain.vision().gaze_x();
        const auto gaze_y = brain.vision().gaze_y();
        const auto adaptation = brain.vision().adaptation();
        const auto previous = brain.vision().previous_luminance();

        const auto path = std::filesystem::temp_directory_path() / "shisei_vision_state.chk";
        std::filesystem::remove(path);
        brain.save_checkpoint(path);

        std::ifstream in(path, std::ios::binary);
        std::array<char, 8> magic{};
        in.read(magic.data(), static_cast<std::streamsize>(magic.size()));
        const std::array<char, 8> expected{'S','H','I','S','E','I','1','1'};
        assert(magic == expected);

        shisei::Brain restored(shisei::BrainConfig::smoke());
        restored.load_checkpoint(path);
        assert(near(restored.vision().gaze_x(), gaze_x));
        assert(near(restored.vision().gaze_y(), gaze_y));
        assert(restored.vision().adaptation() == adaptation);
        assert(restored.vision().previous_luminance() == previous);

        const auto again = restored.present_visual_frame(image, 40, false);
        assert(!again.active_afferents.empty());
        std::filesystem::remove(path);
    }
}

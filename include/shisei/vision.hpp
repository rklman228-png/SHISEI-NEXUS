#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace shisei {

struct Rgb8 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};
static_assert(sizeof(Rgb8) == 3, "Rgb8 must remain tightly packed for PPM telemetry");

struct RgbFrame {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<Rgb8> pixels;

    [[nodiscard]] bool valid() const noexcept {
        return width > 0 && height > 0 &&
               pixels.size() == static_cast<std::size_t>(width) * height;
    }

    [[nodiscard]] const Rgb8& at(std::uint32_t x, std::uint32_t y) const noexcept {
        return pixels[static_cast<std::size_t>(y) * width + x];
    }
};

enum class RetinalChannel : std::uint8_t {
    LuminanceOn = 0,
    LuminanceOff = 1,
    RedGreen = 2,
    GreenRed = 3,
    BlueYellow = 4,
    YellowBlue = 5,
    MotionOn = 6,
    MotionOff = 7,
};

struct RetinalSpike {
    std::uint32_t sensory_neuron = 0;
    std::uint16_t offset_ms = 0;
    float response = 0.0F;
    std::uint8_t eye = 0;
    RetinalChannel channel = RetinalChannel::LuminanceOn;
    std::uint16_t x = 0;
    std::uint16_t y = 0;
};

struct VisionDebugFrame {
    std::uint32_t receptor_width = 0;
    std::uint32_t receptor_height = 0;
    std::uint32_t ganglion_width = 0;
    std::uint32_t ganglion_height = 0;

    std::array<std::vector<Rgb8>, 2> retinal_rgb;
    std::array<std::vector<float>, 2> l_cones;
    std::array<std::vector<float>, 2> m_cones;
    std::array<std::vector<float>, 2> s_cones;
    std::array<std::vector<float>, 2> rods;
    std::array<std::array<std::vector<float>, 8>, 2> ganglion;
};

struct VisionResult {
    std::vector<RetinalSpike> spikes;
    std::vector<std::uint32_t> active_afferents;
    VisionDebugFrame debug;
};

class VisionSystem {
public:
    static constexpr std::uint32_t kHighResAfferentBase = 0x60000000U;
    static constexpr std::uint16_t kHighResGanglionSide = 48U;
    static constexpr std::uint32_t kRetinalPathways = 8U;
    static constexpr std::uint32_t kEyes = 2U;
    static constexpr std::uint32_t kHighResAfferentCount =
        static_cast<std::uint32_t>(kHighResGanglionSide) * kHighResGanglionSide *
        kRetinalPathways * kEyes;

    [[nodiscard]] static constexpr bool is_high_res_afferent(std::uint32_t id) noexcept {
        return id >= kHighResAfferentBase &&
               id < kHighResAfferentBase + kHighResAfferentCount;
    }
    VisionSystem() = default;
    VisionSystem(std::uint32_t sensory_begin, std::uint32_t sensory_capacity) {
        configure(sensory_begin, sensory_capacity);
    }

    void configure(std::uint32_t sensory_begin, std::uint32_t sensory_capacity);

    [[nodiscard]] bool enabled() const noexcept { return ganglion_side_ >= 2; }
    [[nodiscard]] std::uint32_t sensory_begin() const noexcept { return sensory_begin_; }
    [[nodiscard]] std::uint32_t sensory_end() const noexcept { return sensory_begin_ + sensory_count_; }
    [[nodiscard]] std::uint32_t sensory_count() const noexcept { return sensory_count_; }
    [[nodiscard]] std::uint16_t ganglion_side() const noexcept { return ganglion_side_; }
    [[nodiscard]] std::uint16_t receptor_side() const noexcept { return receptor_side_; }

    void set_gaze(float x, float y) noexcept {
        gaze_x_ = std::clamp(x, 0.0F, 1.0F);
        gaze_y_ = std::clamp(y, 0.0F, 1.0F);
    }
    [[nodiscard]] float gaze_x() const noexcept { return gaze_x_; }
    [[nodiscard]] float gaze_y() const noexcept { return gaze_y_; }

    // Monocular camera/world input. Both biological eyes receive the same
    // external image plane; no fake parallax is injected.
    VisionResult process(const RgbFrame& frame, std::uint32_t frame_ms, bool collect_debug = false);

    // True stereo path for a later two-camera / 3-D world. The two views remain
    // separate through retina and optic nerve, as in biology; cortical fusion
    // is learned downstream instead of being hard-coded into retinal spikes.
    VisionResult process_stereo(const RgbFrame& left,
                                const RgbFrame& right,
                                std::uint32_t frame_ms,
                                bool collect_debug = false);

    [[nodiscard]] const std::vector<float>& adaptation() const noexcept { return adaptation_; }
    [[nodiscard]] const std::vector<float>& previous_luminance() const noexcept { return previous_luminance_; }
    [[nodiscard]] float global_adaptation() const noexcept { return global_adaptation_; }
    [[nodiscard]] float pupil_gain() const noexcept { return pupil_gain_; }

    void restore_state(float gaze_x,
                       float gaze_y,
                       std::vector<float> adaptation,
                       std::vector<float> previous_luminance,
                       float global_adaptation = -1.0F,
                       float pupil_gain = -1.0F);

    // Developer reconstruction only. It back-projects the two sampled retinas
    // into one gaze-centred visual field. Shisei never receives this RGB image;
    // her brain receives only retinal spikes.
    static RgbFrame reconstruct_binocular_percept(const VisionDebugFrame& debug,
                                                   float gaze_x,
                                                   float gaze_y,
                                                   std::uint32_t width,
                                                   std::uint32_t height);

    static RgbFrame load_ppm(const std::filesystem::path& path);
    static void save_ppm(const std::filesystem::path& path, const RgbFrame& frame);

private:
    [[nodiscard]] std::uint32_t afferent_index(std::uint8_t eye,
                                                RetinalChannel channel,
                                                std::uint16_t x,
                                                std::uint16_t y) const noexcept;
    [[nodiscard]] std::size_t receptor_index(std::uint8_t eye,
                                             std::uint16_t x,
                                             std::uint16_t y) const noexcept;

    std::uint32_t sensory_begin_ = 0;
    std::uint32_t sensory_count_ = 0;
    std::uint16_t ganglion_side_ = 0;
    std::uint16_t receptor_side_ = 0;
    float gaze_x_ = 0.5F;
    float gaze_y_ = 0.5F;
    float global_adaptation_ = 0.18F;
    float pupil_gain_ = 1.0F;
    std::vector<float> adaptation_;
    std::vector<float> previous_luminance_;
};

} // namespace shisei

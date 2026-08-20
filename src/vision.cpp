#include "shisei/vision.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

namespace shisei {
namespace {

constexpr std::uint32_t kEyes = 2;
constexpr std::uint32_t kChannels = 6;

float clamp01(float v) noexcept {
    return std::clamp(v, 0.0F, 1.0F);
}

float srgb_to_linear(std::uint8_t v) noexcept {
    const float x = static_cast<float>(v) / 255.0F;
    return x <= 0.04045F ? x / 12.92F
                         : std::pow((x + 0.055F) / 1.055F, 2.4F);
}

std::uint8_t linear_to_srgb(float v) noexcept {
    v = clamp01(v);
    const float x = v <= 0.0031308F ? 12.92F * v
                                    : 1.055F * std::pow(v, 1.0F / 2.4F) - 0.055F;
    return static_cast<std::uint8_t>(std::clamp<int>(
        static_cast<int>(std::lround(x * 255.0F)), 0, 255));
}

struct LinearRgb {
    float r = 0.0F;
    float g = 0.0F;
    float b = 0.0F;
};

LinearRgb bilinear(const RgbFrame& frame, float fx, float fy) {
    fx = std::clamp(fx, 0.0F, static_cast<float>(frame.width - 1U));
    fy = std::clamp(fy, 0.0F, static_cast<float>(frame.height - 1U));
    const auto x0 = static_cast<std::uint32_t>(fx);
    const auto y0 = static_cast<std::uint32_t>(fy);
    const auto x1 = std::min(frame.width - 1U, x0 + 1U);
    const auto y1 = std::min(frame.height - 1U, y0 + 1U);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);

    const auto sample = [&](std::uint32_t x, std::uint32_t y) {
        const auto& p = frame.at(x, y);
        return LinearRgb{srgb_to_linear(p.r), srgb_to_linear(p.g), srgb_to_linear(p.b)};
    };
    const auto a = sample(x0, y0);
    const auto b = sample(x1, y0);
    const auto c = sample(x0, y1);
    const auto d = sample(x1, y1);

    const auto mix = [&](float av, float bv, float cv, float dv) {
        const float top = av + (bv - av) * tx;
        const float bottom = cv + (dv - cv) * tx;
        return top + (bottom - top) * ty;
    };
    return {mix(a.r, b.r, c.r, d.r),
            mix(a.g, b.g, c.g, d.g),
            mix(a.b, b.b, c.b, d.b)};
}

LinearRgb optical_sample(const RgbFrame& frame, float fx, float fy) {
    // Small lens/ocular blur. It intentionally removes pixel-perfect access to
    // the source image before phototransduction.
    const auto c = bilinear(frame, fx, fy);
    const auto l = bilinear(frame, fx - 0.65F, fy);
    const auto r = bilinear(frame, fx + 0.65F, fy);
    const auto u = bilinear(frame, fx, fy - 0.65F);
    const auto d = bilinear(frame, fx, fy + 0.65F);
    return {
        0.50F * c.r + 0.125F * (l.r + r.r + u.r + d.r),
        0.50F * c.g + 0.125F * (l.g + r.g + u.g + d.g),
        0.50F * c.b + 0.125F * (l.b + r.b + u.b + d.b),
    };
}

std::string next_ppm_token(std::istream& in) {
    std::string token;
    char ch = 0;
    while (in.get(ch)) {
        if (ch == '#') {
            in.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }
        if (!std::isspace(static_cast<unsigned char>(ch))) {
            token.push_back(ch);
            break;
        }
    }
    while (in.get(ch)) {
        if (std::isspace(static_cast<unsigned char>(ch))) break;
        token.push_back(ch);
    }
    return token;
}

float response_curve(float x) noexcept {
    if (x <= 0.0F) return 0.0F;
    return clamp01(std::tanh(2.6F * x));
}

} // namespace

void VisionSystem::configure(std::uint32_t sensory_begin, std::uint32_t sensory_capacity) {
    ganglion_side_ = 0;
    receptor_side_ = 0;
    sensory_count_ = 0;
    sensory_begin_ = sensory_begin;

    for (std::uint16_t side = 12; side >= 2; --side) {
        const auto need = static_cast<std::uint32_t>(side) * side * kChannels * kEyes;
        if (need <= sensory_capacity) {
            ganglion_side_ = side;
            sensory_count_ = need;
            sensory_begin_ = sensory_begin + (sensory_capacity - need);
            receptor_side_ = static_cast<std::uint16_t>(side * 4U);
            break;
        }
        if (side == 2) break;
    }

    const auto receptor_count = static_cast<std::size_t>(kEyes) * receptor_side_ * receptor_side_;
    adaptation_.assign(receptor_count, 0.18F);
    previous_luminance_.assign(receptor_count, 0.0F);
}

std::uint32_t VisionSystem::afferent_index(std::uint8_t eye,
                                            RetinalChannel channel,
                                            std::uint16_t x,
                                            std::uint16_t y) const noexcept {
    const auto plane = static_cast<std::uint32_t>(ganglion_side_) * ganglion_side_;
    const auto eye_stride = plane * kChannels;
    return sensory_begin_ + static_cast<std::uint32_t>(eye) * eye_stride +
           static_cast<std::uint32_t>(channel) * plane +
           static_cast<std::uint32_t>(y) * ganglion_side_ + x;
}

std::size_t VisionSystem::receptor_index(std::uint8_t eye,
                                         std::uint16_t x,
                                         std::uint16_t y) const noexcept {
    const auto plane = static_cast<std::size_t>(receptor_side_) * receptor_side_;
    return static_cast<std::size_t>(eye) * plane +
           static_cast<std::size_t>(y) * receptor_side_ + x;
}

VisionResult VisionSystem::process(const RgbFrame& frame,
                                   std::uint32_t frame_ms,
                                   bool collect_debug) {
    if (!frame.valid()) throw std::invalid_argument("invalid RGB frame");
    if (!enabled()) return {};
    frame_ms = std::max<std::uint32_t>(1U, frame_ms);

    const auto rside = receptor_side_;
    const auto gside = ganglion_side_;
    const auto receptor_plane = static_cast<std::size_t>(rside) * rside;

    std::array<std::vector<float>, 2> l_plane, m_plane, s_plane, rod_plane, lum_plane, old_lum;
    VisionResult result;
    if (collect_debug) {
        result.debug.receptor_width = rside;
        result.debug.receptor_height = rside;
        result.debug.ganglion_width = gside;
        result.debug.ganglion_height = gside;
    }

    for (std::uint8_t eye = 0; eye < 2; ++eye) {
        l_plane[eye].assign(receptor_plane, 0.0F);
        m_plane[eye].assign(receptor_plane, 0.0F);
        s_plane[eye].assign(receptor_plane, 0.0F);
        rod_plane[eye].assign(receptor_plane, 0.0F);
        lum_plane[eye].assign(receptor_plane, 0.0F);
        old_lum[eye].assign(receptor_plane, 0.0F);
        if (collect_debug) result.debug.retinal_rgb[eye].assign(receptor_plane, {});

        const float eye_shift = eye == 0 ? -0.012F : 0.012F;
        for (std::uint16_t y = 0; y < rside; ++y) {
            for (std::uint16_t x = 0; x < rside; ++x) {
                const float u = (static_cast<float>(x) + 0.5F) / rside * 2.0F - 1.0F;
                const float v = (static_cast<float>(y) + 0.5F) / rside * 2.0F - 1.0F;
                const float radius = std::sqrt(u * u + v * v);
                const float warped_radius = radius > 1.0e-5F
                    ? std::pow(std::min(radius, 1.41421356F) / 1.41421356F, 1.70F) * 1.41421356F
                    : 0.0F;
                const float scale = radius > 1.0e-5F ? warped_radius / radius : 0.0F;
                const float wu = u * scale;
                const float wv = v * scale;

                const float nx = std::clamp(gaze_x_ + eye_shift + 0.50F * wu, 0.0F, 1.0F);
                const float ny = std::clamp(gaze_y_ + 0.50F * wv, 0.0F, 1.0F);
                const float fx = nx * static_cast<float>(frame.width - 1U);
                const float fy = ny * static_cast<float>(frame.height - 1U);
                const auto rgb = optical_sample(frame, fx, fy);

                // Approximate conversion from linear display primaries into
                // broad L/M/S cone excitations. The source is RGB rather than
                // a spectral radiance field, so this is intentionally a reduced
                // phenomenological phototransduction model, not a colorimeter.
                const float raw_l = clamp01(0.381F * rgb.r + 0.578F * rgb.g + 0.041F * rgb.b);
                const float raw_m = clamp01(0.197F * rgb.r + 0.724F * rgb.g + 0.079F * rgb.b);
                const float raw_s = clamp01(0.024F * rgb.r + 0.129F * rgb.g + 0.847F * rgb.b);
                const float raw_lum = clamp01(0.50F * (raw_l + raw_m));
                const float raw_rod = clamp01(0.18F * rgb.r + 0.67F * rgb.g + 0.15F * rgb.b);

                const auto ri = receptor_index(eye, x, y);
                old_lum[eye][static_cast<std::size_t>(y) * rside + x] = previous_luminance_[ri];
                auto& adapt = adaptation_[ri];
                adapt = 0.985F * adapt + 0.015F * raw_lum;
                const float cone_gain = 1.0F / std::sqrt(0.055F + adapt);
                const float rod_gain = std::clamp(1.20F - 0.85F * adapt, 0.18F, 1.35F);

                const auto p = static_cast<std::size_t>(y) * rside + x;
                l_plane[eye][p] = clamp01(raw_l * cone_gain * 0.62F);
                m_plane[eye][p] = clamp01(raw_m * cone_gain * 0.62F);
                s_plane[eye][p] = clamp01(raw_s * cone_gain * 0.62F);
                rod_plane[eye][p] = clamp01(raw_rod * rod_gain);
                lum_plane[eye][p] = clamp01(0.43F * (l_plane[eye][p] + m_plane[eye][p]) +
                                                  0.14F * rod_plane[eye][p]);
                previous_luminance_[ri] = lum_plane[eye][p];

                if (collect_debug) {
                    result.debug.retinal_rgb[eye][p] = {
                        linear_to_srgb(rgb.r), linear_to_srgb(rgb.g), linear_to_srgb(rgb.b)};
                }
            }
        }

        if (collect_debug) {
            result.debug.l_cones[eye] = l_plane[eye];
            result.debug.m_cones[eye] = m_plane[eye];
            result.debug.s_cones[eye] = s_plane[eye];
            result.debug.rods[eye] = rod_plane[eye];
            for (auto& plane : result.debug.ganglion[eye]) {
                plane.assign(static_cast<std::size_t>(gside) * gside, 0.0F);
            }
        }
    }

    const auto mean_at = [&](const std::vector<float>& plane,
                             int cx, int cy, int radius) {
        float sum = 0.0F;
        std::uint32_t count = 0;
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                const int xx = std::clamp(cx + dx, 0, static_cast<int>(rside) - 1);
                const int yy = std::clamp(cy + dy, 0, static_cast<int>(rside) - 1);
                sum += plane[static_cast<std::size_t>(yy) * rside + static_cast<std::size_t>(xx)];
                ++count;
            }
        }
        return count ? sum / static_cast<float>(count) : 0.0F;
    };

    result.spikes.reserve(static_cast<std::size_t>(sensory_count_));
    for (std::uint8_t eye = 0; eye < 2; ++eye) {
        std::vector<float> rg(receptor_plane), by(receptor_plane);
        for (std::size_t i = 0; i < receptor_plane; ++i) {
            rg[i] = l_plane[eye][i] - m_plane[eye][i];
            by[i] = s_plane[eye][i] - 0.5F * (l_plane[eye][i] + m_plane[eye][i]);
        }

        for (std::uint16_t gy = 0; gy < gside; ++gy) {
            for (std::uint16_t gx = 0; gx < gside; ++gx) {
                const int cx = std::clamp<int>(
                    static_cast<int>((static_cast<float>(gx) + 0.5F) * rside / gside),
                    0, static_cast<int>(rside) - 1);
                const int cy = std::clamp<int>(
                    static_cast<int>((static_cast<float>(gy) + 0.5F) * rside / gside),
                    0, static_cast<int>(rside) - 1);

                const float center_lum = mean_at(lum_plane[eye], cx, cy, 1);
                const float surround_lum = mean_at(lum_plane[eye], cx, cy, 4);
                const float previous = mean_at(old_lum[eye], cx, cy, 1);
                const float temporal = center_lum - previous;
                const float lum_drive = 2.15F * (center_lum - surround_lum) + 0.55F * temporal;

                const float center_rg = mean_at(rg, cx, cy, 1);
                const float surround_rg = mean_at(rg, cx, cy, 4);
                const float rg_drive = 2.25F * (center_rg - 0.35F * surround_rg);

                const float center_by = mean_at(by, cx, cy, 1);
                const float surround_by = mean_at(by, cx, cy, 4);
                const float by_drive = 2.10F * (center_by - 0.30F * surround_by);

                const std::array<float, 6> responses{
                    response_curve(lum_drive), response_curve(-lum_drive),
                    response_curve(rg_drive), response_curve(-rg_drive),
                    response_curve(by_drive), response_curve(-by_drive)};

                for (std::uint8_t ch = 0; ch < 6; ++ch) {
                    const float response = responses[ch];
                    if (collect_debug) {
                        result.debug.ganglion[eye][ch][static_cast<std::size_t>(gy) * gside + gx] = response;
                    }
                    if (response < 0.08F) continue;

                    const auto channel = static_cast<RetinalChannel>(ch);
                    const auto neuron = afferent_index(eye, channel, gx, gy);
                    const std::uint32_t count = 1U + std::min<std::uint32_t>(2U,
                        static_cast<std::uint32_t>(response * 2.4F));
                    const auto base_latency = static_cast<std::uint32_t>(
                        (1.0F - response) * static_cast<float>(std::max<std::uint32_t>(1U, frame_ms - 1U)) * 0.65F);
                    for (std::uint32_t s = 0; s < count; ++s) {
                        const auto offset = static_cast<std::uint16_t>(std::min<std::uint32_t>(
                            frame_ms - 1U, base_latency + s * 4U));
                        result.spikes.push_back({neuron, offset, response, eye, channel, gx, gy});
                    }
                    result.active_afferents.push_back(neuron);
                }
            }
        }
    }

    std::sort(result.spikes.begin(), result.spikes.end(), [](const auto& a, const auto& b) {
        if (a.offset_ms != b.offset_ms) return a.offset_ms < b.offset_ms;
        return a.sensory_neuron < b.sensory_neuron;
    });
    std::sort(result.active_afferents.begin(), result.active_afferents.end());
    result.active_afferents.erase(
        std::unique(result.active_afferents.begin(), result.active_afferents.end()),
        result.active_afferents.end());
    return result;
}

void VisionSystem::restore_state(float gaze_x,
                                 float gaze_y,
                                 std::vector<float> adaptation,
                                 std::vector<float> previous_luminance) {
    set_gaze(gaze_x, gaze_y);
    const auto expected = static_cast<std::size_t>(2U) * receptor_side_ * receptor_side_;
    if (adaptation.size() != expected || previous_luminance.size() != expected) {
        throw std::runtime_error("vision state size invalid");
    }
    adaptation_ = std::move(adaptation);
    previous_luminance_ = std::move(previous_luminance);
}

RgbFrame VisionSystem::load_ppm(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open PPM image");
    const auto magic = next_ppm_token(in);
    if (magic != "P6" && magic != "P3") throw std::runtime_error("only P6/P3 PPM is supported");
    const auto width = static_cast<std::uint32_t>(std::stoul(next_ppm_token(in)));
    const auto height = static_cast<std::uint32_t>(std::stoul(next_ppm_token(in)));
    const auto maxv = std::stoul(next_ppm_token(in));
    if (width == 0 || height == 0 || maxv != 255 ||
        static_cast<std::uint64_t>(width) * height > 16ULL * 1024ULL * 1024ULL) {
        throw std::runtime_error("invalid PPM dimensions or range");
    }

    RgbFrame frame;
    frame.width = width;
    frame.height = height;
    frame.pixels.resize(static_cast<std::size_t>(width) * height);
    if (magic == "P6") {
        in.read(reinterpret_cast<char*>(frame.pixels.data()),
                static_cast<std::streamsize>(frame.pixels.size() * sizeof(Rgb8)));
        if (!in) throw std::runtime_error("truncated PPM image");
    } else {
        for (auto& p : frame.pixels) {
            p.r = static_cast<std::uint8_t>(std::stoul(next_ppm_token(in)));
            p.g = static_cast<std::uint8_t>(std::stoul(next_ppm_token(in)));
            p.b = static_cast<std::uint8_t>(std::stoul(next_ppm_token(in)));
        }
    }
    return frame;
}

void VisionSystem::save_ppm(const std::filesystem::path& path, const RgbFrame& frame) {
    if (!frame.valid()) throw std::invalid_argument("invalid RGB frame");
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("cannot create PPM image");
    out << "P6\n" << frame.width << ' ' << frame.height << "\n255\n";
    out.write(reinterpret_cast<const char*>(frame.pixels.data()),
              static_cast<std::streamsize>(frame.pixels.size() * sizeof(Rgb8)));
    if (!out) throw std::runtime_error("cannot write PPM image");
}

} // namespace shisei

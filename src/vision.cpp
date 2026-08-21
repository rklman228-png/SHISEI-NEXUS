#include "shisei/vision.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>

namespace shisei {
namespace {

constexpr std::uint32_t kEyes = 2;
constexpr std::uint32_t kChannels = 8;
constexpr float kRootTwo = 1.41421356237F;
constexpr float kFieldRadius = 0.62F;
constexpr float kFovealWarpPower = 2.45F;

float clamp01(float v) noexcept { return std::clamp(v, 0.0F, 1.0F); }

float smoothstep(float lo, float hi, float x) noexcept {
    if (hi <= lo) return x >= hi ? 1.0F : 0.0F;
    const float t = clamp01((x - lo) / (hi - lo));
    return t * t * (3.0F - 2.0F * t);
}

float srgb_to_linear(std::uint8_t v) noexcept {
    const float x = static_cast<float>(v) / 255.0F;
    return x <= 0.04045F ? x / 12.92F : std::pow((x + 0.055F) / 1.055F, 2.4F);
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

LinearRgb optical_sample(const RgbFrame& frame, float fx, float fy, float blur) {
    const auto c = bilinear(frame, fx, fy);
    blur = std::max(0.035F, blur);
    const auto l = bilinear(frame, fx - blur, fy);
    const auto r = bilinear(frame, fx + blur, fy);
    const auto u = bilinear(frame, fx, fy - blur);
    const auto d = bilinear(frame, fx, fy + blur);

    // Human Eye v3 keeps fixation genuinely sharp and increases the optical
    // point-spread contribution with eccentricity instead of applying the same
    // blur kernel everywhere.
    const float peripheral = clamp01((blur - 0.035F) / 2.65F);
    const float center_weight = 0.84F - 0.34F * peripheral;
    const float surround_weight = 0.25F * (1.0F - center_weight);
    return {center_weight * c.r + surround_weight * (l.r + r.r + u.r + d.r),
            center_weight * c.g + surround_weight * (l.g + r.g + u.g + d.g),
            center_weight * c.b + surround_weight * (l.b + r.b + u.b + d.b)};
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
    return x <= 0.0F ? 0.0F : clamp01(std::tanh(2.6F * x));
}

std::vector<float> resample_two_eye_plane(const std::vector<float>& source,
                                           std::uint16_t target_side) {
    if (source.empty()) return {};
    if ((source.size() & 1U) != 0U) {
        throw std::runtime_error("retinal state shape invalid");
    }
    const auto old_plane = source.size() / 2U;
    const auto old_side = static_cast<std::size_t>(
        std::llround(std::sqrt(static_cast<double>(old_plane))));
    if (old_side * old_side != old_plane || old_side < 2U) {
        throw std::runtime_error("retinal state is not a square two-eye mosaic");
    }
    if (old_side == target_side) return source;

    const auto new_plane = static_cast<std::size_t>(target_side) * target_side;
    std::vector<float> out(2U * new_plane, 0.0F);
    for (std::size_t eye = 0; eye < 2; ++eye) {
        for (std::uint16_t y = 0; y < target_side; ++y) {
            const float sy = (static_cast<float>(y) + 0.5F) * old_side / target_side - 0.5F;
            const auto y0 = static_cast<std::size_t>(std::clamp<int>(
                static_cast<int>(std::floor(sy)), 0, static_cast<int>(old_side) - 1));
            const auto y1 = std::min(old_side - 1U, y0 + 1U);
            const float ty = std::clamp(sy - std::floor(sy), 0.0F, 1.0F);
            for (std::uint16_t x = 0; x < target_side; ++x) {
                const float sx = (static_cast<float>(x) + 0.5F) * old_side / target_side - 0.5F;
                const auto x0 = static_cast<std::size_t>(std::clamp<int>(
                    static_cast<int>(std::floor(sx)), 0, static_cast<int>(old_side) - 1));
                const auto x1 = std::min(old_side - 1U, x0 + 1U);
                const float tx = std::clamp(sx - std::floor(sx), 0.0F, 1.0F);
                const auto at = [&](std::size_t xx, std::size_t yy) {
                    return source[eye * old_plane + yy * old_side + xx];
                };
                const float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * tx;
                const float bottom = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * tx;
                out[eye * new_plane + static_cast<std::size_t>(y) * target_side + x] =
                    top + (bottom - top) * ty;
            }
        }
    }
    return out;
}

LinearRgb sample_debug_rgb(const VisionDebugFrame& debug,
                           std::uint8_t eye,
                           float fx,
                           float fy) {
    const auto side = debug.receptor_width;
    fx = std::clamp(fx, 0.0F, static_cast<float>(side - 1U));
    fy = std::clamp(fy, 0.0F, static_cast<float>(side - 1U));
    const auto x0 = static_cast<std::uint32_t>(fx);
    const auto y0 = static_cast<std::uint32_t>(fy);
    const auto x1 = std::min<std::uint32_t>(side - 1U, x0 + 1U);
    const auto y1 = std::min<std::uint32_t>(side - 1U, y0 + 1U);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);
    const auto sample = [&](std::uint32_t x, std::uint32_t y) {
        const auto& p = debug.retinal_rgb[eye][static_cast<std::size_t>(y) * side + x];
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

float sample_debug_energy(const VisionDebugFrame& debug,
                          std::uint8_t eye,
                          float fx,
                          float fy) {
    const auto side = debug.receptor_width;
    const auto x = static_cast<std::uint32_t>(std::clamp<int>(
        static_cast<int>(std::lround(fx)), 0, static_cast<int>(side) - 1));
    const auto y = static_cast<std::uint32_t>(std::clamp<int>(
        static_cast<int>(std::lround(fy)), 0, static_cast<int>(side) - 1));
    const auto i = static_cast<std::size_t>(y) * side + x;
    return debug.l_cones[eye][i] + debug.m_cones[eye][i] +
           debug.s_cones[eye][i] + debug.rods[eye][i];
}

} // namespace

void VisionSystem::configure(std::uint32_t sensory_begin, std::uint32_t sensory_capacity) {
    ganglion_side_ = receptor_side_ = 0;
    sensory_count_ = 0;
    sensory_begin_ = sensory_begin;

    for (std::uint16_t side = VisionSystem::kHighResGanglionSide; side >= 2; --side) {
        const auto need = static_cast<std::uint32_t>(side) * side * kChannels * kEyes;
        if (need <= sensory_capacity) {
            ganglion_side_ = side;
            sensory_count_ = need;
            sensory_begin_ = sensory_begin + (sensory_capacity - need);
            // More photoreceptors improve fixation acuity without changing the
            // already-lived optic-nerve/cortical anatomy. Old checkpoints are
            // physiologically resampled on restore.
            receptor_side_ = sensory_capacity >= 1024U
                ? 192U
                : static_cast<std::uint16_t>(std::max<std::uint32_t>(32U, side * 8U));
            receptor_side_ = std::min<std::uint16_t>(192U, receptor_side_);
            break;
        }
        if (side == 2) break;
    }

    const auto n = static_cast<std::size_t>(kEyes) * receptor_side_ * receptor_side_;
    adaptation_.assign(n, 0.18F);
    previous_luminance_.assign(n, 0.0F);
    global_adaptation_ = 0.18F;
    pupil_gain_ = 1.0F;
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
    return process_stereo(frame, frame, frame_ms, collect_debug);
}

VisionResult VisionSystem::process_stereo(const RgbFrame& left,
                                          const RgbFrame& right,
                                          std::uint32_t frame_ms,
                                          bool collect_debug) {
    if (!left.valid() || !right.valid()) {
        throw std::invalid_argument("invalid RGB stereo frame");
    }
    if (!enabled()) return {};
    frame_ms = std::max<std::uint32_t>(1U, frame_ms);

    const std::array<const RgbFrame*, 2> views{&left, &right};
    const auto rside = receptor_side_;
    const auto gside = ganglion_side_;
    const auto rplane = static_cast<std::size_t>(rside) * rside;
    std::array<std::vector<float>, 2> l_plane, m_plane, s_plane, rod_plane, lum_plane, old_lum;
    std::array<std::vector<float>, 2> structural_lum, structural_rg, structural_by;
    VisionResult result;
    if (collect_debug) {
        result.debug.receptor_width = result.debug.receptor_height = rside;
        result.debug.ganglion_width = result.debug.ganglion_height = gside;
    }

    double frame_luminance_sum = 0.0;
    std::uint64_t frame_luminance_count = 0;
    const float scotopic = clamp01(1.0F - 2.4F * global_adaptation_);
    const float color_visibility = std::clamp(0.18F + 3.2F * global_adaptation_, 0.18F, 1.0F);

    for (std::uint8_t eye = 0; eye < 2; ++eye) {
        l_plane[eye].assign(rplane, 0.0F);
        m_plane[eye].assign(rplane, 0.0F);
        s_plane[eye].assign(rplane, 0.0F);
        rod_plane[eye].assign(rplane, 0.0F);
        lum_plane[eye].assign(rplane, 0.0F);
        old_lum[eye].assign(rplane, 0.0F);
        structural_lum[eye].assign(rplane, 0.0F);
        structural_rg[eye].assign(rplane, 0.0F);
        structural_by[eye].assign(rplane, 0.0F);
        if (collect_debug) result.debug.retinal_rgb[eye].assign(rplane, {});

        const auto& view = *views[eye];
        for (std::uint16_t y = 0; y < rside; ++y) {
            for (std::uint16_t x = 0; x < rside; ++x) {
                const float u = (static_cast<float>(x) + 0.5F) / rside * 2.0F - 1.0F;
                const float v = (static_cast<float>(y) + 0.5F) / rside * 2.0F - 1.0F;
                const float radius = std::sqrt(u * u + v * v);
                const float ecc = std::min(1.0F, radius / kRootTwo);

                // Dense foveal sampling. True stereo parallax belongs in the
                // left/right input views, not as an artificial retinal shift.
                const float warped = radius > 1.0e-6F
                    ? std::pow(std::min(radius, kRootTwo) / kRootTwo,
                               kFovealWarpPower) * kRootTwo
                    : 0.0F;
                const float scale = radius > 1.0e-6F ? warped / radius : 0.0F;
                const float wu = u * scale;
                const float wv = v * scale;
                const float nx = std::clamp(gaze_x_ + kFieldRadius * wu, 0.0F, 1.0F);
                const float ny = std::clamp(gaze_y_ + kFieldRadius * wv, 0.0F, 1.0F);
                const float fx = nx * static_cast<float>(view.width - 1U);
                const float fy = ny * static_cast<float>(view.height - 1U);
                const float blur = 0.075F + 2.60F * std::pow(ecc, 2.20F);
                auto rgb = optical_sample(view, fx, fy, blur);

                // Complementary optic-disc blind spots remain monocular. Their
                // different positions allow later binocular cortex to fill them.
                const float blind_u = eye == 0 ? -0.39F : 0.39F;
                const float blind_d2 = (u - blind_u) * (u - blind_u) +
                                       (v + 0.025F) * (v + 0.025F);
                const bool blind = blind_d2 < 0.0060F;
                if (blind) rgb = {0.0F, 0.0F, 0.0F};

                const auto p = static_cast<std::size_t>(y) * rside + x;
                const float optical_l = clamp01(0.381F * rgb.r + 0.578F * rgb.g + 0.041F * rgb.b);
                const float optical_m = clamp01(0.197F * rgb.r + 0.724F * rgb.g + 0.079F * rgb.b);
                const float optical_s = clamp01(0.024F * rgb.r + 0.129F * rgb.g + 0.847F * rgb.b);
                structural_lum[eye][p] = 0.50F * (optical_l + optical_m);
                structural_rg[eye][p] = optical_l - optical_m;
                structural_by[eye][p] = optical_s - 0.50F * (optical_l + optical_m);

                rgb.r = clamp01(rgb.r * pupil_gain_);
                rgb.g = clamp01(rgb.g * pupil_gain_);
                rgb.b = clamp01(rgb.b * pupil_gain_);
                const float raw_l = clamp01(0.381F * rgb.r + 0.578F * rgb.g + 0.041F * rgb.b);
                const float raw_m = clamp01(0.197F * rgb.r + 0.724F * rgb.g + 0.079F * rgb.b);
                const float raw_s = clamp01(0.024F * rgb.r + 0.129F * rgb.g + 0.847F * rgb.b);
                const float raw_lum = clamp01(0.50F * (raw_l + raw_m));
                const float raw_rod = clamp01(0.18F * rgb.r + 0.67F * rgb.g + 0.15F * rgb.b);
                frame_luminance_sum += raw_lum;
                ++frame_luminance_count;

                const auto ri = receptor_index(eye, x, y);
                old_lum[eye][p] = previous_luminance_[ri];
                auto& adapt = adaptation_[ri];
                adapt = 0.988F * adapt + 0.012F * raw_lum;
                const float local_cone_gain = 1.0F / std::sqrt(0.050F + adapt);
                const float foveal = std::exp(-ecc * ecc / 0.032F);
                const float cone_density = std::clamp(0.62F + 0.56F * foveal, 0.0F, 1.18F);
                const float rod_density = smoothstep(0.040F, 0.20F, ecc) * (1.0F - 0.18F * ecc);
                const float s_density = 0.66F + 0.34F * smoothstep(0.04F, 0.30F, ecc);
                const float rod_gain = std::clamp(1.35F - 0.92F * adapt, 0.20F, 1.45F);

                l_plane[eye][p] = blind ? 0.0F : clamp01(raw_l * local_cone_gain * 0.58F * cone_density);
                m_plane[eye][p] = blind ? 0.0F : clamp01(raw_m * local_cone_gain * 0.58F * cone_density);
                s_plane[eye][p] = blind ? 0.0F : clamp01(raw_s * local_cone_gain * 0.58F * cone_density * s_density);
                rod_plane[eye][p] = blind ? 0.0F : clamp01(raw_rod * rod_gain * rod_density);
                const float photopic = 0.50F * (l_plane[eye][p] + m_plane[eye][p]);
                lum_plane[eye][p] = clamp01((1.0F - 0.35F * scotopic) * photopic +
                                                   0.52F * scotopic * rod_plane[eye][p]);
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

    if (frame_luminance_count) {
        const float mean = static_cast<float>(
            frame_luminance_sum / static_cast<double>(frame_luminance_count));
        global_adaptation_ = 0.965F * global_adaptation_ + 0.035F * mean;
        pupil_gain_ = std::clamp(
            0.52F + 0.52F / std::sqrt(0.085F + global_adaptation_), 0.72F, 2.15F);
    }

    const auto mean_at = [&](const std::vector<float>& plane,
                             int cx,
                             int cy,
                             int radius) {
        float sum = 0.0F;
        std::uint32_t count = 0;
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                const int xx = std::clamp(cx + dx, 0, static_cast<int>(rside) - 1);
                const int yy = std::clamp(cy + dy, 0, static_cast<int>(rside) - 1);
                sum += plane[static_cast<std::size_t>(yy) * rside +
                             static_cast<std::size_t>(xx)];
                ++count;
            }
        }
        return count ? sum / static_cast<float>(count) : 0.0F;
    };

    result.spikes.reserve(static_cast<std::size_t>(sensory_count_));
    for (std::uint8_t eye = 0; eye < 2; ++eye) {
        std::vector<float> rg(rplane), by(rplane);
        for (std::size_t i = 0; i < rplane; ++i) {
            rg[i] = (l_plane[eye][i] - m_plane[eye][i]) * color_visibility;
            by[i] = (s_plane[eye][i] - 0.5F * (l_plane[eye][i] + m_plane[eye][i])) *
                    color_visibility;
        }

        for (std::uint16_t gy = 0; gy < gside; ++gy) {
            for (std::uint16_t gx = 0; gx < gside; ++gx) {
                const float gu = (static_cast<float>(gx) + 0.5F) / gside * 2.0F - 1.0F;
                const float gv = (static_cast<float>(gy) + 0.5F) / gside * 2.0F - 1.0F;
                const float gecc = std::min(1.0F, std::sqrt(gu * gu + gv * gv) / kRootTwo);
                const int cx = std::clamp<int>(
                    static_cast<int>((static_cast<float>(gx) + 0.5F) * rside / gside),
                    0, static_cast<int>(rside) - 1);
                const int cy = std::clamp<int>(
                    static_cast<int>((static_cast<float>(gy) + 0.5F) * rside / gside),
                    0, static_cast<int>(rside) - 1);
                const int center_r = 1 + static_cast<int>(2.1F * gecc);
                const int surround_r = 5 + static_cast<int>(6.0F * gecc);
                const float center_lum = mean_at(lum_plane[eye], cx, cy, center_r);
                const float surround_lum = mean_at(lum_plane[eye], cx, cy, surround_r);
                const float structural_center_lum = mean_at(structural_lum[eye], cx, cy, center_r);
                const float structural_surround_lum = mean_at(structural_lum[eye], cx, cy, surround_r);
                const float prev_center = mean_at(old_lum[eye], cx, cy, center_r);
                const float prev_surround = mean_at(old_lum[eye], cx, cy, surround_r);
                const float temporal = (center_lum - prev_center) -
                                       0.30F * (surround_lum - prev_surround);
                // Sustained luminance structure must not inherit either the
                // previous world location or its receptor-local gain history.
                // A Weber-like center/surround ratio suppresses common gain
                // changes while retaining local edge polarity and strength.
                const float lum_den = 0.055F +
                    0.5F * (structural_center_lum + structural_surround_lum);
                const float lum_drive = 1.18F *
                    ((structural_center_lum - structural_surround_lum) / lum_den);
                const float center_rg = mean_at(structural_rg[eye], cx, cy, center_r);
                const float surround_rg = mean_at(structural_rg[eye], cx, cy, surround_r);
                const float center_by = mean_at(structural_by[eye], cx, cy, center_r);
                const float surround_by = mean_at(structural_by[eye], cx, cy, surround_r);
                // Chromatic opponent cells also use divisive local gain
                // control. The denominator is achromatic, so actual RG/BY
                // polarity remains available while receptor gain history is
                // suppressed across saccades.
                const float rg_den = 0.075F + structural_center_lum +
                                     0.35F * structural_surround_lum;
                const float by_den = 0.075F + structural_center_lum +
                                     0.30F * structural_surround_lum;
                const float rg_drive = 1.18F *
                    ((center_rg - 0.35F * surround_rg) / rg_den);
                const float by_drive = 1.12F *
                    ((center_by - 0.30F * surround_by) / by_den);
                const float motion_drive = 3.15F * temporal;
                const std::array<float, 8> responses{
                    response_curve(lum_drive), response_curve(-lum_drive),
                    response_curve(rg_drive), response_curve(-rg_drive),
                    response_curve(by_drive), response_curve(-by_drive),
                    response_curve(motion_drive), response_curve(-motion_drive)};

                for (std::uint8_t ch = 0; ch < 8; ++ch) {
                    const float response = responses[ch];
                    if (collect_debug) {
                        result.debug.ganglion[eye][ch][static_cast<std::size_t>(gy) * gside + gx] = response;
                    }
                    if (response < 0.075F) continue;
                    const auto channel = static_cast<RetinalChannel>(ch);
                    const auto neuron = afferent_index(eye, channel, gx, gy);
                    const std::uint32_t count = 1U + std::min<std::uint32_t>(
                        2U, static_cast<std::uint32_t>(response * 2.5F));
                    const auto latency = static_cast<std::uint32_t>(
                        (1.0F - response) *
                        static_cast<float>(std::max<std::uint32_t>(1U, frame_ms - 1U)) *
                        0.62F);
                    for (std::uint32_t s = 0; s < count; ++s) {
                        const auto offset = static_cast<std::uint16_t>(
                            std::min<std::uint32_t>(frame_ms - 1U, latency + s * 4U));
                        result.spikes.push_back({neuron, offset, response, eye, channel, gx, gy});
                    }
                    result.active_afferents.push_back(neuron);
                }
            }
        }
    }

    std::sort(result.spikes.begin(), result.spikes.end(), [](const auto& a, const auto& b) {
        return a.offset_ms != b.offset_ms ? a.offset_ms < b.offset_ms
                                          : a.sensory_neuron < b.sensory_neuron;
    });
    std::sort(result.active_afferents.begin(), result.active_afferents.end());
    result.active_afferents.erase(
        std::unique(result.active_afferents.begin(), result.active_afferents.end()),
        result.active_afferents.end());
    return result;
}

RgbFrame VisionSystem::reconstruct_binocular_percept(const VisionDebugFrame& debug,
                                                      float gaze_x,
                                                      float gaze_y,
                                                      std::uint32_t width,
                                                      std::uint32_t height) {
    if (debug.receptor_width < 2U || debug.receptor_height != debug.receptor_width ||
        width == 0U || height == 0U) {
        throw std::invalid_argument("invalid binocular debug frame");
    }
    const auto side = debug.receptor_width;
    const auto plane = static_cast<std::size_t>(side) * side;
    for (std::uint8_t eye = 0; eye < 2; ++eye) {
        if (debug.retinal_rgb[eye].size() != plane ||
            debug.l_cones[eye].size() != plane ||
            debug.m_cones[eye].size() != plane ||
            debug.s_cones[eye].size() != plane ||
            debug.rods[eye].size() != plane) {
            throw std::invalid_argument("incomplete binocular debug frame");
        }
    }

    RgbFrame out;
    out.width = width;
    out.height = height;
    out.pixels.resize(static_cast<std::size_t>(width) * height);
    gaze_x = clamp01(gaze_x);
    gaze_y = clamp01(gaze_y);

    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const float nx = (static_cast<float>(x) + 0.5F) / width;
            const float ny = (static_cast<float>(y) + 0.5F) / height;
            const float wx = (nx - gaze_x) / kFieldRadius;
            const float wy = (ny - gaze_y) / kFieldRadius;
            const float warped_radius = std::sqrt(wx * wx + wy * wy);

            float u = 0.0F;
            float v = 0.0F;
            if (warped_radius > 1.0e-7F) {
                const float bounded = std::min(warped_radius, kRootTwo);
                const float receptor_radius = kRootTwo *
                    std::pow(bounded / kRootTwo, 1.0F / kFovealWarpPower);
                const float inverse_scale = receptor_radius / warped_radius;
                u = wx * inverse_scale;
                v = wy * inverse_scale;
            }
            u = std::clamp(u, -1.0F, 1.0F);
            v = std::clamp(v, -1.0F, 1.0F);
            const float rx = (u + 1.0F) * 0.5F * static_cast<float>(side) - 0.5F;
            const float ry = (v + 1.0F) * 0.5F * static_cast<float>(side) - 0.5F;

            const auto left_rgb = sample_debug_rgb(debug, 0, rx, ry);
            const auto right_rgb = sample_debug_rgb(debug, 1, rx, ry);
            const float left_energy = sample_debug_energy(debug, 0, rx, ry);
            const float right_energy = sample_debug_energy(debug, 1, rx, ry);

            float wl = 1.0F;
            float wr = 1.0F;
            if (left_energy < 1.0e-5F && right_energy > 0.01F) wl = 0.0F;
            if (right_energy < 1.0e-5F && left_energy > 0.01F) wr = 0.0F;
            const float total = std::max(1.0e-6F, wl + wr);
            const LinearRgb fused{
                (wl * left_rgb.r + wr * right_rgb.r) / total,
                (wl * left_rgb.g + wr * right_rgb.g) / total,
                (wl * left_rgb.b + wr * right_rgb.b) / total};
            out.pixels[static_cast<std::size_t>(y) * width + x] = {
                linear_to_srgb(fused.r), linear_to_srgb(fused.g), linear_to_srgb(fused.b)};
        }
    }
    return out;
}

void VisionSystem::restore_state(float gaze_x,
                                 float gaze_y,
                                 std::vector<float> adaptation,
                                 std::vector<float> previous_luminance,
                                 float global_adaptation,
                                 float pupil_gain) {
    set_gaze(gaze_x, gaze_y);
    const auto expected = static_cast<std::size_t>(2U) * receptor_side_ * receptor_side_;
    adaptation = resample_two_eye_plane(adaptation, receptor_side_);
    previous_luminance = resample_two_eye_plane(previous_luminance, receptor_side_);
    if (adaptation.size() != expected || previous_luminance.size() != expected) {
        throw std::runtime_error("vision state size invalid");
    }
    adaptation_ = std::move(adaptation);
    previous_luminance_ = std::move(previous_luminance);
    if (global_adaptation >= 0.0F && std::isfinite(global_adaptation)) {
        global_adaptation_ = clamp01(global_adaptation);
    } else if (!adaptation_.empty()) {
        global_adaptation_ = clamp01(
            std::accumulate(adaptation_.begin(), adaptation_.end(), 0.0F) /
            static_cast<float>(adaptation_.size()));
    }
    if (pupil_gain > 0.0F && std::isfinite(pupil_gain)) {
        pupil_gain_ = std::clamp(pupil_gain, 0.5F, 2.5F);
    } else {
        pupil_gain_ = std::clamp(
            0.52F + 0.52F / std::sqrt(0.085F + global_adaptation_), 0.72F, 2.15F);
    }
}

RgbFrame VisionSystem::load_ppm(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open PPM image");
    const auto magic = next_ppm_token(in);
    if (magic != "P6" && magic != "P3") {
        throw std::runtime_error("only P6/P3 PPM is supported");
    }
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

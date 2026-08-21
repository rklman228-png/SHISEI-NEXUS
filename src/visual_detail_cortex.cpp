#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace shisei {
namespace {

constexpr std::uint32_t kDetailSide = VisionSystem::kHighResGanglionSide;
constexpr std::uint32_t kDetailPlane = kDetailSide * kDetailSide;
constexpr std::uint32_t kDetailChannels = VisionSystem::kRetinalPathways;
constexpr std::uint32_t kDetailEyes = VisionSystem::kEyes;
constexpr std::uint32_t kEyeDetailCells = kDetailPlane * kDetailChannels * kDetailEyes;       // 36,864
constexpr std::uint32_t kBinocularDetailCells = kDetailPlane * kDetailChannels;               // 18,432
constexpr std::uint32_t kWorldSide = 96U;
constexpr std::uint32_t kWorldPlane = kWorldSide * kWorldSide;
constexpr std::uint32_t kWorldFeatureCells = kWorldPlane * kDetailChannels;                    // 73,728
constexpr std::uint32_t kPredictionErrorCells = kWorldPlane;                                  // 9,216
constexpr std::uint32_t kVisualDetailCells =
    kEyeDetailCells + kBinocularDetailCells + kWorldFeatureCells + kPredictionErrorCells;      // 138,240
constexpr float kVisualFieldRadius = 0.62F;
constexpr float kFovealWarpPower = 2.10F;
constexpr std::uint32_t kNoSpike = std::numeric_limits<std::uint32_t>::max();

std::uint32_t eye_begin(std::uint32_t base) noexcept { return base; }
std::uint32_t binocular_begin(std::uint32_t base) noexcept { return base + kEyeDetailCells; }
std::uint32_t world_begin(std::uint32_t base) noexcept {
    return binocular_begin(base) + kBinocularDetailCells;
}
std::uint32_t error_begin(std::uint32_t base) noexcept { return world_begin(base) + kWorldFeatureCells; }
std::uint32_t detail_end(std::uint32_t base) noexcept { return error_begin(base) + kPredictionErrorCells; }

struct WorldPoint { float x = 0.0F; float y = 0.0F; };

WorldPoint world_point(std::uint32_t x, std::uint32_t y, float gaze_x, float gaze_y) noexcept {
    // Use exactly the same 2-D radial foveal geometry as VisionSystem when it
    // sampled the scene. The ganglion lattice already indexes that foveated
    // receptor mosaic; applying a second independent X/Y warp here compressed
    // nearby foveal details together and destroyed their world-space spacing.
    constexpr float root_two = 1.41421356237F;
    const float u = (static_cast<float>(x) + 0.5F) /
                    static_cast<float>(kDetailSide) * 2.0F - 1.0F;
    const float v = (static_cast<float>(y) + 0.5F) /
                    static_cast<float>(kDetailSide) * 2.0F - 1.0F;
    const float radius = std::sqrt(u * u + v * v);
    const float warped = radius > 1.0e-6F
        ? std::pow(std::min(radius, root_two) / root_two, 2.45F) * root_two
        : 0.0F;
    const float scale = radius > 1.0e-6F ? warped / radius : 0.0F;
    const float nx = std::clamp(gaze_x + kVisualFieldRadius * u * scale, 0.0F, 1.0F);
    const float ny = std::clamp(gaze_y + kVisualFieldRadius * v * scale, 0.0F, 1.0F);
    return {nx * static_cast<float>(kWorldSide - 1U),
            ny * static_cast<float>(kWorldSide - 1U)};
}

void splat(std::vector<float>& plane, float fx, float fy, float value) {
    fx = std::clamp(fx, 0.0F, static_cast<float>(kWorldSide - 1U));
    fy = std::clamp(fy, 0.0F, static_cast<float>(kWorldSide - 1U));
    const auto x0 = static_cast<std::uint32_t>(fx);
    const auto y0 = static_cast<std::uint32_t>(fy);
    const auto x1 = std::min<std::uint32_t>(kWorldSide - 1U, x0 + 1U);
    const auto y1 = std::min<std::uint32_t>(kWorldSide - 1U, y0 + 1U);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);
    plane[static_cast<std::size_t>(y0) * kWorldSide + x0] += value * (1.0F - tx) * (1.0F - ty);
    plane[static_cast<std::size_t>(y0) * kWorldSide + x1] += value * tx * (1.0F - ty);
    plane[static_cast<std::size_t>(y1) * kWorldSide + x0] += value * (1.0F - tx) * ty;
    plane[static_cast<std::size_t>(y1) * kWorldSide + x1] += value * tx * ty;
}

void splat_feature(std::vector<float>& world,
                   std::size_t offset,
                   float fx,
                   float fy,
                   float value) {
    fx = std::clamp(fx, 0.0F, static_cast<float>(kWorldSide - 1U));
    fy = std::clamp(fy, 0.0F, static_cast<float>(kWorldSide - 1U));
    const auto x0 = static_cast<std::uint32_t>(fx);
    const auto y0 = static_cast<std::uint32_t>(fy);
    const auto x1 = std::min<std::uint32_t>(kWorldSide - 1U, x0 + 1U);
    const auto y1 = std::min<std::uint32_t>(kWorldSide - 1U, y0 + 1U);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);
    world[offset + static_cast<std::size_t>(y0) * kWorldSide + x0] += value * (1.0F - tx) * (1.0F - ty);
    world[offset + static_cast<std::size_t>(y0) * kWorldSide + x1] += value * tx * (1.0F - ty);
    world[offset + static_cast<std::size_t>(y1) * kWorldSide + x0] += value * (1.0F - tx) * ty;
    world[offset + static_cast<std::size_t>(y1) * kWorldSide + x1] += value * tx * ty;
}
} // namespace

std::uint32_t Brain::visual_detail_cortex_begin() const noexcept {
    return growth_base_neurons_;
}

std::uint32_t Brain::visual_detail_cortex_end() const noexcept {
    if (growth_base_neurons_ == 0U || growth_base_neurons_ >
        std::numeric_limits<std::uint32_t>::max() - kVisualDetailCells) return growth_base_neurons_;
    return growth_base_neurons_ + kVisualDetailCells;
}

bool Brain::visual_detail_cortex_enabled() const noexcept {
    const auto begin = visual_detail_cortex_begin();
    const auto end = visual_detail_cortex_end();
    return begin != 0U && end > begin && end <= cfg_.neurons && high_res_vision_enabled();
}

bool Brain::is_visual_detail_neuron(std::uint32_t neuron) const noexcept {
    return visual_detail_cortex_enabled() && neuron >= visual_detail_cortex_begin() &&
           neuron < visual_detail_cortex_end();
}

void Brain::configure_visual_detail_cortex() {
    if (!visual_detail_cortex_enabled()) {
        visual_detail_eye_frame_counts_.clear();
        visual_detail_binocular_frame_counts_.clear();
        visual_detail_eye_frame_response_.clear();
        visual_world_current_.clear();
        visual_world_prediction_mean_.clear();
        visual_world_prediction_variance_.clear();
        visual_world_prediction_trend_.clear();
        visual_world_error_baseline_.clear();
        visual_world_prediction_observations_.clear();
        visual_scan_trace_.clear();
        visual_scan_mean_.clear();
        visual_scan_m2_.clear();
        visual_scan_observations_.clear();
        visual_scan_pair_peak_.clear();
        visual_scan_pair_mean_.clear();
        visual_scan_pair_m2_.clear();
        visual_scan_pair_polarity_mean_.clear();
        visual_scan_pair_polarity_m2_.clear();
        visual_scan_pair_observations_.clear();
        visual_scan_best_eccentricity_.clear();
        visual_scan_best_gaze_key_.clear();
        visual_scan_foveal_luma_polarity_.clear();
        visual_scan_foveal_luma_magnitude_.clear();
        visual_scan_last_fixation_ms_ = 0;
        visual_scan_last_gaze_x_ = 0.5F;
        visual_scan_last_gaze_y_ = 0.5F;
        visual_scan_fixations_ = 0;
        visual_scan_valid_ = false;
        visual_world_prediction_valid_ = false;
        return;
    }

    visual_detail_eye_frame_counts_.assign(kEyeDetailCells, 0U);
    visual_detail_binocular_frame_counts_.assign(kBinocularDetailCells, 0U);
    visual_detail_eye_frame_response_.assign(kEyeDetailCells, 0.0F);
    visual_world_current_.assign(kWorldFeatureCells, 0.0F);
    visual_world_prediction_mean_.assign(kWorldFeatureCells, 0.0F);
    visual_world_prediction_variance_.assign(kWorldFeatureCells, 0.0F);
    visual_world_prediction_trend_.assign(kWorldFeatureCells, 0.0F);
    visual_world_error_baseline_.assign(kWorldPlane, 0.0F);
    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);
    visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);
    visual_scan_mean_.assign(kWorldFeatureCells, 0.0F);
    visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);
    visual_scan_observations_.assign(kWorldFeatureCells, 0U);
    visual_scan_pair_peak_.assign(3U * kWorldPlane, 0.0F);
    visual_scan_pair_mean_.assign(3U * kWorldPlane, 0.0F);
    visual_scan_pair_m2_.assign(3U * kWorldPlane, 0.0F);
    visual_scan_pair_polarity_mean_.assign(3U * kWorldPlane, 0.0F);
    visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);
    visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);
    visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);
    visual_scan_best_gaze_key_.assign(kWorldPlane, std::numeric_limits<std::uint32_t>::max());
    visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);
    visual_scan_foveal_luma_magnitude_.assign(kWorldPlane, 0.0F);
    visual_scan_last_fixation_ms_ = 0;
    visual_scan_last_gaze_x_ = vision_.gaze_x();
    visual_scan_last_gaze_y_ = vision_.gaze_y();
    visual_scan_fixations_ = 0;
    visual_scan_valid_ = false;
    visual_world_prediction_valid_ = false;
}

void Brain::reset_visual_detail_frame() {
    if (!visual_detail_cortex_enabled()) return;
    std::fill(visual_detail_eye_frame_counts_.begin(), visual_detail_eye_frame_counts_.end(), 0U);
    std::fill(visual_detail_binocular_frame_counts_.begin(), visual_detail_binocular_frame_counts_.end(), 0U);
    std::fill(visual_detail_eye_frame_response_.begin(), visual_detail_eye_frame_response_.end(), 0.0F);
    std::fill(visual_world_current_.begin(), visual_world_current_.end(), 0.0F);
}

void Brain::project_visual_detail_afferent(const RetinalSpike& spike) {
    if (!visual_detail_cortex_enabled() || spike.eye >= kDetailEyes ||
        spike.x >= kDetailSide || spike.y >= kDetailSide) return;

    const auto channel = static_cast<std::uint32_t>(spike.channel);
    if (channel >= kDetailChannels) return;
    const auto cell = static_cast<std::uint32_t>(spike.y) * kDetailSide + spike.x;
    const auto per_eye = kDetailChannels * kDetailPlane;
    const auto rel = static_cast<std::uint32_t>(spike.eye) * per_eye + channel * kDetailPlane + cell;
    if (rel >= visual_detail_eye_frame_response_.size()) return;

    const float response = std::clamp(spike.response, 0.0F, 1.0F);
    visual_detail_eye_frame_response_[rel] =
        std::min(8.0F, visual_detail_eye_frame_response_[rel] + 0.35F + response);

    const auto target = eye_begin(growth_base_neurons_) + rel;
    const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
    const auto b0 = static_cast<std::uint16_t>(
        (channel * 5U + static_cast<std::uint32_t>(spike.eye) * 11U + cell) %
        cfg_.dendrites_per_neuron);
    const auto b1 = static_cast<std::uint16_t>((b0 + 13U) % cfg_.dendrites_per_neuron);
    dendrite_v_[base + b0] += 1.06F + 0.72F * response;
    dendrite_v_[base + b1] += 0.42F + 0.28F * response;
    activate(target);
}

void Brain::propagate_visual_detail_spike(std::uint32_t neuron) {
    if (!visual_detail_cortex_enabled()) return;
    const auto base_id = growth_base_neurons_;
    const auto eye0 = eye_begin(base_id);
    const auto bino0 = binocular_begin(base_id);
    const auto world0 = world_begin(base_id);
    const auto error0 = error_begin(base_id);

    if (neuron >= eye0 && neuron < bino0) {
        early_vision_telemetry_.eye_detail_cells.push_back(neuron);
        const auto rel = neuron - eye0;
        if (rel < visual_detail_eye_frame_counts_.size() &&
            visual_detail_eye_frame_counts_[rel] != std::numeric_limits<std::uint16_t>::max()) {
            ++visual_detail_eye_frame_counts_[rel];
        }

        const auto per_eye = kDetailChannels * kDetailPlane;
        const auto eye = rel / per_eye;
        const auto within = rel % per_eye;
        const auto other_rel = (1U - std::min<std::uint32_t>(1U, eye)) * per_eye + within;
        const auto other = eye0 + other_rel;
        const auto last = last_spike_ms_[other];
        const auto now = static_cast<std::uint32_t>(clock_.now_ms());
        if (last == kNoSpike || last > now || now - last > 7U) return;

        const auto fusion = bino0 + within;
        const float paired_response = std::min(
            2.0F,
            visual_detail_eye_frame_response_[rel] + visual_detail_eye_frame_response_[other_rel]);
        const auto db = static_cast<std::size_t>(fusion) * cfg_.dendrites_per_neuron;
        const auto b0 = static_cast<std::uint16_t>((within + eye * 7U) % cfg_.dendrites_per_neuron);
        const auto b1 = static_cast<std::uint16_t>((b0 + 17U) % cfg_.dendrites_per_neuron);
        dendrite_v_[db + b0] += 1.02F + 0.24F * paired_response;
        dendrite_v_[db + b1] += 0.48F;
        activate(fusion);
        return;
    }

    if (neuron >= bino0 && neuron < world0) {
        early_vision_telemetry_.binocular_detail_cells.push_back(neuron);
        const auto rel = neuron - bino0;
        if (rel < visual_detail_binocular_frame_counts_.size() &&
            visual_detail_binocular_frame_counts_[rel] != std::numeric_limits<std::uint16_t>::max()) {
            ++visual_detail_binocular_frame_counts_[rel];
        }
        return;
    }

    if (neuron >= world0 && neuron < error0) {
        early_vision_telemetry_.world_feature_cells.push_back(neuron);
        return;
    }

    if (neuron >= error0 && neuron < detail_end(base_id)) {
        early_vision_telemetry_.prediction_error_cells.push_back(neuron);
    }
}

bool Brain::finalize_visual_detail_frame() {
    if (!visual_detail_cortex_enabled() ||
        visual_detail_binocular_frame_counts_.size() != kBinocularDetailCells ||
        visual_world_current_.size() != kWorldFeatureCells) return false;

    std::fill(visual_world_current_.begin(), visual_world_current_.end(), 0.0F);
    std::vector<float> coverage(kWorldPlane, 0.0F);

    for (std::uint32_t cell = 0; cell < kDetailPlane; ++cell) {
        const auto x = cell % kDetailSide;
        const auto y = cell / kDetailSide;
        const auto wp = world_point(x, y, vision_.gaze_x(), vision_.gaze_y());
        const float wx = wp.x;
        const float wy = wp.y;
        splat(coverage, wx, wy, 1.0F);

        for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
            const auto rel = ch * kDetailPlane + cell;
            const auto left = rel;
            const auto right = kDetailChannels * kDetailPlane + rel;
            const float left_rate = visual_detail_eye_frame_response_[left];
            const float right_rate = visual_detail_eye_frame_response_[right];
            const float paired_rate = 0.5F * (left_rate + right_rate);
            const float total_rate = left_rate + right_rate;
            const float eye_balance = total_rate > 1.0e-6F
                ? 1.0F - std::min(1.0F, std::abs(left_rate - right_rate) / total_rate)
                : 0.0F;
            const float coincidence = std::sqrt(std::max(
                0.0F, static_cast<float>(visual_detail_binocular_frame_counts_[rel])));
            // Continuous retinal rate carries the spatial detail. Coincident
            // binocular spikes provide only a small reliability gain instead
            // of becoming the quantized feature value themselves.
            const float activity = std::sqrt(std::max(0.0F, paired_rate)) *
                                   (0.88F + 0.12F * eye_balance) +
                                   0.06F * coincidence;
            if (activity <= 0.0F) continue;
            const auto dst = static_cast<std::size_t>(ch) * kWorldPlane;
            splat_feature(visual_world_current_, dst, wx, wy, activity);
        }
    }

    // Retinal adaptation mostly changes global rate. Normalize each pathway by
    // its own RMS energy so repeated structure remains stable while local fine
    // spatial differences survive.
    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        double sq = 0.0;
        std::uint32_t n = 0;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            if (coverage[q] < 0.025F) continue;
            const float v = visual_world_current_[off + q];
            sq += static_cast<double>(v) * v;
            ++n;
        }
        const float rms = n > 0 ? static_cast<float>(std::sqrt(sq / static_cast<double>(n))) : 0.0F;
        if (rms > 1.0e-5F) {
            const float inv = 1.0F / rms;
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
                visual_world_current_[off + q] *= inv;
            }
        }
    }

    // Developer-only gain-invariant structural diagnostic. Build unsigned
    // gradient orientation from the current world-remapped luminance pair, then
    // normalize each tile by its own total gradient energy. Multiplicative
    // retinal gain therefore cancels; only low-level spatial structure remains.
    early_vision_telemetry_.frame_world_orientation_energy.assign(8U * 8U * 4U, 0.0F);
    constexpr std::uint32_t structural_tiles = 8U;
    constexpr std::uint32_t structural_tile_side = kWorldSide / structural_tiles;
    const auto lum0 = static_cast<std::size_t>(0U) * kWorldPlane;
    const auto lum1 = static_cast<std::size_t>(1U) * kWorldPlane;
    auto luma_at = [&](std::uint32_t x, std::uint32_t y) {
        const auto q = y * kWorldSide + x;
        return std::abs(visual_world_current_[lum0 + q]) +
               std::abs(visual_world_current_[lum1 + q]);
    };
    for (std::uint32_t ty = 0; ty < structural_tiles; ++ty) {
        for (std::uint32_t tx = 0; tx < structural_tiles; ++tx) {
            std::array<double,4> energy{};
            const auto x0 = tx * structural_tile_side;
            const auto y0 = ty * structural_tile_side;
            const auto x1 = (tx + 1U) * structural_tile_side;
            const auto y1 = (ty + 1U) * structural_tile_side;
            for (std::uint32_t y = std::max<std::uint32_t>(1U, y0);
                 y < std::min<std::uint32_t>(kWorldSide - 1U, y1); ++y) {
                for (std::uint32_t x = std::max<std::uint32_t>(1U, x0);
                     x < std::min<std::uint32_t>(kWorldSide - 1U, x1); ++x) {
                    const auto q = y * kWorldSide + x;
                    if (coverage[q] < 0.025F || coverage[q-1U] < 0.025F ||
                        coverage[q+1U] < 0.025F || coverage[q-kWorldSide] < 0.025F ||
                        coverage[q+kWorldSide] < 0.025F) continue;
                    const float center = luma_at(x,y);
                    const float gx = luma_at(x+1U,y) - luma_at(x-1U,y);
                    const float gy = luma_at(x,y+1U) - luma_at(x,y-1U);
                    const float raw = std::sqrt(gx*gx + gy*gy);
                    const float strength = raw / (0.08F + center);
                    if (strength < 0.025F) continue;
                    float angle = std::atan2(gy, gx);
                    constexpr float pi = 3.14159265358979323846F;
                    if (angle < 0.0F) angle += pi;
                    if (angle >= pi) angle -= pi;
                    const auto ori = std::min<std::uint32_t>(3U,
                        static_cast<std::uint32_t>(angle * (4.0F / pi)));
                    energy[ori] += std::min(4.0F, strength);
                }
            }
            double total = 0.0;
            for (const auto e : energy) total += e;
            const auto tile = ty * structural_tiles + tx;
            for (std::uint32_t ori = 0; ori < 4U; ++ori) {
                early_vision_telemetry_.frame_world_orientation_energy[tile*4U+ori] =
                    total > 1.0e-7 ? static_cast<float>(energy[ori] / total) : 0.0F;
            }
        }
    }

    const auto world0 = world_begin(growth_base_neurons_);
    const auto error0 = error_begin(growth_base_neurons_);

    // Active Vision v1: retain a short gaze-stable feature trace across nearby
    // fixations. The same world coordinates are used regardless of eye pose, so
    // a foveal sample acquired after a saccade can complement an earlier one.
    // A long gap or a large discontinuous gaze jump starts a new scan.
    const auto scan_now = clock_.now_ms();
    const auto scan_gap = visual_scan_valid_ && scan_now >= visual_scan_last_fixation_ms_
        ? scan_now - visual_scan_last_fixation_ms_ : 0ULL;
    const float scan_dx = vision_.gaze_x() - visual_scan_last_gaze_x_;
    const float scan_dy = vision_.gaze_y() - visual_scan_last_gaze_y_;
    const float scan_gaze_jump = std::sqrt(scan_dx * scan_dx + scan_dy * scan_dy);
    // Saccade amplitude is not a scene boundary. A large eye movement can still
    // inspect another part of the same world; temporal discontinuity ends the
    // current scan instead.
    const bool continue_scan = visual_scan_valid_ && scan_gap <= 320ULL &&
        visual_scan_trace_.size() == kWorldFeatureCells &&
        visual_scan_observations_.size() == kWorldFeatureCells;

    if (!continue_scan) {
        visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);
        visual_scan_mean_.assign(kWorldFeatureCells, 0.0F);
        visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);
        visual_scan_observations_.assign(kWorldFeatureCells, 0U);
        visual_scan_pair_peak_.assign(3U * kWorldPlane, 0.0F);
        visual_scan_pair_mean_.assign(3U * kWorldPlane, 0.0F);
        visual_scan_pair_m2_.assign(3U * kWorldPlane, 0.0F);
        visual_scan_pair_polarity_mean_.assign(3U * kWorldPlane, 0.0F);
        visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);
        visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);
        visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);
        visual_scan_best_gaze_key_.assign(kWorldPlane, std::numeric_limits<std::uint32_t>::max());
        visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);
        visual_scan_foveal_luma_magnitude_.assign(kWorldPlane, 0.0F);
        visual_scan_fixations_ = 1U;
    } else {
        // A scan is a set of complementary fixations on one continuing scene.
        // Do not privilege whichever patch happened to be inspected last: the
        // max-pooled world trace is commutative across fixation order and is
        // cleared only when the temporal scan boundary is crossed.
        if (scan_gaze_jump > 0.008F &&
            visual_scan_fixations_ != std::numeric_limits<std::uint32_t>::max()) {
            ++visual_scan_fixations_;
        }
        if (visual_scan_fixations_ == 0U) visual_scan_fixations_ = 1U;
    }

    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            if (coverage[q] < 0.025F) continue;
            const auto idx = off + q;
            const float sample = std::abs(visual_world_current_[idx]);
            visual_scan_trace_[idx] = std::max(visual_scan_trace_[idx], sample);

            // Welford running moments are independent of fixation order. Count
            // every covered sample, including a quiet one, so a transient that
            // appears only after one saccade receives high variance instead of
            // masquerading as a stable world feature.
            auto& observations = visual_scan_observations_[idx];
            if (observations != std::numeric_limits<std::uint16_t>::max()) {
                const auto next = static_cast<std::uint16_t>(observations + 1U);
                const float delta = sample - visual_scan_mean_[idx];
                visual_scan_mean_[idx] += delta / static_cast<float>(next);
                const float delta2 = sample - visual_scan_mean_[idx];
                visual_scan_m2_[idx] += delta * delta2;
                observations = next;
            }
        }
    }

    // Pair before temporal accumulation. The per-frame world maps have already
    // been normalized by retinal pathway energy; combining complementary halves
    // here makes the scan state robust to saccade-dependent ON/OFF redistribution.
    if (visual_scan_pair_peak_.size() == 3U * kWorldPlane &&
        visual_scan_pair_mean_.size() == 3U * kWorldPlane &&
        visual_scan_pair_m2_.size() == 3U * kWorldPlane &&
        visual_scan_pair_polarity_mean_.size() == 3U * kWorldPlane &&
        visual_scan_pair_polarity_m2_.size() == 3U * kWorldPlane &&
        visual_scan_pair_observations_.size() == 3U * kWorldPlane) {
        for (std::uint32_t group = 0; group < 3U; ++group) {
            const auto off_a = static_cast<std::size_t>(group * 2U) * kWorldPlane;
            const auto off_b = static_cast<std::size_t>(group * 2U + 1U) * kWorldPlane;
            const auto pair_off = static_cast<std::size_t>(group) * kWorldPlane;
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
                if (coverage[q] < 0.025F) continue;
                const float a = std::abs(visual_world_current_[off_a + q]);
                const float b = std::abs(visual_world_current_[off_b + q]);
                const float raw_magnitude = a + b;
                float magnitude = raw_magnitude;
                float polarity = (a - b) / (0.035F + raw_magnitude);

                // Luminance ON/OFF is especially sensitive to adaptation and
                // fixation history. Convert it to local world-space contrast
                // before temporal accumulation. A common multiplicative gain
                // then cancels, while a small edge/texture change survives.
                if (group == 0U) {
                    const int x = static_cast<int>(q % kWorldSide);
                    const int y = static_cast<int>(q / kWorldSide);
                    double local_sum = 0.0;
                    double local_weight = 0.0;
                    for (int oy = -2; oy <= 2; ++oy) {
                        const int ny = y + oy;
                        if (ny < 0 || ny >= static_cast<int>(kWorldSide)) continue;
                        for (int ox = -2; ox <= 2; ++ox) {
                            const int nx = x + ox;
                            if (nx < 0 || nx >= static_cast<int>(kWorldSide)) continue;
                            const auto nq = static_cast<std::uint32_t>(ny) * kWorldSide +
                                            static_cast<std::uint32_t>(nx);
                            if (coverage[nq] < 0.025F) continue;
                            const float na = std::abs(visual_world_current_[off_a + nq]);
                            const float nb = std::abs(visual_world_current_[off_b + nq]);
                            const float distance2 = static_cast<float>(ox * ox + oy * oy);
                            const float w = 1.0F / (1.0F + 0.55F * distance2);
                            local_sum += static_cast<double>(w) * (na + nb);
                            local_weight += w;
                        }
                    }
                    const float local_mean = local_weight > 1.0e-6
                        ? static_cast<float>(local_sum / local_weight)
                        : raw_magnitude;
                    const float signed_contrast = std::clamp(
                        (raw_magnitude - local_mean) / (0.075F + local_mean),
                        -2.0F, 2.0F);
                    magnitude = std::abs(signed_contrast) /
                                (1.0F + std::abs(signed_contrast));
                    polarity = std::clamp(signed_contrast * 0.72F, -1.0F, 1.0F);
                }
                const auto idx = pair_off + q;

                // Best-foveal ownership is purely geometric and therefore does
                // not depend on the order in which the same gaze set occurred.
                if (group == 0U &&
                    visual_scan_best_eccentricity_.size() == kWorldPlane &&
                    visual_scan_best_gaze_key_.size() == kWorldPlane &&
                    visual_scan_foveal_luma_polarity_.size() == kWorldPlane &&
                    visual_scan_foveal_luma_magnitude_.size() == kWorldPlane) {
                    const float wx = static_cast<float>(q % kWorldSide) /
                                     static_cast<float>(kWorldSide - 1U);
                    const float wy = static_cast<float>(q / kWorldSide) /
                                     static_cast<float>(kWorldSide - 1U);
                    const float dx = wx - vision_.gaze_x();
                    const float dy = wy - vision_.gaze_y();
                    const float eccentricity2 = dx * dx + dy * dy;
                    const auto gx = static_cast<std::uint32_t>(std::lround(
                        std::clamp(vision_.gaze_x(), 0.0F, 1.0F) * 65535.0F));
                    const auto gy = static_cast<std::uint32_t>(std::lround(
                        std::clamp(vision_.gaze_y(), 0.0F, 1.0F) * 65535.0F));
                    const std::uint32_t gaze_key = (gx << 16U) ^ gy;
                    const float best = visual_scan_best_eccentricity_[q];
                    const bool closer = eccentricity2 + 1.0e-8F < best;
                    const bool tied = std::abs(eccentricity2 - best) <= 1.0e-8F;
                    if (closer || (tied && gaze_key < visual_scan_best_gaze_key_[q])) {
                        visual_scan_best_eccentricity_[q] = eccentricity2;
                        visual_scan_best_gaze_key_[q] = gaze_key;
                        visual_scan_foveal_luma_polarity_[q] = polarity;
                        visual_scan_foveal_luma_magnitude_[q] = magnitude;
                    }
                }

                visual_scan_pair_peak_[idx] = std::max(visual_scan_pair_peak_[idx], magnitude);
                auto& observations = visual_scan_pair_observations_[idx];
                if (observations == std::numeric_limits<std::uint16_t>::max()) continue;
                const auto next = static_cast<std::uint16_t>(observations + 1U);

                const float dmag = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_mean_[idx] += dmag / static_cast<float>(next);
                const float dmag2 = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_m2_[idx] += dmag * dmag2;

                const float dpol = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_mean_[idx] += dpol / static_cast<float>(next);
                const float dpol2 = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_m2_[idx] += dpol * dpol2;
                observations = next;
            }
        }
    }

    visual_scan_last_fixation_ms_ = scan_now;
    visual_scan_last_gaze_x_ = vision_.gaze_x();
    visual_scan_last_gaze_y_ = vision_.gaze_y();
    visual_scan_valid_ = true;
    early_vision_telemetry_.scan_fixations = visual_scan_fixations_;
    early_vision_telemetry_.scan_retained_energy = 0.0F;
    early_vision_telemetry_.scan_cue_cells.clear();
    early_vision_telemetry_.scan_cue_cells.reserve(192U);
    early_vision_telemetry_.scan_luma_tail_contrast.clear();
    early_vision_telemetry_.scan_luma_tail_gradient.clear();
    early_vision_telemetry_.scan_luma_tail_contrast.reserve(64U);
    early_vision_telemetry_.scan_luma_tail_gradient.reserve(64U);

    // Stable hierarchical trans-saccadic population code. A 12x12 world
    // support window is large enough to average receptor-history noise. Fine
    // localization is carried by a second, gain-invariant within-tile balance
    // population instead of by making the support window itself smaller.
    constexpr std::uint32_t pair_groups = 3U;
    constexpr std::uint32_t tile_cols = 8U;
    constexpr std::uint32_t tile_rows = 8U;
    constexpr std::uint32_t tile_count = tile_cols * tile_rows;
    constexpr std::uint32_t metrics_per_tile = 3U;
    constexpr std::uint32_t bins_per_metric = 16U;
    constexpr std::uint32_t code_cells =
        pair_groups * tile_count * metrics_per_tile * bins_per_metric; // 9216
    constexpr std::uint32_t code_min_begin = 250'000U;
    constexpr std::uint32_t tile_width = kWorldSide / tile_cols;
    constexpr std::uint32_t tile_height = kWorldSide / tile_rows;

    std::uint32_t code0 = cfg_.neurons;
    for (const auto& stage : growth_stages_) {
        if (stage.from_neurons < code_min_begin || stage.to_neurons < stage.from_neurons) continue;
        if (stage.to_neurons - stage.from_neurons < code_cells) continue;
        code0 = stage.from_neurons;
        break;
    }
    const bool population_code_enabled =
        code0 <= cfg_.neurons && code_cells <= cfg_.neurons - code0;

    if (population_code_enabled) {
        auto code_neuron = [&](std::uint32_t group,
                               std::uint32_t tile,
                               std::uint32_t metric,
                               std::uint32_t bin) {
            const auto rel = (((group * tile_count + tile) * metrics_per_tile + metric) *
                              bins_per_metric + bin);
            return code0 + rel;
        };

        auto stable_pair = [&](std::uint32_t group, std::uint32_t x, std::uint32_t y) {
            const auto idx = static_cast<std::size_t>(group) * kWorldPlane +
                             y * kWorldSide + x;
            if (idx >= visual_scan_pair_observations_.size())
                return std::pair<float,float>{0.0F, 0.0F};
            const auto obs = visual_scan_pair_observations_[idx];
            if (obs == 0U) return std::pair<float,float>{0.0F, 0.0F};

            const float mean = visual_scan_pair_mean_[idx];
            const float peak = visual_scan_pair_peak_[idx];
            const float variance = obs > 1U
                ? visual_scan_pair_m2_[idx] / static_cast<float>(obs - 1U) : 0.12F;
            const float sigma = std::sqrt(std::max(0.0F, variance));
            const float cv = sigma / (0.10F + mean);
            const float magnitude_reliability = 1.0F / (1.0F + 1.05F * cv);

            const float polarity_variance = obs > 1U
                ? visual_scan_pair_polarity_m2_[idx] / static_cast<float>(obs - 1U) : 0.10F;
            const float polarity_reliability =
                1.0F / (1.0F + 1.20F * std::sqrt(std::max(0.0F, polarity_variance)));
            const float support = std::min(
                1.0F, 0.38F + 0.20F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));
            const float magnitude = (0.58F * peak + 0.42F * mean) *
                                    magnitude_reliability * support;
            const float polarity = std::clamp(
                visual_scan_pair_polarity_mean_[idx] * polarity_reliability,
                -1.0F, 1.0F);
            return std::pair<float,float>{magnitude, polarity};
        };

        auto tuned_neighbour = [](float unit, int base) {
            const float scaled = std::clamp(unit, 0.0F, 0.999999F) * 4.0F;
            const float fraction = scaled - std::floor(scaled);
            int step = fraction >= 0.5F ? 1 : -1;
            if (base + step < 0 || base + step >= 4) step = -step;
            return std::clamp(base + step, 0, 3);
        };

        for (std::uint32_t group = 0; group < pair_groups; ++group) {
            for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
                for (std::uint32_t tx = 0; tx < tile_cols; ++tx) {
                    const auto tile = ty * tile_cols + tx;
                    const auto x0 = tx * tile_width;
                    const auto y0 = ty * tile_height;
                    const auto x1 = (tx + 1U) * tile_width;
                    const auto y1 = (ty + 1U) * tile_height;

                    double mag_sum = 0.0;
                    double mag_sq = 0.0;
                    double grad_sum = 0.0;
                    double polarity_weighted = 0.0;
                    double left = 0.0, right = 0.0, top = 0.0, bottom = 0.0;
                    double edge_left = 0.0, edge_right = 0.0;
                    double edge_top = 0.0, edge_bottom = 0.0;
                    std::uint32_t n = 0U, grad_n = 0U;

                    for (std::uint32_t y = y0; y < y1; ++y) {
                        for (std::uint32_t x = x0; x < x1; ++x) {
                            const auto [mag, polarity] = stable_pair(group, x, y);
                            mag_sum += mag;
                            mag_sq += static_cast<double>(mag) * mag;
                            polarity_weighted += static_cast<double>(polarity) *
                                                 static_cast<double>(0.035F + mag);
                            if (x < x0 + tile_width / 2U) left += mag; else right += mag;
                            if (y < y0 + tile_height / 2U) top += mag; else bottom += mag;
                            ++n;
                            if (x + 1U < x1) {
                                const float g = std::abs(mag - stable_pair(group, x + 1U, y).first);
                                grad_sum += g;
                                if (x < x0 + tile_width / 2U) edge_left += g; else edge_right += g;
                                if (y < y0 + tile_height / 2U) edge_top += g; else edge_bottom += g;
                                ++grad_n;
                            }
                            if (y + 1U < y1) {
                                const float g = std::abs(mag - stable_pair(group, x, y + 1U).first);
                                grad_sum += g;
                                if (x < x0 + tile_width / 2U) edge_left += g; else edge_right += g;
                                if (y < y0 + tile_height / 2U) edge_top += g; else edge_bottom += g;
                                ++grad_n;
                            }
                        }
                    }

                    const float mean_mag = n > 0U
                        ? static_cast<float>(mag_sum / static_cast<double>(n)) : 0.0F;
                    const float variance = n > 0U
                        ? std::max(0.0F,
                            static_cast<float>(mag_sq / static_cast<double>(n)) -
                            mean_mag * mean_mag)
                        : 0.0F;
                    const float sigma = std::sqrt(variance);
                    const float grad_mean = grad_n > 0U
                        ? static_cast<float>(grad_sum / static_cast<double>(grad_n)) : 0.0F;
                    const float texture = (0.55F * sigma + 0.45F * grad_mean) /
                                          (0.045F + mean_mag);
                    const float texture_unit = std::clamp(
                        texture / (1.0F + texture), 0.0F, 0.999999F);

                    const float polarity_den = static_cast<float>(
                        static_cast<double>(n) * 0.035 + mag_sum);
                    const float polarity = std::clamp(
                        static_cast<float>(polarity_weighted) / std::max(0.035F, polarity_den),
                        -1.0F, 1.0F);

                    std::uint32_t feature_bin = 0U;
                    float feature_y_unit = 0.5F;
                    float feature_x_unit = 0.5F;
                    if (group == 0U) {
                        std::vector<float> luma_samples;
                        std::vector<float> luma_gradients;
                        luma_samples.reserve(tile_width * tile_height);
                        luma_gradients.reserve(tile_width * tile_height * 2U);
                        for (std::uint32_t y = y0; y < y1; ++y) {
                            for (std::uint32_t x = x0; x < x1; ++x) {
                                const float v = stable_pair(group, x, y).first;
                                luma_samples.push_back(v);
                                if (x + 1U < x1) luma_gradients.push_back(std::abs(
                                    v - stable_pair(group, x + 1U, y).first));
                                if (y + 1U < y1) luma_gradients.push_back(std::abs(
                                    v - stable_pair(group, x, y + 1U).first));
                            }
                        }
                        auto robust_tail = [](std::vector<float>& values,
                                              std::size_t minimum_take,
                                              std::size_t divisor) {
                            if (values.empty()) return 0.0F;
                            std::sort(values.begin(), values.end(), std::greater<float>());
                            const auto take = std::min<std::size_t>(
                                values.size(),
                                std::max<std::size_t>(minimum_take, values.size() / divisor));
                            double sum = 0.0;
                            for (std::size_t i = 0; i < take; ++i) sum += values[i];
                            return static_cast<float>(sum / static_cast<double>(take));
                        };
                        const float tail_contrast = robust_tail(luma_samples, 12U, 10U);
                        const float tail_gradient = robust_tail(luma_gradients, 16U, 10U);
                        const float contrast_unit = std::clamp(
                            tail_contrast / (0.10F + tail_contrast), 0.0F, 0.999999F);
                        const float edge_unit = std::clamp(
                            tail_gradient / (0.075F + tail_gradient), 0.0F, 0.999999F);
                        early_vision_telemetry_.scan_luma_tail_contrast.push_back(contrast_unit);
                        early_vision_telemetry_.scan_luma_tail_gradient.push_back(edge_unit);
                        const auto cb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(contrast_unit * 4.0F));
                        const auto eb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(edge_unit * 4.0F));
                        feature_y_unit = contrast_unit;
                        feature_x_unit = edge_unit;
                        feature_bin = cb * 4U + eb;
                    } else {
                        const auto tb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(texture_unit * 4.0F));
                        const float pu = std::clamp((polarity + 1.0F) * 0.5F, 0.0F, 0.999999F);
                        const auto pb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(pu * 4.0F));
                        feature_y_unit = texture_unit;
                        feature_x_unit = pu;
                        feature_bin = tb * 4U + pb;
                    }

                    const float bx = std::clamp(
                        static_cast<float>(right - left) /
                            std::max(0.025F, static_cast<float>(left + right) + 0.025F),
                        -1.0F, 1.0F);
                    const float by = std::clamp(
                        static_cast<float>(bottom - top) /
                            std::max(0.025F, static_cast<float>(top + bottom) + 0.025F),
                        -1.0F, 1.0F);
                    const float balance_x_unit = std::clamp((bx + 1.0F) * 0.5F, 0.0F, 0.999999F);
                    const float balance_y_unit = std::clamp((by + 1.0F) * 0.5F, 0.0F, 0.999999F);
                    const auto balance_x_bin = std::min<std::uint32_t>(3U,
                        static_cast<std::uint32_t>(balance_x_unit * 4.0F));
                    const auto balance_y_bin = std::min<std::uint32_t>(3U,
                        static_cast<std::uint32_t>(balance_y_unit * 4.0F));
                    const auto balance_bin = balance_y_bin * 4U + balance_x_bin;

                    auto recruit_metric = [&](std::uint32_t metric,
                                              std::uint32_t bin) {
                        const int fy = static_cast<int>(bin / 4U);
                        const int fx = static_cast<int>(bin % 4U);
                        static constexpr std::array<std::array<int,2>,5> offsets{{
                            {{0,0}}, {{-1,0}}, {{1,0}}, {{0,-1}}, {{0,1}}
                        }};
                        for (std::size_t k = 0; k < offsets.size(); ++k) {
                            const int tx = fx + offsets[k][0];
                            const int ty = fy + offsets[k][1];
                            if (tx < 0 || ty < 0 || tx >= 4 || ty >= 4) continue;
                            const auto tuned_bin = static_cast<std::uint32_t>(ty * 4 + tx);
                            const auto cell = code_neuron(group, tile, metric, tuned_bin);
                            early_vision_telemetry_.scan_cue_cells.push_back(cell);
                            stimulate(cell, k == 0U ? 12.0F : 7.0F);
                        }
                    };

                    recruit_metric(0U, feature_bin);
                    early_vision_telemetry_.scan_retained_energy +=
                        texture + mean_mag + 0.35F * std::abs(polarity);
                }
            }
        }
        // Best-foveal 24x24 luminance sign-topology map. For each 4x4
        // patch, classify each stable sample as dark/neutral/bright relative to
        // its local surround, then encode polarity balance and neighbour sign
        // transitions. Multiplicative gain cannot change this code unless it is
        // strong enough to flip the local contrast sign itself.
        constexpr std::uint32_t foveal_side = 24U;
        constexpr std::uint32_t foveal_span = kWorldSide / foveal_side; // 4
        auto micro_neuron = [&](std::uint32_t micro_tile, std::uint32_t bin) {
            constexpr std::uint32_t unused_cells = 3U * tile_count * 2U * bins_per_metric;
            const std::uint32_t flat = (micro_tile * 16U + bin) % unused_cells;
            const std::uint32_t slot = flat / bins_per_metric;
            const std::uint32_t state_bin = flat % bins_per_metric;
            const std::uint32_t group = slot / (tile_count * 2U);
            const std::uint32_t within_group = slot % (tile_count * 2U);
            const std::uint32_t tile = within_group / 2U;
            const std::uint32_t metric = 1U + (within_group % 2U);
            return code_neuron(group, tile, metric, state_bin);
        };

        for (std::uint32_t my = 0; my < foveal_side; ++my) {
            for (std::uint32_t mx = 0; mx < foveal_side; ++mx) {
                const auto x0 = mx * foveal_span;
                const auto y0 = my * foveal_span;
                std::array<std::int8_t, foveal_span * foveal_span> signs{};
                std::array<bool, foveal_span * foveal_span> valid{};
                std::uint32_t bright = 0U, dark = 0U, neutral = 0U, owned = 0U;

                for (std::uint32_t oy = 0; oy < foveal_span; ++oy) {
                    const auto y = y0 + oy;
                    for (std::uint32_t ox = 0; ox < foveal_span; ++ox) {
                        const auto x = x0 + ox;
                        const auto q = y * kWorldSide + x;
                        const auto local = oy * foveal_span + ox;
                        if (q >= visual_scan_best_eccentricity_.size() ||
                            visual_scan_best_eccentricity_[q] > 0.0121F) continue;
                        const float pol = visual_scan_foveal_luma_polarity_[q];
                        // Dead-band suppresses tiny gain/history fluctuations.
                        const std::int8_t sign = pol > 0.095F ? 1 : (pol < -0.095F ? -1 : 0);
                        signs[local] = sign;
                        valid[local] = true;
                        if (sign > 0) ++bright;
                        else if (sign < 0) ++dark;
                        else ++neutral;
                        ++owned;
                    }
                }
                if (owned < 6U) continue;

                std::uint32_t transitions = 0U, comparisons = 0U;
                for (std::uint32_t oy = 0; oy < foveal_span; ++oy) {
                    for (std::uint32_t ox = 0; ox < foveal_span; ++ox) {
                        const auto a = oy * foveal_span + ox;
                        if (!valid[a]) continue;
                        if (ox + 1U < foveal_span) {
                            const auto b = a + 1U;
                            if (valid[b]) {
                                ++comparisons;
                                if (signs[a] != signs[b]) ++transitions;
                            }
                        }
                        if (oy + 1U < foveal_span) {
                            const auto b = a + foveal_span;
                            if (valid[b]) {
                                ++comparisons;
                                if (signs[a] != signs[b]) ++transitions;
                            }
                        }
                    }
                }

                const int signed_count = static_cast<int>(bright) - static_cast<int>(dark);
                const float polarity_balance = std::clamp(
                    0.5F + 0.5F * static_cast<float>(signed_count) /
                                     static_cast<float>(std::max(1U, bright + dark)),
                    0.0F, 0.999999F);
                const float transition_ratio = comparisons > 0U
                    ? static_cast<float>(transitions) / static_cast<float>(comparisons)
                    : 0.0F;
                const auto pb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(polarity_balance * 4.0F));
                const auto tb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(std::clamp(
                        transition_ratio, 0.0F, 0.999999F) * 4.0F));
                const auto micro_tile = my * foveal_side + mx;
                const auto cell = micro_neuron(micro_tile, tb * 4U + pb);
                early_vision_telemetry_.scan_cue_cells.push_back(cell);
                stimulate(cell, 8.0F);
                early_vision_telemetry_.scan_retained_energy +=
                    0.12F * static_cast<float>(transitions + bright + dark) /
                    static_cast<float>(std::max(1U, owned));
            }
        }

        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
                  early_vision_telemetry_.scan_cue_cells.end());
        early_vision_telemetry_.scan_cue_cells.erase(
            std::unique(early_vision_telemetry_.scan_cue_cells.begin(),
                        early_vision_telemetry_.scan_cue_cells.end()),
            early_vision_telemetry_.scan_cue_cells.end());
    }

    std::vector<float> position_error(kWorldPlane, 0.0F);
    std::vector<float> position_fine_error(kWorldPlane, 0.0F);
    bool had_prediction = false;

    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            if (coverage[q] < 0.025F) continue;
            const auto idx = off + q;
            const float current = visual_world_current_[idx];
            const auto obs = visual_world_prediction_observations_[idx];

            if (std::abs(current) > 0.14F) {
                const auto target = world0 + static_cast<std::uint32_t>(idx);
                const auto db = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
                const auto branch = static_cast<std::uint16_t>((q + ch * 7U) % cfg_.dendrites_per_neuron);
                dendrite_v_[db + branch] += 1.02F + 0.20F * std::min(2.0F, std::abs(current));
                activate(target);
            }

            if (obs > 0U) {
                had_prediction = true;
                const float mean = visual_world_prediction_mean_[idx];
                const float trend = obs >= 2U ? visual_world_prediction_trend_[idx] : 0.0F;
                const float predicted = mean + trend;
                const float variance = visual_world_prediction_variance_[idx];
                const float sigma = std::sqrt(std::max(0.0025F, variance));
                const float tolerance = 0.115F + 1.45F * sigma;
                const float excess = std::max(0.0F, std::abs(current - predicted) - tolerance);
                // The first six pathways encode static luminance/opponent
                // structure used for fine spatial discrimination. Motion ON/OFF
                // are temporal transients and can remain active neural channels,
                // but they must not dominate a static scene prediction mismatch.
                const float weight = ch < 6U ? 1.0F : 0.08F;
                position_error[q] += excess * weight;
                if (ch < 6U) position_fine_error[q] += excess;
            }

            if (obs == 0U) {
                visual_world_prediction_mean_[idx] = current;
                visual_world_prediction_variance_[idx] = 0.0025F;
                visual_world_prediction_trend_[idx] = 0.0F;
                visual_world_prediction_observations_[idx] = 1U;
            } else {
                const float old_value = visual_world_prediction_mean_[idx];
                const float observed_delta = current - old_value;
                const float old_trend = visual_world_prediction_trend_[idx];
                const float trend_alpha = obs < 4U ? 0.72F : 0.18F;
                const float new_trend = old_trend + trend_alpha * (observed_delta - old_trend);
                visual_world_prediction_trend_[idx] = new_trend;
                visual_world_prediction_mean_[idx] = current;

                const float predicted_before_update = old_value + (obs >= 2U ? old_trend : 0.0F);
                const float residual = current - predicted_before_update;
                const float variance_alpha = obs < 4U ? 0.07F : 0.04F;
                visual_world_prediction_variance_[idx] =
                    (1.0F - variance_alpha) * visual_world_prediction_variance_[idx] +
                    variance_alpha * residual * residual;
                if (visual_world_prediction_observations_[idx] !=
                    std::numeric_limits<std::uint16_t>::max()) {
                    ++visual_world_prediction_observations_[idx];
                }
            }
        }
    }

    early_vision_telemetry_.prediction_error_energy = 0.0F;
    early_vision_telemetry_.fine_prediction_error_energy = 0.0F;
    early_vision_telemetry_.prediction_error_field = position_error;
    early_vision_telemetry_.fine_prediction_error_field = position_fine_error;
    if (had_prediction) {
        const bool have_error_baseline = visual_world_error_baseline_.size() == kWorldPlane &&
            std::any_of(visual_world_error_baseline_.begin(), visual_world_error_baseline_.end(),
                        [](float v) { return v > 1.0e-6F; });
        early_vision_telemetry_.prediction_innovation_field.assign(kWorldPlane, 0.0F);

        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            const float e = position_error[q];
            early_vision_telemetry_.prediction_error_energy += e;
            early_vision_telemetry_.fine_prediction_error_energy += position_fine_error[q];

            // Predictive coding has two levels here: feature prediction above,
            // then habituation to its own repeatable residual. A retinal gain or
            // adaptation artifact that repeats at the same retinotopic/world
            // location becomes expected; a new local excess still recruits an
            // error neuron. No object/task/identity information participates.
            const float expected_error = have_error_baseline
                ? visual_world_error_baseline_[q] : 0.0F;
            const float innovation = have_error_baseline
                ? std::max(0.0F, e - (1.08F * expected_error + 0.055F))
                : e;
            early_vision_telemetry_.prediction_innovation_field[q] = innovation;

            // Generic lateral inhibition on the 96x96 prediction-error sheet.
            // A strong local error keeps the representative neuron while cells
            // describing the same nearby error cloud are suppressed.
            if (e <= 1.75F) continue;
            constexpr int inhibition_radius = 5;
            const int x = static_cast<int>(q % kWorldSide);
            const int y = static_cast<int>(q / kWorldSide);
            bool local_peak = true;
            for (int dy = -inhibition_radius; dy <= inhibition_radius && local_peak; ++dy) {
                for (int dx = -inhibition_radius; dx <= inhibition_radius; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    const int xx = x + dx, yy = y + dy;
                    if (xx < 0 || yy < 0 || xx >= static_cast<int>(kWorldSide) ||
                        yy >= static_cast<int>(kWorldSide)) continue;
                    const auto nq = static_cast<std::uint32_t>(yy) * kWorldSide +
                                    static_cast<std::uint32_t>(xx);
                    const float neighbour = position_error[nq];
                    if (neighbour > e + 1.0e-6F ||
                        (std::abs(neighbour - e) <= 1.0e-6F && nq < q)) {
                        local_peak = false;
                        break;
                    }
                }
            }
            if (!local_peak) continue;

            early_vision_telemetry_.mismatch_world_cells.push_back(q);
            const auto target = error0 + q;
            const auto db = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
            const auto branch = static_cast<std::uint16_t>(q % cfg_.dendrites_per_neuron);
            dendrite_v_[db + branch] += 1.10F + 0.20F * std::min(2.0F, e);
            activate(target);
        }

        if (visual_world_error_baseline_.size() == kWorldPlane) {
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
                const float e = position_error[q];
                float& baseline = visual_world_error_baseline_[q];
                if (!have_error_baseline) baseline = e;
                else baseline += 0.08F * (e - baseline);
            }
        }
    }

    visual_world_prediction_valid_ = visual_world_prediction_valid_ || had_prediction;
    return true;
}

} // namespace shisei

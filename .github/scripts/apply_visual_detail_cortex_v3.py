from pathlib import Path

# Visual Detail Cortex v3 uses append-only developmental neurons. The old lived
# 0..growth_base-1 core is never repurposed. No object, identity, face, color-name
# or task labels are installed; this is only retinotopy, binocular coincidence,
# eye-position remapping and generic local prediction error.

# ---------------- brain.hpp ----------------
p = Path('include/shisei/brain.hpp')
s = p.read_text()
old = '''    std::vector<std::uint32_t> disparity_cells;\n    std::array<std::uint32_t, 4> orientation_spikes{};\n    std::array<std::uint32_t, 9> disparity_spikes{};\n};\n'''
new = '''    std::vector<std::uint32_t> disparity_cells;\n    std::array<std::uint32_t, 4> orientation_spikes{};\n    std::array<std::uint32_t, 9> disparity_spikes{};\n\n    // Developer telemetry from the append-only high-detail pathway. Values are\n    // neuron IDs except mismatch_world_cells, which are 96x96 retinotopic\n    // positions. Nothing here carries an object/category/identity label.\n    std::vector<std::uint32_t> eye_detail_cells;\n    std::vector<std::uint32_t> binocular_detail_cells;\n    std::vector<std::uint32_t> world_feature_cells;\n    std::vector<std::uint32_t> prediction_error_cells;\n    std::vector<std::uint32_t> mismatch_world_cells;\n    float prediction_error_energy = 0.0F;\n    float fine_prediction_error_energy = 0.0F;\n};\n'''
if old not in s: raise SystemExit('telemetry anchor missing')
s = s.replace(old, new, 1)

old = '''    [[nodiscard]] const std::vector<GrowthStage>& growth_stages() const noexcept { return growth_stages_; }\n\n    [[nodiscard]] const BrainStats& stats() const noexcept { return stats_; }\n'''
new = '''    [[nodiscard]] const std::vector<GrowthStage>& growth_stages() const noexcept { return growth_stages_; }\n\n    // Developer anatomy introspection. The detail cortex exists only when a\n    // grown brain has enough appended neurons; it never steals cells from the\n    // already-lived core.\n    [[nodiscard]] bool visual_detail_cortex_enabled() const noexcept;\n    [[nodiscard]] std::uint32_t visual_detail_cortex_begin() const noexcept;\n    [[nodiscard]] std::uint32_t visual_detail_cortex_end() const noexcept;\n\n    [[nodiscard]] const BrainStats& stats() const noexcept { return stats_; }\n'''
if old not in s: raise SystemExit('public anatomy anchor missing')
s = s.replace(old, new, 1)

old = '''    void propagate_v1_to_simple(std::uint32_t neuron);\n    void propagate_simple_to_complex(std::uint32_t neuron);\n\n    [[nodiscard]] std::uint32_t motor_begin() const noexcept;\n'''
new = '''    void propagate_v1_to_simple(std::uint32_t neuron);\n    void propagate_simple_to_complex(std::uint32_t neuron);\n\n    void configure_visual_detail_cortex();\n    void reset_visual_detail_frame();\n    void project_visual_detail_afferent(const RetinalSpike& spike);\n    void propagate_visual_detail_spike(std::uint32_t neuron);\n    [[nodiscard]] bool is_visual_detail_neuron(std::uint32_t neuron) const noexcept;\n    bool finalize_visual_detail_frame();\n\n    [[nodiscard]] std::uint32_t motor_begin() const noexcept;\n'''
if old not in s: raise SystemExit('private detail method anchor missing')
s = s.replace(old, new, 1)

old = '''    std::vector<std::uint32_t> visual_last_afferent_ms_;\n    std::vector<float> visual_last_afferent_response_;\n    EarlyVisionTelemetry early_vision_telemetry_{};\n'''
new = '''    std::vector<std::uint32_t> visual_last_afferent_ms_;\n    std::vector<float> visual_last_afferent_response_;\n\n    // Transient cortical working state. These vectors are intentionally not\n    // checkpointed: learned synapses and autobiographical memory persist, while\n    // the currently visible scene/prediction workspace is rebuilt after reload.\n    std::vector<std::uint16_t> visual_detail_eye_frame_counts_;\n    std::vector<std::uint16_t> visual_detail_binocular_frame_counts_;\n    std::vector<float> visual_detail_eye_frame_response_;\n    std::vector<float> visual_world_current_;\n    std::vector<float> visual_world_prediction_mean_;\n    std::vector<float> visual_world_prediction_variance_;\n    std::vector<std::uint16_t> visual_world_prediction_observations_;\n    bool visual_world_prediction_valid_ = false;\n\n    EarlyVisionTelemetry early_vision_telemetry_{};\n'''
if old not in s: raise SystemExit('private visual state anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ---------------- brain_core.cpp ----------------
p = Path('src/brain_core.cpp')
s = p.read_text()
old = '''    } else {\n        visual_last_afferent_ms_.clear();\n        visual_last_afferent_response_.clear();\n    }\n    reset_early_vision_telemetry();\n}\n'''
new = '''    } else {\n        visual_last_afferent_ms_.clear();\n        visual_last_afferent_response_.clear();\n    }\n    configure_visual_detail_cortex();\n    reset_early_vision_telemetry();\n}\n'''
if old not in s: raise SystemExit('vision configure anchor missing')
s = s.replace(old, new, 1)

old = '''void Brain::reset_early_vision_telemetry() {\n    early_vision_telemetry_ = {};\n    early_vision_telemetry_.frame_started_ms = clock_.now_ms();\n}\n'''
new = '''void Brain::reset_early_vision_telemetry() {\n    early_vision_telemetry_ = {};\n    early_vision_telemetry_.frame_started_ms = clock_.now_ms();\n    reset_visual_detail_frame();\n}\n'''
if old not in s: raise SystemExit('telemetry reset anchor missing')
s = s.replace(old, new, 1)

old = '''void Brain::project_visual_afferent(const RetinalSpike& spike) {\n    if (!VisionSystem::is_high_res_afferent(spike.sensory_neuron)) {\n        stimulate(spike.sensory_neuron, 16.0F + 5.0F * spike.response);\n        return;\n    }\n\n    constexpr std::uint32_t plane = kV1Plane;\n'''
new = '''void Brain::project_visual_afferent(const RetinalSpike& spike) {\n    if (!VisionSystem::is_high_res_afferent(spike.sensory_neuron)) {\n        stimulate(spike.sensory_neuron, 16.0F + 5.0F * spike.response);\n        return;\n    }\n\n    // The grown detail cortex receives an eye-specific copy before the legacy\n    // binocular V1 convergence below. Thus no information has to be recovered\n    // from an already fused 48x48 representation.\n    project_visual_detail_afferent(spike);\n\n    constexpr std::uint32_t plane = kV1Plane;\n'''
if old not in s: raise SystemExit('afferent projection anchor missing')
s = s.replace(old, new, 1)

old = '''    growth_stages_.push_back(GrowthStage{old_neurons, cfg_.neurons, seed});\n    stats_.active_neurons = static_cast<std::uint32_t>(active_.size());\n}\n'''
new = '''    growth_stages_.push_back(GrowthStage{old_neurons, cfg_.neurons, seed});\n    configure_visual_detail_cortex();\n    stats_.active_neurons = static_cast<std::uint32_t>(active_.size());\n}\n'''
if old not in s: raise SystemExit('growth configure anchor missing')
s = s.replace(old, new, 1)

old = '''    if (is_v1_neuron(cfg_, neuron)) propagate_v1_to_simple(neuron);\n    else if (is_simple_neuron(cfg_, neuron)) propagate_simple_to_complex(neuron);\n    potentiate_recent_inputs(neuron);\n'''
new = '''    if (is_v1_neuron(cfg_, neuron)) propagate_v1_to_simple(neuron);\n    else if (is_simple_neuron(cfg_, neuron)) propagate_simple_to_complex(neuron);\n    propagate_visual_detail_spike(neuron);\n    potentiate_recent_inputs(neuron);\n'''
if old not in s: raise SystemExit('emit detail anchor missing')
s = s.replace(old, new, 1)

old = '''    if (is_v1_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_early_visual_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
new = '''    if (is_visual_detail_neuron(neuron)) {\n        // Direct retinotopic projections carry the dense visual stream. Keep\n        // only a small plastic tail into generic cortex so 250M random edges do\n        // not all fire for every retinal event.\n        end = std::min<std::uint64_t>(end, begin + 24ULL);\n    } else if (is_v1_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_early_visual_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
if s.count(old) < 2: raise SystemExit('expected emit/association fanout anchors missing')
s = s.replace(old, new, 1)
# Same cap in temporal structural association.
s = s.replace(old, new, 1)

old = '''        const float anatomical_threshold =\n            is_disparity_neuron(cfg_, neuron) ? -60.0F :\n            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -59.2F :\n            -50.0F;\n'''
new = '''        const float anatomical_threshold =\n            is_visual_detail_neuron(neuron) ? -59.6F :\n            is_disparity_neuron(cfg_, neuron) ? -60.0F :\n            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -59.2F :\n            -50.0F;\n'''
if old not in s: raise SystemExit('threshold anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ---------------- brain_experience.cpp ----------------
p = Path('src/brain_experience.cpp')
s = p.read_text()
old = '''    for (std::uint32_t t = 0; t < frame_ms; ++t) {\n        while (cursor < result.spikes.size() && result.spikes[cursor].offset_ms == t) {\n            project_visual_afferent(result.spikes[cursor++]);\n        }\n        tick();\n    }\n    auto recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n'''
new = '''    for (std::uint32_t t = 0; t < frame_ms; ++t) {\n        while (cursor < result.spikes.size() && result.spikes[cursor].offset_ms == t) {\n            project_visual_afferent(result.spikes[cursor++]);\n        }\n        tick();\n    }\n\n    // A grown cortex gets a short post-retinal settling phase. These are real\n    // subjective milliseconds in which gaze-stable feature and mismatch cells\n    // can spike and become part of the ongoing experience trace.\n    if (finalize_visual_detail_frame()) think(2);\n\n    auto recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n'''
if old not in s: raise SystemExit('visual finalize anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ---------------- visual_detail_cortex.cpp ----------------
visual = r'''#include "shisei/brain.hpp"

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
constexpr float kRootTwo = 1.41421356237F;
constexpr std::uint32_t kNoSpike = std::numeric_limits<std::uint32_t>::max();

std::uint32_t eye_begin(std::uint32_t base) noexcept { return base; }
std::uint32_t binocular_begin(std::uint32_t base) noexcept { return base + kEyeDetailCells; }
std::uint32_t world_begin(std::uint32_t base) noexcept {
    return binocular_begin(base) + kBinocularDetailCells;
}
std::uint32_t error_begin(std::uint32_t base) noexcept { return world_begin(base) + kWorldFeatureCells; }
std::uint32_t detail_end(std::uint32_t base) noexcept { return error_begin(base) + kPredictionErrorCells; }

float world_coord(std::uint32_t p, float gaze) noexcept {
    // Ganglion positions are samples of the foveated retinal mosaic. Efference
    // copy remaps them into a denser world-centred sheet. Small gaze shifts land
    // on different 96x96 cells, so multiple fixations can contribute genuine
    // temporal super-resolution rather than upscaling one 48x48 snapshot.
    const float receptor = (static_cast<float>(p) + 0.5F) * 4.0F;
    const float u = receptor / 192.0F * 2.0F - 1.0F;
    const float radius = std::abs(u);
    const float warped = radius > 1.0e-6F
        ? std::pow(std::min(radius, 1.0F), kFovealWarpPower)
        : 0.0F;
    const float signed_warp = u < 0.0F ? -warped : warped;
    return std::clamp(gaze + kVisualFieldRadius * signed_warp, 0.0F, 1.0F) *
           static_cast<float>(kWorldSide - 1U);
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
        visual_world_prediction_observations_.clear();
        visual_world_prediction_valid_ = false;
        return;
    }

    visual_detail_eye_frame_counts_.assign(kEyeDetailCells, 0U);
    visual_detail_binocular_frame_counts_.assign(kBinocularDetailCells, 0U);
    visual_detail_eye_frame_response_.assign(kEyeDetailCells, 0.0F);
    visual_world_current_.assign(kWorldFeatureCells, 0.0F);
    visual_world_prediction_mean_.assign(kWorldFeatureCells, 0.0F);
    visual_world_prediction_variance_.assign(kWorldFeatureCells, 0.0F);
    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);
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
        const float wx = world_coord(x, vision_.gaze_x());
        const float wy = world_coord(y, vision_.gaze_y());
        splat(coverage, wx, wy, 1.0F);

        for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
            const auto rel = ch * kDetailPlane + cell;
            const auto left = rel;
            const auto right = kDetailChannels * kDetailPlane + rel;
            const float binocular = static_cast<float>(visual_detail_binocular_frame_counts_[rel]);
            const float monocular_support = 0.18F * static_cast<float>(
                visual_detail_eye_frame_counts_[left] + visual_detail_eye_frame_counts_[right]);
            const float activity = std::sqrt(std::max(0.0F, binocular + monocular_support));
            if (activity <= 0.0F) continue;
            std::vector<float> tmp(kWorldPlane, 0.0F);
            splat(tmp, wx, wy, activity);
            const auto dst = static_cast<std::size_t>(ch) * kWorldPlane;
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
                visual_world_current_[dst + q] += tmp[q];
            }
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

    const auto world0 = world_begin(growth_base_neurons_);
    const auto error0 = error_begin(growth_base_neurons_);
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
                const float variance = visual_world_prediction_variance_[idx];
                const float sigma = std::sqrt(std::max(0.0025F, variance));
                const float tolerance = 0.115F + 1.45F * sigma;
                const float excess = std::max(0.0F, std::abs(current - mean) - tolerance);
                const float weight = ch < 6U ? 1.0F : 0.45F;
                position_error[q] += excess * weight;
                if (ch < 6U) position_fine_error[q] += excess;
            }

            if (obs == 0U) {
                visual_world_prediction_mean_[idx] = current;
                visual_world_prediction_variance_[idx] = 0.0025F;
                visual_world_prediction_observations_[idx] = 1U;
            } else {
                const float alpha = obs < 4U ? 0.12F : 0.055F;
                const float old_mean = visual_world_prediction_mean_[idx];
                const float delta = current - old_mean;
                visual_world_prediction_mean_[idx] = old_mean + alpha * delta;
                visual_world_prediction_variance_[idx] =
                    (1.0F - alpha) * visual_world_prediction_variance_[idx] + alpha * delta * delta;
                if (visual_world_prediction_observations_[idx] !=
                    std::numeric_limits<std::uint16_t>::max()) {
                    ++visual_world_prediction_observations_[idx];
                }
            }
        }
    }

    early_vision_telemetry_.prediction_error_energy = 0.0F;
    early_vision_telemetry_.fine_prediction_error_energy = 0.0F;
    if (had_prediction) {
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            const float e = position_error[q];
            early_vision_telemetry_.prediction_error_energy += e;
            early_vision_telemetry_.fine_prediction_error_energy += position_fine_error[q];
            if (e <= 0.24F) continue;
            early_vision_telemetry_.mismatch_world_cells.push_back(q);
            const auto target = error0 + q;
            const auto db = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
            const auto branch = static_cast<std::uint16_t>(q % cfg_.dendrites_per_neuron);
            dendrite_v_[db + branch] += 1.10F + 0.20F * std::min(2.0F, e);
            activate(target);
        }
    }

    visual_world_prediction_valid_ = visual_world_prediction_valid_ || had_prediction;
    return true;
}

} // namespace shisei
'''
Path('src/visual_detail_cortex.cpp').write_text(visual)

# ---------------- visual_detail_v3_probe.cpp ----------------
probe = r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: shisei_visual_detail_v3_probe <checkpoint>\n";
        return 2;
    }
    shisei::Brain brain(shisei::BrainConfig{});
    brain.load_checkpoint(std::filesystem::path(argv[1]));
    std::cout << "neurons=" << brain.config().neurons
              << " growth_base=" << brain.growth_base_neurons()
              << " growth_stages=" << brain.growth_stages().size()
              << " detail_enabled=" << (brain.visual_detail_cortex_enabled() ? 1 : 0)
              << " detail_begin=" << brain.visual_detail_cortex_begin()
              << " detail_end=" << brain.visual_detail_cortex_end()
              << " memories=" << brain.memory().size()
              << " subjective_ms=" << brain.clock().now_ms() << '\n';
    return brain.visual_detail_cortex_enabled() ? 0 : 3;
}
'''
Path('src/visual_detail_v3_probe.cpp').write_text(probe)

# ---------------- visual_detail_v3 test ----------------
test = r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <queue>
#include <vector>

namespace {

shisei::BrainConfig detail_cfg() {
    shisei::BrainConfig c;
    c.neurons = 100'000;
    c.fanout = 8;
    c.dendrites_per_neuron = 32;
    c.motor_exploration_permille = 0;
    c.structural_maintenance_samples = 64;
    c.structural_regrowth_attempts = 16;
    c.association_samples_per_pass = 16;
    return c;
}

shisei::RgbFrame base_pattern() {
    shisei::RgbFrame f;
    f.width = f.height = 192;
    f.pixels.resize(static_cast<std::size_t>(f.width) * f.height);
    for (std::uint32_t y = 0; y < f.height; ++y) {
        for (std::uint32_t x = 0; x < f.width; ++x) {
            const int radial = static_cast<int>(std::sqrt(
                static_cast<float>((static_cast<int>(x)-96)*(static_cast<int>(x)-96) +
                                   (static_cast<int>(y)-96)*(static_cast<int>(y)-96))));
            const int micro = static_cast<int>((x * 17U + y * 29U + (x/3U) * 11U + (y/5U) * 7U) % 37U);
            int lum = 92 + ((radial * 5 + micro * 3) % 118);
            if (((x/12U) + (y/10U)) % 5U == 0U) lum -= 24;
            lum = std::clamp(lum, 20, 235);
            const int rg = static_cast<int>((x * 3U + y * 5U) % 23U) - 11;
            f.pixels[static_cast<std::size_t>(y) * f.width + x] = shisei::Rgb8{
                static_cast<std::uint8_t>(std::clamp(lum + rg, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum - rg/2, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum + (micro%9)-4, 0, 255))};
        }
    }
    return f;
}

void patch(shisei::RgbFrame& f, int cx, int cy, int radius, int delta) {
    for (int y = cy-radius; y <= cy+radius; ++y) {
        for (int x = cx-radius; x <= cx+radius; ++x) {
            if (x < 0 || y < 0 || x >= static_cast<int>(f.width) || y >= static_cast<int>(f.height)) continue;
            auto& p = f.pixels[static_cast<std::size_t>(y) * f.width + static_cast<std::size_t>(x)];
            p.r = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.r) + delta, 0, 255));
            p.g = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.g) - delta/3, 0, 255));
            p.b = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.b) + delta/5, 0, 255));
        }
    }
}

int clusters(std::vector<std::uint32_t> cells) {
    constexpr int side = 96;
    std::sort(cells.begin(), cells.end());
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
    std::vector<unsigned char> present(side*side, 0), seen(side*side, 0);
    for (auto c : cells) if (c < static_cast<std::uint32_t>(side*side)) present[c] = 1;
    int count = 0;
    for (int root = 0; root < side*side; ++root) {
        if (!present[root] || seen[root]) continue;
        ++count;
        std::queue<int> q; q.push(root); seen[root] = 1;
        while (!q.empty()) {
            const int cur = q.front(); q.pop();
            const int x = cur % side, y = cur / side;
            for (int dy=-4; dy<=4; ++dy) for (int dx=-4; dx<=4; ++dx) {
                const int xx=x+dx, yy=y+dy;
                if (xx<0 || yy<0 || xx>=side || yy>=side) continue;
                const int n=yy*side+xx;
                if (present[n] && !seen[n]) { seen[n]=1; q.push(n); }
            }
        }
    }
    return count;
}

struct Observation {
    float energy = 0.0F;
    float fine = 0.0F;
    std::size_t mismatches = 0;
    int clusters = 0;
    std::size_t eye = 0;
    std::size_t bino = 0;
    std::size_t world = 0;
    std::size_t errors = 0;
};

Observation compare(const shisei::RgbFrame& expected, const shisei::RgbFrame& observed) {
    auto cfg = detail_cfg();
    shisei::Brain b(cfg);
    b.initialize();
    b.grow_to(250'000U);
    assert(b.config().neurons == 250'000U);
    assert(b.growth_base_neurons() == 100'000U);
    assert(b.visual_detail_cortex_enabled());
    assert(b.visual_detail_cortex_begin() == 100'000U);
    assert(b.visual_detail_cortex_end() == 238'240U);
    const auto motor = b.motor_begin_id();
    assert(motor == 95'904U);

    b.set_gaze(0.5F, 0.5F);
    b.present_visual_frame(expected, 70U, false);
    b.present_visual_frame(observed, 70U, false);
    assert(b.motor_begin_id() == motor);

    const auto& t = b.early_vision_telemetry();
    for (const auto n : t.eye_detail_cells) assert(n >= 100'000U && n < 136'864U);
    for (const auto n : t.binocular_detail_cells) assert(n >= 136'864U && n < 155'296U);
    for (const auto n : t.world_feature_cells) assert(n >= 155'296U && n < 229'024U);
    for (const auto n : t.prediction_error_cells) assert(n >= 229'024U && n < 238'240U);

    return Observation{t.prediction_error_energy,
                       t.fine_prediction_error_energy,
                       t.mismatch_world_cells.size(),
                       clusters(t.mismatch_world_cells),
                       t.eye_detail_cells.size(),
                       t.binocular_detail_cells.size(),
                       t.world_feature_cells.size(),
                       t.prediction_error_cells.size()};
}

} // namespace

int main() {
    const auto base = base_pattern();

    auto near = base;
    patch(near, 95, 88, 3, 38);
    patch(near, 106, 102, 2, -34);

    const auto same = compare(base, base);
    const auto twin = compare(base, near);
    std::cout << "near_twin same_energy=" << same.energy
              << " twin_energy=" << twin.energy
              << " same_fine=" << same.fine
              << " twin_fine=" << twin.fine
              << " same_mismatch=" << same.mismatches
              << " twin_mismatch=" << twin.mismatches << '\n';

    assert(same.eye > 0 && same.bino > 0 && same.world > 0);
    assert(twin.eye > 0 && twin.bino > 0 && twin.world > 0);
    assert(twin.fine > same.fine * 1.22F + 0.05F);
    assert(twin.energy > same.energy * 1.18F + 0.05F);

    auto changed = base;
    const std::array<std::array<int,3>,5> edits{{
        {{72,76,42}}, {{92,72,-46}}, {{113,91,48}}, {{79,112,-44}}, {{111,116,46}}
    }};
    for (const auto& e : edits) patch(changed, e[0], e[1], 3, e[2]);

    const auto control = compare(base, base);
    const auto diff = compare(base, changed);
    std::cout << "local_change control_cells=" << control.mismatches
              << " control_clusters=" << control.clusters
              << " control_energy=" << control.energy
              << " changed_cells=" << diff.mismatches
              << " changed_clusters=" << diff.clusters
              << " changed_energy=" << diff.energy
              << " error_spikes=" << diff.errors << '\n';

    assert(control.clusters <= 3);
    assert(diff.clusters >= 5 && diff.clusters <= 9);
    assert(diff.energy > control.energy * 1.35F + 0.10F);
    assert(diff.errors > 0);

    std::cout << "visual_detail_v3 ok\n";
}
'''
Path('tests/visual_detail_v3.cpp').write_text(test)

# ---------------- CMake ----------------
p = Path('CMakeLists.txt')
s = p.read_text()
old = '''    src/checkpoint.cpp\n    src/vision.cpp\n)\n'''
new = '''    src/checkpoint.cpp\n    src/vision.cpp\n    src/visual_detail_cortex.cpp\n)\n'''
if old not in s: raise SystemExit('core source anchor missing')
s = s.replace(old, new, 1)
old = '''add_executable(shisei_growth_probe src/growth_probe.cpp)\ntarget_link_libraries(shisei_growth_probe PRIVATE shisei_core)\n'''
new = '''add_executable(shisei_growth_probe src/growth_probe.cpp)\ntarget_link_libraries(shisei_growth_probe PRIVATE shisei_core)\nadd_executable(shisei_visual_detail_v3_probe src/visual_detail_v3_probe.cpp)\ntarget_link_libraries(shisei_visual_detail_v3_probe PRIVATE shisei_core)\n'''
if old not in s: raise SystemExit('probe CMake anchor missing')
s = s.replace(old, new, 1)
old = 'foreach(test_name smoke development sensorimotor sensorimotor_scale motor_repertoire episodic_binding temporal_episode interference_recall vision vision_state vision_v4 early_visual_cortex developmental_growth)'
new = 'foreach(test_name smoke development sensorimotor sensorimotor_scale motor_repertoire episodic_binding temporal_episode interference_recall vision vision_state vision_v4 early_visual_cortex developmental_growth visual_detail_v3)'
if old not in s: raise SystemExit('test list anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

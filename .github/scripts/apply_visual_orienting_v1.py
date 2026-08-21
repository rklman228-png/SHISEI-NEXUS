from pathlib import Path

# Materialize Visual Orienting Attention v1.
# Generic mechanism only: prediction innovation can recruit existing elementary
# eye-motor populations. No object, face, identity, category or target label is
# available to the mechanism.

# --- Telemetry + transient orienting state ---------------------------------
h = Path('include/shisei/brain.hpp')
s = h.read_text()
telemetry_anchor = '''    std::vector<float> frame_world_orientation_energy;\n    bool visual_recall_hit = false;\n'''
telemetry_repl = '''    std::vector<float> frame_world_orientation_energy;\n\n    // Generic orienting telemetry. The target is a transient world-space\n    // centroid of visual prediction innovation, not an object/category label.\n    float orienting_novelty_energy = 0.0F;\n    float orienting_peak_innovation = 0.0F;\n    float orienting_target_x = 0.5F;\n    float orienting_target_y = 0.5F;\n    std::array<float, 4> orienting_direction_drive{};\n    bool orienting_target_valid = false;\n    bool orienting_motor_recruited = false;\n\n    bool visual_recall_hit = false;\n'''
if 'orienting_novelty_energy' not in s:
    if telemetry_anchor not in s: raise SystemExit('telemetry anchor missing')
    s = s.replace(telemetry_anchor, telemetry_repl, 1)

state_anchor = '''    std::uint32_t visual_scan_fixations_ = 0;\n    bool visual_scan_valid_ = false;\n\n    EarlyVisionTelemetry early_vision_telemetry_{};\n'''
state_repl = '''    std::uint32_t visual_scan_fixations_ = 0;\n    bool visual_scan_valid_ = false;\n\n    // Short-lived superior-colliculus-like orienting goal. It survives a few\n    // fixations so elementary eye muscles can approach a novel location, but it\n    // is not autobiographical state and is deliberately not checkpointed.\n    float visual_orient_target_x_ = 0.5F;\n    float visual_orient_target_y_ = 0.5F;\n    float visual_orient_strength_ = 0.0F;\n    std::uint64_t visual_orient_until_ms_ = 0;\n    bool visual_orient_valid_ = false;\n\n    EarlyVisionTelemetry early_vision_telemetry_{};\n'''
if 'visual_orient_target_x_' not in s:
    if state_anchor not in s: raise SystemExit('orient state anchor missing')
    s = s.replace(state_anchor, state_repl, 1)
h.write_text(s)

# --- Visual innovation -> ordinary oculomotor population ------------------
p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

disabled_anchor = '''        visual_scan_fixations_ = 0;\n        visual_scan_valid_ = false;\n        visual_world_prediction_valid_ = false;\n        return;\n'''
disabled_repl = '''        visual_scan_fixations_ = 0;\n        visual_scan_valid_ = false;\n        visual_orient_target_x_ = 0.5F;\n        visual_orient_target_y_ = 0.5F;\n        visual_orient_strength_ = 0.0F;\n        visual_orient_until_ms_ = 0;\n        visual_orient_valid_ = false;\n        visual_world_prediction_valid_ = false;\n        return;\n'''
if 'visual_orient_until_ms_ = 0;' not in s:
    if disabled_anchor not in s: raise SystemExit('disabled orient reset anchor missing')
    s = s.replace(disabled_anchor, disabled_repl, 1)

enabled_anchor = '''    visual_scan_fixations_ = 0;\n    visual_scan_valid_ = false;\n    visual_world_prediction_valid_ = false;\n}\n\nvoid Brain::reset_visual_detail_frame()'''
enabled_repl = '''    visual_scan_fixations_ = 0;\n    visual_scan_valid_ = false;\n    visual_orient_target_x_ = 0.5F;\n    visual_orient_target_y_ = 0.5F;\n    visual_orient_strength_ = 0.0F;\n    visual_orient_until_ms_ = 0;\n    visual_orient_valid_ = false;\n    visual_world_prediction_valid_ = false;\n}\n\nvoid Brain::reset_visual_detail_frame()'''
if s.count('visual_orient_until_ms_ = 0;') < 2:
    if enabled_anchor not in s: raise SystemExit('enabled orient reset anchor missing')
    s = s.replace(enabled_anchor, enabled_repl, 1)

end_anchor = '''    visual_world_prediction_valid_ = visual_world_prediction_valid_ || had_prediction;\n    return true;\n}\n'''
orient_block = r'''    // Visual orienting attention v1. Use only the generic prediction-innovation
    // sheet already computed above. A spatially concentrated novel residual can
    // establish a short-lived world-space orienting goal. The goal then recruits
    // one of the four pre-existing elementary eye-muscle populations; gaze still
    // moves through the ordinary oculomotor decoder rather than being teleported
    // here. This is analogous to a primitive superior-colliculus orienting
    // reflex, not a semantic detector.
    early_vision_telemetry_.orienting_novelty_energy = 0.0F;
    early_vision_telemetry_.orienting_peak_innovation = 0.0F;
    early_vision_telemetry_.orienting_target_x = visual_orient_target_x_;
    early_vision_telemetry_.orienting_target_y = visual_orient_target_y_;
    early_vision_telemetry_.orienting_direction_drive.fill(0.0F);
    early_vision_telemetry_.orienting_target_valid = visual_orient_valid_;
    early_vision_telemetry_.orienting_motor_recruited = false;

    const auto orient_now = clock_.now_ms();
    if (visual_orient_valid_ && orient_now > visual_orient_until_ms_) {
        visual_orient_valid_ = false;
        visual_orient_strength_ = 0.0F;
    }

    if (had_prediction &&
        early_vision_telemetry_.prediction_innovation_field.size() == kWorldPlane) {
        float peak = 0.0F;
        std::uint32_t peak_q = 0U;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            const float v = early_vision_telemetry_.prediction_innovation_field[q];
            if (v > peak) { peak = v; peak_q = q; }
        }
        early_vision_telemetry_.orienting_peak_innovation = peak;

        // Integrate only the local innovation cloud around the strongest point.
        // Widespread adaptation or global illumination residuals therefore do
        // not acquire an arbitrary directional meaning from a distant tail.
        if (peak >= 0.22F) {
            const int px = static_cast<int>(peak_q % kWorldSide);
            const int py = static_cast<int>(peak_q / kWorldSide);
            const float cutoff = std::max(0.12F, peak * 0.45F);
            float energy = 0.0F, wx = 0.0F, wy = 0.0F;
            std::uint32_t support = 0U;
            constexpr int radius = 10;
            for (int dy = -radius; dy <= radius; ++dy) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    const int x = px + dx, y = py + dy;
                    if (x < 0 || y < 0 || x >= static_cast<int>(kWorldSide) ||
                        y >= static_cast<int>(kWorldSide)) continue;
                    const auto q = static_cast<std::uint32_t>(y) * kWorldSide +
                                   static_cast<std::uint32_t>(x);
                    const float raw = early_vision_telemetry_.prediction_innovation_field[q];
                    const float w = std::max(0.0F, raw - cutoff);
                    if (w <= 0.0F) continue;
                    energy += w;
                    wx += w * static_cast<float>(x);
                    wy += w * static_cast<float>(y);
                    ++support;
                }
            }
            early_vision_telemetry_.orienting_novelty_energy = energy;
            if (support >= 3U && energy >= 0.45F) {
                const float tx = std::clamp(
                    wx / energy / static_cast<float>(kWorldSide - 1U), 0.0F, 1.0F);
                const float ty = std::clamp(
                    wy / energy / static_cast<float>(kWorldSide - 1U), 0.0F, 1.0F);
                const float gx = vision_.gaze_x(), gy = vision_.gaze_y();
                const float dx = tx - gx, dy = ty - gy;
                const float distance = std::sqrt(dx * dx + dy * dy);
                if (distance >= 0.035F) {
                    visual_orient_target_x_ = tx;
                    visual_orient_target_y_ = ty;
                    visual_orient_strength_ = peak;
                    visual_orient_until_ms_ = orient_now + 420ULL;
                    visual_orient_valid_ = true;
                }
            }
        }
    }

    if (visual_orient_valid_) {
        const float dx = visual_orient_target_x_ - vision_.gaze_x();
        const float dy = visual_orient_target_y_ - vision_.gaze_y();
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance < 0.030F) {
            visual_orient_valid_ = false;
            visual_orient_strength_ = 0.0F;
        } else if (oculomotor_count() >= 4U) {
            const std::uint8_t direction = std::abs(dx) >= std::abs(dy)
                ? static_cast<std::uint8_t>(dx < 0.0F ? 0U : 1U)
                : static_cast<std::uint8_t>(dy < 0.0F ? 2U : 3U);
            const float axis_distance = (direction < 2U) ? std::abs(dx) : std::abs(dy);
            const float normalized_drive = std::clamp(
                axis_distance / 0.20F, 0.0F, 1.0F) *
                std::clamp(visual_orient_strength_ / 1.25F, 0.20F, 1.0F);
            early_vision_telemetry_.orienting_direction_drive[direction] = normalized_drive;

            // Recruit several dendritic branches of each muscle neuron. This is
            // the same kind of population event used by spontaneous motor
            // exploration, but its cause is the current visual innovation.
            const auto [first, last] = oculomotor_channel(direction);
            const auto branches = std::min<std::uint16_t>(3U, cfg_.dendrites_per_neuron);
            for (auto n = first; n < last; ++n) {
                const auto base = static_cast<std::size_t>(n) * cfg_.dendrites_per_neuron;
                for (std::uint16_t k = 0; k < branches; ++k) {
                    const auto branch = static_cast<std::uint16_t>(
                        (n + static_cast<std::uint32_t>(k) * 7U +
                         static_cast<std::uint32_t>(direction) * 3U) %
                        cfg_.dendrites_per_neuron);
                    dendrite_v_[base + branch] += 1.55F;
                }
                activate(n);
            }
            early_vision_telemetry_.orienting_motor_recruited = first < last;
        }
    }

    early_vision_telemetry_.orienting_target_x = visual_orient_target_x_;
    early_vision_telemetry_.orienting_target_y = visual_orient_target_y_;
    early_vision_telemetry_.orienting_target_valid = visual_orient_valid_;

    visual_world_prediction_valid_ = visual_world_prediction_valid_ || had_prediction;
    return true;
}
'''
if 'Visual orienting attention v1.' not in s:
    if end_anchor not in s: raise SystemExit('finalize orienting anchor missing')
    s = s.replace(end_anchor, orient_block, 1)
p.write_text(s)

# --- Regression ------------------------------------------------------------
test = r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>

namespace {

shisei::BrainConfig cfg() {
    shisei::BrainConfig c;
    c.neurons = 100'000;
    c.fanout = 8;
    c.dendrites_per_neuron = 32;
    c.motor_exploration_permille = 0;
    c.structural_maintenance_samples = 32;
    c.structural_regrowth_attempts = 8;
    c.association_samples_per_pass = 8;
    return c;
}

shisei::RgbFrame neutral_scene() {
    shisei::RgbFrame f;
    f.width = f.height = 192;
    f.pixels.resize(static_cast<std::size_t>(f.width) * f.height);
    for (std::uint32_t y = 0; y < f.height; ++y) {
        for (std::uint32_t x = 0; x < f.width; ++x) {
            const int texture = static_cast<int>((x * 17U + y * 11U + (x / 7U) * 5U) % 19U) - 9;
            const int lum = std::clamp(126 + texture, 0, 255);
            f.pixels[static_cast<std::size_t>(y) * f.width + x] = shisei::Rgb8{
                static_cast<std::uint8_t>(lum), static_cast<std::uint8_t>(lum),
                static_cast<std::uint8_t>(lum)};
        }
    }
    return f;
}

void add_novel_patch(shisei::RgbFrame& f, int cx) {
    for (int y = 78; y <= 114; ++y) {
        for (int x = cx - 14; x <= cx + 14; ++x) {
            if (x < 0 || x >= static_cast<int>(f.width)) continue;
            auto& p = f.pixels[static_cast<std::size_t>(y) * f.width + static_cast<std::size_t>(x)];
            const bool stripe = ((x + y) & 3) < 2;
            p = stripe ? shisei::Rgb8{232, 54, 48} : shisei::Rgb8{42, 188, 224};
        }
    }
}

struct Outcome {
    float before_x = 0.5F;
    float after_x = 0.5F;
    float target_x = 0.5F;
    float peak = 0.0F;
    float energy = 0.0F;
    std::array<float,4> drive{};
    bool recruited = false;
};

Outcome run_patch(int patch_x) {
    shisei::Brain b(cfg());
    b.initialize();
    b.grow_to(250'000U);
    b.grow_to(259'216U);
    b.set_gaze(0.5F, 0.5F);

    const auto base = neutral_scene();
    // One frame initializes prediction; the second lets repeatable retinal
    // adaptation become part of the generic residual baseline.
    b.present_visual_frame(base, 48U, false);
    b.present_visual_frame(base, 48U, false);

    auto changed = base;
    add_novel_patch(changed, patch_x);
    const float before = b.vision().gaze_x();
    b.present_visual_frame(changed, 48U, false);
    const auto t = b.early_vision_telemetry();
    b.think(24U); // allow any accumulated eye-motor votes to reach their decoder window

    return {before, b.vision().gaze_x(), t.orienting_target_x,
            t.orienting_peak_innovation, t.orienting_novelty_energy,
            t.orienting_direction_drive, t.orienting_motor_recruited};
}

} // namespace

int main() {
    const auto right = run_patch(146);
    const auto left = run_patch(46);

    std::cout << "orient_right before=" << right.before_x
              << " after=" << right.after_x
              << " target=" << right.target_x
              << " peak=" << right.peak
              << " energy=" << right.energy
              << " drive_l=" << right.drive[0]
              << " drive_r=" << right.drive[1]
              << " recruited=" << right.recruited << '\n';
    std::cout << "orient_left before=" << left.before_x
              << " after=" << left.after_x
              << " target=" << left.target_x
              << " peak=" << left.peak
              << " energy=" << left.energy
              << " drive_l=" << left.drive[0]
              << " drive_r=" << left.drive[1]
              << " recruited=" << left.recruited << '\n';

    assert(right.peak > 0.22F && left.peak > 0.22F);
    assert(right.energy > 0.45F && left.energy > 0.45F);
    assert(right.target_x > right.before_x + 0.04F);
    assert(left.target_x < left.before_x - 0.04F);
    assert(right.recruited && left.recruited);
    assert(right.drive[1] > right.drive[0]);
    assert(left.drive[0] > left.drive[1]);
    assert(right.after_x > right.before_x + 0.02F);
    assert(left.after_x < left.before_x - 0.02F);

    std::cout << "visual_orienting_attention_v1 ok\n";
}
'''
Path('tests/visual_attention.cpp').write_text(test)

cm = Path('CMakeLists.txt')
s = cm.read_text()
s = s.replace('project(ShiseiBrain VERSION 2.2.0 LANGUAGES CXX)',
              'project(ShiseiBrain VERSION 2.3.0 LANGUAGES CXX)')
old = 'developmental_growth visual_detail_v3 active_vision)'
if old in s:
    s = s.replace(old, 'developmental_growth visual_detail_v3 active_vision visual_attention)', 1)
elif 'visual_attention)' not in s:
    raise SystemExit('CMake test-list anchor missing')
cm.write_text(s)

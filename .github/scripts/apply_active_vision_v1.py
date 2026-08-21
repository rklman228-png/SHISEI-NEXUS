from pathlib import Path

# Materialize Active Vision v1 on top of Visual Detail Cortex v3.
# The pathway stays generic: no face/object/identity labels, landmarks or target answers.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'scan_cue_cells' not in s:
    anchor = '    std::vector<float> prediction_innovation_field;\n'
    repl = anchor + '''\n    // Gaze-stable multi-fixation working trace. These are ordinary world-feature\n    // neuron IDs selected from what the retina/cortex actually activated; no\n    // object, face, identity or landmark label is stored here.\n    std::vector<std::uint32_t> scan_cue_cells;\n    std::uint32_t scan_fixations = 0;\n    float scan_retained_energy = 0.0F;\n    bool visual_recall_hit = false;\n    float visual_recall_similarity = 0.0F;\n'''
    if anchor not in s: raise SystemExit('telemetry anchor missing')
    s = s.replace(anchor, repl, 1)

    anchor = '''    std::vector<std::uint16_t> visual_world_prediction_observations_;\n    bool visual_world_prediction_valid_ = false;\n'''
    repl = anchor + '''\n\n    // Short-lived visual working memory across saccades. This state is\n    // intentionally transient: autobiographical persistence lives in the\n    // ordinary episodic memory/synapses, while a current scan is rebuilt from\n    // fresh retinal input after reload.\n    std::vector<float> visual_scan_trace_;\n    std::vector<std::uint16_t> visual_scan_observations_;\n    std::uint64_t visual_scan_last_fixation_ms_ = 0;\n    float visual_scan_last_gaze_x_ = 0.5F;\n    float visual_scan_last_gaze_y_ = 0.5F;\n    std::uint32_t visual_scan_fixations_ = 0;\n    bool visual_scan_valid_ = false;\n'''
    if anchor not in s: raise SystemExit('scan state anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
if 'visual_scan_trace_.clear()' not in s:
    anchor = '''        visual_world_prediction_observations_.clear();\n        visual_world_prediction_valid_ = false;\n        return;\n'''
    repl = '''        visual_world_prediction_observations_.clear();\n        visual_scan_trace_.clear();\n        visual_scan_observations_.clear();\n        visual_scan_last_fixation_ms_ = 0;\n        visual_scan_last_gaze_x_ = 0.5F;\n        visual_scan_last_gaze_y_ = 0.5F;\n        visual_scan_fixations_ = 0;\n        visual_scan_valid_ = false;\n        visual_world_prediction_valid_ = false;\n        return;\n'''
    if anchor not in s: raise SystemExit('disabled configure anchor missing')
    s = s.replace(anchor, repl, 1)

    anchor = '''    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);\n    visual_world_prediction_valid_ = false;\n}\n'''
    repl = '''    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);\n    visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);\n    visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n    visual_scan_last_fixation_ms_ = 0;\n    visual_scan_last_gaze_x_ = vision_.gaze_x();\n    visual_scan_last_gaze_y_ = vision_.gaze_y();\n    visual_scan_fixations_ = 0;\n    visual_scan_valid_ = false;\n    visual_world_prediction_valid_ = false;\n}\n'''
    if anchor not in s: raise SystemExit('enabled configure anchor missing')
    s = s.replace(anchor, repl, 1)

    anchor = '''    const auto world0 = world_begin(growth_base_neurons_);\n    const auto error0 = error_begin(growth_base_neurons_);\n    std::vector<float> position_error(kWorldPlane, 0.0F);\n'''
    insert = '''    const auto world0 = world_begin(growth_base_neurons_);\n    const auto error0 = error_begin(growth_base_neurons_);\n\n    // Active Vision v1: retain a short gaze-stable feature trace across nearby\n    // fixations. The same world coordinates are used regardless of eye pose, so\n    // a foveal sample acquired after a saccade can complement an earlier one.\n    // A long gap or a large discontinuous gaze jump starts a new scan.\n    const auto scan_now = clock_.now_ms();\n    const auto scan_gap = visual_scan_valid_ && scan_now >= visual_scan_last_fixation_ms_\n        ? scan_now - visual_scan_last_fixation_ms_ : 0ULL;\n    const float scan_dx = vision_.gaze_x() - visual_scan_last_gaze_x_;\n    const float scan_dy = vision_.gaze_y() - visual_scan_last_gaze_y_;\n    const float scan_gaze_jump = std::sqrt(scan_dx * scan_dx + scan_dy * scan_dy);\n    const bool continue_scan = visual_scan_valid_ && scan_gap <= 320ULL && scan_gaze_jump <= 0.22F &&\n        visual_scan_trace_.size() == kWorldFeatureCells &&\n        visual_scan_observations_.size() == kWorldFeatureCells;\n\n    if (!continue_scan) {\n        visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);\n        visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n        visual_scan_fixations_ = 1U;\n    } else {\n        const float retention = std::exp(-static_cast<float>(scan_gap) / 900.0F);\n        for (auto& v : visual_scan_trace_) v *= retention;\n        if (scan_gaze_jump > 0.008F &&\n            visual_scan_fixations_ != std::numeric_limits<std::uint32_t>::max()) {\n            ++visual_scan_fixations_;\n        }\n        if (visual_scan_fixations_ == 0U) visual_scan_fixations_ = 1U;\n    }\n\n    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {\n        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n            if (coverage[q] < 0.025F) continue;\n            const auto idx = off + q;\n            const float sample = std::abs(visual_world_current_[idx]);\n            if (sample <= 0.10F) continue;\n            visual_scan_trace_[idx] = std::max(visual_scan_trace_[idx], sample);\n            auto& observations = visual_scan_observations_[idx];\n            if (observations != std::numeric_limits<std::uint16_t>::max()) ++observations;\n        }\n    }\n\n    visual_scan_last_fixation_ms_ = scan_now;\n    visual_scan_last_gaze_x_ = vision_.gaze_x();\n    visual_scan_last_gaze_y_ = vision_.gaze_y();\n    visual_scan_valid_ = true;\n    early_vision_telemetry_.scan_fixations = visual_scan_fixations_;\n    early_vision_telemetry_.scan_retained_energy = 0.0F;\n    early_vision_telemetry_.scan_cue_cells.clear();\n    early_vision_telemetry_.scan_cue_cells.reserve(192U);\n\n    // Episodic memory can currently retain 192 cue cells. Balance that finite\n    // bandwidth across retinal pathways instead of letting luminance alone win:\n    // 28 samples from each static pathway and 12 from each motion pathway.\n    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {\n        const std::uint32_t budget = ch < 6U ? 28U : 12U;\n        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;\n        std::vector<std::pair<float, std::uint32_t>> candidates;\n        candidates.reserve(kWorldPlane);\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n            const auto idx = off + q;\n            const float v = visual_scan_trace_[idx];\n            if (v <= 0.16F) continue;\n            const float seen = static_cast<float>(std::min<std::uint16_t>(8U, visual_scan_observations_[idx]));\n            const float score = v * (1.0F + 0.025F * seen);\n            candidates.emplace_back(score, q);\n        }\n        std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {\n            if (std::abs(a.first - b.first) > 1.0e-6F) return a.first > b.first;\n            return a.second < b.second;\n        });\n        const auto take = std::min<std::size_t>(budget, candidates.size());\n        for (std::size_t i = 0; i < take; ++i) {\n            const auto q = candidates[i].second;\n            early_vision_telemetry_.scan_cue_cells.push_back(\n                world0 + static_cast<std::uint32_t>(off + q));\n            early_vision_telemetry_.scan_retained_energy += candidates[i].first;\n        }\n    }\n    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n              early_vision_telemetry_.scan_cue_cells.end());\n\n    std::vector<float> position_error(kWorldPlane, 0.0F);\n'''
    if anchor not in s: raise SystemExit('world/error anchor missing')
    s = s.replace(anchor, insert, 1)
    p.write_text(s)

p = Path('src/brain_experience.cpp')
s = p.read_text()
if 'scan_cue = early_vision_telemetry_.scan_cue_cells' not in s:
    old = '''    auto recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n    if (!recalled.episode && high_res && !legacy.active_afferents.empty()) {\n        recalled = memory_.recall(clock_.now_ms(), legacy.active_afferents);\n    }\n    if (recalled.episode) {\n        replay_episode(*recalled.episode, 3.0F, recalled.matched_offset_ms);\n        think(8);\n    }\n    remember_experience(result.active_afferents);\n    recording_experience_ = false;\n    return result;\n'''
    new = '''    // Prefer the gaze-stable multi-fixation cortical cue for new visual\n    // memories. Legacy retinal cues remain a compatibility fallback so Shisei\n    // can still retrieve experiences lived before Active Vision v1 existed.\n    const auto& scan_cue = early_vision_telemetry_.scan_cue_cells;\n    Recall recalled;\n    if (!scan_cue.empty()) recalled = memory_.recall(clock_.now_ms(), scan_cue);\n    if (!recalled.episode) recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n    if (!recalled.episode && high_res && !legacy.active_afferents.empty()) {\n        recalled = memory_.recall(clock_.now_ms(), legacy.active_afferents);\n    }\n    early_vision_telemetry_.visual_recall_hit = recalled.episode != nullptr;\n    early_vision_telemetry_.visual_recall_similarity = recalled.similarity;\n    if (recalled.episode) {\n        replay_episode(*recalled.episode, 3.0F, recalled.matched_offset_ms);\n        think(8);\n    }\n    if (!scan_cue.empty()) remember_experience(scan_cue);\n    else remember_experience(result.active_afferents);\n    recording_experience_ = false;\n    return result;\n'''
    if old not in s: raise SystemExit('visual memory block anchor missing')
    s = s.replace(old, new, 1)
    p.write_text(s)

p = Path('CMakeLists.txt')
s = p.read_text()
s = s.replace('project(ShiseiBrain VERSION 2.1.0 LANGUAGES CXX)',
              'project(ShiseiBrain VERSION 2.2.0 LANGUAGES CXX)')
old = 'developmental_growth visual_detail_v3)'
if old in s:
    s = s.replace(old, 'developmental_growth visual_detail_v3 active_vision)', 1)
p.write_text(s)

Path('tests/active_vision.cpp').write_text(r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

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

shisei::RgbFrame portrait_like() {
    shisei::RgbFrame f;
    f.width = f.height = 192;
    f.pixels.resize(static_cast<std::size_t>(f.width) * f.height);
    for (std::uint32_t y = 0; y < f.height; ++y) {
        for (std::uint32_t x = 0; x < f.width; ++x) {
            const float dx = (static_cast<float>(x) - 96.0F) / 68.0F;
            const float dy = (static_cast<float>(y) - 96.0F) / 84.0F;
            const float r2 = dx*dx + dy*dy;
            int lum = r2 < 1.0F ? 166 : 104;
            lum += static_cast<int>((x * 11U + y * 7U + (x/5U)*13U + (y/3U)*5U) % 29U) - 14;
            if ((x > 55U && x < 86U && y > 70U && y < 82U) ||
                (x > 106U && x < 137U && y > 70U && y < 82U)) lum -= 42;
            if (x > 91U && x < 101U && y > 82U && y < 119U) lum -= 15;
            if (y > 126U && y < 133U && x > 72U && x < 120U) lum -= 34;
            const int warm = r2 < 1.0F ? 14 : 0;
            f.pixels[static_cast<std::size_t>(y) * f.width + x] = shisei::Rgb8{
                static_cast<std::uint8_t>(std::clamp(lum + warm, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum + 2, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum - warm/2, 0, 255))};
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
            p.g = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.g) - delta/4, 0, 255));
            p.b = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.b) + delta/6, 0, 255));
        }
    }
}

float dice(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {
    std::sort(a.begin(), a.end()); a.erase(std::unique(a.begin(), a.end()), a.end());
    std::sort(b.begin(), b.end()); b.erase(std::unique(b.begin(), b.end()), b.end());
    std::size_t i=0,j=0,common=0;
    while (i<a.size() && j<b.size()) {
        if (a[i]==b[j]) { ++common; ++i; ++j; }
        else if (a[i]<b[j]) ++i;
        else ++j;
    }
    if (a.empty() || b.empty()) return 0.0F;
    return static_cast<float>(2.0 * static_cast<double>(common) /
                              static_cast<double>(a.size()+b.size()));
}

struct ScanResult {
    std::vector<std::uint32_t> cue;
    std::uint32_t fixations = 0;
    float retained = 0.0F;
    std::size_t cue_trace = 0;
};

ScanResult scan(const shisei::RgbFrame& frame,
                const std::array<std::array<float,2>,5>& gazes) {
    shisei::Brain b(cfg());
    b.initialize();
    b.grow_to(250'000U);
    assert(b.visual_detail_cortex_enabled());
    assert(b.motor_begin_id() == 95'904U);

    for (const auto& g : gazes) {
        b.set_gaze(g[0], g[1]);
        b.present_visual_frame(frame, 52U, false);
    }
    const auto& t = b.early_vision_telemetry();
    assert(t.scan_fixations >= 5U);
    assert(t.scan_cue_cells.size() > 80U && t.scan_cue_cells.size() <= 192U);
    for (const auto n : t.scan_cue_cells) assert(n >= 155'296U && n < 229'024U);
    assert(!b.memory().episodes().empty());
    const auto& e = b.memory().episodes().back();
    assert(!e.cue.empty());
    assert(!e.cue_trace.empty());
    return {t.scan_cue_cells, t.scan_fixations, t.scan_retained_energy, e.cue_trace.size()};
}

} // namespace

int main() {
    const auto base = portrait_like();
    auto twin = base;
    // Five small local differences, deliberately distributed across likely
    // fixation regions. The brain receives only pixels/retinal activity; these
    // coordinates and the fact this is a "twin" exist only in the test harness.
    patch(twin, 68, 76, 2, 28);
    patch(twin, 122, 78, 2, -30);
    patch(twin, 96, 103, 2, 25);
    patch(twin, 78, 128, 2, -27);
    patch(twin, 114, 130, 2, 29);

    const std::array<std::array<float,2>,5> order_a{{
        {{0.36F,0.40F}}, {{0.64F,0.40F}}, {{0.50F,0.52F}}, {{0.40F,0.66F}}, {{0.60F,0.66F}}
    }};
    const std::array<std::array<float,2>,5> order_b{{
        {{0.60F,0.66F}}, {{0.40F,0.66F}}, {{0.50F,0.52F}}, {{0.64F,0.40F}}, {{0.36F,0.40F}}
    }};

    const auto a = scan(base, order_a);
    const auto reordered = scan(base, order_b);
    const auto near = scan(twin, order_a);
    const float same_order_invariant = dice(a.cue, reordered.cue);
    const float near_twin_overlap = dice(a.cue, near.cue);

    std::cout << "active_scan cue=" << a.cue.size()
              << " fixations=" << a.fixations
              << " retained=" << a.retained
              << " cue_trace=" << a.cue_trace
              << " reorder_dice=" << same_order_invariant
              << " near_twin_dice=" << near_twin_overlap << '\n';

    // Structural requirements are hard from the first run. The discrimination
    // margin is printed diagnostically first and tightened after observing the
    // real model rather than choosing a number to fit an assumption.
    assert(a.fixations >= 5U);
    assert(a.cue.size() <= 192U);
    assert(a.cue_trace >= a.cue.size());
    assert(same_order_invariant > 0.35F);
    assert(a.cue != near.cue);

    // A gap longer than the scan horizon must start a new current percept while
    // leaving episodic memory intact.
    shisei::Brain reset(cfg());
    reset.initialize();
    reset.grow_to(250'000U);
    reset.set_gaze(0.36F, 0.40F);
    reset.present_visual_frame(base, 52U, false);
    reset.set_gaze(0.64F, 0.40F);
    reset.present_visual_frame(base, 52U, false);
    assert(reset.early_vision_telemetry().scan_fixations >= 2U);
    const auto memories_before = reset.memory().size();
    reset.think(360U);
    reset.set_gaze(0.50F, 0.52F);
    reset.present_visual_frame(base, 52U, false);
    assert(reset.early_vision_telemetry().scan_fixations == 1U);
    assert(reset.memory().size() >= memories_before);

    std::cout << "active_vision_v1 ok\n";
}
''')

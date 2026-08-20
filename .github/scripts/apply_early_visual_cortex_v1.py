from pathlib import Path

# ---- brain.hpp -------------------------------------------------------------
p = Path('include/shisei/brain.hpp')
s = p.read_text()

anchor = '''struct EyeMotorTelemetry {\n    std::uint64_t decoded_at_ms = 0;\n    std::uint16_t best_votes = 0;\n    std::uint16_t runner_up_votes = 0;\n    std::uint16_t threshold = 0;\n    std::uint8_t winner = 0;\n    bool moved = false;\n    float gaze_x_before = 0.5F;\n    float gaze_y_before = 0.5F;\n    float gaze_x_after = 0.5F;\n    float gaze_y_after = 0.5F;\n    std::array<std::uint16_t, 4> votes{};\n};\n\n'''
insert = anchor + '''// Developer telemetry for the early visual pathway. These are neural spike\n// populations only; no object/category labels exist here.\nstruct EarlyVisionTelemetry {\n    std::uint64_t frame_started_ms = 0;\n    std::vector<std::uint32_t> v1_cells;\n    std::vector<std::uint32_t> simple_cells;\n    std::vector<std::uint32_t> complex_cells;\n    std::vector<std::uint32_t> disparity_cells;\n    std::array<std::uint32_t, 4> orientation_spikes{};\n    std::array<std::uint32_t, 5> disparity_spikes{};\n};\n\n'''
if anchor not in s:
    raise SystemExit('brain.hpp: EyeMotorTelemetry anchor missing')
s = s.replace(anchor, insert, 1)

anchor = '''    VisionResult present_visual_frame(const RgbFrame& frame,\n                                      std::uint32_t frame_ms = 40,\n                                      bool collect_debug = false);\n'''
insert = anchor + '''    VisionResult present_visual_stereo_frame(const RgbFrame& left,\n                                             const RgbFrame& right,\n                                             std::uint32_t frame_ms = 40,\n                                             bool collect_debug = false);\n'''
if anchor not in s:
    raise SystemExit('brain.hpp: present_visual_frame anchor missing')
s = s.replace(anchor, insert, 1)

anchor = '''    [[nodiscard]] const EyeMotorTelemetry& eye_motor_telemetry() const noexcept {\n        return eye_motor_telemetry_;\n    }\n'''
insert = anchor + '''    [[nodiscard]] const EarlyVisionTelemetry& early_vision_telemetry() const noexcept {\n        return early_vision_telemetry_;\n    }\n'''
if anchor not in s:
    raise SystemExit('brain.hpp: telemetry accessor anchor missing')
s = s.replace(anchor, insert, 1)

anchor = '''    void configure_vision_anatomy();\n    [[nodiscard]] bool high_res_vision_enabled() const noexcept;\n    void project_visual_afferent(const RetinalSpike& spike);\n'''
insert = '''    void configure_vision_anatomy();\n    [[nodiscard]] bool high_res_vision_enabled() const noexcept;\n    void project_visual_afferent(const RetinalSpike& spike);\n    void reset_early_vision_telemetry();\n    void record_early_visual_spike(std::uint32_t neuron);\n    void propagate_v1_to_simple(std::uint32_t neuron);\n    void propagate_simple_to_complex(std::uint32_t neuron);\n'''
if anchor not in s:
    raise SystemExit('brain.hpp: vision private anchor missing')
s = s.replace(anchor, insert, 1)

anchor = '''    VisionSystem vision_;\n    VisionSystem legacy_vision_;\n    TierManager tiers_;\n'''
insert = '''    VisionSystem vision_;\n    VisionSystem legacy_vision_;\n    std::vector<std::uint32_t> visual_last_afferent_ms_;\n    EarlyVisionTelemetry early_vision_telemetry_{};\n    TierManager tiers_;\n'''
if anchor not in s:
    raise SystemExit('brain.hpp: vision fields anchor missing')
s = s.replace(anchor, insert, 1)
p.write_text(s)

# ---- brain_core.cpp --------------------------------------------------------
p = Path('src/brain_core.cpp')
s = p.read_text()

anchor = '''constexpr std::uint32_t kV1Cells = kV1Plane * VisionSystem::kRetinalPathways;\nconstexpr std::uint64_t kV1SparseFanout = 64ULL;\nconstexpr std::uint32_t kEyeMotorReserve = 64U;\n'''
insert = '''constexpr std::uint32_t kV1Cells = kV1Plane * VisionSystem::kRetinalPathways;\nconstexpr std::uint32_t kSimpleOrientations = 4U;\nconstexpr std::uint32_t kSimpleCells = kV1Plane * kSimpleOrientations;\nconstexpr std::uint32_t kComplexSide = VisionSystem::kHighResGanglionSide / 2U;\nconstexpr std::uint32_t kComplexPlane = kComplexSide * kComplexSide;\nconstexpr std::uint32_t kComplexCells = kComplexPlane * kSimpleOrientations;\nconstexpr std::uint32_t kDisparityBins = 5U;\nconstexpr std::uint32_t kDisparityCells = kComplexPlane * kDisparityBins;\nconstexpr std::uint64_t kEarlyVisualSparseFanout = 64ULL;\nconstexpr std::uint32_t kEyeMotorReserve = 64U;\nconstexpr std::uint32_t kNoVisualSpike = std::numeric_limits<std::uint32_t>::max();\n'''
if anchor not in s:
    raise SystemExit('brain_core: V1 constants anchor missing')
s = s.replace(anchor, insert, 1)

anchor = '''bool is_v1_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= v1_begin(cfg) && neuron < v1_end(cfg);\n}\n\n} // namespace\n'''
insert = '''bool is_v1_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= v1_begin(cfg) && neuron < v1_end(cfg);\n}\n\nstd::uint32_t simple_begin(const BrainConfig& cfg) noexcept { return v1_end(cfg); }\nstd::uint32_t simple_end(const BrainConfig& cfg) noexcept {\n    const auto begin = simple_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kSimpleCells, limit - begin);\n}\nstd::uint32_t complex_begin(const BrainConfig& cfg) noexcept { return simple_end(cfg); }\nstd::uint32_t complex_end(const BrainConfig& cfg) noexcept {\n    const auto begin = complex_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kComplexCells, limit - begin);\n}\nstd::uint32_t disparity_begin(const BrainConfig& cfg) noexcept { return complex_end(cfg); }\nstd::uint32_t disparity_end(const BrainConfig& cfg) noexcept {\n    const auto begin = disparity_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kDisparityCells, limit - begin);\n}\nbool early_visual_complete(const BrainConfig& cfg) noexcept {\n    return v1_end(cfg) - v1_begin(cfg) == kV1Cells &&\n           simple_end(cfg) - simple_begin(cfg) == kSimpleCells &&\n           complex_end(cfg) - complex_begin(cfg) == kComplexCells &&\n           disparity_end(cfg) - disparity_begin(cfg) == kDisparityCells;\n}\nbool is_simple_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= simple_begin(cfg) && neuron < simple_end(cfg);\n}\nbool is_complex_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= complex_begin(cfg) && neuron < complex_end(cfg);\n}\nbool is_disparity_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= disparity_begin(cfg) && neuron < disparity_end(cfg);\n}\nbool is_early_visual_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return is_v1_neuron(cfg, neuron) || is_simple_neuron(cfg, neuron) ||\n           is_complex_neuron(cfg, neuron) || is_disparity_neuron(cfg, neuron);\n}\n\n} // namespace\n'''
if anchor not in s:
    raise SystemExit('brain_core: V1 helper anchor missing')
s = s.replace(anchor, insert, 1)

old = '''    legacy_vision_.set_gaze(vision_.gaze_x(), vision_.gaze_y());\n}\n\nvoid Brain::project_visual_afferent'''
new = '''    legacy_vision_.set_gaze(vision_.gaze_x(), vision_.gaze_y());\n    if (high_res_vision_enabled()) {\n        visual_last_afferent_ms_.assign(VisionSystem::kHighResAfferentCount, kNoVisualSpike);\n    } else {\n        visual_last_afferent_ms_.clear();\n    }\n    reset_early_vision_telemetry();\n}\n\nvoid Brain::reset_early_vision_telemetry() {\n    early_vision_telemetry_ = {};\n    early_vision_telemetry_.frame_started_ms = clock_.now_ms();\n}\n\nvoid Brain::record_early_visual_spike(std::uint32_t neuron) {\n    if (is_v1_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.v1_cells.push_back(neuron);\n        return;\n    }\n    if (is_simple_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.simple_cells.push_back(neuron);\n        const auto rel = neuron - simple_begin(cfg_);\n        const auto ori = std::min<std::uint32_t>(kSimpleOrientations - 1U, rel / kV1Plane);\n        ++early_vision_telemetry_.orientation_spikes[ori];\n        return;\n    }\n    if (is_complex_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.complex_cells.push_back(neuron);\n        return;\n    }\n    if (is_disparity_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.disparity_cells.push_back(neuron);\n        const auto rel = neuron - disparity_begin(cfg_);\n        const auto bin = std::min<std::uint32_t>(kDisparityBins - 1U, rel / kComplexPlane);\n        ++early_vision_telemetry_.disparity_spikes[bin];\n    }\n}\n\nvoid Brain::propagate_v1_to_simple(std::uint32_t neuron) {\n    if (!early_visual_complete(cfg_) || !is_v1_neuron(cfg_, neuron)) return;\n    const auto rel = neuron - v1_begin(cfg_);\n    const auto channel = rel / kV1Plane;\n    if (channel >= 6U) return; // motion channels remain temporal V1 signals for now\n    const auto cell = rel % kV1Plane;\n    const int x = static_cast<int>(cell % VisionSystem::kHighResGanglionSide);\n    const int y = static_cast<int>(cell / VisionSystem::kHighResGanglionSide);\n    static constexpr std::array<int, 4> dx{1, 1, 0, 1};\n    static constexpr std::array<int, 4> dy{0, 1, 1, -1};\n\n    for (std::uint32_t ori = 0; ori < kSimpleOrientations; ++ori) {\n        for (int phase = -1; phase <= 1; ++phase) {\n            const int cx = x - phase * dx[ori];\n            const int cy = y - phase * dy[ori];\n            if (cx < 0 || cy < 0 ||\n                cx >= static_cast<int>(VisionSystem::kHighResGanglionSide) ||\n                cy >= static_cast<int>(VisionSystem::kHighResGanglionSide)) continue;\n            const auto target = simple_begin(cfg_) + ori * kV1Plane +\n                static_cast<std::uint32_t>(cy) * VisionSystem::kHighResGanglionSide +\n                static_cast<std::uint32_t>(cx);\n            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>(\n                (channel * 5U + static_cast<std::uint32_t>(phase + 1) * 7U) %\n                cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += phase == 0 ? 0.46F : 0.38F;\n            activate(target);\n        }\n    }\n}\n\nvoid Brain::propagate_simple_to_complex(std::uint32_t neuron) {\n    if (!early_visual_complete(cfg_) || !is_simple_neuron(cfg_, neuron)) return;\n    const auto rel = neuron - simple_begin(cfg_);\n    const auto ori = rel / kV1Plane;\n    const auto cell = rel % kV1Plane;\n    const auto x = static_cast<std::uint32_t>(cell % VisionSystem::kHighResGanglionSide);\n    const auto y = static_cast<std::uint32_t>(cell / VisionSystem::kHighResGanglionSide);\n    const int cx = static_cast<int>(x / 2U);\n    const int cy = static_cast<int>(y / 2U);\n\n    // Overlapping 2x2-ish pooling gives a small amount of position tolerance\n    // without supplying any object identity. Adjacent complex cells share input.\n    for (int oy = -1; oy <= 1; ++oy) {\n        for (int ox = -1; ox <= 1; ++ox) {\n            const int tx = cx + ox;\n            const int ty = cy + oy;\n            if (tx < 0 || ty < 0 || tx >= static_cast<int>(kComplexSide) ||\n                ty >= static_cast<int>(kComplexSide)) continue;\n            const auto target = complex_begin(cfg_) + ori * kComplexPlane +\n                static_cast<std::uint32_t>(ty) * kComplexSide + static_cast<std::uint32_t>(tx);\n            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>(\n                ((x & 1U) * 3U + (y & 1U) * 11U + ori * 5U) % cfg_.dendrites_per_neuron);\n            const float gain = (ox == 0 && oy == 0) ? 0.58F : 0.24F;\n            dendrite_v_[base + branch] += gain;\n            activate(target);\n        }\n    }\n}\n\nvoid Brain::project_visual_afferent'''
if old not in s:
    raise SystemExit('brain_core: configure_vision_anatomy tail anchor missing')
s = s.replace(old, new, 1)

# Inject binocular disparity timing before the V1 dendritic drive.
anchor = '''    const auto retinal_cell = within_eye % plane;\n\n    // Binocular convergence happens here rather than in the retina.'''
insert = '''    const auto retinal_cell = within_eye % plane;\n\n    if (early_visual_complete(cfg_) && visual_last_afferent_ms_.size() == VisionSystem::kHighResAfferentCount) {\n        const auto now = static_cast<std::uint32_t>(clock_.now_ms());\n        const auto local_index = eye * eye_stride + within_eye;\n        visual_last_afferent_ms_[local_index] = now;\n        const auto x = static_cast<int>(spike.x);\n        const auto y = static_cast<int>(spike.y);\n        const auto other_eye = 1U - eye;\n        for (int d = -2; d <= 2; ++d) {\n            const int ox = x + d;\n            if (ox < 0 || ox >= static_cast<int>(VisionSystem::kHighResGanglionSide)) continue;\n            const auto other_cell = static_cast<std::uint32_t>(y) *\n                VisionSystem::kHighResGanglionSide + static_cast<std::uint32_t>(ox);\n            const auto other_index = other_eye * eye_stride + channel * plane + other_cell;\n            const auto last = visual_last_afferent_ms_[other_index];\n            if (last == kNoVisualSpike || now - last > 6U) continue;\n            const int signed_d = eye == 0U ? d : -d;\n            const auto bin = static_cast<std::uint32_t>(std::clamp(signed_d + 2, 0, 4));\n            const auto coarse_x = static_cast<std::uint32_t>(x) / 2U;\n            const auto coarse_y = static_cast<std::uint32_t>(y) / 2U;\n            const auto target = disparity_begin(cfg_) + bin * kComplexPlane +\n                coarse_y * kComplexSide + coarse_x;\n            if (target >= disparity_end(cfg_)) continue;\n            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>(\n                (channel * 3U + eye * 13U) % cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += 0.44F;\n            activate(target);\n        }\n    }\n\n    // Binocular convergence happens here rather than in the retina.'''
if anchor not in s:
    raise SystemExit('brain_core: retinal_cell anchor missing')
s = s.replace(anchor, insert, 1)

# Record/propagate early visual spikes and generalize the sparse fanout cap.
anchor = '''void Brain::emit_spike(std::uint32_t neuron) {\n    ++stats_.total_spikes;\n    potentiate_recent_inputs(neuron);\n'''
insert = '''void Brain::emit_spike(std::uint32_t neuron) {\n    ++stats_.total_spikes;\n    record_early_visual_spike(neuron);\n    if (is_v1_neuron(cfg_, neuron)) propagate_v1_to_simple(neuron);\n    else if (is_simple_neuron(cfg_, neuron)) propagate_simple_to_complex(neuron);\n    potentiate_recent_inputs(neuron);\n'''
if anchor not in s:
    raise SystemExit('brain_core: emit_spike anchor missing')
s = s.replace(anchor, insert, 1)

old = '''    // V1 is a sparse early sensory projection. Allowing the generic 1000-edge\n    // recurrent fanout here causes an artificial avalanche that biology avoids\n    // through strongly local, sparse feed-forward/recurrent microcircuits.\n    if (is_v1_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseFanout);\n    }\n'''
new = '''    // Early visual cortex is locally wired and sparse. Its anatomical direct\n    // projections above carry retinotopy; only a small plastic recurrent tail\n    // enters the generic cortex.\n    if (is_early_visual_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
if old not in s:
    raise SystemExit('brain_core: V1 sparse fanout anchor missing')
s = s.replace(old, new, 1)

# Keep structural plasticity inside the part of an early-visual source's fanout that can actually emit.
old = '''    const auto begin = network_.edge_begin(source);\n    const auto end = network_.edge_end(source);\n    if (begin >= end || edges[static_cast<std::size_t>(begin)].inhibitory()) return false;\n'''
new = '''    const auto begin = network_.edge_begin(source);\n    auto end = network_.edge_end(source);\n    if (is_early_visual_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n    if (begin >= end || edges[static_cast<std::size_t>(begin)].inhibitory()) return false;\n'''
if old not in s:
    raise SystemExit('brain_core: associate fanout anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ---- brain_experience.cpp --------------------------------------------------
p = Path('src/brain_experience.cpp')
s = p.read_text()
old = '''VisionResult Brain::present_visual_frame(const RgbFrame& frame,\n                                         std::uint32_t frame_ms,\n                                         bool collect_debug) {\n    if (!vision_.enabled()) configure_vision_anatomy();\n    frame_ms = std::max<std::uint32_t>(1U, frame_ms);\n    const bool high_res = high_res_vision_enabled() &&\n                          VisionSystem::is_high_res_afferent(vision_.sensory_begin());\n    VisionResult legacy;\n    if (high_res) {\n        legacy_vision_.set_gaze(vision_.gaze_x(), vision_.gaze_y());\n        legacy = legacy_vision_.process(frame, frame_ms, false);\n    }\n    auto result = vision_.process(frame, frame_ms, collect_debug);\n    begin_experience();\n    std::size_t cursor = 0;\n    for (std::uint32_t t = 0; t < frame_ms; ++t) {\n        while (cursor < result.spikes.size() && result.spikes[cursor].offset_ms == t) {\n            project_visual_afferent(result.spikes[cursor++]);\n        }\n        tick();\n    }\n    auto recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n    if (!recalled.episode && high_res && !legacy.active_afferents.empty()) {\n        recalled = memory_.recall(clock_.now_ms(), legacy.active_afferents);\n    }\n    if (recalled.episode) {\n        replay_episode(*recalled.episode, 3.0F, recalled.matched_offset_ms);\n        think(8);\n    }\n    remember_experience(result.active_afferents);\n    recording_experience_ = false;\n    return result;\n}\n'''
new = '''VisionResult Brain::present_visual_frame(const RgbFrame& frame,\n                                         std::uint32_t frame_ms,\n                                         bool collect_debug) {\n    return present_visual_stereo_frame(frame, frame, frame_ms, collect_debug);\n}\n\nVisionResult Brain::present_visual_stereo_frame(const RgbFrame& left,\n                                                const RgbFrame& right,\n                                                std::uint32_t frame_ms,\n                                                bool collect_debug) {\n    if (!vision_.enabled()) configure_vision_anatomy();\n    frame_ms = std::max<std::uint32_t>(1U, frame_ms);\n    reset_early_vision_telemetry();\n    const bool high_res = high_res_vision_enabled() &&\n                          VisionSystem::is_high_res_afferent(vision_.sensory_begin());\n    VisionResult legacy;\n    if (high_res) {\n        legacy_vision_.set_gaze(vision_.gaze_x(), vision_.gaze_y());\n        legacy = legacy_vision_.process_stereo(left, right, frame_ms, false);\n    }\n    auto result = vision_.process_stereo(left, right, frame_ms, collect_debug);\n    begin_experience();\n    std::size_t cursor = 0;\n    for (std::uint32_t t = 0; t < frame_ms; ++t) {\n        while (cursor < result.spikes.size() && result.spikes[cursor].offset_ms == t) {\n            project_visual_afferent(result.spikes[cursor++]);\n        }\n        tick();\n    }\n    auto recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n    if (!recalled.episode && high_res && !legacy.active_afferents.empty()) {\n        recalled = memory_.recall(clock_.now_ms(), legacy.active_afferents);\n    }\n    if (recalled.episode) {\n        replay_episode(*recalled.episode, 3.0F, recalled.matched_offset_ms);\n        think(8);\n    }\n    remember_experience(result.active_afferents);\n    recording_experience_ = false;\n    return result;\n}\n'''
if old not in s:
    raise SystemExit('brain_experience: visual frame block missing')
p.write_text(s.replace(old, new, 1))

# ---- CMake + test ----------------------------------------------------------
p = Path('CMakeLists.txt')
s = p.read_text()
old = 'foreach(test_name smoke development sensorimotor sensorimotor_scale motor_repertoire episodic_binding temporal_episode interference_recall vision vision_state vision_v4)'
new = 'foreach(test_name smoke development sensorimotor sensorimotor_scale motor_repertoire episodic_binding temporal_episode interference_recall vision vision_state vision_v4 early_visual_cortex)'
if old not in s:
    raise SystemExit('CMake test list anchor missing')
p.write_text(s.replace(old, new, 1))

Path('tests/early_visual_cortex.cpp').write_text(r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
using shisei::RgbFrame;

RgbFrame canvas() {
    RgbFrame f; f.width=192; f.height=192; f.pixels.assign((size_t)f.width*f.height,{32,32,32}); return f;
}
void dot(RgbFrame& f,int cx,int cy,int r,shisei::Rgb8 c){
    for(int y=cy-r;y<=cy+r;++y)for(int x=cx-r;x<=cx+r;++x)if(x>=0&&y>=0&&x<(int)f.width&&y<(int)f.height)f.pixels[(size_t)y*f.width+x]=c;
}
RgbFrame line(bool vertical,int shift=0){
    auto f=canvas();
    if(vertical){for(int y=35;y<157;++y)for(int x=93+shift;x<=99+shift;++x)f.pixels[(size_t)y*f.width+x]={235,235,235};}
    else{for(int y=93+shift;y<=99+shift;++y)for(int x=35;x<157;++x)f.pixels[(size_t)y*f.width+x]={235,235,235};}
    return f;
}
RgbFrame detail_scene(bool changed){
    auto f=canvas();
    for(int y=48;y<144;++y)for(int x=48;x<144;++x)f.pixels[(size_t)y*f.width+x]={150,72,55};
    std::array<std::pair<int,int>,5> p{{{76,76},{116,78},{93,101},{70,122},{121,119}}};
    for(size_t i=0;i<p.size();++i){auto [x,y]=p[i]; dot(f,x,y,2,(changed&&i==3)?shisei::Rgb8{80,210,90}:shisei::Rgb8{235,210,190});}
    if(changed){dot(f,116,78,1,{40,40,220}); dot(f,93,101,1,{150,72,55});}
    return f;
}
shisei::BrainConfig cfg(){auto c=shisei::BrainConfig::smoke();c.neurons=60000;c.fanout=16;c.sensory_neurons=512;c.text_sensory_neurons=256;c.motor_neurons=512;return c;}
std::vector<uint32_t> unique(std::vector<uint32_t> v){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());return v;}
double jaccard(std::vector<uint32_t> a,std::vector<uint32_t> b){a=unique(std::move(a));b=unique(std::move(b));size_t i=0,j=0,c=0;while(i<a.size()&&j<b.size()){if(a[i]==b[j]){++c;++i;++j;}else if(a[i]<b[j])++i;else ++j;}const auto u=a.size()+b.size()-c;return u?double(c)/double(u):0.0;}
}

int main(){
    shisei::Brain h(cfg()); h.initialize(); h.present_visual_frame(line(false),70,false); auto ht=h.early_vision_telemetry();
    shisei::Brain v(cfg()); v.initialize(); v.present_visual_frame(line(true),70,false); auto vt=v.early_vision_telemetry();
    assert(!ht.simple_cells.empty() && !vt.simple_cells.empty());
    assert(!ht.complex_cells.empty() && !vt.complex_cells.empty());
    // 0=horizontal, 2=vertical: low-level cortical preference follows geometry.
    assert(ht.orientation_spikes[0] > ht.orientation_spikes[2]);
    assert(vt.orientation_spikes[2] > vt.orientation_spikes[0]);

    shisei::Brain hs(cfg()); hs.initialize(); hs.present_visual_frame(line(false,2),70,false); auto hst=hs.early_vision_telemetry();
    const double same_shift=jaccard(ht.complex_cells,hst.complex_cells);
    const double cross_orientation=jaccard(ht.complex_cells,vt.complex_cells);
    assert(same_shift > cross_orientation + 0.05);

    shisei::Brain d0(cfg()); d0.initialize(); auto base=detail_scene(false); d0.present_visual_frame(base,80,false); auto t0=d0.early_vision_telemetry();
    shisei::Brain d1(cfg()); d1.initialize(); auto changed=detail_scene(true); d1.present_visual_frame(changed,80,false); auto t1=d1.early_vision_telemetry();
    const double detail_overlap=jaccard(t0.complex_cells,t1.complex_cells);
    assert(detail_overlap < 0.995);

    shisei::Brain stereo0(cfg()); stereo0.initialize(); auto s=line(true); stereo0.present_visual_stereo_frame(s,s,80,false); auto st0=stereo0.early_vision_telemetry();
    shisei::Brain stereo1(cfg()); stereo1.initialize(); stereo1.present_visual_stereo_frame(line(true,-4),line(true,4),80,false); auto st1=stereo1.early_vision_telemetry();
    const auto off0=st0.disparity_spikes[0]+st0.disparity_spikes[1]+st0.disparity_spikes[3]+st0.disparity_spikes[4];
    const auto off1=st1.disparity_spikes[0]+st1.disparity_spikes[1]+st1.disparity_spikes[3]+st1.disparity_spikes[4];
    assert(st0.disparity_spikes[2] > 0);
    assert(off1 > off0);

    std::cout<<"early_visual_cortex ok horizontal="<<ht.orientation_spikes[0]<<"/"<<ht.orientation_spikes[2]
             <<" vertical="<<vt.orientation_spikes[0]<<"/"<<vt.orientation_spikes[2]
             <<" shift_jaccard="<<same_shift<<" cross="<<cross_orientation
             <<" detail_overlap="<<detail_overlap<<" disparity_off="<<off0<<"->"<<off1<<'\n';
}
''')

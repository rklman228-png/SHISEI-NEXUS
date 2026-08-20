from pathlib import Path

# ---------- header: 9-bin disparity + response history ----------------------
p = Path('include/shisei/brain.hpp')
s = p.read_text()
s = s.replace('std::array<std::uint32_t, 5> disparity_spikes{};',
              'std::array<std::uint32_t, 9> disparity_spikes{};', 1)
s = s.replace('std::vector<std::uint32_t> visual_last_afferent_ms_;\n    EarlyVisionTelemetry early_vision_telemetry_{};',
              'std::vector<std::uint32_t> visual_last_afferent_ms_;\n    std::vector<float> visual_last_afferent_response_;\n    EarlyVisionTelemetry early_vision_telemetry_{};', 1)
p.write_text(s)

# ---------- core tuning ------------------------------------------------------
p = Path('src/brain_core.cpp')
s = p.read_text()
s = s.replace('constexpr std::uint32_t kDisparityBins = 5U;',
              'constexpr std::uint32_t kDisparityBins = 9U;', 1)

old = '''    if (high_res_vision_enabled()) {\n        visual_last_afferent_ms_.assign(VisionSystem::kHighResAfferentCount, kNoVisualSpike);\n    } else {\n        visual_last_afferent_ms_.clear();\n    }\n'''
new = '''    if (high_res_vision_enabled()) {\n        visual_last_afferent_ms_.assign(VisionSystem::kHighResAfferentCount, kNoVisualSpike);\n        visual_last_afferent_response_.assign(VisionSystem::kHighResAfferentCount, 0.0F);\n    } else {\n        visual_last_afferent_ms_.clear();\n        visual_last_afferent_response_.clear();\n    }\n'''
if old not in s: raise SystemExit('configure history anchor missing')
s = s.replace(old, new, 1)

old = '''            const auto branch = static_cast<std::uint16_t>(\n                (channel * 5U + static_cast<std::uint32_t>(phase + 1) * 7U) %\n                cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += phase == 0 ? 0.46F : 0.38F;\n'''
new = '''            // Collinear retinal evidence must meet on the same dendritic branch\n            // to form an orientation-selective coincidence. Phase chooses which\n            // neighbouring simple cell receives the evidence, not a different\n            // branch inside that cell.\n            const auto branch = static_cast<std::uint16_t>(\n                (channel * 5U + ori * 7U) % cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += phase == 0 ? 0.62F : 0.50F;\n'''
if old not in s: raise SystemExit('simple branch anchor missing')
s = s.replace(old, new, 1)

old = '''    if (early_visual_complete(cfg_) && visual_last_afferent_ms_.size() == VisionSystem::kHighResAfferentCount) {\n        const auto now = static_cast<std::uint32_t>(clock_.now_ms());\n        const auto local_index = eye * eye_stride + within_eye;\n        visual_last_afferent_ms_[local_index] = now;\n        const auto x = static_cast<int>(spike.x);\n        const auto y = static_cast<int>(spike.y);\n        const auto other_eye = 1U - eye;\n        for (int d = -2; d <= 2; ++d) {\n            const int ox = x + d;\n            if (ox < 0 || ox >= static_cast<int>(VisionSystem::kHighResGanglionSide)) continue;\n            const auto other_cell = static_cast<std::uint32_t>(y) *\n                VisionSystem::kHighResGanglionSide + static_cast<std::uint32_t>(ox);\n            const auto other_index = other_eye * eye_stride + channel * plane + other_cell;\n            const auto last = visual_last_afferent_ms_[other_index];\n            if (last == kNoVisualSpike || now - last > 6U) continue;\n            const int signed_d = eye == 0U ? d : -d;\n            const auto bin = static_cast<std::uint32_t>(std::clamp(signed_d + 2, 0, 4));\n            const auto coarse_x = static_cast<std::uint32_t>(x) / 2U;\n            const auto coarse_y = static_cast<std::uint32_t>(y) / 2U;\n            const auto target = disparity_begin(cfg_) + bin * kComplexPlane +\n                coarse_y * kComplexSide + coarse_x;\n            if (target >= disparity_end(cfg_)) continue;\n            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>(\n                (channel * 3U + eye * 13U) % cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += 0.44F;\n            activate(target);\n        }\n    }\n'''
new = '''    if (early_visual_complete(cfg_) &&\n        visual_last_afferent_ms_.size() == VisionSystem::kHighResAfferentCount &&\n        visual_last_afferent_response_.size() == VisionSystem::kHighResAfferentCount) {\n        const auto now = static_cast<std::uint32_t>(clock_.now_ms());\n        const auto local_index = eye * eye_stride + within_eye;\n        const auto x = static_cast<int>(spike.x);\n        const auto y = static_cast<int>(spike.y);\n        const auto other_eye = 1U - eye;\n\n        // One ganglion event votes for one best binocular correspondence, not\n        // every nearby candidate. This local winner-take-best rule suppresses\n        // the false broad disparity cloud that identical images produced.\n        int best_d = 99;\n        float best_score = std::numeric_limits<float>::max();\n        if (channel <= 1U) { // luminance ON/OFF carry the most reliable geometry\n            for (int d = -4; d <= 4; ++d) {\n                const int ox = x + d;\n                if (ox < 0 || ox >= static_cast<int>(VisionSystem::kHighResGanglionSide)) continue;\n                const auto other_cell = static_cast<std::uint32_t>(y) *\n                    VisionSystem::kHighResGanglionSide + static_cast<std::uint32_t>(ox);\n                const auto other_index = other_eye * eye_stride + channel * plane + other_cell;\n                const auto last = visual_last_afferent_ms_[other_index];\n                if (last == kNoVisualSpike || last > now || now - last > 7U) continue;\n                const float response_error = std::abs(\n                    spike.response - visual_last_afferent_response_[other_index]);\n                const float timing_error = 0.065F * static_cast<float>(now - last);\n                const float foveal_prior = 0.012F * static_cast<float>(std::abs(d));\n                const float score = response_error + timing_error + foveal_prior;\n                if (score < best_score) { best_score = score; best_d = d; }\n            }\n        }\n\n        if (best_d != 99 && best_score < 0.58F) {\n            const int signed_d = eye == 0U ? best_d : -best_d;\n            const auto bin = static_cast<std::uint32_t>(std::clamp(signed_d + 4, 0, 8));\n            const auto coarse_x = static_cast<std::uint32_t>(x) / 2U;\n            const auto coarse_y = static_cast<std::uint32_t>(y) / 2U;\n            const auto target = disparity_begin(cfg_) + bin * kComplexPlane +\n                coarse_y * kComplexSide + coarse_x;\n            if (target < disparity_end(cfg_)) {\n                const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n                const auto branch = static_cast<std::uint16_t>(\n                    (channel * 3U + eye * 13U) % cfg_.dendrites_per_neuron);\n                dendrite_v_[base + branch] += 0.72F;\n                activate(target);\n            }\n        }\n\n        visual_last_afferent_ms_[local_index] = now;\n        visual_last_afferent_response_[local_index] = spike.response;\n    }\n'''
if old not in s: raise SystemExit('disparity block anchor missing')
s = s.replace(old, new, 1)

old = '''        const float dynamic_threshold = -50.0F + calcium_[neuron] * 0.8F;\n'''
new = '''        const float anatomical_threshold =\n            is_disparity_neuron(cfg_, neuron) ? -60.0F :\n            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -58.5F :\n            -50.0F;\n        const float dynamic_threshold = anatomical_threshold + calcium_[neuron] * 0.8F;\n'''
if old not in s: raise SystemExit('threshold anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ---------- tests: keep assert active in Release ----------------------------
p = Path('CMakeLists.txt')
s = p.read_text()
old = '''        target_link_libraries(shisei_${test_name} PRIVATE shisei_core)\n        add_test(NAME shisei_${test_name} COMMAND shisei_${test_name})\n'''
new = '''        target_link_libraries(shisei_${test_name} PRIVATE shisei_core)\n        # Regression tests intentionally use assert(). Release builds define\n        # NDEBUG globally, so undefine it for test translation units; otherwise\n        # a green CI run can silently execute zero assertions.\n        if(MSVC)\n            target_compile_options(shisei_${test_name} PRIVATE /UNDEBUG)\n        else()\n            target_compile_options(shisei_${test_name} PRIVATE -UNDEBUG)\n        endif()\n        add_test(NAME shisei_${test_name} COMMAND shisei_${test_name})\n'''
if old not in s: raise SystemExit('CMake test target anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ---------- EVC test: adapt to 9 disparity bins -----------------------------
p = Path('tests/early_visual_cortex.cpp')
s = p.read_text()
old = '''    const auto off0=st0.disparity_spikes[0]+st0.disparity_spikes[1]+st0.disparity_spikes[3]+st0.disparity_spikes[4];\n    const auto off1=st1.disparity_spikes[0]+st1.disparity_spikes[1]+st1.disparity_spikes[3]+st1.disparity_spikes[4];\n    assert(st0.disparity_spikes[2] > 0);\n    assert(off1 > off0);\n'''
new = '''    uint32_t off0=0,off1=0;\n    for(size_t i=0;i<9;++i){if(i!=4){off0+=st0.disparity_spikes[i];off1+=st1.disparity_spikes[i];}}\n    assert(st0.disparity_spikes[4] > 0);\n    assert(st0.disparity_spikes[4] > off0);\n    assert(off1 > off0);\n'''
if old not in s: raise SystemExit('test disparity anchor missing')
p.write_text(s.replace(old, new, 1))

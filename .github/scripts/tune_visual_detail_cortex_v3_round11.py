from pathlib import Path

p = Path('include/shisei/brain.hpp')
s = p.read_text()
old = '''    std::vector<float> prediction_error_field;\n};\n'''
new = '''    std::vector<float> prediction_error_field;\n    std::vector<float> prediction_innovation_field;\n};\n'''
if old not in s: raise SystemExit('innovation telemetry declaration anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''        const bool have_error_baseline = visual_world_error_baseline_.size() == kWorldPlane &&\n            std::any_of(visual_world_error_baseline_.begin(), visual_world_error_baseline_.end(),\n                        [](float v) { return v > 1.0e-6F; });\n\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n'''
new = '''        const bool have_error_baseline = visual_world_error_baseline_.size() == kWorldPlane &&\n            std::any_of(visual_world_error_baseline_.begin(), visual_world_error_baseline_.end(),\n                        [](float v) { return v > 1.0e-6F; });\n        early_vision_telemetry_.prediction_innovation_field.assign(kWorldPlane, 0.0F);\n\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n'''
if old not in s: raise SystemExit('innovation telemetry allocation anchor missing')
s = s.replace(old, new, 1)
old = '''            const float innovation = have_error_baseline\n                ? std::max(0.0F, e - (1.08F * expected_error + 0.055F))\n                : e;\n            if (innovation <= 0.18F) continue;\n'''
new = '''            const float innovation = have_error_baseline\n                ? std::max(0.0F, e - (1.08F * expected_error + 0.055F))\n                : e;\n            early_vision_telemetry_.prediction_innovation_field[q] = innovation;\n            if (innovation <= 0.18F) continue;\n'''
if old not in s: raise SystemExit('innovation telemetry write anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('tests/visual_detail_v3.cpp')
s = p.read_text()
old = '''    std::vector<float> field;\n};\n'''
new = '''    std::vector<float> field;\n    std::vector<float> innovation;\n};\n'''
if old not in s: raise SystemExit('innovation observation anchor missing')
s = s.replace(old, new, 1)
old = '''                       t.prediction_error_cells.size(),\n                       t.prediction_error_field};\n'''
new = '''                       t.prediction_error_cells.size(),\n                       t.prediction_error_field,\n                       t.prediction_innovation_field};\n'''
if old not in s: raise SystemExit('innovation observation return anchor missing')
s = s.replace(old, new, 1)
old = '''    assert(control.clusters <= 3);\n'''
new = '''    for (const float threshold : {0.10F, 0.18F, 0.25F, 0.35F, 0.50F, 0.75F, 1.00F, 1.25F}) {\n        std::vector<std::uint32_t> cc, dc;\n        for (std::uint32_t q = 0; q < control.innovation.size(); ++q) {\n            if (control.innovation[q] > threshold) cc.push_back(q);\n        }\n        for (std::uint32_t q = 0; q < diff.innovation.size(); ++q) {\n            if (diff.innovation[q] > threshold) dc.push_back(q);\n        }\n        std::cout << "innovation_threshold=" << threshold\n                  << " control_cells=" << cc.size()\n                  << " control_clusters=" << clusters(cc)\n                  << " changed_cells=" << dc.size()\n                  << " changed_clusters=" << clusters(dc) << '\\n';\n    }\n\n    assert(control.clusters <= 3);\n'''
if old not in s: raise SystemExit('innovation diagnostic print anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

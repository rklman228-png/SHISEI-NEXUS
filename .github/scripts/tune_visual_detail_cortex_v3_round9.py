from pathlib import Path

p = Path('include/shisei/brain.hpp')
s = p.read_text()
old = '''    float prediction_error_energy = 0.0F;\n    float fine_prediction_error_energy = 0.0F;\n};\n'''
new = '''    float prediction_error_energy = 0.0F;\n    float fine_prediction_error_energy = 0.0F;\n    std::vector<float> prediction_error_field;\n};\n'''
if old not in s: raise SystemExit('detail telemetry error-field anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''    early_vision_telemetry_.prediction_error_energy = 0.0F;\n    early_vision_telemetry_.fine_prediction_error_energy = 0.0F;\n    if (had_prediction) {\n'''
new = '''    early_vision_telemetry_.prediction_error_energy = 0.0F;\n    early_vision_telemetry_.fine_prediction_error_energy = 0.0F;\n    early_vision_telemetry_.prediction_error_field = position_error;\n    if (had_prediction) {\n'''
if old not in s: raise SystemExit('detail telemetry field write anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('tests/visual_detail_v3.cpp')
s = p.read_text()
old = '''    std::size_t world = 0;\n    std::size_t errors = 0;\n};\n'''
new = '''    std::size_t world = 0;\n    std::size_t errors = 0;\n    std::vector<float> field;\n};\n'''
if old not in s: raise SystemExit('observation field anchor missing')
s = s.replace(old, new, 1)

old = '''                       t.binocular_detail_cells.size(),\n                       t.world_feature_cells.size(),\n                       t.prediction_error_cells.size()};\n'''
new = '''                       t.binocular_detail_cells.size(),\n                       t.world_feature_cells.size(),\n                       t.prediction_error_cells.size(),\n                       t.prediction_error_field};\n'''
if old not in s: raise SystemExit('observation return anchor missing')
s = s.replace(old, new, 1)

old = '''              << " changed_energy=" << diff.energy\n              << " error_spikes=" << diff.errors << '\\n';\n\n    assert(control.clusters <= 3);\n'''
new = '''              << " changed_energy=" << diff.energy\n              << " error_spikes=" << diff.errors << '\\n';\n\n    for (const float threshold : {0.30F, 0.40F, 0.50F, 0.60F, 0.80F, 1.00F, 1.25F, 1.50F}) {\n        std::vector<std::uint32_t> cc, dc;\n        for (std::uint32_t q = 0; q < control.field.size(); ++q) {\n            if (control.field[q] > threshold) cc.push_back(q);\n        }\n        for (std::uint32_t q = 0; q < diff.field.size(); ++q) {\n            if (diff.field[q] > threshold) dc.push_back(q);\n        }\n        std::cout << "threshold=" << threshold\n                  << " control_cells=" << cc.size()\n                  << " control_clusters=" << clusters(cc)\n                  << " changed_cells=" << dc.size()\n                  << " changed_clusters=" << clusters(dc) << '\\n';\n    }\n\n    assert(control.clusters <= 3);\n'''
if old not in s: raise SystemExit('local-change diagnostic anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

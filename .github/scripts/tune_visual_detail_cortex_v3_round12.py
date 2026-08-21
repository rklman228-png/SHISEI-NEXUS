from pathlib import Path

# Diagnostic only: expose the spatial fine-frequency prediction-error field.
# Existing acceptance assertions are intentionally unchanged.

p = Path('include/shisei/brain.hpp')
s = p.read_text()
old = '''    std::vector<float> prediction_error_field;\n    std::vector<float> prediction_innovation_field;\n};\n'''
new = '''    std::vector<float> prediction_error_field;\n    std::vector<float> fine_prediction_error_field;\n    std::vector<float> prediction_innovation_field;\n};\n'''
if old not in s: raise SystemExit('fine error telemetry declaration anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''    early_vision_telemetry_.prediction_error_field = position_error;\n    if (had_prediction) {\n'''
new = '''    early_vision_telemetry_.prediction_error_field = position_error;\n    early_vision_telemetry_.fine_prediction_error_field = position_fine_error;\n    if (had_prediction) {\n'''
if old not in s: raise SystemExit('fine error telemetry write anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('tests/visual_detail_v3.cpp')
s = p.read_text()
old = '''    std::vector<float> field;\n    std::vector<float> innovation;\n};\n'''
new = '''    std::vector<float> field;\n    std::vector<float> fine_field;\n    std::vector<float> innovation;\n};\n'''
if old not in s: raise SystemExit('fine observation declaration anchor missing')
s = s.replace(old, new, 1)
old = '''                       t.prediction_error_cells.size(),\n                       t.prediction_error_field,\n                       t.prediction_innovation_field};\n'''
new = '''                       t.prediction_error_cells.size(),\n                       t.prediction_error_field,\n                       t.fine_prediction_error_field,\n                       t.prediction_innovation_field};\n'''
if old not in s: raise SystemExit('fine observation return anchor missing')
s = s.replace(old, new, 1)
old = '''    for (const float threshold : {0.10F, 0.18F, 0.25F, 0.35F, 0.50F, 0.75F, 1.00F, 1.25F}) {\n'''
insert = '''    for (const float threshold : {0.10F, 0.15F, 0.20F, 0.25F, 0.30F, 0.40F, 0.50F, 0.75F, 1.00F}) {\n        std::vector<std::uint32_t> cc, dc;\n        for (std::uint32_t q = 0; q < control.fine_field.size(); ++q) {\n            if (control.fine_field[q] > threshold) cc.push_back(q);\n        }\n        for (std::uint32_t q = 0; q < diff.fine_field.size(); ++q) {\n            if (diff.fine_field[q] > threshold) dc.push_back(q);\n        }\n        std::cout << "fine_threshold=" << threshold\n                  << " control_cells=" << cc.size()\n                  << " control_clusters=" << clusters(cc)\n                  << " changed_cells=" << dc.size()\n                  << " changed_clusters=" << clusters(dc) << '\\n';\n    }\n\n    for (const float threshold : {0.10F, 0.18F, 0.25F, 0.35F, 0.50F, 0.75F, 1.00F, 1.25F}) {\n'''
if old not in s: raise SystemExit('fine diagnostic insertion anchor missing')
s = s.replace(old, insert, 1)
p.write_text(s)

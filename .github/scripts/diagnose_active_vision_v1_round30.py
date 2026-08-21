from pathlib import Path

# Round 30 diagnostic only: locate where the pre-existing early-visual detail
# regression collapses after round28. No product behavior is changed. We print
# the set overlap at V1, simple and complex stages for the same synthetic detail
# pair already used by tests/early_visual_cortex.cpp.

p = Path('tests/early_visual_cortex.cpp')
s = p.read_text()
old = '''    const double detail_overlap=jaccard(t0.complex_cells,t1.complex_cells);\n    assert(detail_overlap < 0.995);\n'''
new = '''    const double v1_detail_overlap=jaccard(t0.v1_cells,t1.v1_cells);\n    const double simple_detail_overlap=jaccard(t0.simple_cells,t1.simple_cells);\n    const double detail_overlap=jaccard(t0.complex_cells,t1.complex_cells);\n    std::cerr<<"detail_pipeline v1="<<v1_detail_overlap\n             <<" simple="<<simple_detail_overlap\n             <<" complex="<<detail_overlap\n             <<" sizes_v1="<<unique(t0.v1_cells).size()<<"/"<<unique(t1.v1_cells).size()\n             <<" sizes_simple="<<unique(t0.simple_cells).size()<<"/"<<unique(t1.simple_cells).size()\n             <<" sizes_complex="<<unique(t0.complex_cells).size()<<"/"<<unique(t1.complex_cells).size()\n             <<std::endl;\n    assert(detail_overlap < 0.995);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'detail_pipeline v1=' not in s:
    raise SystemExit('round30 detail diagnostic anchor missing')
p.write_text(s)

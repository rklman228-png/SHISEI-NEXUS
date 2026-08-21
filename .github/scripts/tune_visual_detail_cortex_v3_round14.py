from pathlib import Path

# Diagnostic only: count spatially separated high-error peaks before changing
# the cortical error population. Existing acceptance assertions stay intact.

p = Path('tests/visual_detail_v3.cpp')
s = p.read_text()
anchor = '''int clusters(std::vector<std::uint32_t> cells) {\n'''
if anchor not in s: raise SystemExit('clusters anchor missing')
# Insert helper immediately before Observation.
obs_anchor = '''struct Observation {\n'''
helper = r'''int nms_peaks(const std::vector<float>& field, float threshold, int radius) {
    constexpr int side = 96;
    std::vector<std::uint32_t> order;
    for (std::uint32_t q = 0; q < field.size(); ++q)
        if (field[q] > threshold) order.push_back(q);
    std::sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        return field[a] > field[b];
    });
    std::vector<std::uint32_t> keep;
    for (const auto q : order) {
        const int x = static_cast<int>(q % side), y = static_cast<int>(q / side);
        bool suppressed = false;
        for (const auto k : keep) {
            const int kx = static_cast<int>(k % side), ky = static_cast<int>(k / side);
            if (std::max(std::abs(x-kx), std::abs(y-ky)) <= radius) {
                suppressed = true;
                break;
            }
        }
        if (!suppressed) keep.push_back(q);
    }
    return static_cast<int>(keep.size());
}

'''
if obs_anchor not in s: raise SystemExit('observation anchor missing')
s = s.replace(obs_anchor, helper + obs_anchor, 1)

old = '''    for (const float threshold : {0.10F, 0.18F, 0.25F, 0.35F, 0.50F, 0.75F, 1.00F, 1.25F}) {\n'''
insert = '''    for (const int radius : {3, 4, 5, 6}) {\n        for (const float threshold : {0.80F, 1.00F, 1.25F, 1.50F, 1.75F, 2.00F, 2.25F}) {\n            std::cout << "peak radius=" << radius << " threshold=" << threshold\n                      << " control=" << nms_peaks(control.field, threshold, radius)\n                      << " changed=" << nms_peaks(diff.field, threshold, radius) << '\\n';\n        }\n    }\n\n    for (const float threshold : {0.10F, 0.18F, 0.25F, 0.35F, 0.50F, 0.75F, 1.00F, 1.25F}) {\n'''
if old not in s: raise SystemExit('peak diagnostic insertion anchor missing')
s = s.replace(old, insert, 1)
p.write_text(s)

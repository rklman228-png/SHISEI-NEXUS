from pathlib import Path

# Round 27: make best-foveal ownership strictly order-independent and replace
# the remaining amplitude-based micro code with luminance sign topology.
# Equal-distance fixation ties previously depended on which gaze arrived first;
# a deterministic gaze key now breaks ties. The micro state itself uses only
# signed local Weber contrast and sign-transition structure, making it robust to
# residual receptor/adaptation gain. No semantic labels, landmarks or identity.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'visual_scan_best_gaze_key_' not in s:
    anchor = '''    std::vector<float> visual_scan_best_eccentricity_;\n'''
    repl = anchor + '''    std::vector<std::uint32_t> visual_scan_best_gaze_key_;\n'''
    if anchor not in s:
        raise SystemExit('round27 brain gaze-key anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

# Clear/configure/reset deterministic owner key alongside best eccentricity.
if 'visual_scan_best_gaze_key_.clear();' not in s:
    anchor = '''        visual_scan_best_eccentricity_.clear();\n'''
    repl = anchor + '''        visual_scan_best_gaze_key_.clear();\n'''
    if anchor not in s:
        raise SystemExit('round27 clear owner-key anchor missing')
    s = s.replace(anchor, repl, 1)

# There are two assign sites: configure and scan reset.
s = s.replace(
    '''    visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);\n    visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);\n''',
    '''    visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);\n    visual_scan_best_gaze_key_.assign(kWorldPlane, std::numeric_limits<std::uint32_t>::max());\n    visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);\n''', 1)
# Reset occurrence is indented by 8 spaces.
s = s.replace(
    '''        visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);\n        visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);\n''',
    '''        visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);\n        visual_scan_best_gaze_key_.assign(kWorldPlane, std::numeric_limits<std::uint32_t>::max());\n        visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);\n''', 1)
if s.count('visual_scan_best_gaze_key_.assign') < 2:
    raise SystemExit('round27 owner-key assignment sites missing')

old = '''                if (group == 0U &&\n                    visual_scan_best_eccentricity_.size() == kWorldPlane &&\n                    visual_scan_foveal_luma_polarity_.size() == kWorldPlane &&\n                    visual_scan_foveal_luma_magnitude_.size() == kWorldPlane) {\n                    const float wx = static_cast<float>(q % kWorldSide) /\n                                     static_cast<float>(kWorldSide - 1U);\n                    const float wy = static_cast<float>(q / kWorldSide) /\n                                     static_cast<float>(kWorldSide - 1U);\n                    const float dx = wx - vision_.gaze_x();\n                    const float dy = wy - vision_.gaze_y();\n                    const float eccentricity2 = dx * dx + dy * dy;\n                    if (eccentricity2 + 1.0e-8F < visual_scan_best_eccentricity_[q]) {\n                        visual_scan_best_eccentricity_[q] = eccentricity2;\n                        visual_scan_foveal_luma_polarity_[q] = polarity;\n                        visual_scan_foveal_luma_magnitude_[q] = magnitude;\n                    }\n                }\n'''
new = '''                if (group == 0U &&\n                    visual_scan_best_eccentricity_.size() == kWorldPlane &&\n                    visual_scan_best_gaze_key_.size() == kWorldPlane &&\n                    visual_scan_foveal_luma_polarity_.size() == kWorldPlane &&\n                    visual_scan_foveal_luma_magnitude_.size() == kWorldPlane) {\n                    const float wx = static_cast<float>(q % kWorldSide) /\n                                     static_cast<float>(kWorldSide - 1U);\n                    const float wy = static_cast<float>(q / kWorldSide) /\n                                     static_cast<float>(kWorldSide - 1U);\n                    const float dx = wx - vision_.gaze_x();\n                    const float dy = wy - vision_.gaze_y();\n                    const float eccentricity2 = dx * dx + dy * dy;\n                    const auto gx = static_cast<std::uint32_t>(std::lround(\n                        std::clamp(vision_.gaze_x(), 0.0F, 1.0F) * 65535.0F));\n                    const auto gy = static_cast<std::uint32_t>(std::lround(\n                        std::clamp(vision_.gaze_y(), 0.0F, 1.0F) * 65535.0F));\n                    const std::uint32_t gaze_key = (gx << 16U) ^ gy;\n                    const float best = visual_scan_best_eccentricity_[q];\n                    const bool closer = eccentricity2 + 1.0e-8F < best;\n                    const bool tied = std::abs(eccentricity2 - best) <= 1.0e-8F;\n                    if (closer || (tied && gaze_key < visual_scan_best_gaze_key_[q])) {\n                        visual_scan_best_eccentricity_[q] = eccentricity2;\n                        visual_scan_best_gaze_key_[q] = gaze_key;\n                        visual_scan_foveal_luma_polarity_[q] = polarity;\n                        visual_scan_foveal_luma_magnitude_[q] = magnitude;\n                    }\n                }\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'const bool tied = std::abs(eccentricity2 - best)' not in s:
    raise SystemExit('round27 deterministic ownership anchor missing')

# Replace round26's amplitude micro-state block with sign topology.
start = s.find('        // Best-foveal 24x24 luminance micro-map.')
end = s.find('        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),', start)
if start < 0 or end < 0:
    raise SystemExit('round27 micro-map block anchors missing')

block = r'''        // Best-foveal 24x24 luminance sign-topology map. For each 4x4
        // patch, classify each stable sample as dark/neutral/bright relative to
        // its local surround, then encode polarity balance and neighbour sign
        // transitions. Multiplicative gain cannot change this code unless it is
        // strong enough to flip the local contrast sign itself.
        constexpr std::uint32_t foveal_side = 24U;
        constexpr std::uint32_t foveal_span = kWorldSide / foveal_side; // 4
        auto micro_neuron = [&](std::uint32_t micro_tile, std::uint32_t bin) {
            constexpr std::uint32_t unused_cells = 3U * tile_count * 2U * bins_per_metric;
            const std::uint32_t flat = (micro_tile * 16U + bin) % unused_cells;
            const std::uint32_t slot = flat / bins_per_metric;
            const std::uint32_t state_bin = flat % bins_per_metric;
            const std::uint32_t group = slot / (tile_count * 2U);
            const std::uint32_t within_group = slot % (tile_count * 2U);
            const std::uint32_t tile = within_group / 2U;
            const std::uint32_t metric = 1U + (within_group % 2U);
            return code_neuron(group, tile, metric, state_bin);
        };

        for (std::uint32_t my = 0; my < foveal_side; ++my) {
            for (std::uint32_t mx = 0; mx < foveal_side; ++mx) {
                const auto x0 = mx * foveal_span;
                const auto y0 = my * foveal_span;
                std::array<std::int8_t, foveal_span * foveal_span> signs{};
                std::array<bool, foveal_span * foveal_span> valid{};
                std::uint32_t bright = 0U, dark = 0U, neutral = 0U, owned = 0U;

                for (std::uint32_t oy = 0; oy < foveal_span; ++oy) {
                    const auto y = y0 + oy;
                    for (std::uint32_t ox = 0; ox < foveal_span; ++ox) {
                        const auto x = x0 + ox;
                        const auto q = y * kWorldSide + x;
                        const auto local = oy * foveal_span + ox;
                        if (q >= visual_scan_best_eccentricity_.size() ||
                            visual_scan_best_eccentricity_[q] > 0.0121F) continue;
                        const float pol = visual_scan_foveal_luma_polarity_[q];
                        // Dead-band suppresses tiny gain/history fluctuations.
                        const std::int8_t sign = pol > 0.095F ? 1 : (pol < -0.095F ? -1 : 0);
                        signs[local] = sign;
                        valid[local] = true;
                        if (sign > 0) ++bright;
                        else if (sign < 0) ++dark;
                        else ++neutral;
                        ++owned;
                    }
                }
                if (owned < 6U) continue;

                std::uint32_t transitions = 0U, comparisons = 0U;
                for (std::uint32_t oy = 0; oy < foveal_span; ++oy) {
                    for (std::uint32_t ox = 0; ox < foveal_span; ++ox) {
                        const auto a = oy * foveal_span + ox;
                        if (!valid[a]) continue;
                        if (ox + 1U < foveal_span) {
                            const auto b = a + 1U;
                            if (valid[b]) {
                                ++comparisons;
                                if (signs[a] != signs[b]) ++transitions;
                            }
                        }
                        if (oy + 1U < foveal_span) {
                            const auto b = a + foveal_span;
                            if (valid[b]) {
                                ++comparisons;
                                if (signs[a] != signs[b]) ++transitions;
                            }
                        }
                    }
                }

                const int signed_count = static_cast<int>(bright) - static_cast<int>(dark);
                const float polarity_balance = std::clamp(
                    0.5F + 0.5F * static_cast<float>(signed_count) /
                                     static_cast<float>(std::max(1U, bright + dark)),
                    0.0F, 0.999999F);
                const float transition_ratio = comparisons > 0U
                    ? static_cast<float>(transitions) / static_cast<float>(comparisons)
                    : 0.0F;
                const auto pb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(polarity_balance * 4.0F));
                const auto tb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(std::clamp(
                        transition_ratio, 0.0F, 0.999999F) * 4.0F));
                const auto micro_tile = my * foveal_side + mx;
                const auto cell = micro_neuron(micro_tile, tb * 4U + pb);
                early_vision_telemetry_.scan_cue_cells.push_back(cell);
                stimulate(cell, 8.0F);
                early_vision_telemetry_.scan_retained_energy +=
                    0.12F * static_cast<float>(transitions + bright + dark) /
                    static_cast<float>(std::max(1U, owned));
            }
        }

'''
s = s[:start] + block + s[end:]
p.write_text(s)

from pathlib import Path

# Round 15: trans-saccadic accumulation is quality-gated by retinal eccentricity.
# A world location should be represented by its best foveal observations, not by
# an equal mixture of sharp foveal and blurry/adapted peripheral samples. The
# quality gate depends only on gaze geometry and is commutative across fixation
# order. No semantic/object/face/identity information is used.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'visual_scan_pair_quality_' not in s:
    anchor = '''    std::vector<float> visual_scan_pair_polarity_m2_;\n    std::vector<std::uint16_t> visual_scan_pair_observations_;\n'''
    repl = '''    std::vector<float> visual_scan_pair_polarity_m2_;\n    std::vector<std::uint16_t> visual_scan_pair_observations_;\n    // Best geometric sampling quality retained for each opponent-pair world\n    // position during the current scan. Transient; never checkpointed.\n    std::vector<float> visual_scan_pair_quality_;\n'''
    if anchor not in s: raise SystemExit('round15 pair quality header anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

if 'visual_scan_pair_quality_.clear();' not in s:
    anchor = '''        visual_scan_pair_polarity_m2_.clear();\n        visual_scan_pair_observations_.clear();\n'''
    repl = '''        visual_scan_pair_polarity_m2_.clear();\n        visual_scan_pair_observations_.clear();\n        visual_scan_pair_quality_.clear();\n'''
    if anchor not in s: raise SystemExit('round15 disabled quality clear anchor missing')
    s = s.replace(anchor, repl, 1)

if 'visual_scan_pair_quality_.assign(3U * kWorldPlane' not in s:
    anchor = '''    visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);\n    visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n'''
    repl = '''    visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);\n    visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n    visual_scan_pair_quality_.assign(3U * kWorldPlane, -1.0F);\n'''
    if anchor not in s: raise SystemExit('round15 enabled quality assign anchor missing')
    s = s.replace(anchor, repl, 1)

# New-scan reset has the same pair-state assignment later in the function.
scan_pos = s.find('if (!continue_scan)')
if scan_pos < 0:
    raise SystemExit('round15 continue_scan anchor missing')
quality_reset = s.find('visual_scan_pair_quality_.assign(3U * kWorldPlane, -1.0F);', scan_pos)
if quality_reset < 0:
    anchor = '''        visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);\n        visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n        visual_scan_fixations_ = 1U;\n'''
    repl = '''        visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);\n        visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n        visual_scan_pair_quality_.assign(3U * kWorldPlane, -1.0F);\n        visual_scan_fixations_ = 1U;\n'''
    if anchor not in s: raise SystemExit('round15 scan quality reset anchor missing')
    s = s.replace(anchor, repl, 1)

# Build a per-frame world-space map of how foveally each location was sampled.
if 'std::vector<float> foveal_quality(kWorldPlane' not in s:
    anchor = '''    std::vector<float> coverage(kWorldPlane, 0.0F);\n\n'''
    repl = '''    std::vector<float> coverage(kWorldPlane, 0.0F);\n    std::vector<float> foveal_quality(kWorldPlane, 0.0F);\n\n'''
    if anchor not in s: raise SystemExit('round15 quality plane anchor missing')
    s = s.replace(anchor, repl, 1)

if 'const float sampling_quality = std::exp' not in s:
    anchor = '''        const float wx = wp.x;\n        const float wy = wp.y;\n        splat(coverage, wx, wy, 1.0F);\n\n'''
    repl = '''        const float wx = wp.x;\n        const float wy = wp.y;\n        splat(coverage, wx, wy, 1.0F);\n\n        // Eccentricity is anatomy, not content. Central ganglion samples carry\n        // more spatial detail; peripheral samples remain useful for discovery\n        // but should not overwrite a sharper foveal observation of the same\n        // world location in trans-saccadic working memory.\n        const float gu = (static_cast<float>(x) + 0.5F) /\n                         static_cast<float>(kDetailSide) * 2.0F - 1.0F;\n        const float gv = (static_cast<float>(y) + 0.5F) /\n                         static_cast<float>(kDetailSide) * 2.0F - 1.0F;\n        const float eccentricity2 = 0.5F * (gu * gu + gv * gv);\n        const float sampling_quality = std::exp(-3.4F * eccentricity2);\n        splat(foveal_quality, wx, wy, sampling_quality);\n\n'''
    if anchor not in s: raise SystemExit('round15 sampling quality anchor missing')
    s = s.replace(anchor, repl, 1)

# Require the new quality state before pair accumulation.
old = '''        visual_scan_pair_polarity_m2_.size() == 3U * kWorldPlane &&\n        visual_scan_pair_observations_.size() == 3U * kWorldPlane) {\n'''
new = '''        visual_scan_pair_polarity_m2_.size() == 3U * kWorldPlane &&\n        visual_scan_pair_observations_.size() == 3U * kWorldPlane &&\n        visual_scan_pair_quality_.size() == 3U * kWorldPlane) {\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'visual_scan_pair_quality_.size() == 3U * kWorldPlane' not in s:
    raise SystemExit('round15 pair quality guard anchor missing')

old = r'''                const auto idx = pair_off + q;
                visual_scan_pair_peak_[idx] = std::max(visual_scan_pair_peak_[idx], magnitude);
                auto& observations = visual_scan_pair_observations_[idx];
                if (observations == std::numeric_limits<std::uint16_t>::max()) continue;
                const auto next = static_cast<std::uint16_t>(observations + 1U);

                const float dmag = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_mean_[idx] += dmag / static_cast<float>(next);
                const float dmag2 = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_m2_[idx] += dmag * dmag2;

                const float dpol = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_mean_[idx] += dpol / static_cast<float>(next);
                const float dpol2 = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_m2_[idx] += dpol * dpol2;
                observations = next;
'''
new = r'''                const auto idx = pair_off + q;
                const float geometric_quality = foveal_quality[q] /
                    std::max(1.0e-6F, coverage[q]);
                auto& best_quality = visual_scan_pair_quality_[idx];
                auto& observations = visual_scan_pair_observations_[idx];

                // Keep a narrow band around the best foveal quality. The rule is
                // order-independent: a clearly better observation replaces all
                // lower-quality moments; nearly equal best observations are
                // pooled regardless of which one arrived first.
                constexpr float quality_band = 0.025F;
                if (best_quality < 0.0F || geometric_quality > best_quality + quality_band) {
                    best_quality = geometric_quality;
                    visual_scan_pair_peak_[idx] = magnitude;
                    visual_scan_pair_mean_[idx] = magnitude;
                    visual_scan_pair_m2_[idx] = 0.0F;
                    visual_scan_pair_polarity_mean_[idx] = polarity;
                    visual_scan_pair_polarity_m2_[idx] = 0.0F;
                    observations = 1U;
                    continue;
                }
                if (geometric_quality + quality_band < best_quality) continue;
                best_quality = std::max(best_quality, geometric_quality);
                visual_scan_pair_peak_[idx] = std::max(visual_scan_pair_peak_[idx], magnitude);
                if (observations == std::numeric_limits<std::uint16_t>::max()) continue;
                const auto next = static_cast<std::uint16_t>(observations + 1U);

                const float dmag = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_mean_[idx] += dmag / static_cast<float>(next);
                const float dmag2 = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_m2_[idx] += dmag * dmag2;

                const float dpol = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_mean_[idx] += dpol / static_cast<float>(next);
                const float dpol2 = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_m2_[idx] += dpol * dpol2;
                observations = next;
'''
if old in s:
    s = s.replace(old, new, 1)
elif 'constexpr float quality_band = 0.025F;' not in s:
    raise SystemExit('round15 pair accumulation anchor missing')

p.write_text(s)

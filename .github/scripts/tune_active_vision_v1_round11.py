from pathlib import Path

# Round 11: luminance is stabilized as local world-space contrast before
# trans-saccadic accumulation. This removes global/adaptation gain while
# preserving fine spatial luminance structure. Chromatic opponent pairs keep
# the already successful round9 accumulation. Also add a grayscale near-twin
# diagnostic so discrimination cannot be won by colour alone.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

old = r'''                const float a = std::abs(visual_world_current_[off_a + q]);
                const float b = std::abs(visual_world_current_[off_b + q]);
                const float magnitude = a + b;
                const float polarity = (a - b) / (0.035F + magnitude);
                const auto idx = pair_off + q;
'''
new = r'''                const float a = std::abs(visual_world_current_[off_a + q]);
                const float b = std::abs(visual_world_current_[off_b + q]);
                const float raw_magnitude = a + b;
                float magnitude = raw_magnitude;
                float polarity = (a - b) / (0.035F + raw_magnitude);

                // Luminance ON/OFF is especially sensitive to adaptation and
                // fixation history. Convert it to local world-space contrast
                // before temporal accumulation. A common multiplicative gain
                // then cancels, while a small edge/texture change survives.
                if (group == 0U) {
                    const int x = static_cast<int>(q % kWorldSide);
                    const int y = static_cast<int>(q / kWorldSide);
                    double local_sum = 0.0;
                    double local_weight = 0.0;
                    for (int oy = -2; oy <= 2; ++oy) {
                        const int ny = y + oy;
                        if (ny < 0 || ny >= static_cast<int>(kWorldSide)) continue;
                        for (int ox = -2; ox <= 2; ++ox) {
                            const int nx = x + ox;
                            if (nx < 0 || nx >= static_cast<int>(kWorldSide)) continue;
                            const auto nq = static_cast<std::uint32_t>(ny) * kWorldSide +
                                            static_cast<std::uint32_t>(nx);
                            if (coverage[nq] < 0.025F) continue;
                            const float na = std::abs(visual_world_current_[off_a + nq]);
                            const float nb = std::abs(visual_world_current_[off_b + nq]);
                            const float distance2 = static_cast<float>(ox * ox + oy * oy);
                            const float w = 1.0F / (1.0F + 0.55F * distance2);
                            local_sum += static_cast<double>(w) * (na + nb);
                            local_weight += w;
                        }
                    }
                    const float local_mean = local_weight > 1.0e-6
                        ? static_cast<float>(local_sum / local_weight)
                        : raw_magnitude;
                    const float signed_contrast = std::clamp(
                        (raw_magnitude - local_mean) / (0.075F + local_mean),
                        -2.0F, 2.0F);
                    magnitude = std::abs(signed_contrast) /
                                (1.0F + std::abs(signed_contrast));
                    polarity = std::clamp(signed_contrast * 0.72F, -1.0F, 1.0F);
                }
                const auto idx = pair_off + q;
'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Convert it to local world-space contrast' not in s:
    raise SystemExit('round11 luminance pair accumulation anchor missing')
p.write_text(s)

# Add a grayscale-only near-twin diagnostic. Coordinates exist only in the
# synthetic test harness; the brain receives pixels/retinal activity only.
t = Path('tests/active_vision.cpp')
s = t.read_text()
if 'void patch_gray(' not in s:
    anchor = '''float dice(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {\n'''
    helper = r'''void patch_gray(shisei::RgbFrame& f, int cx, int cy, int radius, int delta) {
    for (int y = cy-radius; y <= cy+radius; ++y) {
        for (int x = cx-radius; x <= cx+radius; ++x) {
            if (x < 0 || y < 0 || x >= static_cast<int>(f.width) || y >= static_cast<int>(f.height)) continue;
            auto& p = f.pixels[static_cast<std::size_t>(y) * f.width + static_cast<std::size_t>(x)];
            p.r = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.r) + delta, 0, 255));
            p.g = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.g) + delta, 0, 255));
            p.b = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.b) + delta, 0, 255));
        }
    }
}

'''
    if anchor not in s: raise SystemExit('round11 patch_gray anchor missing')
    s = s.replace(anchor, helper + anchor, 1)

if 'gray_near_twin_dice=' not in s:
    anchor = '''    const auto near = scan(twin, order_a);\n    const float same_order_invariant = dice(a.cue, reordered.cue);\n    const float near_twin_overlap = dice(a.cue, near.cue);\n\n'''
    repl = r'''    const auto near = scan(twin, order_a);
    auto gray_twin = base;
    patch_gray(gray_twin, 68, 76, 2, 24);
    patch_gray(gray_twin, 122, 78, 2, -25);
    patch_gray(gray_twin, 96, 103, 2, 22);
    patch_gray(gray_twin, 78, 128, 2, -23);
    patch_gray(gray_twin, 114, 130, 2, 25);
    const auto gray_near = scan(gray_twin, order_a);
    const float same_order_invariant = dice(a.cue, reordered.cue);
    const float near_twin_overlap = dice(a.cue, near.cue);
    const float gray_near_twin_overlap = dice(a.cue, gray_near.cue);

'''
    if anchor not in s: raise SystemExit('round11 gray scan anchor missing')
    s = s.replace(anchor, repl, 1)

    anchor2 = '''              << " near_twin_dice=" << near_twin_overlap << '\\n';\n'''
    repl2 = '''              << " near_twin_dice=" << near_twin_overlap\n              << " gray_near_twin_dice=" << gray_near_twin_overlap << '\\n';\n'''
    if anchor2 not in s: raise SystemExit('round11 gray print anchor missing')
    s = s.replace(anchor2, repl2, 1)

t.write_text(s)

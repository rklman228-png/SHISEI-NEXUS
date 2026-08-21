from pathlib import Path

# Round 13: keep the stable 8x8 retinotopic grid, but make the luminance
# population sensitive to small local detail. Instead of averaging a whole
# 12x12 tile, encode robust top-tail local contrast plus top-tail high-frequency
# gradient. Both are computed from round11's gain-invariant luminance contrast.
# No semantic/object/face/identity/landmark information is introduced.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = r'''                    if (group == 0U) {
                        // Local luminance magnitude is already contrast-normalized
                        // by round11. Keep a fine 16-state strength population so
                        // small grayscale structure is not averaged away.
                        const float strength = std::clamp(
                            0.62F * (mean_mag / (0.16F + mean_mag)) +
                            0.38F * texture_unit,
                            0.0F, 0.999999F);
                        bin = static_cast<std::uint32_t>(strength * 16.0F);
                    } else {
'''
new = r'''                    if (group == 0U) {
                        // A tiny luminance change can occupy only a fraction of
                        // a 12x12 tile, so mean energy hides exactly the details
                        // active vision is meant to preserve. Use robust upper
                        // tails instead of a raw maximum: small local structure
                        // changes the tail, while one noisy sample cannot own it.
                        std::vector<float> luma_samples;
                        std::vector<float> luma_gradients;
                        luma_samples.reserve(tile_width * tile_height);
                        luma_gradients.reserve(tile_width * tile_height * 2U);
                        for (std::uint32_t y = y0; y < y1; ++y) {
                            for (std::uint32_t x = x0; x < x1; ++x) {
                                const float v = stable_pair(group, x, y).first;
                                luma_samples.push_back(v);
                                if (x + 1U < x1) {
                                    luma_gradients.push_back(std::abs(
                                        v - stable_pair(group, x + 1U, y).first));
                                }
                                if (y + 1U < y1) {
                                    luma_gradients.push_back(std::abs(
                                        v - stable_pair(group, x, y + 1U).first));
                                }
                            }
                        }
                        auto robust_tail = [](std::vector<float>& values,
                                              std::size_t minimum_take,
                                              std::size_t divisor) {
                            if (values.empty()) return 0.0F;
                            std::sort(values.begin(), values.end(), std::greater<float>());
                            const auto take = std::min<std::size_t>(
                                values.size(),
                                std::max<std::size_t>(minimum_take, values.size() / divisor));
                            double sum = 0.0;
                            for (std::size_t i = 0; i < take; ++i) sum += values[i];
                            return static_cast<float>(sum / static_cast<double>(take));
                        };
                        const float tail_contrast = robust_tail(luma_samples, 12U, 10U);
                        const float tail_gradient = robust_tail(luma_gradients, 16U, 10U);
                        const float contrast_unit = std::clamp(
                            tail_contrast / (0.10F + tail_contrast), 0.0F, 0.999999F);
                        const float edge_unit = std::clamp(
                            tail_gradient / (0.075F + tail_gradient), 0.0F, 0.999999F);
                        const auto cb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(contrast_unit * 4.0F));
                        const auto eb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(edge_unit * 4.0F));
                        bin = cb * 4U + eb;
                    } else {
'''
if old in s:
    s = s.replace(old, new, 1)
elif 'robust upper' not in s:
    raise SystemExit('round13 luminance bin anchor missing')
p.write_text(s)

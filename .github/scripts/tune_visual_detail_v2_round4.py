from pathlib import Path

p = Path('src/brain_core.cpp')
s = p.read_text()

old = 'constexpr std::uint32_t kStableFeatureChannels = 10U;\n'
new = 'constexpr std::uint32_t kStableFeatureChannels = 16U;\n'
if old in s:
    s = s.replace(old, new, 1)
elif new not in s:
    raise SystemExit('stable feature channel anchor missing')

start = s.index('bool Brain::finalize_visual_detail_frame() {')
end = s.index('void Brain::project_visual_afferent(const RetinalSpike& spike) {', start)

new_fn = r'''bool Brain::finalize_visual_detail_frame() {
    if (!visual_detail_complete(cfg_) || visual_detail_frame_counts_.size() != kDetailCells ||
        visual_world_prediction_.size() != kStableFeatureCells ||
        visual_world_prediction_confidence_.size() != kV1Plane) return false;

    constexpr auto side = VisionSystem::kHighResGanglionSide;
    constexpr std::uint32_t kCoarseChannels = 9U;
    constexpr std::uint32_t kFineBegin = 9U;
    std::vector<float> retinal(kStableFeatureCells, 0.0F);

    // Coarse channels remain illumination-normalized and semantic-free:
    // luminance contrast, signed red/green and blue/yellow opponency, chroma
    // magnitude, and the four simple-cell orientation populations.
    std::vector<float> lum(kV1Plane, 0.0F), rg(kV1Plane, 0.0F), by(kV1Plane, 0.0F);
    for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
        const float on = static_cast<float>(visual_detail_frame_counts_[0U * kV1Plane + cell]);
        const float off = static_cast<float>(visual_detail_frame_counts_[1U * kV1Plane + cell]);
        const float rgp = static_cast<float>(visual_detail_frame_counts_[2U * kV1Plane + cell]);
        const float rgn = static_cast<float>(visual_detail_frame_counts_[3U * kV1Plane + cell]);
        const float byp = static_cast<float>(visual_detail_frame_counts_[4U * kV1Plane + cell]);
        const float byn = static_cast<float>(visual_detail_frame_counts_[5U * kV1Plane + cell]);
        lum[cell] = 1.0F - std::exp(-0.34F * (on + off));
        rg[cell] = std::tanh(0.42F * (rgp - rgn));
        by[cell] = std::tanh(0.42F * (byp - byn));
    }

    const auto local_mean = [&](const std::vector<float>& plane, int x, int y, int radius) {
        float sum = 0.0F;
        std::uint32_t n = 0;
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                const int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= static_cast<int>(side) || yy >= static_cast<int>(side)) continue;
                sum += plane[static_cast<std::size_t>(yy) * side + static_cast<std::size_t>(xx)];
                ++n;
            }
        }
        return n ? sum / static_cast<float>(n) : 0.0F;
    };

    for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
        const int x = static_cast<int>(cell % side), y = static_cast<int>(cell / side);
        const float lm = local_mean(lum, x, y, 2);
        const float rgm = local_mean(rg, x, y, 2);
        const float bym = local_mean(by, x, y, 2);
        const float lnorm = std::clamp((lum[cell] - 0.35F * lm) / (0.12F + 0.65F * lm), -1.0F, 1.0F);

        retinal[0U * kV1Plane + cell] = lnorm;
        retinal[1U * kV1Plane + cell] = rg[cell];
        retinal[2U * kV1Plane + cell] = by[cell];
        retinal[3U * kV1Plane + cell] = std::min(1.0F, std::abs(rg[cell]) + std::abs(by[cell]));
        retinal[4U * kV1Plane + cell] = 1.0F - std::exp(-0.55F * (lum[cell] + std::abs(rg[cell]) + std::abs(by[cell])));

        // Fine identity residuals preserve small local geometry after removing
        // local illumination. They encode no face/person concept: the same
        // mechanism applies to any texture, mark, edge or tiny scene change.
        retinal[9U * kV1Plane + cell] = std::clamp((lum[cell] - lm) * 2.2F, -1.0F, 1.0F);
        retinal[10U * kV1Plane + cell] = std::clamp((rg[cell] - rgm) * 1.8F, -1.0F, 1.0F);
        retinal[11U * kV1Plane + cell] = std::clamp((by[cell] - bym) * 1.8F, -1.0F, 1.0F);

        const auto at = [&](const std::vector<float>& plane, int xx, int yy) {
            xx = std::clamp(xx, 0, static_cast<int>(side) - 1);
            yy = std::clamp(yy, 0, static_cast<int>(side) - 1);
            return plane[static_cast<std::size_t>(yy) * side + static_cast<std::size_t>(xx)];
        };
        retinal[12U * kV1Plane + cell] = std::clamp((at(lum, x + 1, y) - at(lum, x - 1, y)) * 1.6F, -1.0F, 1.0F);
        retinal[13U * kV1Plane + cell] = std::clamp((at(lum, x, y + 1) - at(lum, x, y - 1)) * 1.6F, -1.0F, 1.0F);
        const float lap = 4.0F * lum[cell] - at(lum, x - 1, y) - at(lum, x + 1, y) - at(lum, x, y - 1) - at(lum, x, y + 1);
        retinal[14U * kV1Plane + cell] = std::clamp(lap * 1.35F, -1.0F, 1.0F);
        retinal[15U * kV1Plane + cell] = std::clamp(std::abs(lum[cell] - lm) * 2.0F + 0.45F * (std::abs(rg[cell] - rgm) + std::abs(by[cell] - bym)), 0.0F, 1.0F);
    }

    // Orientation is a coarse stable cue, but not an identity label.
    for (const auto neuron : early_vision_telemetry_.simple_cells) {
        if (neuron < simple_begin(cfg_) || neuron >= simple_end(cfg_)) continue;
        const auto rel = neuron - simple_begin(cfg_);
        const auto ori = rel / kV1Plane;
        const auto cell = rel % kV1Plane;
        if (ori < 4U) retinal[(5U + ori) * kV1Plane + cell] += 0.42F;
    }
    for (std::uint32_t ch = 5U; ch < 9U; ++ch) {
        for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
            retinal[ch * kV1Plane + cell] = std::min(1.0F, retinal[ch * kV1Plane + cell]);
        }
    }

    std::vector<float> world(kStableFeatureCells, 0.0F), coverage(kV1Plane, 0.0F);
    const auto splat = [&](std::vector<float>& plane, float fx, float fy, float value) {
        fx = std::clamp(fx, 0.0F, static_cast<float>(side - 1U));
        fy = std::clamp(fy, 0.0F, static_cast<float>(side - 1U));
        const auto x0 = static_cast<std::uint32_t>(fx), y0 = static_cast<std::uint32_t>(fy);
        const auto x1 = std::min<std::uint32_t>(side - 1U, x0 + 1U), y1 = std::min<std::uint32_t>(side - 1U, y0 + 1U);
        const float tx = fx - static_cast<float>(x0), ty = fy - static_cast<float>(y0);
        plane[static_cast<std::size_t>(y0) * side + x0] += value * (1.0F - tx) * (1.0F - ty);
        plane[static_cast<std::size_t>(y0) * side + x1] += value * tx * (1.0F - ty);
        plane[static_cast<std::size_t>(y1) * side + x0] += value * (1.0F - tx) * ty;
        plane[static_cast<std::size_t>(y1) * side + x1] += value * tx * ty;
    };

    for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
        const auto gx = cell % side, gy = cell / side;
        const float receptor_x = (static_cast<float>(gx) + 0.625F) * 4.0F;
        const float receptor_y = (static_cast<float>(gy) + 0.625F) * 4.0F;
        const float u = receptor_x / 192.0F * 2.0F - 1.0F;
        const float v = receptor_y / 192.0F * 2.0F - 1.0F;
        const float radius = std::sqrt(u * u + v * v);
        const float warped = radius > 1.0e-6F
            ? std::pow(std::min(radius, kVisualRootTwo) / kVisualRootTwo, kVisualFovealWarpPower) * kVisualRootTwo
            : 0.0F;
        const float scale = radius > 1.0e-6F ? warped / radius : 0.0F;
        const float nx = std::clamp(vision_.gaze_x() + kVisualFieldRadius * u * scale, 0.0F, 1.0F);
        const float ny = std::clamp(vision_.gaze_y() + kVisualFieldRadius * v * scale, 0.0F, 1.0F);
        const float wx = nx * (side - 1U), wy = ny * (side - 1U);
        splat(coverage, wx, wy, 1.0F);
        for (std::uint32_t ch = 0; ch < kStableFeatureChannels; ++ch) {
            std::vector<float> plane(kV1Plane, 0.0F);
            splat(plane, wx, wy, retinal[ch * kV1Plane + cell]);
            for (std::uint32_t q = 0; q < kV1Plane; ++q) world[ch * kV1Plane + q] += plane[q];
        }
    }

    // Only coarse channels get mild cortical smoothing. High-frequency residuals
    // stay unsmoothed, otherwise near-identical geometry collapses together.
    std::vector<float> coarse(world);
    for (std::uint32_t ch = 0; ch < kCoarseChannels; ++ch) {
        const auto base = static_cast<std::size_t>(ch) * kV1Plane;
        for (std::uint32_t y = 0; y < side; ++y) {
            for (std::uint32_t x = 0; x < side; ++x) {
                float sum = 0.0F, wg = 0.0F;
                for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                    const int xx = static_cast<int>(x) + dx, yy = static_cast<int>(y) + dy;
                    if (xx < 0 || yy < 0 || xx >= static_cast<int>(side) || yy >= static_cast<int>(side)) continue;
                    const float w = (dx == 0 && dy == 0) ? 1.0F : ((dx == 0 || dy == 0) ? 0.16F : 0.05F);
                    sum += w * world[base + static_cast<std::size_t>(yy) * side + static_cast<std::size_t>(xx)];
                    wg += w;
                }
                coarse[base + static_cast<std::size_t>(y) * side + x] = wg > 0.0F ? sum / wg : 0.0F;
            }
        }
    }
    for (std::uint32_t ch = 0; ch < kCoarseChannels; ++ch)
        for (std::uint32_t cell = 0; cell < kV1Plane; ++cell)
            world[ch * kV1Plane + cell] = coarse[ch * kV1Plane + cell];

    for (std::uint32_t ch = 0; ch < kStableFeatureChannels; ++ch) {
        for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
            const float a = std::abs(world[ch * kV1Plane + cell]);
            if (a > (ch < kFineBegin ? 0.10F : 0.075F))
                early_vision_telemetry_.world_feature_cells.push_back(ch * kV1Plane + cell);
        }
    }

    const auto coarse_error = [&](std::uint32_t cur, std::uint32_t pred) {
        float sum = 0.0F, maxd = 0.0F;
        for (std::uint32_t ch = 0; ch < kCoarseChannels; ++ch) {
            const float d = std::abs(world[ch * kV1Plane + cur] - visual_world_prediction_[ch * kV1Plane + pred]);
            sum += d;
            maxd = std::max(maxd, d);
        }
        return 0.62F * maxd + 0.11F * sum;
    };
    const auto fine_error = [&](std::uint32_t cur, std::uint32_t pred) {
        float sum = 0.0F, maxd = 0.0F;
        for (std::uint32_t ch = kFineBegin; ch < kStableFeatureChannels; ++ch) {
            const float d = std::abs(world[ch * kV1Plane + cur] - visual_world_prediction_[ch * kV1Plane + pred]);
            sum += d;
            maxd = std::max(maxd, d);
        }
        return 0.58F * maxd + 0.07F * sum;
    };

    bool any_error = false;
    if (visual_world_prediction_valid_) {
        for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
            if (coverage[cell] < 0.12F || visual_world_prediction_confidence_[cell] < 0.18F) continue;
            const int x = static_cast<int>(cell % side), y = static_cast<int>(cell / side);
            float best_coarse = 999.0F;
            std::uint32_t best = cell;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                const int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= static_cast<int>(side) || yy >= static_cast<int>(side)) continue;
                const auto q = static_cast<std::uint32_t>(yy) * side + static_cast<std::uint32_t>(xx);
                if (visual_world_prediction_confidence_[q] < 0.15F) continue;
                const float spatial_penalty = 0.035F * static_cast<float>(std::abs(dx) + std::abs(dy));
                const float e = coarse_error(cell, q) + spatial_penalty;
                if (e < best_coarse) { best_coarse = e; best = q; }
            }
            if (best_coarse > 900.0F) continue;

            // Fine residuals are compared at the coarse alignment and also at
            // the exact world location. The exact term prevents a two-pixel eye
            // or mark displacement from being explained away as harmless jitter.
            const float fine_aligned = fine_error(cell, best);
            const float fine_exact = fine_error(cell, cell);
            const float fine = 0.45F * fine_aligned + 0.55F * fine_exact;
            const float error = 0.58F * best_coarse + 0.92F * fine;
            early_vision_telemetry_.prediction_error_energy += error;

            const bool fine_surprise = fine > 0.19F;
            if (error < 0.285F || (!fine_surprise && error < 0.38F)) continue;
            early_vision_telemetry_.mismatch_world_cells.push_back(cell);
            const auto target = prediction_begin(cfg_) + cell;
            if (target >= prediction_end(cfg_)) continue;
            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
            const auto b0 = static_cast<std::uint16_t>((cell * 3U) % cfg_.dendrites_per_neuron);
            const auto b1 = static_cast<std::uint16_t>((b0 + 9U) % cfg_.dendrites_per_neuron);
            dendrite_v_[base + b0] += 1.05F + 0.72F * std::min(1.0F, error);
            dendrite_v_[base + b1] += 0.48F;
            activate(target);
            any_error = true;
        }
    }

    // Faster confidence-weighted acquisition prevents the first fixation from
    // dominating the world model. Repeated gaze samples converge on one stable
    // map while preserving high-frequency residuals instead of blurring them.
    for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
        if (coverage[cell] < 0.07F) continue;
        auto& conf = visual_world_prediction_confidence_[cell];
        const bool known = conf >= 0.12F;
        const float alpha = known ? 0.16F : 1.0F;
        for (std::uint32_t ch = 0; ch < kStableFeatureChannels; ++ch) {
            const auto i = static_cast<std::size_t>(ch) * kV1Plane + cell;
            visual_world_prediction_[i] = known
                ? (1.0F - alpha) * visual_world_prediction_[i] + alpha * world[i]
                : world[i];
        }
        conf = std::min(1.0F, conf + 0.30F * std::min(1.0F, coverage[cell]));
    }
    visual_world_prediction_valid_ = true;
    return any_error;
}

'''

s = s[:start] + new_fn + s[end:]
p.write_text(s)

from pathlib import Path

p = Path('src/brain_core.cpp')
s = p.read_text()
old = 'constexpr std::uint32_t kPredictionCells = kV1Plane;\n'
new = ('constexpr std::uint32_t kWorldSide = 96U;\n'
       'constexpr std::uint32_t kWorldPlane = kWorldSide * kWorldSide;\n'
       'constexpr std::uint32_t kPredictionCells = kWorldPlane;\n')
if old in s:
    s = s.replace(old, new, 1)
elif 'constexpr std::uint32_t kWorldSide = 96U;' not in s:
    raise SystemExit('prediction/world constant anchor missing')
s = s.replace('constexpr std::uint32_t kStableFeatureCells = kV1Plane * kStableFeatureChannels;',
              'constexpr std::uint32_t kStableFeatureCells = kWorldPlane * kStableFeatureChannels;', 1)
s = s.replace('visual_world_prediction_confidence_.assign(kV1Plane, 0.0F);',
              'visual_world_prediction_confidence_.assign(kWorldPlane, 0.0F);', 1)
s = s.replace('visual_world_prediction_confidence_.size() != kV1Plane) return false;',
              'visual_world_prediction_confidence_.size() != kWorldPlane) return false;', 1)

f0 = s.index('bool Brain::finalize_visual_detail_frame() {')

# High-resolution allocentric map. Retinal features stay 48x48; repeated gaze
# positions splat them into a 96x96 transient world trace.
start = s.index('    std::vector<float> world(kStableFeatureCells', f0)
end = s.index('    // Only coarse channels get mild cortical smoothing.', start)
new_map = r'''    constexpr auto world_side = kWorldSide;
    std::vector<float> world(kStableFeatureCells, 0.0F), coverage(kWorldPlane, 0.0F);
    const auto splat_world = [&](std::vector<float>& plane, float fx, float fy, float value) {
        fx = std::clamp(fx, 0.0F, static_cast<float>(world_side - 1U));
        fy = std::clamp(fy, 0.0F, static_cast<float>(world_side - 1U));
        const auto x0 = static_cast<std::uint32_t>(fx), y0 = static_cast<std::uint32_t>(fy);
        const auto x1 = std::min<std::uint32_t>(world_side - 1U, x0 + 1U);
        const auto y1 = std::min<std::uint32_t>(world_side - 1U, y0 + 1U);
        const float tx = fx - static_cast<float>(x0), ty = fy - static_cast<float>(y0);
        plane[static_cast<std::size_t>(y0) * world_side + x0] += value * (1.0F - tx) * (1.0F - ty);
        plane[static_cast<std::size_t>(y0) * world_side + x1] += value * tx * (1.0F - ty);
        plane[static_cast<std::size_t>(y1) * world_side + x0] += value * (1.0F - tx) * ty;
        plane[static_cast<std::size_t>(y1) * world_side + x1] += value * tx * ty;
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
        const float wx = nx * static_cast<float>(world_side - 1U);
        const float wy = ny * static_cast<float>(world_side - 1U);
        splat_world(coverage, wx, wy, 1.0F);
        for (std::uint32_t ch = 0; ch < kStableFeatureChannels; ++ch) {
            std::vector<float> plane(kWorldPlane, 0.0F);
            splat_world(plane, wx, wy, retinal[ch * kV1Plane + cell]);
            const auto base = static_cast<std::size_t>(ch) * kWorldPlane;
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) world[base + q] += plane[q];
        }
    }

'''
s = s[:start] + new_map + s[end:]

# Rewrite coarse smoothing + developer feature telemetry for 96x96 world space.
start = s.index('    // Only coarse channels get mild cortical smoothing.', f0)
end = s.index('    const auto normalized_feature_error =', start)
new_smooth = r'''    // Only coarse channels get mild smoothing. The 96x96 high-frequency
    // residual map stays sharp so different saccades can accumulate sub-grid detail.
    std::vector<float> coarse(world);
    for (std::uint32_t ch = 0; ch < kCoarseChannels; ++ch) {
        const auto base = static_cast<std::size_t>(ch) * kWorldPlane;
        for (std::uint32_t y = 0; y < world_side; ++y) {
            for (std::uint32_t x = 0; x < world_side; ++x) {
                float sum = 0.0F, wg = 0.0F;
                for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                    const int xx = static_cast<int>(x) + dx, yy = static_cast<int>(y) + dy;
                    if (xx < 0 || yy < 0 || xx >= static_cast<int>(world_side) || yy >= static_cast<int>(world_side)) continue;
                    const float w = (dx == 0 && dy == 0) ? 1.0F : ((dx == 0 || dy == 0) ? 0.12F : 0.035F);
                    sum += w * world[base + static_cast<std::size_t>(yy) * world_side + static_cast<std::size_t>(xx)];
                    wg += w;
                }
                coarse[base + static_cast<std::size_t>(y) * world_side + x] = wg > 0.0F ? sum / wg : 0.0F;
            }
        }
    }
    for (std::uint32_t ch = 0; ch < kCoarseChannels; ++ch)
        for (std::uint32_t cell = 0; cell < kWorldPlane; ++cell)
            world[ch * kWorldPlane + cell] = coarse[ch * kWorldPlane + cell];

    for (std::uint32_t ch = 0; ch < kStableFeatureChannels; ++ch) {
        for (std::uint32_t cell = 0; cell < kWorldPlane; ++cell) {
            const float a = std::abs(world[ch * kWorldPlane + cell]);
            if (a > (ch < kFineBegin ? 0.085F : 0.060F))
                early_vision_telemetry_.world_feature_cells.push_back(ch * kWorldPlane + cell);
        }
    }

'''
s = s[:start] + new_smooth + s[end:]

# Error lambdas operate on the high-resolution world map, not retinal plane.
start = s.index('    const auto normalized_feature_error =', f0)
end = s.index('    bool any_error = false;', start)
chunk = s[start:end].replace('kV1Plane', 'kWorldPlane')
s = s[:start] + chunk + s[end:]

# Prediction error / lateral competition now uses 96x96 coordinates.
start = s.index('    bool any_error = false;', f0)
end = s.index('    // Learn both expected feature value', start)
chunk = s[start:end]
chunk = chunk.replace('std::vector<float> error_map(kV1Plane, 0.0F), fine_map(kV1Plane, 0.0F);',
                      'std::vector<float> error_map(kWorldPlane, 0.0F), fine_map(kWorldPlane, 0.0F);')
chunk = chunk.replace('cell < kV1Plane', 'cell < kWorldPlane')
chunk = chunk.replace('cell % side', 'cell % world_side').replace('cell / side', 'cell / world_side')
chunk = chunk.replace('xx >= static_cast<int>(side)', 'xx >= static_cast<int>(world_side)')
chunk = chunk.replace('yy >= static_cast<int>(side)', 'yy >= static_cast<int>(world_side)')
chunk = chunk.replace('static_cast<std::uint32_t>(yy) * side', 'static_cast<std::uint32_t>(yy) * world_side')
# Strong peaks at 96x96 should suppress a slightly larger physical neighborhood.
chunk = chunk.replace('for (int dy = -2; dy <= 2 && peak; ++dy) for (int dx = -2; dx <= 2; ++dx)',
                      'for (int dy = -3; dy <= 3 && peak; ++dy) for (int dx = -3; dx <= 3; ++dx)')
s = s[:start] + chunk + s[end:]

# Mean/variance predictor state uses 96x96 world positions.
start = s.index('    // Learn both expected feature value', f0)
end = s.index('    visual_world_prediction_valid_ = true;', start)
chunk = s[start:end].replace('cell < kV1Plane', 'cell < kWorldPlane').replace('kV1Plane + cell', 'kWorldPlane + cell')
s = s[:start] + chunk + s[end:]

p.write_text(s)

# The validation clustering now interprets mismatch indices in the 96x96 world map.
p = Path('tests/visual_detail_v2.cpp')
s = p.read_text()
s = s.replace('constexpr int S=48;', 'constexpr int S=96;', 1)
# At doubled spatial resolution a 5x5 adjacency window preserves approximately
# the same physical grouping radius as before.
s = s.replace('for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx)',
              'for(int dy=-4;dy<=4;++dy)for(int dx=-4;dx<=4;++dx)', 1)
p.write_text(s)

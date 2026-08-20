from pathlib import Path

# Visual Detail Cortex v2: high-frequency retinotopic features plus a gaze-stable
# short-term world trace and generic prediction-error population. No semantic
# object/person/difference labels are introduced.

# ------------------------------ brain.hpp ---------------------------------
p = Path('include/shisei/brain.hpp')
s = p.read_text()
old = '''    std::array<std::uint32_t, 4> orientation_spikes{};\n    std::array<std::uint32_t, 9> disparity_spikes{};\n};\n'''
new = '''    std::array<std::uint32_t, 4> orientation_spikes{};\n    std::array<std::uint32_t, 9> disparity_spikes{};\n\n    // Fine-detail and predictive-coding telemetry. world_feature_cells and\n    // mismatch_world_cells are indices in the gaze-stable 48x48 world map,\n    // optionally offset by retinal channel for feature signatures. They are\n    // developer telemetry only and carry no semantic labels.\n    std::vector<std::uint32_t> detail_cells;\n    std::vector<std::uint32_t> world_feature_cells;\n    std::vector<std::uint32_t> prediction_error_cells;\n    std::vector<std::uint32_t> mismatch_world_cells;\n    float prediction_error_energy = 0.0F;\n};\n'''
if old not in s: raise SystemExit('telemetry anchor missing')
s = s.replace(old, new, 1)

old = '''    void propagate_v1_to_simple(std::uint32_t neuron);\n    void propagate_simple_to_complex(std::uint32_t neuron);\n\n    [[nodiscard]] std::uint32_t motor_begin() const noexcept;\n'''
new = '''    void propagate_v1_to_simple(std::uint32_t neuron);\n    void propagate_simple_to_complex(std::uint32_t neuron);\n    void propagate_v1_to_detail(std::uint32_t neuron);\n    bool finalize_visual_detail_frame();\n\n    [[nodiscard]] std::uint32_t motor_begin() const noexcept;\n'''
if old not in s: raise SystemExit('method anchor missing')
s = s.replace(old, new, 1)

old = '''    std::vector<std::uint32_t> visual_last_afferent_ms_;\n    std::vector<float> visual_last_afferent_response_;\n    EarlyVisionTelemetry early_vision_telemetry_{};\n    TierManager tiers_;\n'''
new = '''    std::vector<std::uint32_t> visual_last_afferent_ms_;\n    std::vector<float> visual_last_afferent_response_;\n\n    // Transient visual working state. It is deliberately not checkpointed:\n    // power-off loses working vision just as sleep/unconsciousness loses active\n    // visual working memory, while learned synapses and autobiographical memory\n    // remain in the checkpoint.\n    std::vector<std::uint16_t> visual_detail_frame_counts_;\n    std::vector<float> visual_world_prediction_;\n    std::vector<float> visual_world_prediction_confidence_;\n    bool visual_world_prediction_valid_ = false;\n\n    EarlyVisionTelemetry early_vision_telemetry_{};\n    TierManager tiers_;\n'''
if old not in s: raise SystemExit('state anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ---------------------------- brain_core.cpp ------------------------------
p = Path('src/brain_core.cpp')
s = p.read_text()
old = '''constexpr std::uint32_t kDisparityBins = 9U;\nconstexpr std::uint32_t kDisparityCells = kComplexPlane * kDisparityBins;\nconstexpr std::uint64_t kV1SparseRecurrentFanout = 8ULL;\nconstexpr std::uint64_t kEarlyVisualSparseFanout = 64ULL;\n'''
new = '''constexpr std::uint32_t kDisparityBins = 9U;\nconstexpr std::uint32_t kDisparityCells = kComplexPlane * kDisparityBins;\n\n// V2 detail keeps all eight signed retinal pathways at the full 48x48 optic\n// resolution. A second 48x48 population carries only generic local prediction\n// error. Both remain inside the existing 100k-neuron brain budget.\nconstexpr std::uint32_t kDetailChannels = VisionSystem::kRetinalPathways;\nconstexpr std::uint32_t kDetailCells = kV1Plane * kDetailChannels;\nconstexpr std::uint32_t kPredictionCells = kV1Plane;\nconstexpr std::uint64_t kV1SparseRecurrentFanout = 8ULL;\nconstexpr std::uint64_t kDetailSparseFanout = 24ULL;\nconstexpr std::uint64_t kPredictionSparseFanout = 16ULL;\nconstexpr std::uint64_t kEarlyVisualSparseFanout = 64ULL;\nconstexpr float kVisualFieldRadius = 0.62F;\nconstexpr float kVisualFovealWarpPower = 2.45F;\nconstexpr float kVisualRootTwo = 1.41421356237F;\n'''
if old not in s: raise SystemExit('constant anchor missing')
s = s.replace(old, new, 1)

old = '''std::uint32_t disparity_begin(const BrainConfig& cfg) noexcept { return complex_end(cfg); }\nstd::uint32_t disparity_end(const BrainConfig& cfg) noexcept {\n    const auto begin = disparity_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kDisparityCells, limit - begin);\n}\nbool early_visual_complete(const BrainConfig& cfg) noexcept {\n'''
new = '''std::uint32_t disparity_begin(const BrainConfig& cfg) noexcept { return complex_end(cfg); }\nstd::uint32_t disparity_end(const BrainConfig& cfg) noexcept {\n    const auto begin = disparity_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kDisparityCells, limit - begin);\n}\nstd::uint32_t detail_begin(const BrainConfig& cfg) noexcept { return disparity_end(cfg); }\nstd::uint32_t detail_end(const BrainConfig& cfg) noexcept {\n    const auto begin = detail_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kDetailCells, limit - begin);\n}\nstd::uint32_t prediction_begin(const BrainConfig& cfg) noexcept { return detail_end(cfg); }\nstd::uint32_t prediction_end(const BrainConfig& cfg) noexcept {\n    const auto begin = prediction_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kPredictionCells, limit - begin);\n}\nbool early_visual_complete(const BrainConfig& cfg) noexcept {\n'''
if old not in s: raise SystemExit('allocation anchor missing')
s = s.replace(old, new, 1)

old = '''bool is_disparity_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= disparity_begin(cfg) && neuron < disparity_end(cfg);\n}\nbool is_early_visual_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return is_v1_neuron(cfg, neuron) || is_simple_neuron(cfg, neuron) ||\n           is_complex_neuron(cfg, neuron) || is_disparity_neuron(cfg, neuron);\n}\n'''
new = '''bool is_disparity_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= disparity_begin(cfg) && neuron < disparity_end(cfg);\n}\nbool is_detail_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= detail_begin(cfg) && neuron < detail_end(cfg);\n}\nbool is_prediction_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= prediction_begin(cfg) && neuron < prediction_end(cfg);\n}\nbool visual_detail_complete(const BrainConfig& cfg) noexcept {\n    return early_visual_complete(cfg) &&\n           detail_end(cfg) - detail_begin(cfg) == kDetailCells &&\n           prediction_end(cfg) - prediction_begin(cfg) == kPredictionCells;\n}\nbool is_early_visual_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return is_v1_neuron(cfg, neuron) || is_simple_neuron(cfg, neuron) ||\n           is_complex_neuron(cfg, neuron) || is_disparity_neuron(cfg, neuron) ||\n           is_detail_neuron(cfg, neuron) || is_prediction_neuron(cfg, neuron);\n}\n'''
if old not in s: raise SystemExit('range predicate anchor missing')
s = s.replace(old, new, 1)

old = '''    if (high_res_vision_enabled()) {\n        visual_last_afferent_ms_.assign(VisionSystem::kHighResAfferentCount, kNoVisualSpike);\n        visual_last_afferent_response_.assign(VisionSystem::kHighResAfferentCount, 0.0F);\n    } else {\n        visual_last_afferent_ms_.clear();\n        visual_last_afferent_response_.clear();\n    }\n    reset_early_vision_telemetry();\n}\n'''
new = '''    if (high_res_vision_enabled()) {\n        visual_last_afferent_ms_.assign(VisionSystem::kHighResAfferentCount, kNoVisualSpike);\n        visual_last_afferent_response_.assign(VisionSystem::kHighResAfferentCount, 0.0F);\n    } else {\n        visual_last_afferent_ms_.clear();\n        visual_last_afferent_response_.clear();\n    }\n    if (visual_detail_complete(cfg_)) {\n        visual_detail_frame_counts_.assign(kDetailCells, 0U);\n        visual_world_prediction_.assign(kDetailCells, 0.0F);\n        visual_world_prediction_confidence_.assign(kV1Plane, 0.0F);\n    } else {\n        visual_detail_frame_counts_.clear();\n        visual_world_prediction_.clear();\n        visual_world_prediction_confidence_.clear();\n    }\n    visual_world_prediction_valid_ = false;\n    reset_early_vision_telemetry();\n}\n'''
if old not in s: raise SystemExit('configure state anchor missing')
s = s.replace(old, new, 1)

old = '''void Brain::reset_early_vision_telemetry() {\n    early_vision_telemetry_ = {};\n    early_vision_telemetry_.frame_started_ms = clock_.now_ms();\n}\n'''
new = '''void Brain::reset_early_vision_telemetry() {\n    early_vision_telemetry_ = {};\n    early_vision_telemetry_.frame_started_ms = clock_.now_ms();\n    if (!visual_detail_frame_counts_.empty()) {\n        std::fill(visual_detail_frame_counts_.begin(), visual_detail_frame_counts_.end(), 0U);\n    }\n}\n'''
if old not in s: raise SystemExit('telemetry reset anchor missing')
s = s.replace(old, new, 1)

old = '''    if (is_disparity_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.disparity_cells.push_back(neuron);\n        const auto rel = neuron - disparity_begin(cfg_);\n        const auto bin = std::min<std::uint32_t>(kDisparityBins - 1U, rel / kComplexPlane);\n        ++early_vision_telemetry_.disparity_spikes[bin];\n    }\n}\n'''
new = '''    if (is_disparity_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.disparity_cells.push_back(neuron);\n        const auto rel = neuron - disparity_begin(cfg_);\n        const auto bin = std::min<std::uint32_t>(kDisparityBins - 1U, rel / kComplexPlane);\n        ++early_vision_telemetry_.disparity_spikes[bin];\n        return;\n    }\n    if (is_detail_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.detail_cells.push_back(neuron);\n        const auto rel = neuron - detail_begin(cfg_);\n        if (rel < visual_detail_frame_counts_.size() &&\n            visual_detail_frame_counts_[rel] != std::numeric_limits<std::uint16_t>::max()) {\n            ++visual_detail_frame_counts_[rel];\n        }\n        return;\n    }\n    if (is_prediction_neuron(cfg_, neuron)) {\n        early_vision_telemetry_.prediction_error_cells.push_back(neuron);\n    }\n}\n'''
if old not in s: raise SystemExit('record spike anchor missing')
s = s.replace(old, new, 1)

# Insert fine detail propagation and predictive world-map finalization before raw afferent projection.
anchor = 'void Brain::project_visual_afferent(const RetinalSpike& spike) {'
idx = s.index(anchor)
insert = r'''void Brain::propagate_v1_to_detail(std::uint32_t neuron) {
    if (!visual_detail_complete(cfg_) || !is_v1_neuron(cfg_, neuron)) return;
    const auto rel = neuron - v1_begin(cfg_);
    const auto channel = rel / kV1Plane;
    const auto cell = rel % kV1Plane;
    if (channel >= kDetailChannels) return;
    const auto target = detail_begin(cfg_) + channel * kV1Plane + cell;
    if (target >= detail_end(cfg_)) return;

    // V2 detail preserves the full optic-nerve lattice but requires a cortical
    // V1 event first. Signed ON/OFF/opponent/motion pathways remain separate;
    // no feature has an object or identity meaning.
    const auto x = cell % VisionSystem::kHighResGanglionSide;
    const auto y = cell / VisionSystem::kHighResGanglionSide;
    const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
    const auto b0 = static_cast<std::uint16_t>(
        (channel * 3U + (x & 1U) * 7U + (y & 1U) * 11U) % cfg_.dendrites_per_neuron);
    const auto b1 = static_cast<std::uint16_t>((b0 + 13U) % cfg_.dendrites_per_neuron);
    dendrite_v_[base + b0] += 1.08F;
    dendrite_v_[base + b1] += 0.38F;
    activate(target);
}

bool Brain::finalize_visual_detail_frame() {
    if (!visual_detail_complete(cfg_) || visual_detail_frame_counts_.size() != kDetailCells ||
        visual_world_prediction_.size() != kDetailCells ||
        visual_world_prediction_confidence_.size() != kV1Plane) return false;

    std::vector<float> world(kDetailCells, 0.0F);
    std::vector<float> coverage(kV1Plane, 0.0F);
    constexpr auto side = VisionSystem::kHighResGanglionSide;

    const auto splat = [&](std::vector<float>& plane, float fx, float fy, float value) {
        fx = std::clamp(fx, 0.0F, static_cast<float>(side - 1U));
        fy = std::clamp(fy, 0.0F, static_cast<float>(side - 1U));
        const auto x0 = static_cast<std::uint32_t>(fx);
        const auto y0 = static_cast<std::uint32_t>(fy);
        const auto x1 = std::min<std::uint32_t>(side - 1U, x0 + 1U);
        const auto y1 = std::min<std::uint32_t>(side - 1U, y0 + 1U);
        const float tx = fx - static_cast<float>(x0);
        const float ty = fy - static_cast<float>(y0);
        plane[static_cast<std::size_t>(y0) * side + x0] += value * (1.0F - tx) * (1.0F - ty);
        plane[static_cast<std::size_t>(y0) * side + x1] += value * tx * (1.0F - ty);
        plane[static_cast<std::size_t>(y1) * side + x0] += value * (1.0F - tx) * ty;
        plane[static_cast<std::size_t>(y1) * side + x1] += value * tx * ty;
    };

    // Efference-copy remapping: retinotopic detail is projected into a compact
    // gaze-stable world trace using the same foveal geometry as the eye. This is
    // a coordinate transform, not an object recognizer.
    for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
        const auto gx = cell % side;
        const auto gy = cell / side;
        const float u = (static_cast<float>(gx) + 0.5F) / side * 2.0F - 1.0F;
        const float v = (static_cast<float>(gy) + 0.5F) / side * 2.0F - 1.0F;
        const float radius = std::sqrt(u * u + v * v);
        const float warped = radius > 1.0e-6F
            ? std::pow(std::min(radius, kVisualRootTwo) / kVisualRootTwo,
                       kVisualFovealWarpPower) * kVisualRootTwo
            : 0.0F;
        const float scale = radius > 1.0e-6F ? warped / radius : 0.0F;
        const float nx = std::clamp(vision_.gaze_x() + kVisualFieldRadius * u * scale, 0.0F, 1.0F);
        const float ny = std::clamp(vision_.gaze_y() + kVisualFieldRadius * v * scale, 0.0F, 1.0F);
        const float wx = nx * static_cast<float>(side - 1U);
        const float wy = ny * static_cast<float>(side - 1U);
        splat(coverage, wx, wy, 1.0F);

        for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
            const auto rel = ch * kV1Plane + cell;
            const auto count = visual_detail_frame_counts_[rel];
            if (count == 0U) continue;
            const float activity = 1.0F - std::exp(-0.52F * static_cast<float>(count));
            std::vector<float> proxy; // never used; keeps splat helper typed locally below
            (void)proxy;
            // Manual four-point splat into the channel plane without allocating a view.
            const auto x0 = static_cast<std::uint32_t>(std::floor(std::clamp(wx, 0.0F, static_cast<float>(side-1U))));
            const auto y0 = static_cast<std::uint32_t>(std::floor(std::clamp(wy, 0.0F, static_cast<float>(side-1U))));
            const auto x1 = std::min<std::uint32_t>(side-1U, x0+1U);
            const auto y1 = std::min<std::uint32_t>(side-1U, y0+1U);
            const float tx = wx-static_cast<float>(x0), ty=wy-static_cast<float>(y0);
            const auto base = static_cast<std::size_t>(ch) * kV1Plane;
            world[base + static_cast<std::size_t>(y0)*side+x0] += activity*(1.0F-tx)*(1.0F-ty);
            world[base + static_cast<std::size_t>(y0)*side+x1] += activity*tx*(1.0F-ty);
            world[base + static_cast<std::size_t>(y1)*side+x0] += activity*(1.0F-tx)*ty;
            world[base + static_cast<std::size_t>(y1)*side+x1] += activity*tx*ty;
        }
    }

    // Local horizontal/vertical cortical pooling makes the world trace tolerant
    // to one-cell sampling jitter while retaining changes at the 48x48 scale.
    std::vector<float> smooth(world.size(), 0.0F);
    for (std::uint32_t ch=0; ch<kDetailChannels; ++ch) {
        const auto base = static_cast<std::size_t>(ch)*kV1Plane;
        for (std::uint32_t y=0; y<side; ++y) for (std::uint32_t x=0; x<side; ++x) {
            float sum=0.0F, weight=0.0F;
            for (int dy=-1; dy<=1; ++dy) for (int dx=-1; dx<=1; ++dx) {
                const int xx=static_cast<int>(x)+dx, yy=static_cast<int>(y)+dy;
                if(xx<0||yy<0||xx>=static_cast<int>(side)||yy>=static_cast<int>(side)) continue;
                const float w=(dx==0&&dy==0)?1.0F:((dx==0||dy==0)?0.34F:0.16F);
                sum += w*world[base+static_cast<std::size_t>(yy)*side+static_cast<std::size_t>(xx)];
                weight += w;
            }
            smooth[base+static_cast<std::size_t>(y)*side+x]=weight?sum/weight:0.0F;
        }
    }
    world.swap(smooth);

    for (std::uint32_t ch=0; ch<kDetailChannels; ++ch) {
        const auto base=static_cast<std::size_t>(ch)*kV1Plane;
        for(std::uint32_t cell=0; cell<kV1Plane; ++cell) {
            if(world[base+cell] > 0.115F)
                early_vision_telemetry_.world_feature_cells.push_back(ch*kV1Plane+cell);
        }
    }

    bool any_error=false;
    if (visual_world_prediction_valid_) {
        for (std::uint32_t cell=0; cell<kV1Plane; ++cell) {
            if (coverage[cell] < 0.16F || visual_world_prediction_confidence_[cell] < 0.24F) continue;
            float diff=0.0F, energy=0.0F;
            for (std::uint32_t ch=0; ch<kDetailChannels; ++ch) {
                const auto i=static_cast<std::size_t>(ch)*kV1Plane+cell;
                diff += std::abs(world[i]-visual_world_prediction_[i]);
                energy += std::max(world[i], visual_world_prediction_[i]);
            }
            const float error = diff / (0.55F + energy);
            early_vision_telemetry_.prediction_error_energy += error;
            if (error < 0.205F) continue;

            early_vision_telemetry_.mismatch_world_cells.push_back(cell);
            const auto target=prediction_begin(cfg_)+cell;
            if(target>=prediction_end(cfg_)) continue;
            const auto base=static_cast<std::size_t>(target)*cfg_.dendrites_per_neuron;
            const auto b0=static_cast<std::uint16_t>((cell*3U)%cfg_.dendrites_per_neuron);
            const auto b1=static_cast<std::uint16_t>((b0+9U)%cfg_.dendrites_per_neuron);
            dendrite_v_[base+b0] += 1.05F + 0.85F*std::min(1.0F,error);
            dendrite_v_[base+b1] += 0.48F;
            activate(target);
            any_error=true;
        }
    }

    // Prediction is a slow working trace. Previously unseen world positions are
    // initialized immediately; familiar positions change slowly enough that a
    // brief surprising detail remains an error signal rather than rewriting the
    // expectation on first sight.
    for (std::uint32_t cell=0; cell<kV1Plane; ++cell) {
        if (coverage[cell] < 0.08F) continue;
        auto& confidence=visual_world_prediction_confidence_[cell];
        const bool known=confidence>=0.12F;
        for (std::uint32_t ch=0; ch<kDetailChannels; ++ch) {
            const auto i=static_cast<std::size_t>(ch)*kV1Plane+cell;
            visual_world_prediction_[i] = known
                ? 0.94F*visual_world_prediction_[i] + 0.06F*world[i]
                : world[i];
        }
        confidence=std::min(1.0F, confidence + 0.38F*std::min(1.0F,coverage[cell]));
    }
    visual_world_prediction_valid_=true;
    return any_error;
}

'''
s = s[:idx] + insert + s[idx:]

old = '''    record_early_visual_spike(neuron);\n    if (is_v1_neuron(cfg_, neuron)) propagate_v1_to_simple(neuron);\n    else if (is_simple_neuron(cfg_, neuron)) propagate_simple_to_complex(neuron);\n'''
new = '''    record_early_visual_spike(neuron);\n    if (is_v1_neuron(cfg_, neuron)) {\n        propagate_v1_to_simple(neuron);\n        propagate_v1_to_detail(neuron);\n    } else if (is_simple_neuron(cfg_, neuron)) {\n        propagate_simple_to_complex(neuron);\n    }\n'''
if old not in s: raise SystemExit('emit propagation anchor missing')
s = s.replace(old, new, 1)

old = '''    if (is_v1_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_early_visual_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
new = '''    if (is_v1_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_detail_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kDetailSparseFanout);\n    } else if (is_prediction_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kPredictionSparseFanout);\n    } else if (is_early_visual_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
if s.count(old) != 1: raise SystemExit(f'emit sparse anchor count={s.count(old)}')
s = s.replace(old, new, 1)

old = '''    if (is_v1_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_early_visual_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
new = '''    if (is_v1_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_detail_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kDetailSparseFanout);\n    } else if (is_prediction_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kPredictionSparseFanout);\n    } else if (is_early_visual_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
if old not in s: raise SystemExit('association sparse anchor missing')
s = s.replace(old, new, 1)

old = '''        const float anatomical_threshold =\n            is_disparity_neuron(cfg_, neuron) ? -60.0F :\n            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -59.2F :\n            -50.0F;\n'''
new = '''        const float anatomical_threshold =\n            is_prediction_neuron(cfg_, neuron) ? -60.5F :\n            is_detail_neuron(cfg_, neuron) ? -59.6F :\n            is_disparity_neuron(cfg_, neuron) ? -60.0F :\n            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -59.2F :\n            -50.0F;\n'''
if old not in s: raise SystemExit('threshold anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# -------------------------- brain_experience.cpp ---------------------------
p = Path('src/brain_experience.cpp')
s = p.read_text()
old = '''    for (std::uint32_t t = 0; t < frame_ms; ++t) {\n        while (cursor < result.spikes.size() && result.spikes[cursor].offset_ms == t) {\n            project_visual_afferent(result.spikes[cursor++]);\n        }\n        tick();\n    }\n    auto recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n'''
new = '''    for (std::uint32_t t = 0; t < frame_ms; ++t) {\n        while (cursor < result.spikes.size() && result.spikes[cursor].offset_ms == t) {\n            project_visual_afferent(result.spikes[cursor++]);\n        }\n        tick();\n    }\n    if (finalize_visual_detail_frame()) {\n        // Allow generic prediction-error neurons to become ordinary recurrent\n        // spikes before memory binding. No task-specific response is requested.\n        think(6);\n    }\n    auto recalled = memory_.recall(clock_.now_ms(), result.active_afferents);\n'''
if old not in s: raise SystemExit('visual finalize anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

# ------------------------------- tests ------------------------------------
test = r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <queue>
#include <set>
#include <vector>

namespace {
using shisei::Rgb8;
using shisei::RgbFrame;

shisei::BrainConfig cfg(){
    auto c=shisei::BrainConfig::smoke();
    c.neurons=80000; c.fanout=12; c.sensory_neurons=512; c.text_sensory_neurons=256;
    c.motor_neurons=512; c.motor_exploration_permille=0; return c;
}
RgbFrame canvas(Rgb8 bg={38,40,44}){RgbFrame f;f.width=192;f.height=192;f.pixels.assign((size_t)f.width*f.height,bg);return f;}
void rect(RgbFrame&f,int x0,int y0,int x1,int y1,Rgb8 c){for(int y=std::max(0,y0);y<std::min((int)f.height,y1);++y)for(int x=std::max(0,x0);x<std::min((int)f.width,x1);++x)f.pixels[(size_t)y*f.width+x]=c;}
void dot(RgbFrame&f,int cx,int cy,int r,Rgb8 c){for(int y=cy-r;y<=cy+r;++y)for(int x=cx-r;x<=cx+r;++x)if(x>=0&&y>=0&&x<(int)f.width&&y<(int)f.height&&((x-cx)*(x-cx)+(y-cy)*(y-cy)<=r*r))f.pixels[(size_t)y*f.width+x]=c;}
void line(RgbFrame&f,int x0,int y0,int x1,int y1,int w,Rgb8 c){const int steps=std::max(std::abs(x1-x0),std::abs(y1-y0));for(int i=0;i<=steps;++i){float t=steps?float(i)/steps:0;int x=std::lround(x0+(x1-x0)*t),y=std::lround(y0+(y1-y0)*t);rect(f,x-w,y-w,x+w+1,y+w+1,c);}}

RgbFrame five_scene(bool changed){
    auto f=canvas({46,48,52});
    // Dense but deterministic background structure prevents a toy blank-canvas solution.
    for(int y=12;y<180;y+=18)for(int x=12;x<180;x+=18){const int q=(x*13+y*7)%37;dot(f,x,y,1,{(uint8_t)(64+q),(uint8_t)(70+q/2),(uint8_t)(76+q/3)});}
    rect(f,26,26,72,72,{132,82,68}); line(f,32,58,65,39,2,{225,215,190}); dot(f,52,50,4,{210,62,55});
    rect(f,120,25,166,72,{65,103,142}); line(f,126,39,160,58,2,{225,225,205}); dot(f,143,49,4,{62,205,110});
    rect(f,73,73,119,119,{117,92,145}); line(f,80,96,112,96,2,{235,220,85}); dot(f,96,92,3,{65,195,225});
    rect(f,25,120,72,167,{94,132,83}); line(f,34,130,63,159,2,{230,210,195}); dot(f,49,145,4,{220,85,185});
    rect(f,120,120,167,167,{145,112,62}); line(f,128,157,158,130,2,{220,225,235}); dot(f,145,145,4,{85,115,230});
    if(changed){
        // Exactly five separated local changes; none is announced to the brain.
        dot(f,52,50,4,{62,205,110});                       // color
        line(f,126,58,160,39,2,{225,225,205});             // orientation
        dot(f,96,92,3,{210,70,55});                         // chromatic micro feature
        rect(f,45,142,54,149,{94,132,83});                  // remove/occlude local mark
        dot(f,151,139,3,{85,115,230}); dot(f,145,145,4,{145,112,62}); // shifted mark
    }
    return f;
}

RgbFrame face_like(bool twin,int brighten=0){
    auto f=canvas({58,60,64});
    // anonymous synthetic face-like geometry, never a real-person identity.
    const Rgb8 skin{(uint8_t)std::min(255,184+brighten),(uint8_t)std::min(255,139+brighten),(uint8_t)std::min(255,116+brighten)};
    for(int y=35;y<166;++y)for(int x=46;x<147;++x){const float dx=(x-96)/50.0F,dy=(y-98)/66.0F;if(dx*dx+dy*dy<1.0F)f.pixels[(size_t)y*f.width+x]=skin;}
    const int eye_shift=twin?2:0;
    line(f,63-eye_shift,75,84-eye_shift,72,2,{70,48,42}); line(f,108+eye_shift,72,129+eye_shift,76,2,{70,48,42});
    dot(f,75-eye_shift,83,5,{232,232,222}); dot(f,118+eye_shift,83,5,{232,232,222});
    dot(f,75-eye_shift,83,2,{52,76,70}); dot(f,118+eye_shift,83,2,{52,76,70});
    line(f,96,87,93,116,2,{139,93,78}); line(f,93,116,101,118,1,{139,93,78});
    line(f,75,132,96,136+(twin?2:0),2,{128,56,62}); line(f,96,136+(twin?2:0),119,131,2,{128,56,62});
    dot(f,twin?110:108,twin?105:103,1,{105,67,58});
    dot(f,twin?82:84,twin?112:110,1,{103,65,57});
    if(twin) line(f,58,98,63,101,1,{150,103,87}); else line(f,58,98,64,98,1,{150,103,87});
    return f;
}

std::vector<uint32_t> uniq(std::vector<uint32_t> v){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());return v;}
double jaccard(std::vector<uint32_t>a,std::vector<uint32_t>b){a=uniq(std::move(a));b=uniq(std::move(b));size_t i=0,j=0,c=0;while(i<a.size()&&j<b.size()){if(a[i]==b[j]){++c;++i;++j;}else if(a[i]<b[j])++i;else ++j;}const auto u=a.size()+b.size()-c;return u?double(c)/u:0.0;}

int clusters(std::vector<uint32_t> cells){
    constexpr int S=48; std::set<int> remaining; for(auto c:cells)remaining.insert((int)(c%(S*S)));
    int n=0; while(!remaining.empty()){
        const int seed=*remaining.begin(); remaining.erase(remaining.begin()); std::queue<int>q;q.push(seed);int area=0;
        while(!q.empty()){int p=q.front();q.pop();++area;int x=p%S,y=p/S;for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx){if(dx==0&&dy==0)continue;int xx=x+dx,yy=y+dy;if(xx<0||yy<0||xx>=S||yy>=S)continue;int k=yy*S+xx;auto it=remaining.find(k);if(it!=remaining.end()){remaining.erase(it);q.push(k);}}}
        if(area>=2)++n;
    } return n;
}
}

int main(){
    // 1) Gaze-stable representation: same synthetic face under changed fixation
    // and mild illumination should remain more similar than a near-twin whose
    // differences are only local geometry/details.
    shisei::Brain a(cfg());a.initialize();a.set_gaze(.47F,.50F);a.present_visual_frame(face_like(false,0),85,false);auto ta=a.early_vision_telemetry();
    shisei::Brain b(cfg());b.initialize();b.set_gaze(.53F,.50F);b.present_visual_frame(face_like(false,8),85,false);auto tb=b.early_vision_telemetry();
    shisei::Brain c(cfg());c.initialize();c.set_gaze(.47F,.50F);c.present_visual_frame(face_like(true,0),85,false);auto tc=c.early_vision_telemetry();
    assert(!ta.detail_cells.empty()&&!ta.world_feature_cells.empty());
    const double same=jaccard(ta.world_feature_cells,tb.world_feature_cells);
    const double twin=jaccard(ta.world_feature_cells,tc.world_feature_cells);
    assert(same > twin + 0.025);
    assert(twin < 0.985);

    // 2) Find-five-differences analogue. First acquire a prediction of scene A
    // with natural foveal fixations, then scan scene B. The test clusters only
    // Shisei's neural prediction-error locations; it never pixel-diffs A/B.
    shisei::Brain d(cfg());d.initialize();
    const auto base=five_scene(false), changed=five_scene(true);
    const std::array<std::pair<float,float>,5> gaze{{{.27F,.27F},{.74F,.27F},{.50F,.50F},{.27F,.74F},{.74F,.74F}}};
    for(int pass=0;pass<2;++pass)for(auto [gx,gy]:gaze){d.set_gaze(gx,gy);d.present_visual_frame(base,80,false);}
    std::vector<uint32_t> mismatch;std::size_t error_spikes=0;float error_energy=0;
    for(auto [gx,gy]:gaze){d.set_gaze(gx,gy);d.present_visual_frame(changed,80,false);auto t=d.early_vision_telemetry();mismatch.insert(mismatch.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());error_spikes+=t.prediction_error_cells.size();error_energy+=t.prediction_error_energy;}
    mismatch=uniq(std::move(mismatch));const int found=clusters(mismatch);
    assert(error_spikes>0);assert(error_energy>0.0F);
    assert(found>=5 && found<=8);

    std::cout<<"visual_detail_v2 ok same_face="<<same<<" near_twin="<<twin
             <<" mismatch_cells="<<mismatch.size()<<" clusters="<<found
             <<" prediction_spikes="<<error_spikes<<" error_energy="<<error_energy<<'\n';
}
'''
Path('tests/visual_detail_v2.cpp').write_text(test)

# ------------------------------- CMake ------------------------------------
p=Path('CMakeLists.txt');s=p.read_text()
old='foreach(test_name smoke development sensorimotor sensorimotor_scale motor_repertoire episodic_binding temporal_episode interference_recall vision vision_state vision_v4 early_visual_cortex)'
new='foreach(test_name smoke development sensorimotor sensorimotor_scale motor_repertoire episodic_binding temporal_episode interference_recall vision vision_state vision_v4 early_visual_cortex visual_detail_v2)'
if old not in s: raise SystemExit('CMake list anchor missing')
p.write_text(s.replace(old,new,1))

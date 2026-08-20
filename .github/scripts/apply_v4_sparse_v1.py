from pathlib import Path

p = Path('src/brain_core.cpp')
s = p.read_text()

anchor = 'namespace shisei {\n\nBrain::Brain(BrainConfig cfg)'
insert = '''namespace shisei {\nnamespace {\n\n// Human Eye v4 keeps the 48x48 x 8 x 2 optic nerve outside the recurrent\n// cortical graph. The first cortical visual stage is binocular: corresponding\n// left/right ganglion afferents converge onto the same retinotopic V1 cell but\n// arrive on eye-specific dendritic branches. This preserves 48x48 spatial\n// detail and binocular difference without making every optic-nerve fibre a\n// generic 1000-fanout recurrent neuron.\nconstexpr std::uint32_t kV1Plane =\n    static_cast<std::uint32_t>(VisionSystem::kHighResGanglionSide) *\n    VisionSystem::kHighResGanglionSide;\nconstexpr std::uint32_t kV1Cells = kV1Plane * VisionSystem::kRetinalPathways;\nconstexpr std::uint64_t kV1SparseFanout = 64ULL;\nconstexpr std::uint32_t kEyeMotorReserve = 64U;\n\nstd::uint32_t v1_begin(const BrainConfig& cfg) noexcept {\n    return std::min(cfg.sensory_neurons, cfg.neurons);\n}\n\nstd::uint32_t v1_limit(const BrainConfig& cfg) noexcept {\n    const auto motor_count = std::min(cfg.motor_neurons, cfg.neurons);\n    const auto motor_begin = cfg.neurons - motor_count;\n    return motor_begin > kEyeMotorReserve ? motor_begin - kEyeMotorReserve : motor_begin;\n}\n\nstd::uint32_t v1_end(const BrainConfig& cfg) noexcept {\n    const auto begin = v1_begin(cfg);\n    const auto limit = v1_limit(cfg);\n    if (limit <= begin) return begin;\n    return begin + std::min<std::uint32_t>(kV1Cells, limit - begin);\n}\n\nbool is_v1_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {\n    return neuron >= v1_begin(cfg) && neuron < v1_end(cfg);\n}\n\n} // namespace\n\nBrain::Brain(BrainConfig cfg)'''
if anchor not in s:
    raise SystemExit('missing namespace anchor')
s = s.replace(anchor, insert, 1)

old = '''bool Brain::high_res_vision_enabled() const noexcept {\n    if (cfg_.neurons == 0 || cfg_.dendrites_per_neuron == 0) return false;\n    const auto legacy_end = std::min(cfg_.sensory_neurons, cfg_.neurons);\n    const auto motor_count = std::min(cfg_.motor_neurons, cfg_.neurons);\n    const auto motor_first = cfg_.neurons - motor_count;\n    return motor_first > legacy_end + VisionSystem::kHighResAfferentCount;\n}\n'''
new = '''bool Brain::high_res_vision_enabled() const noexcept {\n    if (cfg_.neurons == 0 || cfg_.dendrites_per_neuron == 0) return false;\n    return v1_end(cfg_) - v1_begin(cfg_) == kV1Cells;\n}\n'''
if old not in s:
    raise SystemExit('missing high_res_vision_enabled anchor')
s = s.replace(old, new, 1)

old = '''void Brain::project_visual_afferent(const RetinalSpike& spike) {\n    if (!VisionSystem::is_high_res_afferent(spike.sensory_neuron)) {\n        stimulate(spike.sensory_neuron, 16.0F + 5.0F * spike.response);\n        return;\n    }\n    constexpr std::uint32_t side = VisionSystem::kHighResGanglionSide;\n    constexpr std::uint32_t plane = side * side;\n    constexpr std::uint32_t eye_stride = plane * VisionSystem::kRetinalPathways;\n    const auto relative = spike.sensory_neuron - VisionSystem::kHighResAfferentBase;\n    const auto eye = std::min<std::uint32_t>(1U, relative / eye_stride);\n    const auto column = relative % eye_stride;\n    const auto cortex_begin = std::min(cfg_.sensory_neurons, cfg_.neurons);\n    const auto target = cortex_begin + column * 2U + eye;\n    if (target >= cfg_.neurons || target >= oculomotor_begin()) return;\n    const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n    const auto b0 = static_cast<std::uint16_t>((column + eye * 7U) % cfg_.dendrites_per_neuron);\n    const auto b1 = static_cast<std::uint16_t>((b0 + 11U) % cfg_.dendrites_per_neuron);\n    const float drive = 0.60F + 0.72F * std::clamp(spike.response, 0.0F, 1.0F);\n    dendrite_v_[base + b0] += drive;\n    dendrite_v_[base + b1] += drive * 0.88F;\n    activate(target);\n}\n'''
new = '''void Brain::project_visual_afferent(const RetinalSpike& spike) {\n    if (!VisionSystem::is_high_res_afferent(spike.sensory_neuron)) {\n        stimulate(spike.sensory_neuron, 16.0F + 5.0F * spike.response);\n        return;\n    }\n\n    constexpr std::uint32_t plane = kV1Plane;\n    constexpr std::uint32_t eye_stride = plane * VisionSystem::kRetinalPathways;\n    const auto relative = spike.sensory_neuron - VisionSystem::kHighResAfferentBase;\n    const auto eye = std::min<std::uint32_t>(1U, relative / eye_stride);\n    const auto within_eye = relative % eye_stride;\n    const auto channel = std::min<std::uint32_t>(\n        VisionSystem::kRetinalPathways - 1U, within_eye / plane);\n    const auto retinal_cell = within_eye % plane;\n\n    // Binocular convergence happens here rather than in the retina. The same\n    // retinotopic/channel cell receives both eyes, while separate dendritic\n    // branches retain eye-of-origin for later disparity/vergence learning.\n    const auto target = v1_begin(cfg_) + channel * plane + retinal_cell;\n    if (target >= v1_end(cfg_)) return;\n\n    const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n    const auto eye_phase = eye * 8U +\n        ((static_cast<std::uint32_t>(spike.x) & 1U) << 2U) +\n        (static_cast<std::uint32_t>(spike.y) & 3U);\n    const auto b0 = static_cast<std::uint16_t>(eye_phase % cfg_.dendrites_per_neuron);\n    const auto b1 = static_cast<std::uint16_t>((eye_phase + 16U) % cfg_.dendrites_per_neuron);\n    const float drive = 0.34F + 0.56F * std::clamp(spike.response, 0.0F, 1.0F);\n    dendrite_v_[base + b0] += drive;\n    dendrite_v_[base + b1] += drive * 0.72F;\n    activate(target);\n}\n'''
if old not in s:
    raise SystemExit('missing project_visual_afferent anchor')
s = s.replace(old, new, 1)

old = '''    const auto begin = network_.edge_begin(neuron);\n    const auto end = network_.edge_end(neuron);\n    auto& edges = network_.edges_mut();\n'''
new = '''    const auto begin = network_.edge_begin(neuron);\n    auto end = network_.edge_end(neuron);\n    // V1 is a sparse early sensory projection. Allowing the generic 1000-edge\n    // recurrent fanout here causes an artificial avalanche that biology avoids\n    // through strongly local, sparse feed-forward/recurrent microcircuits.\n    if (is_v1_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseFanout);\n    }\n    auto& edges = network_.edges_mut();\n'''
if old not in s:
    raise SystemExit('missing emit_spike edge anchor')
s = s.replace(old, new, 1)

p.write_text(s)

# Tighten the v4 regression so it catches a return to the 1000-fanout visual avalanche.
t = Path('tests/vision_v4.cpp')
ts = t.read_text()
old = ''' assert(b.vision().ganglion_side()==48);assert(lived.active_afferents.size()>100);assert(b.stats().total_spikes>before);assert(b.memory().size()>=1);\n'''
new = ''' assert(b.vision().ganglion_side()==48);assert(lived.active_afferents.size()>100);assert(b.stats().total_spikes>before);assert(b.memory().size()>=1);\n assert(b.stats().total_synaptic_events < 2500000ULL);\n'''
if old not in ts:
    raise SystemExit('missing vision_v4 test anchor')
t.write_text(ts.replace(old, new, 1))

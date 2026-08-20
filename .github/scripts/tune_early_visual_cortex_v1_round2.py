from pathlib import Path

# Motor exploration refractory state (transient physiology; no checkpoint format change).
p = Path('include/shisei/brain.hpp')
s = p.read_text()
anchor = '''    std::uint64_t next_motor_decode_ms_ = 0;\n    std::uint64_t motor_suppress_until_ms_ = 0;\n'''
insert = '''    std::uint64_t next_motor_decode_ms_ = 0;\n    std::uint64_t motor_suppress_until_ms_ = 0;\n    std::uint64_t next_motor_exploration_ms_ = 0;\n'''
if anchor not in s: raise SystemExit('motor field anchor missing')
p.write_text(s.replace(anchor, insert, 1))

# Motor command timing: one spontaneous primitive gets a chance to become an
# action before another primitive competes in the same decoder window.
p = Path('src/brain_motor.cpp')
s = p.read_text()
anchor = '''    const auto now = clock_.now_ms();\n    std::uint32_t chosen = static_cast<std::uint32_t>(maintenance_rng_.next() & 0xFFULL);\n'''
insert = '''    const auto now = clock_.now_ms();\n    if (now < next_motor_exploration_ms_) return;\n    std::uint32_t chosen = static_cast<std::uint32_t>(maintenance_rng_.next() & 0xFFULL);\n'''
# This exact fragment appears once in maybe_motor_explore (oculomotor uses &3ULL).
if anchor not in s: raise SystemExit('motor now anchor missing')
s = s.replace(anchor, insert, 1)
anchor = '''    motor_channel_command_until_ms_[chosen] = now + kMotorNoveltyCooldownMs;\n    ++stats_.motor_explorations;\n'''
insert = '''    motor_channel_command_until_ms_[chosen] = now + kMotorNoveltyCooldownMs;\n    next_motor_exploration_ms_ = now + 18U;\n    ++stats_.motor_explorations;\n'''
if anchor not in s: raise SystemExit('motor cooldown anchor missing')
p.write_text(s.replace(anchor, insert, 1))

# Early visual physiology tuning.
p = Path('src/brain_core.cpp')
s = p.read_text()
s = s.replace('constexpr std::uint64_t kEarlyVisualSparseFanout = 64ULL;',
              'constexpr std::uint64_t kV1SparseRecurrentFanout = 8ULL;\nconstexpr std::uint64_t kEarlyVisualSparseFanout = 64ULL;', 1)

start = s.index('void Brain::propagate_v1_to_simple(std::uint32_t neuron) {')
end = s.index('void Brain::propagate_simple_to_complex(std::uint32_t neuron) {', start)
new_fn = r'''void Brain::propagate_v1_to_simple(std::uint32_t neuron) {
    if (!early_visual_complete(cfg_) || !is_v1_neuron(cfg_, neuron)) return;
    const auto rel = neuron - v1_begin(cfg_);
    const auto channel = rel / kV1Plane;
    if (channel >= 6U) return;
    const auto cell = rel % kV1Plane;
    const int x = static_cast<int>(cell % VisionSystem::kHighResGanglionSide);
    const int y = static_cast<int>(cell / VisionSystem::kHighResGanglionSide);
    static constexpr std::array<int, 4> dx{1, 1, 0, 1};
    static constexpr std::array<int, 4> dy{0, 1, 1, -1};
    const auto now = static_cast<std::uint32_t>(clock_.now_ms());

    // Simple-cell orientation preference is a local spatiotemporal coincidence:
    // a V1 spike becomes strong evidence only when nearby V1 cells on the same
    // axis fired within a few milliseconds. This is low-level anatomy, not a
    // fixed object/shape classifier; no unit knows what a line or object is.
    for (std::uint32_t ori = 0; ori < kSimpleOrientations; ++ori) {
        std::uint32_t support = 1U;
        for (int radius = 1; radius <= 2; ++radius) {
            for (int sign : {-1, 1}) {
                const int nx = x + sign * radius * dx[ori];
                const int ny = y + sign * radius * dy[ori];
                if (nx < 0 || ny < 0 ||
                    nx >= static_cast<int>(VisionSystem::kHighResGanglionSide) ||
                    ny >= static_cast<int>(VisionSystem::kHighResGanglionSide)) continue;
                const auto neighbour = v1_begin(cfg_) + channel * kV1Plane +
                    static_cast<std::uint32_t>(ny) * VisionSystem::kHighResGanglionSide +
                    static_cast<std::uint32_t>(nx);
                const auto last = last_spike_ms_[neighbour];
                if (last == std::numeric_limits<std::uint32_t>::max() || last > now || now - last > 5U)
                    continue;
                support += radius == 1 ? 2U : 1U;
            }
        }
        if (support < 3U) continue;

        const auto target = simple_begin(cfg_) + ori * kV1Plane + cell;
        const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
        const auto branch = static_cast<std::uint16_t>(
            (channel * 5U + ori * 7U) % cfg_.dendrites_per_neuron);
        dendrite_v_[base + branch] += 0.88F + 0.13F * static_cast<float>(std::min(5U, support));
        activate(target);
    }
}

'''
s = s[:start] + new_fn + s[end:]

start = s.index('void Brain::propagate_simple_to_complex(std::uint32_t neuron) {')
end = s.index('void Brain::project_visual_afferent(const RetinalSpike& spike) {', start)
new_fn = r'''void Brain::propagate_simple_to_complex(std::uint32_t neuron) {
    if (!early_visual_complete(cfg_) || !is_simple_neuron(cfg_, neuron)) return;
    const auto rel = neuron - simple_begin(cfg_);
    const auto ori = rel / kV1Plane;
    const auto cell = rel % kV1Plane;
    const auto x = static_cast<std::uint32_t>(cell % VisionSystem::kHighResGanglionSide);
    const auto y = static_cast<std::uint32_t>(cell / VisionSystem::kHighResGanglionSide);
    const int cx = static_cast<int>(x / 2U);
    const int cy = static_cast<int>(y / 2U);

    // Neighbouring simple cells of the same orientation converge on overlapping
    // complex-cell pools. The shared branch creates limited position tolerance
    // while preserving orientation and local spatial structure.
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            const int tx = cx + ox;
            const int ty = cy + oy;
            if (tx < 0 || ty < 0 || tx >= static_cast<int>(kComplexSide) ||
                ty >= static_cast<int>(kComplexSide)) continue;
            const auto target = complex_begin(cfg_) + ori * kComplexPlane +
                static_cast<std::uint32_t>(ty) * kComplexSide + static_cast<std::uint32_t>(tx);
            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
            const auto branch = static_cast<std::uint16_t>((ori * 7U) % cfg_.dendrites_per_neuron);
            dendrite_v_[base + branch] += (ox == 0 && oy == 0) ? 0.62F : 0.30F;
            activate(target);
        }
    }
}

'''
s = s[:start] + new_fn + s[end:]

old_emit = '''    if (is_early_visual_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
new_emit = '''    if (is_v1_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_early_visual_neuron(cfg_, neuron)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
if old_emit not in s: raise SystemExit('emit sparse fanout anchor missing')
s = s.replace(old_emit, new_emit, 1)

old_assoc = '''    if (is_early_visual_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
new_assoc = '''    if (is_v1_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);\n    } else if (is_early_visual_neuron(cfg_, source)) {\n        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);\n    }\n'''
if old_assoc not in s: raise SystemExit('association sparse fanout anchor missing')
s = s.replace(old_assoc, new_assoc, 1)

s = s.replace('is_disparity_neuron(cfg_, neuron) ? -60.0F :\n            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -58.5F :',
              'is_disparity_neuron(cfg_, neuron) ? -60.0F :\n            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -59.2F :', 1)
# Initialize the transient motor refractory on fresh birth.
s = s.replace('motor_suppress_until_ms_ = 0;\n    last_motor_emit_ms_ = 0;',
              'motor_suppress_until_ms_ = 0;\n    next_motor_exploration_ms_ = 0;\n    last_motor_emit_ms_ = 0;', 1)
p.write_text(s)

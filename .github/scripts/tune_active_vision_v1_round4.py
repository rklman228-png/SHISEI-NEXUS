from pathlib import Path

p = Path('tests/active_vision.cpp')
s = p.read_text()
if 'channel_dice ch=' in s:
    raise SystemExit(0)

anchor = '''    const float same_order_invariant = dice(a.cue, reordered.cue);\n    const float near_twin_overlap = dice(a.cue, near.cue);\n\n'''
insert = anchor + r'''    constexpr std::uint32_t world0 = 155'296U;
    constexpr std::uint32_t world_plane = 96U * 96U;
    auto channel = [&](const std::vector<std::uint32_t>& cue, std::uint32_t ch) {
        std::vector<std::uint32_t> out;
        const auto lo = world0 + ch * world_plane;
        const auto hi = lo + world_plane;
        for (const auto n : cue) if (n >= lo && n < hi) out.push_back(n);
        return out;
    };
    auto range = [&](const std::vector<std::uint32_t>& cue, std::uint32_t first, std::uint32_t last) {
        std::vector<std::uint32_t> out;
        const auto lo = world0 + first * world_plane;
        const auto hi = world0 + last * world_plane;
        for (const auto n : cue) if (n >= lo && n < hi) out.push_back(n);
        return out;
    };
    for (std::uint32_t ch = 0; ch < 8U; ++ch) {
        const auto ca = channel(a.cue, ch);
        const auto cr = channel(reordered.cue, ch);
        const auto cn = channel(near.cue, ch);
        std::cout << "channel_dice ch=" << ch
                  << " reorder=" << dice(ca, cr)
                  << " near=" << dice(ca, cn)
                  << " n=" << ca.size() << '\n';
    }
    const auto a_static = range(a.cue, 0U, 6U);
    const auto r_static = range(reordered.cue, 0U, 6U);
    const auto n_static = range(near.cue, 0U, 6U);
    const auto a_motion = range(a.cue, 6U, 8U);
    const auto r_motion = range(reordered.cue, 6U, 8U);
    const auto n_motion = range(near.cue, 6U, 8U);
    std::cout << "static_dice reorder=" << dice(a_static, r_static)
              << " near=" << dice(a_static, n_static)
              << " motion_reorder=" << dice(a_motion, r_motion)
              << " motion_near=" << dice(a_motion, n_motion) << '\n';

'''
if anchor not in s: raise SystemExit('round4 diagnostic anchor missing')
s = s.replace(anchor, insert, 1)
p.write_text(s)

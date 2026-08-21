#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {

shisei::BrainConfig cfg() {
    shisei::BrainConfig c;
    c.neurons = 100'000;
    c.fanout = 8;
    c.dendrites_per_neuron = 32;
    c.motor_exploration_permille = 0;
    c.structural_maintenance_samples = 32;
    c.structural_regrowth_attempts = 8;
    c.association_samples_per_pass = 8;
    return c;
}

shisei::RgbFrame portrait_like() {
    shisei::RgbFrame f;
    f.width = f.height = 192;
    f.pixels.resize(static_cast<std::size_t>(f.width) * f.height);
    for (std::uint32_t y = 0; y < f.height; ++y) {
        for (std::uint32_t x = 0; x < f.width; ++x) {
            const float dx = (static_cast<float>(x) - 96.0F) / 68.0F;
            const float dy = (static_cast<float>(y) - 96.0F) / 84.0F;
            const float r2 = dx*dx + dy*dy;
            int lum = r2 < 1.0F ? 166 : 104;
            lum += static_cast<int>((x * 11U + y * 7U + (x/5U)*13U + (y/3U)*5U) % 29U) - 14;
            if ((x > 55U && x < 86U && y > 70U && y < 82U) ||
                (x > 106U && x < 137U && y > 70U && y < 82U)) lum -= 42;
            if (x > 91U && x < 101U && y > 82U && y < 119U) lum -= 15;
            if (y > 126U && y < 133U && x > 72U && x < 120U) lum -= 34;
            const int warm = r2 < 1.0F ? 14 : 0;
            f.pixels[static_cast<std::size_t>(y) * f.width + x] = shisei::Rgb8{
                static_cast<std::uint8_t>(std::clamp(lum + warm, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum + 2, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum - warm/2, 0, 255))};
        }
    }
    return f;
}

void patch(shisei::RgbFrame& f, int cx, int cy, int radius, int delta) {
    for (int y = cy-radius; y <= cy+radius; ++y) {
        for (int x = cx-radius; x <= cx+radius; ++x) {
            if (x < 0 || y < 0 || x >= static_cast<int>(f.width) || y >= static_cast<int>(f.height)) continue;
            auto& p = f.pixels[static_cast<std::size_t>(y) * f.width + static_cast<std::size_t>(x)];
            p.r = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.r) + delta, 0, 255));
            p.g = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.g) - delta/4, 0, 255));
            p.b = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.b) + delta/6, 0, 255));
        }
    }
}

float dice(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {
    std::sort(a.begin(), a.end()); a.erase(std::unique(a.begin(), a.end()), a.end());
    std::sort(b.begin(), b.end()); b.erase(std::unique(b.begin(), b.end()), b.end());
    std::size_t i=0,j=0,common=0;
    while (i<a.size() && j<b.size()) {
        if (a[i]==b[j]) { ++common; ++i; ++j; }
        else if (a[i]<b[j]) ++i;
        else ++j;
    }
    if (a.empty() || b.empty()) return 0.0F;
    return static_cast<float>(2.0 * static_cast<double>(common) /
                              static_cast<double>(a.size()+b.size()));
}

struct ScanResult {
    std::vector<std::uint32_t> cue;
    std::uint32_t fixations = 0;
    float retained = 0.0F;
    std::size_t cue_trace = 0;
};

ScanResult scan(const shisei::RgbFrame& frame,
                const std::array<std::array<float,2>,5>& gazes) {
    shisei::Brain b(cfg());
    b.initialize();
    b.grow_to(250'000U);
    assert(b.visual_detail_cortex_enabled());
    assert(b.motor_begin_id() == 95'904U);

    for (const auto& g : gazes) {
        b.set_gaze(g[0], g[1]);
        b.present_visual_frame(frame, 52U, false);
    }
    const auto& t = b.early_vision_telemetry();
    assert(t.scan_fixations >= 5U);
    assert(t.scan_cue_cells.size() > 80U && t.scan_cue_cells.size() <= 192U);
    for (const auto n : t.scan_cue_cells) assert(n >= 155'296U && n < 229'024U);
    assert(!b.memory().episodes().empty());
    const auto& e = b.memory().episodes().back();
    assert(!e.cue.empty());
    assert(!e.cue_trace.empty());
    return {t.scan_cue_cells, t.scan_fixations, t.scan_retained_energy, e.cue_trace.size()};
}

} // namespace

int main() {
    const auto base = portrait_like();
    auto twin = base;
    // Five small local differences, deliberately distributed across likely
    // fixation regions. The brain receives only pixels/retinal activity; these
    // coordinates and the fact this is a "twin" exist only in the test harness.
    patch(twin, 68, 76, 2, 28);
    patch(twin, 122, 78, 2, -30);
    patch(twin, 96, 103, 2, 25);
    patch(twin, 78, 128, 2, -27);
    patch(twin, 114, 130, 2, 29);

    const std::array<std::array<float,2>,5> order_a{{
        {{0.36F,0.40F}}, {{0.64F,0.40F}}, {{0.50F,0.52F}}, {{0.40F,0.66F}}, {{0.60F,0.66F}}
    }};
    const std::array<std::array<float,2>,5> order_b{{
        {{0.60F,0.66F}}, {{0.40F,0.66F}}, {{0.50F,0.52F}}, {{0.64F,0.40F}}, {{0.36F,0.40F}}
    }};

    const auto a = scan(base, order_a);
    const auto reordered = scan(base, order_b);
    const auto near = scan(twin, order_a);
    const float same_order_invariant = dice(a.cue, reordered.cue);
    const float near_twin_overlap = dice(a.cue, near.cue);

    constexpr std::uint32_t world0 = 155'296U;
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

    std::cout << "active_scan cue=" << a.cue.size()
              << " fixations=" << a.fixations
              << " retained=" << a.retained
              << " cue_trace=" << a.cue_trace
              << " reorder_dice=" << same_order_invariant
              << " near_twin_dice=" << near_twin_overlap << '\n';

    // Structural requirements are hard from the first run. The discrimination
    // margin is printed diagnostically first and tightened after observing the
    // real model rather than choosing a number to fit an assumption.
    assert(a.fixations >= 5U);
    assert(a.cue.size() <= 192U);
    assert(a.cue_trace >= a.cue.size());
    assert(same_order_invariant > 0.35F);
    assert(a.cue != near.cue);

    // A gap longer than the scan horizon must start a new current percept while
    // leaving episodic memory intact.
    shisei::Brain reset(cfg());
    reset.initialize();
    reset.grow_to(250'000U);
    reset.set_gaze(0.36F, 0.40F);
    reset.present_visual_frame(base, 52U, false);
    reset.set_gaze(0.64F, 0.40F);
    reset.present_visual_frame(base, 52U, false);
    assert(reset.early_vision_telemetry().scan_fixations >= 2U);
    const auto memories_before = reset.memory().size();
    reset.think(360U);
    reset.set_gaze(0.50F, 0.52F);
    reset.present_visual_frame(base, 52U, false);
    assert(reset.early_vision_telemetry().scan_fixations == 1U);
    assert(reset.memory().size() >= memories_before);

    std::cout << "active_vision_v1 ok\n";
}

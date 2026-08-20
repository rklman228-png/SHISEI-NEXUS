#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include "shisei/vision.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <vector>

namespace {

shisei::RgbFrame make_scene() {
    shisei::RgbFrame frame;
    frame.width = 128;
    frame.height = 96;
    frame.pixels.resize(static_cast<std::size_t>(frame.width) * frame.height);

    for (std::uint32_t y = 0; y < frame.height; ++y) {
        for (std::uint32_t x = 0; x < frame.width; ++x) {
            auto& p = frame.pixels[static_cast<std::size_t>(y) * frame.width + x];
            if (x < frame.width / 2U) p = {220, 35, 30};
            else p = {35, 205, 45};

            const auto dx = static_cast<int>(x) - 64;
            const auto dy = static_cast<int>(y) - 48;
            if (dx * dx + dy * dy < 15 * 15) p = {30, 70, 235};
        }
    }
    return frame;
}

float sum_plane(const std::vector<float>& values) {
    return std::accumulate(values.begin(), values.end(), 0.0F);
}

std::size_t common_count(const std::vector<std::uint32_t>& a,
                         const std::vector<std::uint32_t>& b) {
    std::size_t i = 0, j = 0, common = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] == b[j]) { ++common; ++i; ++j; }
        else if (a[i] < b[j]) ++i;
        else ++j;
    }
    return common;
}

} // namespace

int main() {
    const auto scene = make_scene();

    // Full 100k anatomy has 2048 non-text sensory cells. The retinal layout
    // consumes 12x12 positions x 6 opponent channels x 2 eyes = 1728 cells,
    // leaving a small legacy/general sensory strip below it.
    shisei::VisionSystem vision(2048, 2048);
    assert(vision.enabled());
    assert(vision.ganglion_side() == 12);
    assert(vision.receptor_side() == 48);
    assert(vision.sensory_count() == 1728);
    assert(vision.sensory_begin() == 2368);
    assert(vision.sensory_end() == 4096);

    auto first = vision.process(scene, 40, true);
    assert(!first.spikes.empty());
    assert(!first.active_afferents.empty());
    for (const auto n : first.active_afferents) {
        assert(n >= vision.sensory_begin() && n < vision.sensory_end());
    }

    float rg = 0.0F, gr = 0.0F, by = 0.0F, yb = 0.0F, on = 0.0F, off = 0.0F;
    for (std::uint8_t eye = 0; eye < 2; ++eye) {
        on += sum_plane(first.debug.ganglion[eye][0]);
        off += sum_plane(first.debug.ganglion[eye][1]);
        rg += sum_plane(first.debug.ganglion[eye][2]);
        gr += sum_plane(first.debug.ganglion[eye][3]);
        by += sum_plane(first.debug.ganglion[eye][4]);
        yb += sum_plane(first.debug.ganglion[eye][5]);
    }
    assert(on > 0.1F && off > 0.1F);
    assert(rg > 0.1F && gr > 0.1F);
    assert(by > 0.1F || yb > 0.1F);

    // Changing gaze changes the retinal afferent population instead of handing
    // the whole source image to the brain at uniform resolution.
    const auto old_afferents = first.active_afferents;
    vision.set_gaze(0.25F, 0.50F);
    auto shifted = vision.process(scene, 40, false);
    const auto common = common_count(old_afferents, shifted.active_afferents);
    assert(common < std::min(old_afferents.size(), shifted.active_afferents.size()));

    // The smoke brain gets a scaled 4x4 retina through the same code path. A
    // visual frame must enter ordinary episodic/plastic dynamics without any
    // object labels or classifier output.
    auto cfg = shisei::BrainConfig::smoke();
    shisei::Brain brain(cfg);
    brain.initialize();
    const auto before = brain.clock().now_ms();
    const auto visual = brain.present_visual_frame(scene, 32, false);
    assert(brain.clock().now_ms() >= before + 32U);
    assert(brain.vision().ganglion_side() == 4);
    assert(brain.vision().sensory_count() == 192);
    assert(!visual.active_afferents.empty());
    assert(brain.stats().episodic_memories >= 1);

    std::cout << "ok: full_ganglion=" << vision.ganglion_side()
              << " full_afferents=" << first.active_afferents.size()
              << " smoke_afferents=" << visual.active_afferents.size()
              << " opponent_rg=" << rg
              << " opponent_gr=" << gr << '\n';
}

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

void patch_gray(shisei::RgbFrame& f, int cx, int cy, int radius, int delta) {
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

std::vector<float> orientation_scan_vector(
    const shisei::RgbFrame& frame,
    const std::array<std::array<float,2>,5>& gazes) {
    shisei::Brain b(cfg()); b.initialize(); b.grow_to(250'000U);
    std::vector<float> pooled(256U, 0.0F);
    for (const auto& g : gazes) {
        b.set_gaze(g[0], g[1]);
        b.present_visual_frame(frame, 52U, false);
        const auto& v = b.early_vision_telemetry().frame_world_orientation_energy;
        assert(v.size() == pooled.size());
        for (std::size_t i=0;i<v.size();++i) pooled[i] = std::max(pooled[i], v[i]);
    }
    // Normalize each world tile after commutative max-pooling across fixations.
    for (std::size_t tile=0; tile<64U; ++tile) {
        float sum=0.0F; for (std::size_t o=0;o<4U;++o) sum += pooled[tile*4U+o];
        if (sum > 1.0e-6F) for (std::size_t o=0;o<4U;++o) pooled[tile*4U+o] /= sum;
    }
    return pooled;
}

float vector_l1(const std::vector<float>& a,const std::vector<float>& b) {
    assert(a.size()==b.size()); double s=0.0; for(std::size_t i=0;i<a.size();++i)s+=std::abs(a[i]-b[i]);
    return static_cast<float>(s / static_cast<double>(a.size()));
}
float vector_cos(const std::vector<float>& a,const std::vector<float>& b) {
    assert(a.size()==b.size()); double ab=0,aa=0,bb=0; for(std::size_t i=0;i<a.size();++i){ab+=a[i]*b[i];aa+=a[i]*a[i];bb+=b[i]*b[i];}
    return aa>0&&bb>0?static_cast<float>(ab/std::sqrt(aa*bb)):0.0F;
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
    std::vector<float> luma_contrast;
    std::vector<float> luma_gradient;
};

ScanResult scan(const shisei::RgbFrame& frame,
                const std::array<std::array<float,2>,5>& gazes) {
    shisei::Brain b(cfg());
    b.initialize();
    b.grow_to(250'000U);
    b.grow_to(259'216U);
    assert(b.visual_detail_cortex_enabled());
    assert(b.motor_begin_id() == 95'904U);

    for (const auto& g : gazes) {
        b.set_gaze(g[0], g[1]);
        b.present_visual_frame(frame, 52U, false);
    }
    const auto& t = b.early_vision_telemetry();
    assert(t.scan_fixations >= 5U);
    assert(t.scan_cue_cells.size() > 700U && t.scan_cue_cells.size() <= 1'200U);
    assert(b.config().memory_engram_neurons >= t.scan_cue_cells.size());
    for (const auto n : t.scan_cue_cells) assert(n >= 250'000U && n < 259'216U);
    assert(!b.memory().episodes().empty());
    const auto& e = b.memory().episodes().back();
    assert(!e.cue.empty());
    assert(!e.cue_trace.empty());
    return {t.scan_cue_cells, t.scan_fixations, t.scan_retained_energy, e.cue_trace.size(),
            t.scan_luma_tail_contrast, t.scan_luma_tail_gradient};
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
    auto gray_twin = base;
    patch_gray(gray_twin, 68, 76, 2, 24);
    patch_gray(gray_twin, 122, 78, 2, -25);
    patch_gray(gray_twin, 96, 103, 2, 22);
    patch_gray(gray_twin, 78, 128, 2, -23);
    patch_gray(gray_twin, 114, 130, 2, 25);
    const auto gray_near = scan(gray_twin, order_a);
    auto micro_gray_twin = base;
    patch_gray(micro_gray_twin, 68, 76, 1, 18);
    patch_gray(micro_gray_twin, 122, 78, 1, -19);
    patch_gray(micro_gray_twin, 96, 103, 1, 17);
    patch_gray(micro_gray_twin, 78, 128, 1, -18);
    patch_gray(micro_gray_twin, 114, 130, 1, 19);
    const auto micro_gray_near = scan(micro_gray_twin, order_a);
    const float same_order_invariant = dice(a.cue, reordered.cue);
    const float near_twin_overlap = dice(a.cue, near.cue);
    const float gray_near_twin_overlap = dice(a.cue, gray_near.cue);

    const auto oa = orientation_scan_vector(base, order_a);
    const auto oor = orientation_scan_vector(base, order_b);
    const auto on = orientation_scan_vector(twin, order_a);
    const auto og = orientation_scan_vector(gray_twin, order_a);
    std::cout << "orientation_structure reorder_l1=" << vector_l1(oa,oor)
              << " near_l1=" << vector_l1(oa,on)
              << " gray_l1=" << vector_l1(oa,og)
              << " reorder_cos=" << vector_cos(oa,oor)
              << " near_cos=" << vector_cos(oa,on)
              << " gray_cos=" << vector_cos(oa,og) << '\n';

    assert(a.luma_contrast.size() == 64U && a.luma_gradient.size() == 64U);
    assert(reordered.luma_contrast.size() == 64U && reordered.luma_gradient.size() == 64U);
    assert(near.luma_contrast.size() == 64U && near.luma_gradient.size() == 64U);
    assert(gray_near.luma_contrast.size() == 64U && gray_near.luma_gradient.size() == 64U);

    auto prequant_stats = [](const std::vector<float>& base,
                             const std::vector<float>& reorder,
                             const std::vector<float>& color,
                             const std::vector<float>& gray,
                             const char* name) {
        double reorder_sum = 0.0, color_sum = 0.0, gray_sum = 0.0;
        float reorder_max = 0.0F, color_max = 0.0F, gray_max = 0.0F;
        std::array<std::uint32_t,4> reorder_counts{}, color_counts{}, gray_counts{};
        constexpr std::array<float,4> thresholds{0.005F, 0.010F, 0.020F, 0.040F};
        for (std::size_t i = 0; i < base.size(); ++i) {
            const float rd = std::abs(base[i] - reorder[i]);
            const float cd = std::abs(base[i] - color[i]);
            const float gd = std::abs(base[i] - gray[i]);
            reorder_sum += rd; color_sum += cd; gray_sum += gd;
            reorder_max = std::max(reorder_max, rd);
            color_max = std::max(color_max, cd);
            gray_max = std::max(gray_max, gd);
            for (std::size_t k = 0; k < thresholds.size(); ++k) {
                if (rd >= thresholds[k]) ++reorder_counts[k];
                if (cd >= thresholds[k]) ++color_counts[k];
                if (gd >= thresholds[k]) ++gray_counts[k];
            }
        }
        std::cout << "prequant_luma feature=" << name
                  << " reorder_mean=" << reorder_sum / base.size()
                  << " color_mean=" << color_sum / base.size()
                  << " gray_mean=" << gray_sum / base.size()
                  << " reorder_max=" << reorder_max
                  << " color_max=" << color_max
                  << " gray_max=" << gray_max << '\n';
        for (std::size_t k = 0; k < thresholds.size(); ++k) {
            std::cout << "prequant_threshold feature=" << name
                      << " t=" << thresholds[k]
                      << " reorder=" << reorder_counts[k]
                      << " color=" << color_counts[k]
                      << " gray=" << gray_counts[k] << '\n';
        }
    };
    prequant_stats(a.luma_contrast, reordered.luma_contrast,
                   near.luma_contrast, gray_near.luma_contrast, "contrast");
    prequant_stats(a.luma_gradient, reordered.luma_gradient,
                   near.luma_gradient, gray_near.luma_gradient, "gradient");

    std::cout << "active_scan cue=" << a.cue.size()
              << " fixations=" << a.fixations
              << " retained=" << a.retained
              << " cue_trace=" << a.cue_trace
              << " reorder_dice=" << same_order_invariant
              << " near_twin_dice=" << near_twin_overlap
              << " gray_near_twin_dice=" << gray_near_twin_overlap
              << " micro_gray_near_twin_dice=" << dice(a.cue, micro_gray_near.cue) << '\n';

    // Structural requirements are hard from the first run. The discrimination
    // margin is printed diagnostically first and tightened after observing the
    // real model rather than choosing a number to fit an assumption.
    assert(a.fixations >= 5U);
    assert(a.cue.size() > 700U && a.cue.size() <= 1'200U);
    assert(a.cue_trace >= a.cue.size());
    assert(same_order_invariant > 0.35F);
    assert(a.cue != near.cue);

    // A gap longer than the scan horizon must start a new current percept while
    // leaving episodic memory intact.
    shisei::Brain reset(cfg());
    reset.initialize();
    reset.grow_to(250'000U);
    reset.grow_to(259'216U);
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

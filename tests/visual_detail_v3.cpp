#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <queue>
#include <vector>

namespace {

shisei::BrainConfig detail_cfg() {
    shisei::BrainConfig c;
    c.neurons = 100'000;
    c.fanout = 8;
    c.dendrites_per_neuron = 32;
    c.motor_exploration_permille = 0;
    c.structural_maintenance_samples = 64;
    c.structural_regrowth_attempts = 16;
    c.association_samples_per_pass = 16;
    return c;
}

shisei::RgbFrame base_pattern() {
    shisei::RgbFrame f;
    f.width = f.height = 192;
    f.pixels.resize(static_cast<std::size_t>(f.width) * f.height);
    for (std::uint32_t y = 0; y < f.height; ++y) {
        for (std::uint32_t x = 0; x < f.width; ++x) {
            const int radial = static_cast<int>(std::sqrt(
                static_cast<float>((static_cast<int>(x)-96)*(static_cast<int>(x)-96) +
                                   (static_cast<int>(y)-96)*(static_cast<int>(y)-96))));
            const int micro = static_cast<int>((x * 17U + y * 29U + (x/3U) * 11U + (y/5U) * 7U) % 37U);
            int lum = 92 + ((radial * 5 + micro * 3) % 118);
            if (((x/12U) + (y/10U)) % 5U == 0U) lum -= 24;
            lum = std::clamp(lum, 20, 235);
            const int rg = static_cast<int>((x * 3U + y * 5U) % 23U) - 11;
            f.pixels[static_cast<std::size_t>(y) * f.width + x] = shisei::Rgb8{
                static_cast<std::uint8_t>(std::clamp(lum + rg, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum - rg/2, 0, 255)),
                static_cast<std::uint8_t>(std::clamp(lum + (micro%9)-4, 0, 255))};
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
            p.g = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.g) - delta/3, 0, 255));
            p.b = static_cast<std::uint8_t>(std::clamp(static_cast<int>(p.b) + delta/5, 0, 255));
        }
    }
}

int clusters(std::vector<std::uint32_t> cells) {
    constexpr int side = 96;
    std::sort(cells.begin(), cells.end());
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
    std::vector<unsigned char> present(side*side, 0), seen(side*side, 0);
    for (auto c : cells) if (c < static_cast<std::uint32_t>(side*side)) present[c] = 1;
    int count = 0;
    for (int root = 0; root < side*side; ++root) {
        if (!present[root] || seen[root]) continue;
        ++count;
        std::queue<int> q; q.push(root); seen[root] = 1;
        while (!q.empty()) {
            const int cur = q.front(); q.pop();
            const int x = cur % side, y = cur / side;
            for (int dy=-4; dy<=4; ++dy) for (int dx=-4; dx<=4; ++dx) {
                const int xx=x+dx, yy=y+dy;
                if (xx<0 || yy<0 || xx>=side || yy>=side) continue;
                const int n=yy*side+xx;
                if (present[n] && !seen[n]) { seen[n]=1; q.push(n); }
            }
        }
    }
    return count;
}

int nms_peaks(const std::vector<float>& field, float threshold, int radius) {
    constexpr int side = 96;
    std::vector<std::uint32_t> order;
    for (std::uint32_t q = 0; q < field.size(); ++q)
        if (field[q] > threshold) order.push_back(q);
    std::sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        return field[a] > field[b];
    });
    std::vector<std::uint32_t> keep;
    for (const auto q : order) {
        const int x = static_cast<int>(q % side), y = static_cast<int>(q / side);
        bool suppressed = false;
        for (const auto k : keep) {
            const int kx = static_cast<int>(k % side), ky = static_cast<int>(k / side);
            if (std::max(std::abs(x-kx), std::abs(y-ky)) <= radius) {
                suppressed = true;
                break;
            }
        }
        if (!suppressed) keep.push_back(q);
    }
    return static_cast<int>(keep.size());
}

struct Observation {
    float energy = 0.0F;
    float fine = 0.0F;
    std::size_t mismatches = 0;
    int clusters = 0;
    std::size_t eye = 0;
    std::size_t bino = 0;
    std::size_t world = 0;
    std::size_t errors = 0;
    std::vector<float> field;
    std::vector<float> fine_field;
    std::vector<float> innovation;
};

Observation compare(const shisei::RgbFrame& expected, const shisei::RgbFrame& observed) {
    auto cfg = detail_cfg();
    shisei::Brain b(cfg);
    b.initialize();
    b.grow_to(250'000U);
    assert(b.config().neurons == 250'000U);
    assert(b.growth_base_neurons() == 100'000U);
    assert(b.visual_detail_cortex_enabled());
    assert(b.visual_detail_cortex_begin() == 100'000U);
    assert(b.visual_detail_cortex_end() == 238'240U);
    const auto motor = b.motor_begin_id();
    assert(motor == 95'904U);

    b.set_gaze(0.5F, 0.5F);
    // Two ordinary fixations let generic predictive coding estimate the
    // retina's own adaptation variance before the comparison fixation.
    b.present_visual_frame(expected, 70U, false);
    b.present_visual_frame(expected, 70U, false);
    b.present_visual_frame(observed, 70U, false);
    assert(b.motor_begin_id() == motor);

    const auto& t = b.early_vision_telemetry();
    for (const auto n : t.eye_detail_cells) assert(n >= 100'000U && n < 136'864U);
    for (const auto n : t.binocular_detail_cells) assert(n >= 136'864U && n < 155'296U);
    for (const auto n : t.world_feature_cells) assert(n >= 155'296U && n < 229'024U);
    for (const auto n : t.prediction_error_cells) assert(n >= 229'024U && n < 238'240U);

    return Observation{t.prediction_error_energy,
                       t.fine_prediction_error_energy,
                       t.mismatch_world_cells.size(),
                       clusters(t.mismatch_world_cells),
                       t.eye_detail_cells.size(),
                       t.binocular_detail_cells.size(),
                       t.world_feature_cells.size(),
                       t.prediction_error_cells.size(),
                       t.prediction_error_field,
                       t.fine_prediction_error_field,
                       t.prediction_innovation_field};
}

} // namespace

int main() {
    const auto base = base_pattern();

    auto near = base;
    patch(near, 95, 88, 3, 38);
    patch(near, 106, 102, 2, -34);

    const auto same = compare(base, base);
    const auto twin = compare(base, near);
    std::cout << "near_twin same_energy=" << same.energy
              << " twin_energy=" << twin.energy
              << " same_fine=" << same.fine
              << " twin_fine=" << twin.fine
              << " same_mismatch=" << same.mismatches
              << " twin_mismatch=" << twin.mismatches << '\n';

    assert(same.eye > 0 && same.bino > 0 && same.world > 0);
    assert(twin.eye > 0 && twin.bino > 0 && twin.world > 0);
    assert(twin.fine > same.fine * 1.22F + 0.05F);
    assert(twin.energy > same.energy * 1.18F + 0.05F);

    auto changed = base;
    const std::array<std::array<int,3>,5> edits{{
        {{72,76,42}}, {{92,72,-46}}, {{113,91,48}}, {{79,112,-44}}, {{111,116,46}}
    }};
    for (const auto& e : edits) patch(changed, e[0], e[1], 3, e[2]);

    const auto control = compare(base, base);
    const auto diff = compare(base, changed);
    std::cout << "local_change control_cells=" << control.mismatches
              << " control_clusters=" << control.clusters
              << " control_energy=" << control.energy
              << " changed_cells=" << diff.mismatches
              << " changed_clusters=" << diff.clusters
              << " changed_energy=" << diff.energy
              << " error_spikes=" << diff.errors << '\n';

    for (const float threshold : {0.30F, 0.40F, 0.50F, 0.60F, 0.80F, 1.00F, 1.25F, 1.50F}) {
        std::vector<std::uint32_t> cc, dc;
        for (std::uint32_t q = 0; q < control.field.size(); ++q) {
            if (control.field[q] > threshold) cc.push_back(q);
        }
        for (std::uint32_t q = 0; q < diff.field.size(); ++q) {
            if (diff.field[q] > threshold) dc.push_back(q);
        }
        std::cout << "threshold=" << threshold
                  << " control_cells=" << cc.size()
                  << " control_clusters=" << clusters(cc)
                  << " changed_cells=" << dc.size()
                  << " changed_clusters=" << clusters(dc) << '\n';
    }

    for (const float threshold : {0.10F, 0.15F, 0.20F, 0.25F, 0.30F, 0.40F, 0.50F, 0.75F, 1.00F}) {
        std::vector<std::uint32_t> cc, dc;
        for (std::uint32_t q = 0; q < control.fine_field.size(); ++q) {
            if (control.fine_field[q] > threshold) cc.push_back(q);
        }
        for (std::uint32_t q = 0; q < diff.fine_field.size(); ++q) {
            if (diff.fine_field[q] > threshold) dc.push_back(q);
        }
        std::cout << "fine_threshold=" << threshold
                  << " control_cells=" << cc.size()
                  << " control_clusters=" << clusters(cc)
                  << " changed_cells=" << dc.size()
                  << " changed_clusters=" << clusters(dc) << '\n';
    }

    for (const int radius : {3, 4, 5, 6}) {
        for (const float threshold : {0.80F, 1.00F, 1.25F, 1.50F, 1.75F, 2.00F, 2.25F}) {
            std::cout << "peak radius=" << radius << " threshold=" << threshold
                      << " control=" << nms_peaks(control.field, threshold, radius)
                      << " changed=" << nms_peaks(diff.field, threshold, radius) << '\n';
        }
    }

    for (const float threshold : {0.10F, 0.18F, 0.25F, 0.35F, 0.50F, 0.75F, 1.00F, 1.25F}) {
        std::vector<std::uint32_t> cc, dc;
        for (std::uint32_t q = 0; q < control.innovation.size(); ++q) {
            if (control.innovation[q] > threshold) cc.push_back(q);
        }
        for (std::uint32_t q = 0; q < diff.innovation.size(); ++q) {
            if (diff.innovation[q] > threshold) dc.push_back(q);
        }
        std::cout << "innovation_threshold=" << threshold
                  << " control_cells=" << cc.size()
                  << " control_clusters=" << clusters(cc)
                  << " changed_cells=" << dc.size()
                  << " changed_clusters=" << clusters(dc) << '\n';
    }

    assert(control.clusters <= 3);
    assert(diff.clusters >= 5 && diff.clusters <= 9);
    assert(diff.energy > control.energy * 1.35F + 0.10F);
    assert(diff.errors > 0);

    std::cout << "visual_detail_v3 ok\n";
}

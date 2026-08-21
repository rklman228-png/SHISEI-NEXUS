from pathlib import Path

# Round 10: preserve complementary-pathway amplitude before trans-saccadic
# accumulation. Static opponent pairs share one per-frame RMS normalization
# scale instead of normalizing each half independently. Motion pathways retain
# independent normalization. This is low-level retinal/cortical gain control;
# no semantic, object, face, identity or landmark information is introduced.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = r'''    // Retinal adaptation mostly changes global rate. Normalize each pathway by
    // its own RMS energy so repeated structure remains stable while local fine
    // spatial differences survive.
    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        double sq = 0.0;
        std::uint32_t n = 0;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            if (coverage[q] < 0.025F) continue;
            const float v = visual_world_current_[off + q];
            sq += static_cast<double>(v) * v;
            ++n;
        }
        const float rms = n > 0 ? static_cast<float>(std::sqrt(sq / static_cast<double>(n))) : 0.0F;
        if (rms > 1.0e-5F) {
            const float inv = 1.0F / rms;
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
                visual_world_current_[off + q] *= inv;
            }
        }
    }
'''
new = r'''    // Complementary static pathways are one physiological code split into
    // opposite halves. Giving ON/OFF (and the two chromatic opponent halves)
    // separate gain controls destroys their relative amplitude before the
    // trans-saccadic workspace can pair them. Normalize each static opponent
    // pair with one shared RMS scale. Motion ON/OFF remain independent because
    // they are temporal transients rather than stable scene/identity cues.
    for (std::uint32_t group = 0; group < 3U; ++group) {
        const auto ch_a = group * 2U;
        const auto ch_b = ch_a + 1U;
        const auto off_a = static_cast<std::size_t>(ch_a) * kWorldPlane;
        const auto off_b = static_cast<std::size_t>(ch_b) * kWorldPlane;
        double sq = 0.0;
        std::uint32_t n = 0U;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            if (coverage[q] < 0.025F) continue;
            const float a = visual_world_current_[off_a + q];
            const float b = visual_world_current_[off_b + q];
            sq += static_cast<double>(a) * a + static_cast<double>(b) * b;
            n += 2U;
        }
        const float rms = n > 0U
            ? static_cast<float>(std::sqrt(sq / static_cast<double>(n))) : 0.0F;
        if (rms <= 1.0e-5F) continue;
        const float inv = 1.0F / rms;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            visual_world_current_[off_a + q] *= inv;
            visual_world_current_[off_b + q] *= inv;
        }
    }
    for (std::uint32_t ch = 6U; ch < kDetailChannels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        double sq = 0.0;
        std::uint32_t n = 0U;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            if (coverage[q] < 0.025F) continue;
            const float v = visual_world_current_[off + q];
            sq += static_cast<double>(v) * v;
            ++n;
        }
        const float rms = n > 0U
            ? static_cast<float>(std::sqrt(sq / static_cast<double>(n))) : 0.0F;
        if (rms <= 1.0e-5F) continue;
        const float inv = 1.0F / rms;
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            visual_world_current_[off + q] *= inv;
        }
    }
'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Complementary static pathways are one physiological code split into' not in s:
    raise SystemExit('round10 normalization anchor missing')
p.write_text(s)

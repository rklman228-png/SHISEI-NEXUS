#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace shisei {

struct TimedEngramNode {
    std::uint32_t neuron = 0;
    std::uint16_t offset_ms = 0;
};

struct Episode {
    std::uint64_t born_ms = 0;
    std::uint64_t ended_ms = 0;
    std::uint64_t last_recalled_ms = 0;
    float strength = 1.0F;
    float salience = 0.25F;
    std::uint32_t recalls = 0;
    std::vector<std::uint32_t> cue;
    // Sensory retrieval cues sampled through the lived scene. Unlike `cue`,
    // which preserves the opening snapshot for backwards compatibility and
    // one-shot recall, this trace lets a later event match the middle of a
    // remembered trajectory and continue from there.
    std::vector<TimedEngramNode> cue_trace;
    std::vector<std::uint32_t> engram;
    std::vector<TimedEngramNode> trace;
};

struct Recall {
    const Episode* episode = nullptr;
    float similarity = 0.0F;
    std::uint16_t matched_offset_ms = 0;
};

class MemorySystem {
public:
    MemorySystem(std::uint32_t max_episodes = 65'536, std::uint16_t max_engram = 192)
        : max_episodes_(std::max<std::uint32_t>(1, max_episodes)),
          max_engram_(std::max<std::uint16_t>(8, max_engram)) {}

    void clear() { episodes_.clear(); }
    [[nodiscard]] std::size_t size() const noexcept { return episodes_.size(); }
    [[nodiscard]] const std::vector<Episode>& episodes() const noexcept { return episodes_; }
    [[nodiscard]] std::uint16_t max_engram() const noexcept { return max_engram_; }
    void expand_engram_limit(std::uint16_t limit) noexcept {
        max_engram_ = std::max(max_engram_, std::max<std::uint16_t>(8U, limit));
    }
    void restore(std::vector<Episode> episodes) { episodes_ = std::move(episodes); }

    // Compatibility overload for non-temporal synthetic/test events.
    void record(std::uint64_t now_ms,
                std::span<const std::uint32_t> cue,
                std::span<const std::uint32_t> engram,
                float salience);

    // Lived events carry the first-spike time of each recruited neuron relative
    // to that event. Close events can then form one scene without throwing away
    // the order in which its neural populations or sensory retrieval cues
    // became active.
    void record(std::uint64_t now_ms,
                std::uint64_t event_start_ms,
                std::span<const std::uint32_t> cue,
                std::span<const std::uint32_t> engram,
                std::span<const std::uint16_t> offsets_ms,
                float salience);

    Recall recall(std::uint64_t now_ms, std::span<const std::uint32_t> cue);
    std::vector<const Episode*> replay_batch(std::uint64_t now_ms, std::size_t count) const;
    void decay_and_forget(std::uint64_t now_ms);

private:
    static std::vector<std::uint32_t> canonicalize(std::span<const std::uint32_t> values, std::size_t limit);
    static std::vector<TimedEngramNode> build_trace(std::span<const std::uint32_t> neurons,
                                                     std::span<const std::uint16_t> offsets,
                                                     std::uint16_t base_offset,
                                                     std::size_t limit);
    static std::vector<TimedEngramNode> compress_trace(std::vector<TimedEngramNode> trace,
                                                        std::size_t limit);
    static float overlap(std::span<const std::uint32_t> a, std::span<const std::uint32_t> b) noexcept;
    static float retention_score(const Episode& e, std::uint64_t now_ms) noexcept;

    std::uint32_t max_episodes_;
    std::uint16_t max_engram_;
    std::vector<Episode> episodes_;
};

} // namespace shisei

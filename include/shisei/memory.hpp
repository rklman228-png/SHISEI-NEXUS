#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace shisei {

struct Episode {
    std::uint64_t born_ms = 0;
    std::uint64_t last_recalled_ms = 0;
    float strength = 1.0F;
    float salience = 0.25F;
    std::uint32_t recalls = 0;
    std::vector<std::uint32_t> cue;
    std::vector<std::uint32_t> engram;
};

struct Recall {
    const Episode* episode = nullptr;
    float similarity = 0.0F;
};

class MemorySystem {
public:
    MemorySystem(std::uint32_t max_episodes = 65'536, std::uint16_t max_engram = 192)
        : max_episodes_(std::max<std::uint32_t>(1, max_episodes)),
          max_engram_(std::max<std::uint16_t>(8, max_engram)) {}

    void clear() { episodes_.clear(); }
    [[nodiscard]] std::size_t size() const noexcept { return episodes_.size(); }
    [[nodiscard]] const std::vector<Episode>& episodes() const noexcept { return episodes_; }
    void restore(std::vector<Episode> episodes) { episodes_ = std::move(episodes); }

    void record(std::uint64_t now_ms,
                std::span<const std::uint32_t> cue,
                std::span<const std::uint32_t> engram,
                float salience);

    Recall recall(std::uint64_t now_ms, std::span<const std::uint32_t> cue);
    std::vector<const Episode*> replay_batch(std::uint64_t now_ms, std::size_t count) const;
    void decay_and_forget(std::uint64_t now_ms);

private:
    static std::vector<std::uint32_t> canonicalize(std::span<const std::uint32_t> values, std::size_t limit);
    static float overlap(std::span<const std::uint32_t> a, std::span<const std::uint32_t> b) noexcept;
    static float retention_score(const Episode& e, std::uint64_t now_ms) noexcept;

    std::uint32_t max_episodes_;
    std::uint16_t max_engram_;
    std::vector<Episode> episodes_;
};

} // namespace shisei

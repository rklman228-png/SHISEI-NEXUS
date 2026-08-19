#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace shisei {

enum class Tier : std::uint8_t { Cold, Warm, Hot };

struct EnsembleHeat {
    std::uint32_t id = 0;
    float score = 0.0F;
    Tier tier = Tier::Cold;
};

class TierManager {
public:
    explicit TierManager(std::uint32_t ensemble_count = 0) : heat_(ensemble_count) {
        for (std::uint32_t i = 0; i < ensemble_count; ++i) heat_[i].id = i;
    }

    void touch(std::uint32_t ensemble, float amount = 1.0F) {
        if (ensemble < heat_.size()) heat_[ensemble].score += amount;
    }

    void decay_and_rebalance(std::size_t hot_budget, std::size_t warm_budget) {
        for (auto& h : heat_) h.score *= 0.985F;
        std::vector<std::uint32_t> order(heat_.size());
        for (std::uint32_t i = 0; i < order.size(); ++i) order[i] = i;
        const auto selected = std::min(order.size(), hot_budget + warm_budget);
        std::partial_sort(order.begin(), order.begin() + selected, order.end(),
                          [&](auto a, auto b) { return heat_[a].score > heat_[b].score; });
        for (auto& h : heat_) h.tier = Tier::Cold;
        std::size_t pos = 0;
        for (; pos < order.size() && pos < hot_budget; ++pos) heat_[order[pos]].tier = Tier::Hot;
        for (; pos < order.size() && pos < hot_budget + warm_budget; ++pos) heat_[order[pos]].tier = Tier::Warm;
    }

    [[nodiscard]] const std::vector<EnsembleHeat>& states() const noexcept { return heat_; }
    void restore_states(std::vector<EnsembleHeat> states) { heat_ = std::move(states); }

private:
    std::vector<EnsembleHeat> heat_;
};

} // namespace shisei

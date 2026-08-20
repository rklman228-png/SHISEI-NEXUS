#include "shisei/memory.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {

std::vector<std::uint32_t> range(std::uint32_t begin, std::uint32_t count) {
    std::vector<std::uint32_t> out;
    out.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) out.push_back(begin + i);
    return out;
}

std::vector<std::uint32_t> merge(std::vector<std::uint32_t> a,
                                 const std::vector<std::uint32_t>& b) {
    a.insert(a.end(), b.begin(), b.end());
    std::sort(a.begin(), a.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    return a;
}

bool contains(const std::vector<std::uint32_t>& values, std::uint32_t value) {
    return std::binary_search(values.begin(), values.end(), value);
}

} // namespace

int main() {
    const auto identity_a = range(1, 8);
    const auto identity_b = range(21, 8);
    const auto context_1 = range(101, 16);
    const auto context_2 = range(201, 16);
    const auto context_3 = range(301, 16);
    const auto novel_context = range(401, 16);
    const auto later_context = range(501, 16);
    const auto outcome_a = range(1001, 32);
    const auto outcome_b = range(2001, 32);

    // One-shot episodic recall must remain intact when the cue is effectively exact.
    {
        shisei::MemorySystem one_shot;
        const auto cue = merge(identity_a, context_1);
        one_shot.record(1'000, cue, outcome_a, 0.8F);
        const auto recalled = one_shot.recall(1'100, cue);
        if (!recalled.episode || !contains(recalled.episode->engram, 1001)) {
            std::cerr << "exact one-shot recall regressed\n";
            return 1;
        }
    }

    // A known background alone must not complete a previously seen entity when
    // the diagnostic part of the current cue is novel.
    {
        shisei::MemorySystem memory;
        memory.record(1'000, merge(identity_a, context_1), outcome_a, 0.8F);
        memory.record(2'000, merge(identity_a, context_2), outcome_a, 0.8F);
        memory.record(3'000, merge(identity_a, context_3), outcome_a, 0.8F);
        const auto unfamiliar = memory.recall(3'100, merge(identity_b, context_1));
        if (unfamiliar.episode) {
            std::cerr << "single familiar context falsely completed another entity\n";
            return 2;
        }
    }

    // Two entities share all three backgrounds. Each entity's own cue repeats
    // across those backgrounds and predicts a coherent but different neural continuation.
    shisei::MemorySystem memory;
    memory.record(1'000, merge(identity_a, context_1), outcome_a, 0.8F);
    memory.record(2'000, merge(identity_a, context_2), outcome_a, 0.8F);
    memory.record(3'000, merge(identity_a, context_3), outcome_a, 0.8F);
    memory.record(4'000, merge(identity_b, context_1), outcome_b, 0.8F);
    memory.record(5'000, merge(identity_b, context_2), outcome_b, 0.8F);
    memory.record(6'000, merge(identity_b, context_3), outcome_b, 0.8F);

    // A is then seen once in a novel background. A raw-overlap nearest-neighbor
    // will incorrectly choose this recent A episode when B later appears in the
    // same novel background, because 16/24 current cue cells are shared context.
    memory.record(7'000, merge(identity_a, novel_context), outcome_a, 0.8F);

    const auto recalled_b = memory.recall(7'100, merge(identity_b, novel_context));
    if (!recalled_b.episode) {
        std::cerr << "repeated diagnostic cue failed to support partial recall\n";
        return 3;
    }
    if (!contains(recalled_b.episode->engram, 2001) ||
        contains(recalled_b.episode->engram, 1001)) {
        std::cerr << "shared recent context overrode repeated diagnostic evidence\n";
        return 4;
    }

    // A conflicting lived episode is not deleted or rewritten. It remains in
    // autobiography, but one newer outlier must not replace the more coherent
    // continuation established by several prior experiences of the same cue.
    memory.record(8'000, merge(identity_b, novel_context), outcome_a, 0.8F);
    const auto after_conflict = memory.recall(8'100, merge(identity_b, later_context));
    if (!after_conflict.episode ||
        !contains(after_conflict.episode->engram, 2001) ||
        contains(after_conflict.episode->engram, 1001)) {
        std::cerr << "newer conflicting episode displaced coherent repeated continuation\n";
        return 5;
    }

    std::cout << "interference-aware episodic recall PASS\n";
    return 0;
}

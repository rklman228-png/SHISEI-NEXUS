#include "shisei/memory.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {

bool contains(const std::vector<std::uint32_t>& values, std::uint32_t value) {
    return std::binary_search(values.begin(), values.end(), value);
}

} // namespace

int main() {
    shisei::MemorySystem memory(64, 64);

    const std::vector<std::uint32_t> familiar_context{1, 2, 3, 4};
    const std::vector<std::uint32_t> context_activity{10, 11, 12};
    const std::vector<std::uint32_t> later_event{20, 21};
    const std::vector<std::uint32_t> later_activity{30, 31, 32, 33};

    memory.record(1'000, familiar_context, context_activity, 0.30F);
    memory.record(1'140, later_event, later_activity, 0.45F);

    // Two temporally adjacent sensory events are one lived scene. The first
    // event remains the retrieval anchor while later activity is part of what
    // happened in that scene.
    assert(memory.size() == 1);
    const auto& first_scene = memory.episodes().front();
    assert(first_scene.born_ms == 1'000);
    assert(first_scene.cue == familiar_context);
    for (const auto n : context_activity) assert(contains(first_scene.engram, n));
    for (const auto n : later_activity) assert(contains(first_scene.engram, n));

    // A later encounter with the same context is a new episodic event rather
    // than being erased into the old row merely because the cue is similar.
    memory.record(3'000, familiar_context, std::vector<std::uint32_t>{40, 41}, 0.25F);
    assert(memory.size() == 2);
    assert(memory.episodes().back().born_ms == 3'000);

    // A close consequence joins that newer scene too.
    memory.record(3'120, later_event, std::vector<std::uint32_t>{50, 51}, 0.35F);
    assert(memory.size() == 2);
    const auto& second_scene = memory.episodes().back();
    assert(second_scene.cue == familiar_context);
    assert(contains(second_scene.engram, 50));
    assert(contains(second_scene.engram, 51));

    // With the same anchor available in old and new biography, fresh episodic
    // context should be the easier completion target.
    const auto recalled = memory.recall(3'200, familiar_context);
    assert(recalled.episode != nullptr);
    assert(recalled.episode->born_ms == 3'000);
    assert(contains(recalled.episode->engram, 50));

    std::cout << "ok: scenes=" << memory.size()
              << " recall_born_ms=" << recalled.episode->born_ms << "\n";
}

#include "shisei/memory.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    shisei::MemorySystem memory(32, 32);

    const std::vector<std::uint32_t> anchor{1, 2, 3};
    const std::vector<std::uint32_t> first_activity{10, 11, 12};
    const std::vector<std::uint16_t> first_time{5, 20, 45};
    memory.record(1'050, 1'000, anchor, first_activity, first_time, 0.30F);

    const std::vector<std::uint32_t> continuation_cue{4, 5};
    const std::vector<std::uint32_t> continuation_activity{20, 21, 22};
    const std::vector<std::uint16_t> continuation_time{2, 25, 70};
    memory.record(1'170, 1'100, continuation_cue, continuation_activity,
                  continuation_time, 0.40F);

    assert(memory.size() == 1);
    const auto& scene = memory.episodes().front();
    assert(scene.born_ms == 1'000);
    assert(scene.ended_ms == 1'170);
    assert(scene.trace.size() == 6);

    assert(scene.trace[0].neuron == 10 && scene.trace[0].offset_ms == 5);
    assert(scene.trace[1].neuron == 11 && scene.trace[1].offset_ms == 20);
    assert(scene.trace[2].neuron == 12 && scene.trace[2].offset_ms == 45);
    assert(scene.trace[3].neuron == 20 && scene.trace[3].offset_ms == 102);
    assert(scene.trace[4].neuron == 21 && scene.trace[4].offset_ms == 125);
    assert(scene.trace[5].neuron == 22 && scene.trace[5].offset_ms == 170);

    // Retrieval cues must preserve where they occurred inside the same scene.
    assert(scene.cue_trace.size() == 5);
    assert(scene.cue_trace[0].neuron == 1 && scene.cue_trace[0].offset_ms == 0);
    assert(scene.cue_trace[1].neuron == 2 && scene.cue_trace[1].offset_ms == 0);
    assert(scene.cue_trace[2].neuron == 3 && scene.cue_trace[2].offset_ms == 0);
    assert(scene.cue_trace[3].neuron == 4 && scene.cue_trace[3].offset_ms == 100);
    assert(scene.cue_trace[4].neuron == 5 && scene.cue_trace[4].offset_ms == 100);

    const auto middle = memory.recall(1'300, continuation_cue);
    assert(middle.episode != nullptr);
    assert(middle.episode == &scene);
    assert(middle.matched_offset_ms == 100);

    const auto opening = memory.recall(1'400, anchor);
    assert(opening.episode != nullptr);
    assert(opening.matched_offset_ms == 0);

    // Recalling a scene may update last_recalled_ms, but it must not extend the
    // scene's lived end time and accidentally absorb a later unrelated event.
    assert(opening.episode->ended_ms == 1'170);

    const std::vector<std::uint32_t> later_activity{30, 31};
    const std::vector<std::uint16_t> later_time{1, 10};
    memory.record(1'710, 1'700, anchor, later_activity, later_time, 0.20F);
    assert(memory.size() == 2);
    assert(memory.episodes().back().born_ms == 1'700);
    assert(memory.episodes().back().trace.size() == 2);
    assert(memory.episodes().back().cue_trace.size() == anchor.size());

    std::cout << "ok: first_trace=" << scene.trace.size()
              << " cue_trace=" << scene.cue_trace.size()
              << " midpoint=" << middle.matched_offset_ms
              << " scenes=" << memory.size() << '\n';
}

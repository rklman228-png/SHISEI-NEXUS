#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>

int main() {
    // Keep the test cheap while matching the production motor cohort exactly:
    // 4096 motor cells / 256 output channels = 16 cells per channel, with the
    // same 32 dendritic compartments used by the 100M brain.
    shisei::BrainConfig cfg;
    cfg.neurons = 8'192;
    cfg.fanout = 96;
    cfg.dendrites_per_neuron = 32;
    cfg.sensory_neurons = 1'024;
    cfg.text_sensory_neurons = 512;
    cfg.motor_neurons = 4'096;
    cfg.local_radius_neurons = 512;
    cfg.memory_max_episodes = 512;
    cfg.memory_engram_neurons = 64;
    cfg.sleep_replay_batch = 4;
    cfg.structural_maintenance_samples = 256;
    cfg.structural_regrowth_attempts = 64;
    cfg.coactivity_capacity = 1'024;
    cfg.association_samples_per_pass = 32;
    cfg.association_period_ms = 20;
    cfg.motor_exploration_permille = 1;

    shisei::Brain brain(cfg);
    brain.initialize();

    std::string self_output;
    for (int block = 0; block < 250 && self_output.empty(); ++block) {
        brain.think(40);
        self_output += brain.take_text_output();
    }
    assert(!self_output.empty());

    // The cue is selected only after the brain itself produced it. Nothing in
    // this test supplies a desired actuator or correct answer.
    const auto byte = static_cast<unsigned char>(self_output.front());

    // Let the just-used actuator leave refractory state, then consolidate the
    // experienced action→sensation relationship through ordinary sleep. The
    // important regression is that a sensory event immediately after waking is
    // still allowed to become an action; there is no artificial wake blackout.
    brain.think(40);
    (void)brain.take_text_output();
    brain.sleep(500);
    (void)brain.take_text_output();

    const std::string cue(1, static_cast<char>(byte));
    brain.present_text(cue, 2);
    brain.think(24);
    const auto response = brain.take_text_output();

    const bool echoed = std::any_of(response.begin(), response.end(), [&](char c) {
        return static_cast<unsigned char>(c) == byte;
    });

    std::cout << "production_scale_wake_echo byte=" << static_cast<unsigned>(byte)
              << " response_bytes=" << response.size()
              << " echoed=" << echoed << '\n';
    assert(echoed);
}

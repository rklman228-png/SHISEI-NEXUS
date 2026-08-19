#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    bool target = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--target") target = true;
    }

    auto cfg = target ? shisei::BrainConfig{} : shisei::BrainConfig::smoke();
    std::cout << "Shisei brain bootstrap\n"
              << "neurons: " << cfg.neurons << "\n"
              << "synapses: " << cfg.synapse_count() << "\n"
              << "dendrites/neuron: " << cfg.dendrites_per_neuron << "\n";

    const auto start = std::chrono::steady_clock::now();
    shisei::Brain brain(cfg);
    brain.initialize();
    const auto init_end = std::chrono::steady_clock::now();

    brain.present_text("Привет, Шисэй. Hi, Shisei.", 4);
    for (int i = 0; i < 500; ++i) brain.tick();

    const auto end = std::chrono::steady_clock::now();
    const auto init_s = std::chrono::duration<double>(init_end - start).count();
    const auto run_s = std::chrono::duration<double>(end - init_end).count();
    const auto& s = brain.stats();

    std::cout << std::fixed << std::setprecision(3)
              << "init seconds: " << init_s << "\n"
              << "run seconds: " << run_s << "\n"
              << "subjective ms: " << s.subjective_ms << "\n"
              << "spikes: " << s.total_spikes << "\n"
              << "synaptic events: " << s.total_synaptic_events << "\n"
              << "active neurons: " << s.active_neurons << "\n";
    return EXIT_SUCCESS;
}

#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>

static shisei::BrainConfig composition_cfg() {
    auto cfg = shisei::BrainConfig::smoke();
    cfg.neurons = 16'384;
    cfg.fanout = 128;
    cfg.sensory_neurons = 2'048;
    cfg.motor_neurons = 4'096;
    cfg.memory_engram_neurons = 128;
    cfg.local_radius_neurons = 1'024;
    return cfg;
}

int main() {
    shisei::Brain brain(composition_cfg());
    brain.initialize();

    brain.teach_chunk("red", "красный ", 12);
    brain.teach_chunk("blue", "синий ", 12);
    brain.teach_chunk("circle", "круг", 12);
    brain.teach_chunk("square", "квадрат", 12);

    // No spaces or token boundaries are supplied. These complete streams were
    // never teacher-forced as complete utterances.
    assert(brain.compose_from_sensory_stream("bluecircle") == "синий круг");
    assert(brain.compose_from_sensory_stream("redsquare") == "красный квадрат");

    // Punctuation is ordinary sensory noise, not a parser delimiter.
    assert(brain.compose_from_sensory_stream("blue...square") == "синий квадрат");

    const auto path = std::filesystem::temp_directory_path() / "shisei-composition-v4.chk";
    brain.save_checkpoint(path);

    shisei::Brain restored(composition_cfg());
    restored.load_checkpoint(path);
    assert(restored.compose_from_sensory_stream("redcircle") == "красный круг");
    assert(restored.compose_from_sensory_stream("blue---circle") == "синий круг");
    std::filesystem::remove(path);

    std::cout << "ok: boundary-free temporal composition + checkpoint\n";
}

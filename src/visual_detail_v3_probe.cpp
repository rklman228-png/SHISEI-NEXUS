#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: shisei_visual_detail_v3_probe <checkpoint>\n";
        return 2;
    }
    shisei::Brain brain(shisei::BrainConfig{});
    brain.load_checkpoint(std::filesystem::path(argv[1]));
    std::cout << "neurons=" << brain.config().neurons
              << " growth_base=" << brain.growth_base_neurons()
              << " growth_stages=" << brain.growth_stages().size()
              << " detail_enabled=" << (brain.visual_detail_cortex_enabled() ? 1 : 0)
              << " detail_begin=" << brain.visual_detail_cortex_begin()
              << " detail_end=" << brain.visual_detail_cortex_end()
              << " memories=" << brain.memory().size()
              << " subjective_ms=" << brain.clock().now_ms() << '\n';
    return brain.visual_detail_cortex_enabled() ? 0 : 3;
}

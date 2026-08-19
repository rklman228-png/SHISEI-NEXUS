#include "shisei/brain.hpp"
#include "shisei/config.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

static std::string learn_and_recall(const std::string& prompt,
                                    const std::string& response,
                                    std::uint32_t repetitions = 12) {
    auto cfg = shisei::BrainConfig::smoke();
    shisei::Brain brain(cfg);
    brain.initialize();
    brain.teach_response(prompt, response, repetitions);
    assert(brain.take_text_output().empty()); // teacher forcing is never her speech
    brain.present_text(prompt, 2);
    brain.think(600);
    return brain.take_text_output();
}

int main() {
    assert(learn_and_recall("x", "abc") == "abc");
    assert(learn_and_recall("x", "abcd") == "abcd");
    assert(learn_and_recall("x", "aba") == "aba");
    assert(learn_and_recall("x", "hello") == "hello");
    assert(learn_and_recall("пр", "ивет") == "ивет");

    auto cfg = shisei::BrainConfig::smoke();
    shisei::Brain learned(cfg);
    learned.initialize();
    learned.teach_response("пр", "ивет", 12);

    const auto path = std::filesystem::temp_directory_path() / "shisei-sequence-v3.chk";
    learned.save_checkpoint(path);

    shisei::Brain restored(cfg);
    restored.load_checkpoint(path);
    restored.present_text("пр", 2);
    restored.think(600);
    assert(restored.take_text_output() == "ивет");
    std::filesystem::remove(path);

    std::cout << "ok: temporal sequences + checkpoint\n";
}

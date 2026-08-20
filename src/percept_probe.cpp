#include "shisei/vision.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        if (argc != 3) {
            std::cerr << "usage: shisei_percept_probe <input.ppm> <output.ppm>\n";
            return 2;
        }

        const std::filesystem::path input = argv[1];
        const std::filesystem::path output = argv[2];
        const auto frame = shisei::VisionSystem::load_ppm(input);

        shisei::VisionSystem vision(2048, 2048);
        vision.set_gaze(0.5F, 0.5F);

        // Let photoreceptor/local adaptation settle once, then collect the
        // actual two-eye retinal state used for the reconstructed percept.
        (void)vision.process(frame, 45U, false);
        const auto seen = vision.process(frame, 45U, true);
        const auto percept = shisei::VisionSystem::reconstruct_binocular_percept(
            seen.debug, vision.gaze_x(), vision.gaze_y(), frame.width, frame.height);
        shisei::VisionSystem::save_ppm(output, percept);

        std::cout << "input=" << frame.width << 'x' << frame.height
                  << " receptor=" << vision.receptor_side()
                  << " ganglion=" << vision.ganglion_side()
                  << " optic_afferents=" << vision.sensory_count()
                  << " active=" << seen.active_afferents.size()
                  << " spikes=" << seen.spikes.size()
                  << " gaze=" << vision.gaze_x() << ',' << vision.gaze_y()
                  << " pupil_gain=" << vision.pupil_gain()
                  << " output=" << output.string() << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "percept probe error: " << e.what() << '\n';
        return 1;
    }
}

#include "shisei/vision.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

shisei::RgbFrame make_scene() {
    shisei::RgbFrame frame;
    frame.width = 320;
    frame.height = 200;
    frame.pixels.resize(static_cast<std::size_t>(frame.width) * frame.height);

    for (std::uint32_t y = 0; y < frame.height; ++y) {
        for (std::uint32_t x = 0; x < frame.width; ++x) {
            const float fx = static_cast<float>(x) / static_cast<float>(frame.width - 1U);
            const float fy = static_cast<float>(y) / static_cast<float>(frame.height - 1U);
            auto& p = frame.pixels[static_cast<std::size_t>(y) * frame.width + x];
            p = {
                static_cast<std::uint8_t>(35 + 35 * fx),
                static_cast<std::uint8_t>(42 + 28 * fy),
                static_cast<std::uint8_t>(58 + 32 * fx),
            };

            const int dx = static_cast<int>(x) - 115;
            const int dy = static_cast<int>(y) - 100;
            if (dx * dx + dy * dy < 38 * 38) p = {225, 45, 35};

            if (x >= 190 && x < 255 && y >= 65 && y < 130) p = {40, 210, 65};
            if (x > 270 && y > 25 && y < 175) p = {35, 70, 235};
        }
    }
    return frame;
}

std::string hex_color(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    std::ostringstream out;
    out << '#' << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(r)
        << std::setw(2) << static_cast<int>(g)
        << std::setw(2) << static_cast<int>(b);
    return out.str();
}

void svg_title(std::ostream& out, float x, float y, const std::string& title) {
    out << "<text x='" << x << "' y='" << y
        << "' font-family='Arial,sans-serif' font-size='15' fill='#e8e8e8'>"
        << title << "</text>\n";
}

void svg_rgb_panel(std::ostream& out,
                   float x0, float y0, float w, float h,
                   std::uint32_t width, std::uint32_t height,
                   const std::vector<shisei::Rgb8>& pixels,
                   const std::string& title,
                   std::uint32_t max_cells = 64) {
    svg_title(out, x0, y0 - 8.0F, title);
    const auto sx = std::max<std::uint32_t>(1U, width / max_cells);
    const auto sy = std::max<std::uint32_t>(1U, height / max_cells);
    const auto cols = (width + sx - 1U) / sx;
    const auto rows = (height + sy - 1U) / sy;
    const float cw = w / static_cast<float>(cols);
    const float ch = h / static_cast<float>(rows);
    for (std::uint32_t ry = 0, y = 0; y < height; y += sy, ++ry) {
        for (std::uint32_t rx = 0, xx = 0; xx < width; xx += sx, ++rx) {
            const auto& p = pixels[static_cast<std::size_t>(y) * width + xx];
            out << "<rect x='" << (x0 + rx * cw) << "' y='" << (y0 + ry * ch)
                << "' width='" << (cw + 0.4F) << "' height='" << (ch + 0.4F)
                << "' fill='" << hex_color(p.r, p.g, p.b) << "'/>\n";
        }
    }
    out << "<rect x='" << x0 << "' y='" << y0 << "' width='" << w << "' height='" << h
        << "' fill='none' stroke='#555' stroke-width='1'/>\n";
}

void svg_float_panel(std::ostream& out,
                     float x0, float y0, float w, float h,
                     std::uint32_t width, std::uint32_t height,
                     const std::vector<float>& values,
                     const std::string& title,
                     const std::array<float, 3>& tint) {
    svg_title(out, x0, y0 - 8.0F, title);
    const float cw = w / static_cast<float>(width);
    const float ch = h / static_cast<float>(height);
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const float v = std::clamp(values[static_cast<std::size_t>(y) * width + x], 0.0F, 1.0F);
            const auto r = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(255.0F * v * tint[0]), 0, 255));
            const auto g = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(255.0F * v * tint[1]), 0, 255));
            const auto b = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(255.0F * v * tint[2]), 0, 255));
            out << "<rect x='" << (x0 + x * cw) << "' y='" << (y0 + y * ch)
                << "' width='" << (cw + 0.4F) << "' height='" << (ch + 0.4F)
                << "' fill='" << hex_color(r, g, b) << "'/>\n";
        }
    }
    out << "<rect x='" << x0 << "' y='" << y0 << "' width='" << w << "' height='" << h
        << "' fill='none' stroke='#555' stroke-width='1'/>\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        const std::filesystem::path out_dir = argc > 1 ? argv[1] : "vision_debug";
        std::filesystem::create_directories(out_dir);

        const auto scene = make_scene();
        shisei::VisionSystem vision(2048, 2048);
        vision.set_gaze(0.50F, 0.50F);
        const auto result = vision.process(scene, 40, true);
        shisei::VisionSystem::save_ppm(out_dir / "source.ppm", scene);

        for (std::uint8_t eye = 0; eye < 2; ++eye) {
            shisei::RgbFrame retinal;
            retinal.width = result.debug.receptor_width;
            retinal.height = result.debug.receptor_height;
            retinal.pixels = result.debug.retinal_rgb[eye];
            shisei::VisionSystem::save_ppm(
                out_dir / (eye == 0 ? "left_retina.ppm" : "right_retina.ppm"), retinal);
        }

        std::ofstream csv(out_dir / "optic_nerve.csv", std::ios::trunc);
        csv << "offset_ms,sensory_neuron,eye,channel,x,y,response\n";
        for (const auto& spike : result.spikes) {
            csv << spike.offset_ms << ',' << spike.sensory_neuron << ','
                << static_cast<unsigned>(spike.eye) << ','
                << static_cast<unsigned>(spike.channel) << ','
                << spike.x << ',' << spike.y << ',' << spike.response << '\n';
        }

        std::ofstream svg(out_dir / "vision_report.svg", std::ios::trunc);
        if (!svg) throw std::runtime_error("cannot create vision_report.svg");
        svg << "<svg xmlns='http://www.w3.org/2000/svg' width='1280' height='1040' viewBox='0 0 1280 1040'>\n"
            << "<rect width='1280' height='1040' fill='#111318'/>\n"
            << "<text x='40' y='42' font-family='Arial,sans-serif' font-size='26' fill='#f5f5f5'>Shisei retinal debug: light to brain afferents</text>\n"
            << "<text x='40' y='68' font-family='Arial,sans-serif' font-size='14' fill='#aaa'>No classifier, object label or RGB framebuffer crosses the optic-nerve boundary.</text>\n";

        svg_rgb_panel(svg, 40, 105, 360, 225, scene.width, scene.height, scene.pixels, "External light field (developer view)");
        svg_rgb_panel(svg, 455, 105, 225, 225, result.debug.receptor_width, result.debug.receptor_height,
                      result.debug.retinal_rgb[0], "Left retinal sampling / optics");
        svg_rgb_panel(svg, 735, 105, 225, 225, result.debug.receptor_width, result.debug.receptor_height,
                      result.debug.retinal_rgb[1], "Right retinal sampling / optics");

        const std::array<float, 3> l_tint{1.0F, 0.25F, 0.12F};
        const std::array<float, 3> m_tint{0.20F, 1.0F, 0.20F};
        const std::array<float, 3> s_tint{0.20F, 0.35F, 1.0F};
        const std::array<float, 3> rod_tint{1.0F, 1.0F, 1.0F};
        svg_float_panel(svg, 40, 385, 210, 210, result.debug.receptor_width, result.debug.receptor_height,
                        result.debug.l_cones[0], "L cones", l_tint);
        svg_float_panel(svg, 285, 385, 210, 210, result.debug.receptor_width, result.debug.receptor_height,
                        result.debug.m_cones[0], "M cones", m_tint);
        svg_float_panel(svg, 530, 385, 210, 210, result.debug.receptor_width, result.debug.receptor_height,
                        result.debug.s_cones[0], "S cones", s_tint);
        svg_float_panel(svg, 775, 385, 210, 210, result.debug.receptor_width, result.debug.receptor_height,
                        result.debug.rods[0], "Rods / low-light luminance", rod_tint);

        const std::array<std::string, 6> names{
            "Luminance ON", "Luminance OFF", "L-M / red-green", "M-L / green-red",
            "S-(L+M) / blue-yellow", "(L+M)-S / yellow-blue"};
        const std::array<std::array<float,3>, 6> tints{{
            {1.0F,1.0F,1.0F}, {0.7F,0.7F,0.7F}, {1.0F,0.15F,0.10F},
            {0.10F,1.0F,0.18F}, {0.15F,0.30F,1.0F}, {1.0F,0.85F,0.10F}}};
        for (std::uint32_t ch = 0; ch < 6; ++ch) {
            const float x = 40.0F + static_cast<float>(ch) * 195.0F;
            svg_float_panel(svg, x, 650, 165, 165, result.debug.ganglion_width,
                            result.debug.ganglion_height, result.debug.ganglion[0][ch], names[ch], tints[ch]);
        }

        svg << "<text x='40' y='875' font-family='Arial,sans-serif' font-size='17' fill='#f0f0f0'>retinal ganglion spikes  ->  optic nerve  ->  sensory neurons "
            << vision.sensory_begin() << ".." << (vision.sensory_end() - 1U)
            << "  ->  ordinary recurrent brain plasticity</text>\n";
        svg << "<text x='40' y='905' font-family='Arial,sans-serif' font-size='15' fill='#b8c7d9'>active afferents this frame: "
            << result.active_afferents.size() << " / " << vision.sensory_count()
            << ", retinal spikes: " << result.spikes.size() << "</text>\n";
        svg << "<text x='40' y='936' font-family='monospace' font-size='13' fill='#8fd3ff'>first active brain-border cells: ";
        const auto take = std::min<std::size_t>(18, result.active_afferents.size());
        for (std::size_t i = 0; i < take; ++i) {
            if (i) svg << ' ';
            svg << result.active_afferents[i];
        }
        svg << "</text>\n";
        svg << "<text x='40' y='976' font-family='Arial,sans-serif' font-size='13' fill='#888'>The colored intermediate panels are developer telemetry only. Shisei receives only the spike events listed in optic_nerve.csv.</text>\n";
        svg << "</svg>\n";

        std::ofstream pipeline(out_dir / "pipeline.txt", std::ios::trunc);
        pipeline << "external RGB light source (developer/world representation)\n"
                 << "  -> foveated binocular optical sampling + blur\n"
                 << "  -> L/M/S cones + rods + local adaptation\n"
                 << "  -> center-surround + temporal contrast\n"
                 << "  -> ON/OFF + L-M/M-L + S-(L+M)/(L+M)-S ganglion channels\n"
                 << "  -> latency/rate-coded retinal spikes\n"
                 << "  -> optic-nerve sensory neurons " << vision.sensory_begin() << ".."
                 << (vision.sensory_end() - 1U) << "\n"
                 << "  -> ordinary Shisei recurrent network / plasticity / episodic memory\n";

        std::cout << "vision_report=" << (out_dir / "vision_report.svg") << '\n'
                  << "ganglion_side=" << vision.ganglion_side()
                  << " receptor_side=" << vision.receptor_side()
                  << " afferents=" << vision.sensory_count()
                  << " active=" << result.active_afferents.size()
                  << " spikes=" << result.spikes.size() << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "vision probe error: " << e.what() << '\n';
        return 1;
    }
}

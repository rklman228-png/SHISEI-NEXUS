#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include "shisei/vision.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {
shisei::RgbFrame scene(){shisei::RgbFrame f;f.width=96;f.height=72;f.pixels.resize(static_cast<std::size_t>(f.width)*f.height);for(std::uint32_t y=0;y<f.height;++y)for(std::uint32_t x=0;x<f.width;++x){auto&p=f.pixels[static_cast<std::size_t>(y)*f.width+x];p=x<f.width/2U?shisei::Rgb8{225,40,35}:shisei::Rgb8{35,80,225};const int dx=static_cast<int>(x)-48,dy=static_cast<int>(y)-36;if(dx*dx+dy*dy<121)p={40,215,55};}return f;}
bool near(float a,float b,float eps=1.0e-6F){return std::abs(a-b)<eps;}
}

int main(){
 // Independent eye effectors still sit before the unchanged speech motor IDs.
 {
  auto cfg=shisei::BrainConfig::smoke();cfg.motor_exploration_permille=0;shisei::Brain brain(cfg);brain.initialize();brain.set_gaze(.5F,.5F);
  const auto speech_begin=cfg.neurons-cfg.motor_neurons;constexpr std::uint32_t eye_cells=16U;const auto eye_begin=speech_begin-eye_cells;
  for(std::uint32_t n=eye_begin;n<eye_begin+4U;++n)brain.stimulate(n,22.0F);brain.think(15);
  assert(brain.vision().gaze_x()<.5F&&near(brain.vision().gaze_y(),.5F));assert(brain.eye_motor_telemetry().moved&&brain.eye_motor_telemetry().winner==0U);
 }

 // A legacy full-size V11 retinal mosaic was 48x48 per eye. Human Eye v2
 // is now migrated to the 192x192 receptor mosaic while preserving/interpolating physiological history.
 {
  shisei::VisionSystem full(2048,2048);assert(full.receptor_side()==192);
  std::vector<float> old_adapt(2U*48U*48U,0.2F),old_prev(2U*48U*48U,0.1F);
  old_adapt[24U*48U+24U]=0.8F;
  full.restore_state(.31F,.63F,std::move(old_adapt),std::move(old_prev));
  assert(full.adaptation().size()==2U*192U*192U);assert(full.previous_luminance().size()==2U*192U*192U);
  assert(near(full.gaze_x(),.31F)&&near(full.gaze_y(),.63F));
  float peak=0.0F;for(float v:full.adaptation())peak=std::max(peak,v);assert(peak>0.5F);
 }

 // Current retinal mosaic, gaze and light history survive power-off exactly.
 {
  auto cfg=shisei::BrainConfig::smoke();cfg.motor_exploration_permille=0;shisei::Brain brain(cfg);brain.initialize();brain.set_gaze(.23F,.71F);
  const auto image=scene();const auto result=brain.present_visual_frame(image,40,false);assert(!result.active_afferents.empty());
  const auto gx=brain.vision().gaze_x(),gy=brain.vision().gaze_y();const auto adapt=brain.vision().adaptation(),prev=brain.vision().previous_luminance();
  const auto path=std::filesystem::temp_directory_path()/"shisei_vision_state.chk";std::filesystem::remove(path);brain.save_checkpoint(path);
  std::ifstream in(path,std::ios::binary);std::array<char,8> magic{};in.read(magic.data(),static_cast<std::streamsize>(magic.size()));const std::array<char,8> expected{'S','H','I','S','E','I','1','2'};assert(magic==expected);
  shisei::Brain restored(shisei::BrainConfig::smoke());restored.load_checkpoint(path);
  assert(near(restored.vision().gaze_x(),gx)&&near(restored.vision().gaze_y(),gy));assert(restored.vision().adaptation()==adapt);assert(restored.vision().previous_luminance()==prev);
  const auto again=restored.present_visual_frame(image,40,false);assert(!again.active_afferents.empty());std::filesystem::remove(path);
 }
}

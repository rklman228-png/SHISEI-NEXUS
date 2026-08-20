#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include "shisei/vision.hpp"
#include <algorithm>
#include <cassert>
#include <filesystem>
#include <iostream>
namespace {
shisei::RgbFrame scene(){shisei::RgbFrame f;f.width=192;f.height=192;f.pixels.assign((size_t)f.width*f.height,{218,218,218});for(uint32_t y=45;y<147;++y)for(uint32_t x=45;x<147;++x){int dx=(int)x-96,dy=(int)y-96;if(dx*dx+dy*dy<42*42)f.pixels[(size_t)y*f.width+x]={220,30,25};}return f;}
}
int main(){
 shisei::VisionSystem eye(shisei::VisionSystem::kHighResAfferentBase,shisei::VisionSystem::kHighResAfferentCount);
 assert(eye.ganglion_side()==48);assert(eye.receptor_side()==192);assert(eye.sensory_count()==36864);
 auto vr=eye.process(scene(),40,false);assert(!vr.active_afferents.empty());assert(std::all_of(vr.active_afferents.begin(),vr.active_afferents.end(),[](auto id){return shisei::VisionSystem::is_high_res_afferent(id);}));
 auto cfg=shisei::BrainConfig::smoke();cfg.neurons=50000;cfg.fanout=12;cfg.sensory_neurons=512;cfg.text_sensory_neurons=256;cfg.motor_neurons=512;
 shisei::Brain b(cfg);b.initialize();auto before=b.stats().total_spikes;auto lived=b.present_visual_frame(scene(),60,false);
 assert(b.vision().ganglion_side()==48);assert(lived.active_afferents.size()>100);assert(b.stats().total_spikes>before);assert(b.memory().size()>=1);
 assert(b.stats().total_synaptic_events < 2500000ULL);
 const auto& cue=b.memory().episodes().back().cue;assert(!cue.empty());assert(std::all_of(cue.begin(),cue.end(),[](auto id){return shisei::VisionSystem::is_high_res_afferent(id);}));
 auto path=std::filesystem::temp_directory_path()/"shisei-v4-roundtrip.chk";std::filesystem::remove(path);b.save_checkpoint(path);shisei::Brain r(shisei::BrainConfig::smoke());r.load_checkpoint(path);assert(r.vision().ganglion_side()==48);assert(r.memory().size()==b.memory().size());std::filesystem::remove(path);
 std::cout<<"ok: v4 ganglion=48 afferents="<<lived.active_afferents.size()<<" internal_spikes="<<(b.stats().total_spikes-before)<<'\n';
}

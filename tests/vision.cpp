#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include "shisei/vision.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <vector>

namespace {
shisei::RgbFrame make_scene(int shift = 0) {
    shisei::RgbFrame frame;
    frame.width = 160; frame.height = 112;
    frame.pixels.resize(static_cast<std::size_t>(frame.width) * frame.height);
    for (std::uint32_t y=0;y<frame.height;++y) for(std::uint32_t x=0;x<frame.width;++x) {
        auto& p=frame.pixels[static_cast<std::size_t>(y)*frame.width+x];
        p = x < frame.width/2U ? shisei::Rgb8{220,35,30} : shisei::Rgb8{35,205,45};
        const int dx=static_cast<int>(x)-(72+shift), dy=static_cast<int>(y)-56;
        if(dx*dx+dy*dy<16*16) p={30,70,235};
    }
    return frame;
}
float sum_plane(const std::vector<float>& v){return std::accumulate(v.begin(),v.end(),0.0F);}
std::size_t common_count(const std::vector<std::uint32_t>&a,const std::vector<std::uint32_t>&b){
    std::size_t i=0,j=0,c=0; while(i<a.size()&&j<b.size()){if(a[i]==b[j]){++c;++i;++j;}else if(a[i]<b[j])++i;else ++j;} return c;
}
}

int main(){
    const auto scene=make_scene();
    shisei::VisionSystem vision(2048,2048);
    assert(vision.enabled());
    // 2048 already-lived non-text cells support 11x11 x 8 pathways x 2 eyes.
    // The photoreceptor mosaic expands independently to 96x96 per eye.
    assert(vision.ganglion_side()==11);
    assert(vision.receptor_side()==96);
    assert(vision.sensory_count()==1936);
    assert(vision.sensory_begin()==2160);
    assert(vision.sensory_end()==4096);

    auto first=vision.process(scene,40,true);
    assert(!first.spikes.empty()&&!first.active_afferents.empty());
    for(const auto n:first.active_afferents) assert(n>=vision.sensory_begin()&&n<vision.sensory_end());

    std::array<float,8> sums{};
    for(std::uint8_t eye=0;eye<2;++eye) for(std::uint8_t ch=0;ch<8;++ch)
        sums[ch]+=sum_plane(first.debug.ganglion[eye][ch]);
    assert(sums[0]>0.1F&&sums[1]>0.1F);
    assert(sums[2]>0.1F&&sums[3]>0.1F);
    assert(sums[4]>0.1F||sums[5]>0.1F);

    // A displaced object creates explicit transient/motion pathways.
    auto moved=vision.process(make_scene(22),40,true);
    float motion=sum_plane(moved.debug.ganglion[0][6])+sum_plane(moved.debug.ganglion[0][7])+
                 sum_plane(moved.debug.ganglion[1][6])+sum_plane(moved.debug.ganglion[1][7]);
    assert(motion>0.1F);

    // Active retinal population changes when the eye looks elsewhere.
    const auto old_afferents=moved.active_afferents;
    vision.set_gaze(0.22F,0.50F);
    auto shifted=vision.process(scene,40,false);
    assert(common_count(old_afferents,shifted.active_afferents)<std::min(old_afferents.size(),shifted.active_afferents.size()));

    // Rods are strongly suppressed at the foveal center relative to the nearby
    // peripheral mosaic, approximating the human rod-free foveola.
    auto dbg=vision.process(scene,40,true);
    const auto side=dbg.debug.receptor_width;
    const auto center=static_cast<std::size_t>(side/2U)*side+side/2U;
    const auto peripheral=static_cast<std::size_t>(side/2U)*side+(side*3U/4U);
    assert(dbg.debug.rods[0][center] <= dbg.debug.rods[0][peripheral] + 1.0e-5F);

    auto cfg=shisei::BrainConfig::smoke();
    shisei::Brain brain(cfg); brain.initialize();
    const auto before=brain.clock().now_ms();
    const auto visual=brain.present_visual_frame(scene,32,false);
    assert(brain.clock().now_ms()>=before+32U);
    assert(brain.vision().ganglion_side()==4);
    assert(brain.vision().receptor_side()==32);
    assert(brain.vision().sensory_count()==256);
    assert(!visual.active_afferents.empty());
    assert(brain.stats().episodic_memories>=1);

    std::cout<<"ok: receptor="<<vision.receptor_side()<<" ganglion="<<vision.ganglion_side()
             <<" optic_afferents="<<vision.sensory_count()<<" motion="<<motion<<'\n';
}

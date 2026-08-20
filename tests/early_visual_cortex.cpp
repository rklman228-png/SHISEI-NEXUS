#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
using shisei::RgbFrame;

RgbFrame canvas() {
    RgbFrame f; f.width=192; f.height=192; f.pixels.assign((size_t)f.width*f.height,{32,32,32}); return f;
}
void dot(RgbFrame& f,int cx,int cy,int r,shisei::Rgb8 c){
    for(int y=cy-r;y<=cy+r;++y)for(int x=cx-r;x<=cx+r;++x)if(x>=0&&y>=0&&x<(int)f.width&&y<(int)f.height)f.pixels[(size_t)y*f.width+x]=c;
}
RgbFrame line(bool vertical,int shift=0){
    auto f=canvas();
    if(vertical){for(int y=35;y<157;++y)for(int x=93+shift;x<=99+shift;++x)f.pixels[(size_t)y*f.width+x]={235,235,235};}
    else{for(int y=93+shift;y<=99+shift;++y)for(int x=35;x<157;++x)f.pixels[(size_t)y*f.width+x]={235,235,235};}
    return f;
}
RgbFrame detail_scene(bool changed){
    auto f=canvas();
    for(int y=48;y<144;++y)for(int x=48;x<144;++x)f.pixels[(size_t)y*f.width+x]={150,72,55};
    std::array<std::pair<int,int>,5> p{{{76,76},{116,78},{93,101},{70,122},{121,119}}};
    for(size_t i=0;i<p.size();++i){auto [x,y]=p[i]; dot(f,x,y,2,(changed&&i==3)?shisei::Rgb8{80,210,90}:shisei::Rgb8{235,210,190});}
    if(changed){dot(f,116,78,1,{40,40,220}); dot(f,93,101,1,{150,72,55});}
    return f;
}
shisei::BrainConfig cfg(){auto c=shisei::BrainConfig::smoke();c.neurons=60000;c.fanout=16;c.sensory_neurons=512;c.text_sensory_neurons=256;c.motor_neurons=512;return c;}
std::vector<uint32_t> unique(std::vector<uint32_t> v){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());return v;}
double jaccard(std::vector<uint32_t> a,std::vector<uint32_t> b){a=unique(std::move(a));b=unique(std::move(b));size_t i=0,j=0,c=0;while(i<a.size()&&j<b.size()){if(a[i]==b[j]){++c;++i;++j;}else if(a[i]<b[j])++i;else ++j;}const auto u=a.size()+b.size()-c;return u?double(c)/double(u):0.0;}
}

int main(){
    shisei::Brain h(cfg()); h.initialize(); h.present_visual_frame(line(false),70,false); auto ht=h.early_vision_telemetry();
    shisei::Brain v(cfg()); v.initialize(); v.present_visual_frame(line(true),70,false); auto vt=v.early_vision_telemetry();
    std::cerr<<"orientation_raw h=["<<ht.orientation_spikes[0]<<","<<ht.orientation_spikes[1]<<","<<ht.orientation_spikes[2]<<","<<ht.orientation_spikes[3]<<"] v=["<<vt.orientation_spikes[0]<<","<<vt.orientation_spikes[1]<<","<<vt.orientation_spikes[2]<<","<<vt.orientation_spikes[3]<<"] simple="<<ht.simple_cells.size()<<"/"<<vt.simple_cells.size()<<" complex="<<ht.complex_cells.size()<<"/"<<vt.complex_cells.size()<<std::endl;
    assert(!ht.simple_cells.empty() && !vt.simple_cells.empty());
    assert(!ht.complex_cells.empty() && !vt.complex_cells.empty());
    // 0=horizontal, 2=vertical: low-level cortical preference follows geometry.
    assert(ht.orientation_spikes[0] > ht.orientation_spikes[2]);
    assert(vt.orientation_spikes[2] > vt.orientation_spikes[0]);

    shisei::Brain hs(cfg()); hs.initialize(); hs.present_visual_frame(line(false,2),70,false); auto hst=hs.early_vision_telemetry();
    const double same_shift=jaccard(ht.complex_cells,hst.complex_cells);
    const double cross_orientation=jaccard(ht.complex_cells,vt.complex_cells);
    assert(same_shift > cross_orientation + 0.05);

    shisei::Brain d0(cfg()); d0.initialize(); auto base=detail_scene(false); d0.present_visual_frame(base,80,false); auto t0=d0.early_vision_telemetry();
    shisei::Brain d1(cfg()); d1.initialize(); auto changed=detail_scene(true); d1.present_visual_frame(changed,80,false); auto t1=d1.early_vision_telemetry();
    const double detail_overlap=jaccard(t0.complex_cells,t1.complex_cells);
    assert(detail_overlap < 0.995);

    shisei::Brain stereo0(cfg()); stereo0.initialize(); auto s=line(true); stereo0.present_visual_stereo_frame(s,s,80,false); auto st0=stereo0.early_vision_telemetry();
    shisei::Brain stereo1(cfg()); stereo1.initialize(); stereo1.present_visual_stereo_frame(line(true,-4),line(true,4),80,false); auto st1=stereo1.early_vision_telemetry();
    uint32_t off0=0,off1=0;
    for(size_t i=0;i<9;++i){if(i!=4){off0+=st0.disparity_spikes[i];off1+=st1.disparity_spikes[i];}}
    assert(st0.disparity_spikes[4] > 0);
    assert(st0.disparity_spikes[4] > off0);
    assert(off1 > off0);

    std::cout<<"early_visual_cortex ok horizontal="<<ht.orientation_spikes[0]<<"/"<<ht.orientation_spikes[2]
             <<" vertical="<<vt.orientation_spikes[0]<<"/"<<vt.orientation_spikes[2]
             <<" shift_jaccard="<<same_shift<<" cross="<<cross_orientation
             <<" detail_overlap="<<detail_overlap<<" disparity_off="<<off0<<"->"<<off1<<'\n';
}

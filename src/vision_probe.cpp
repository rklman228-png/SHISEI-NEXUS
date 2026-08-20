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
shisei::RgbFrame make_scene(int shift=0){
    shisei::RgbFrame f; f.width=320; f.height=200; f.pixels.resize(static_cast<std::size_t>(f.width)*f.height);
    for(std::uint32_t y=0;y<f.height;++y) for(std::uint32_t x=0;x<f.width;++x){
        const float fx=static_cast<float>(x)/(f.width-1U), fy=static_cast<float>(y)/(f.height-1U);
        auto&p=f.pixels[static_cast<std::size_t>(y)*f.width+x];
        p={static_cast<std::uint8_t>(30+38*fx),static_cast<std::uint8_t>(38+30*fy),static_cast<std::uint8_t>(52+38*fx)};
        const int dx=static_cast<int>(x)-(112+shift),dy=static_cast<int>(y)-100;
        if(dx*dx+dy*dy<38*38)p={225,45,35};
        if(x>=190U+static_cast<std::uint32_t>(std::max(0,shift))&&x<255U+static_cast<std::uint32_t>(std::max(0,shift))&&y>=65&&y<130)p={40,210,65};
        if(x>270&&y>25&&y<175)p={35,70,235};
    } return f;
}
std::string hex_color(std::uint8_t r,std::uint8_t g,std::uint8_t b){std::ostringstream o;o<<'#'<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<int>(r)<<std::setw(2)<<static_cast<int>(g)<<std::setw(2)<<static_cast<int>(b);return o.str();}
void title(std::ostream&o,float x,float y,const std::string&s){o<<"<text x='"<<x<<"' y='"<<y<<"' font-family='Arial,sans-serif' font-size='14' fill='#e8e8e8'>"<<s<<"</text>\n";}
void rgb_panel(std::ostream&o,float x0,float y0,float w,float h,std::uint32_t W,std::uint32_t H,const std::vector<shisei::Rgb8>&p,const std::string&t,std::uint32_t maxc=64){
 title(o,x0,y0-7,t);const auto sx=std::max<std::uint32_t>(1,W/maxc),sy=std::max<std::uint32_t>(1,H/maxc);const auto cols=(W+sx-1)/sx,rows=(H+sy-1)/sy;const float cw=w/cols,ch=h/rows;
 for(std::uint32_t ry=0,y=0;y<H;y+=sy,++ry)for(std::uint32_t rx=0,x=0;x<W;x+=sx,++rx){const auto&q=p[static_cast<std::size_t>(y)*W+x];o<<"<rect x='"<<x0+rx*cw<<"' y='"<<y0+ry*ch<<"' width='"<<cw+.4F<<"' height='"<<ch+.4F<<"' fill='"<<hex_color(q.r,q.g,q.b)<<"'/>\n";}
 o<<"<rect x='"<<x0<<"' y='"<<y0<<"' width='"<<w<<"' height='"<<h<<"' fill='none' stroke='#555'/>\n";
}
void float_panel(std::ostream&o,float x0,float y0,float w,float h,std::uint32_t W,std::uint32_t H,const std::vector<float>&v,const std::string&t,const std::array<float,3>&tint){
 title(o,x0,y0-7,t);const float cw=w/W,ch=h/H;for(std::uint32_t y=0;y<H;++y)for(std::uint32_t x=0;x<W;++x){const float q=std::clamp(v[static_cast<std::size_t>(y)*W+x],0.0F,1.0F);const auto r=static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(255*q*tint[0]),0,255));const auto g=static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(255*q*tint[1]),0,255));const auto b=static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(255*q*tint[2]),0,255));o<<"<rect x='"<<x0+x*cw<<"' y='"<<y0+y*ch<<"' width='"<<cw+.3F<<"' height='"<<ch+.3F<<"' fill='"<<hex_color(r,g,b)<<"'/>\n";}o<<"<rect x='"<<x0<<"' y='"<<y0<<"' width='"<<w<<"' height='"<<h<<"' fill='none' stroke='#555'/>\n";
}
}

int main(int argc,char**argv){try{
 const std::filesystem::path dir=argc>1?argv[1]:"vision_debug";std::filesystem::create_directories(dir);
 const auto scene=make_scene();shisei::VisionSystem vision(2048,2048);vision.set_gaze(.50F,.50F);
 // Prime temporal state, then move scene so the report contains real transient channels.
 (void)vision.process(scene,40,false);const auto result=vision.process(make_scene(28),40,true);
 shisei::VisionSystem::save_ppm(dir/"source.ppm",make_scene(28));
 for(std::uint8_t eye=0;eye<2;++eye){shisei::RgbFrame r;r.width=result.debug.receptor_width;r.height=result.debug.receptor_height;r.pixels=result.debug.retinal_rgb[eye];shisei::VisionSystem::save_ppm(dir/(eye?"right_retina.ppm":"left_retina.ppm"),r);}
 std::ofstream csv(dir/"optic_nerve.csv",std::ios::trunc);csv<<"offset_ms,sensory_neuron,eye,channel,x,y,response\n";for(const auto&s:result.spikes)csv<<s.offset_ms<<','<<s.sensory_neuron<<','<<static_cast<unsigned>(s.eye)<<','<<static_cast<unsigned>(s.channel)<<','<<s.x<<','<<s.y<<','<<s.response<<'\n';
 std::ofstream svg(dir/"vision_report.svg",std::ios::trunc);if(!svg)throw std::runtime_error("cannot create report");
 svg<<"<svg xmlns='http://www.w3.org/2000/svg' width='1280' height='1280' viewBox='0 0 1280 1280'><rect width='1280' height='1280' fill='#111318'/>\n"
    <<"<text x='40' y='42' font-family='Arial,sans-serif' font-size='26' fill='#f5f5f5'>Shisei Human Eye v2 — light → retina → optic nerve</text>\n"
    <<"<text x='40' y='68' font-family='Arial,sans-serif' font-size='14' fill='#aaa'>96×96 foveated photoreceptor mosaic per eye; only ganglion spikes cross into the brain.</text>\n";
 rgb_panel(svg,40,105,360,225,320,200,make_scene(28).pixels,"External light field (developer view)");
 rgb_panel(svg,455,105,225,225,result.debug.receptor_width,result.debug.receptor_height,result.debug.retinal_rgb[0],"Left retinal sampling");
 rgb_panel(svg,735,105,225,225,result.debug.receptor_width,result.debug.receptor_height,result.debug.retinal_rgb[1],"Right retinal sampling");
 float_panel(svg,40,385,210,210,result.debug.receptor_width,result.debug.receptor_height,result.debug.l_cones[0],"L cones",{1,.25F,.12F});
 float_panel(svg,285,385,210,210,result.debug.receptor_width,result.debug.receptor_height,result.debug.m_cones[0],"M cones",{.2F,1,.2F});
 float_panel(svg,530,385,210,210,result.debug.receptor_width,result.debug.receptor_height,result.debug.s_cones[0],"S cones",{.2F,.35F,1});
 float_panel(svg,775,385,210,210,result.debug.receptor_width,result.debug.receptor_height,result.debug.rods[0],"Rods (peripheral / dim)",{1,1,1});
 const std::array<std::string,8> names{"Luminance ON","Luminance OFF","L−M red/green","M−L green/red","S−(L+M) blue/yellow","(L+M)−S yellow/blue","Motion ON","Motion OFF"};
 const std::array<std::array<float,3>,8> tint{{{1,1,1},{.7F,.7F,.7F},{1,.15F,.1F},{.1F,1,.18F},{.15F,.3F,1},{1,.85F,.1F},{.85F,.35F,1},{.15F,1,.85F}}};
 for(std::uint32_t ch=0;ch<8;++ch){const auto row=ch/4,col=ch%4;float x=40+col*295.0F,y=660+row*205.0F;float_panel(svg,x,y,250,165,result.debug.ganglion_width,result.debug.ganglion_height,result.debug.ganglion[0][ch],names[ch],tint[ch]);}
 svg<<"<text x='40' y='1090' font-family='Arial,sans-serif' font-size='17' fill='#eee'>ganglion spikes → optic nerve sensory neurons "<<vision.sensory_begin()<<".."<<vision.sensory_end()-1U<<" → recurrent brain</text>\n"
    <<"<text x='40' y='1122' font-family='Arial,sans-serif' font-size='15' fill='#b8c7d9'>receptors/eye="<<vision.receptor_side()<<"×"<<vision.receptor_side()<<", ganglion grid="<<vision.ganglion_side()<<"×"<<vision.ganglion_side()<<"×8×2, active="<<result.active_afferents.size()<<"/"<<vision.sensory_count()<<", spikes="<<result.spikes.size()<<"</text>\n"
    <<"<text x='40' y='1152' font-family='Arial,sans-serif' font-size='15' fill='#b8c7d9'>gaze="<<vision.gaze_x()<<","<<vision.gaze_y()<<" pupil_gain="<<vision.pupil_gain()<<" global_adaptation="<<vision.global_adaptation()<<"</text>\n"
    <<"<text x='40' y='1200' font-family='Arial,sans-serif' font-size='13' fill='#888'>Colored panels are telemetry only. Shisei receives only events listed in optic_nerve.csv.</text></svg>\n";
 std::ofstream p(dir/"pipeline.txt",std::ios::trunc);p<<"RGB world radiance proxy\n  -> binocular optics + eccentric blur + foveated sampling + monocular blind spot\n  -> L/M/S cones + rods + local/global light adaptation\n  -> eccentricity-dependent center-surround\n  -> luminance ON/OFF + red/green + blue/yellow + temporal motion ON/OFF\n  -> rate/latency retinal spikes\n  -> optic nerve cells "<<vision.sensory_begin()<<".."<<vision.sensory_end()-1U<<"\n  -> ordinary recurrent Shisei network\n";
 std::cout<<"vision_report="<<(dir/"vision_report.svg")<<'\n'<<"ganglion_side="<<vision.ganglion_side()<<" receptor_side="<<vision.receptor_side()<<" afferents="<<vision.sensory_count()<<" active="<<result.active_afferents.size()<<" spikes="<<result.spikes.size()<<'\n';
 return 0;
}catch(const std::exception&e){std::cerr<<"vision probe error: "<<e.what()<<'\n';return 1;}}

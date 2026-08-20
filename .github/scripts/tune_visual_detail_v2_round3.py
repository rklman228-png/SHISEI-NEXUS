from pathlib import Path

# Rebuild the gaze-stable prediction representation from illumination-normalized
# form/chromatic features rather than raw retinal event magnitudes. Motion ON/OFF
# is intentionally excluded from the stable world trace because self-generated
# saccades should not look like a changed world.
p=Path('src/brain_core.cpp')
s=p.read_text()
anchor='constexpr std::uint32_t kPredictionCells = kV1Plane;\n'
if anchor not in s: raise SystemExit('stable feature constant anchor missing')
s=s.replace(anchor,anchor+'constexpr std::uint32_t kStableFeatureChannels = 10U;\nconstexpr std::uint32_t kStableFeatureCells = kV1Plane * kStableFeatureChannels;\n',1)
s=s.replace('visual_world_prediction_.assign(kDetailCells, 0.0F);','visual_world_prediction_.assign(kStableFeatureCells, 0.0F);',1)

start=s.index('bool Brain::finalize_visual_detail_frame() {')
end=s.index('void Brain::project_visual_afferent(const RetinalSpike& spike) {',start)
new_fn=r'''bool Brain::finalize_visual_detail_frame() {
    if (!visual_detail_complete(cfg_) || visual_detail_frame_counts_.size() != kDetailCells ||
        visual_world_prediction_.size() != kStableFeatureCells ||
        visual_world_prediction_confidence_.size() != kV1Plane) return false;

    constexpr auto side = VisionSystem::kHighResGanglionSide;
    std::vector<float> retinal(kStableFeatureCells, 0.0F);

    // Stable feature channels:
    // 0 luminance-contrast magnitude (ON+OFF), 1/2 red-green opponent signs,
    // 3/4 blue-yellow opponent signs, 5..8 four local orientation populations,
    // 9 normalized feature presence. Motion channels 6/7 are not included in
    // the world-stability trace because saccades generate legitimate transients.
    for(std::uint32_t cell=0;cell<kV1Plane;++cell){
        const auto c0=visual_detail_frame_counts_[0U*kV1Plane+cell];
        const auto c1=visual_detail_frame_counts_[1U*kV1Plane+cell];
        retinal[0U*kV1Plane+cell]=1.0F-std::exp(-0.34F*static_cast<float>(c0+c1));
        for(std::uint32_t ch=1;ch<=4;++ch){
            const auto source=(ch+1U)*kV1Plane+cell; // stable 1..4 <- retinal 2..5
            retinal[ch*kV1Plane+cell]=1.0F-std::exp(-0.48F*static_cast<float>(visual_detail_frame_counts_[source]));
        }
    }
    for(const auto neuron:early_vision_telemetry_.simple_cells){
        if(neuron<simple_begin(cfg_)||neuron>=simple_end(cfg_))continue;
        const auto rel=neuron-simple_begin(cfg_);const auto ori=rel/kV1Plane;const auto cell=rel%kV1Plane;
        if(ori<4U)retinal[(5U+ori)*kV1Plane+cell]+=0.34F;
    }
    for(std::uint32_t cell=0;cell<kV1Plane;++cell){
        float total=0.0F;for(std::uint32_t ch=0;ch<9U;++ch)total+=retinal[ch*kV1Plane+cell];
        const float denom=0.18F+total;
        for(std::uint32_t ch=0;ch<9U;++ch)retinal[ch*kV1Plane+cell]=std::min(1.0F,retinal[ch*kV1Plane+cell]/denom);
        retinal[9U*kV1Plane+cell]=1.0F-std::exp(-0.42F*total);
    }

    std::vector<float> world(kStableFeatureCells,0.0F),coverage(kV1Plane,0.0F);
    const auto splat_one=[&](std::vector<float>& plane,float fx,float fy,float value){
        fx=std::clamp(fx,0.0F,static_cast<float>(side-1U));fy=std::clamp(fy,0.0F,static_cast<float>(side-1U));
        const auto x0=static_cast<std::uint32_t>(fx),y0=static_cast<std::uint32_t>(fy);
        const auto x1=std::min<std::uint32_t>(side-1U,x0+1U),y1=std::min<std::uint32_t>(side-1U,y0+1U);
        const float tx=fx-x0,ty=fy-y0;
        plane[(size_t)y0*side+x0]+=value*(1-tx)*(1-ty);plane[(size_t)y0*side+x1]+=value*tx*(1-ty);
        plane[(size_t)y1*side+x0]+=value*(1-tx)*ty;plane[(size_t)y1*side+x1]+=value*tx*ty;
    };
    for(std::uint32_t cell=0;cell<kV1Plane;++cell){
        const auto gx=cell%side,gy=cell/side;
        // Use the exact center of the 4x4 receptor block sampled by this 48x48 ganglion location.
        const float receptor_x=(static_cast<float>(gx)+0.625F)*4.0F;
        const float receptor_y=(static_cast<float>(gy)+0.625F)*4.0F;
        const float u=receptor_x/192.0F*2.0F-1.0F,v=receptor_y/192.0F*2.0F-1.0F;
        const float radius=std::sqrt(u*u+v*v);
        const float warped=radius>1e-6F?std::pow(std::min(radius,kVisualRootTwo)/kVisualRootTwo,kVisualFovealWarpPower)*kVisualRootTwo:0.0F;
        const float scale=radius>1e-6F?warped/radius:0.0F;
        const float nx=std::clamp(vision_.gaze_x()+kVisualFieldRadius*u*scale,0.0F,1.0F);
        const float ny=std::clamp(vision_.gaze_y()+kVisualFieldRadius*v*scale,0.0F,1.0F);
        const float wx=nx*(side-1U),wy=ny*(side-1U);
        splat_one(coverage,wx,wy,1.0F);
        const auto x0=static_cast<std::uint32_t>(std::floor(std::clamp(wx,0.0F,float(side-1U))));
        const auto y0=static_cast<std::uint32_t>(std::floor(std::clamp(wy,0.0F,float(side-1U))));
        const auto x1=std::min<std::uint32_t>(side-1U,x0+1U),y1=std::min<std::uint32_t>(side-1U,y0+1U);
        const float tx=wx-x0,ty=wy-y0;
        for(std::uint32_t ch=0;ch<kStableFeatureChannels;++ch){
            const float a=retinal[ch*kV1Plane+cell];if(a<0.002F)continue;const auto base=(size_t)ch*kV1Plane;
            world[base+(size_t)y0*side+x0]+=a*(1-tx)*(1-ty);world[base+(size_t)y0*side+x1]+=a*tx*(1-ty);
            world[base+(size_t)y1*side+x0]+=a*(1-tx)*ty;world[base+(size_t)y1*side+x1]+=a*tx*ty;
        }
    }

    // One-cell cortical spatial tolerance. Stronger center weight keeps genuine
    // micro-details while reducing sub-cell gaze-registration jitter.
    std::vector<float> smooth(world.size(),0.0F);
    for(std::uint32_t ch=0;ch<kStableFeatureChannels;++ch){const auto base=(size_t)ch*kV1Plane;
        for(std::uint32_t y=0;y<side;++y)for(std::uint32_t x=0;x<side;++x){float sum=0,wg=0;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){int xx=(int)x+dx,yy=(int)y+dy;if(xx<0||yy<0||xx>=(int)side||yy>=(int)side)continue;
                const float w=(dx==0&&dy==0)?1.0F:((dx==0||dy==0)?0.22F:0.08F);sum+=w*world[base+(size_t)yy*side+xx];wg+=w;}
            smooth[base+(size_t)y*side+x]=wg?sum/wg:0.0F;
        }}
    world.swap(smooth);

    // Normalize again after remapping, because foveal splatting changes local gain.
    for(std::uint32_t cell=0;cell<kV1Plane;++cell){float total=0;for(std::uint32_t ch=0;ch<9U;++ch)total+=world[ch*kV1Plane+cell];
        const float presence=1.0F-std::exp(-0.70F*total),denom=0.12F+total;
        for(std::uint32_t ch=0;ch<9U;++ch)world[ch*kV1Plane+cell]=std::min(1.0F,world[ch*kV1Plane+cell]/denom);
        world[9U*kV1Plane+cell]=presence;
    }
    for(std::uint32_t ch=0;ch<9U;++ch)for(std::uint32_t cell=0;cell<kV1Plane;++cell)
        if(world[ch*kV1Plane+cell]>0.105F)early_vision_telemetry_.world_feature_cells.push_back(ch*kV1Plane+cell);

    const auto pair_error=[&](std::uint32_t current_cell,std::uint32_t predicted_cell){
        float sum=0,maxd=0;
        for(std::uint32_t ch=0;ch<9U;++ch){const float d=std::abs(world[ch*kV1Plane+current_cell]-visual_world_prediction_[ch*kV1Plane+predicted_cell]);sum+=d;maxd=std::max(maxd,d);}
        const float presence=std::abs(world[9U*kV1Plane+current_cell]-visual_world_prediction_[9U*kV1Plane+predicted_cell]);
        return 0.58F*maxd+0.14F*sum+0.28F*presence;
    };
    const auto valid_cell=[&](int x,int y){return x>=0&&y>=0&&x<(int)side&&y<(int)side;};

    bool any_error=false;
    if(visual_world_prediction_valid_){
        for(std::uint32_t cell=0;cell<kV1Plane;++cell){
            if(coverage[cell]<0.14F||visual_world_prediction_confidence_[cell]<0.22F)continue;
            const int x=cell%side,y=cell/side;
            float forward=999.0F,reverse=999.0F;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){const int xx=x+dx,yy=y+dy;if(!valid_cell(xx,yy))continue;const auto q=(std::uint32_t)yy*side+(std::uint32_t)xx;
                if(visual_world_prediction_confidence_[q]>=0.18F)forward=std::min(forward,pair_error(cell,q));
                if(coverage[q]>=0.10F)reverse=std::min(reverse,pair_error(q,cell));
            }
            if(forward>900)forward=0;if(reverse>900)reverse=0;const float error=std::max(forward,reverse);
            early_vision_telemetry_.prediction_error_energy+=error;
            if(error<0.245F)continue;
            early_vision_telemetry_.mismatch_world_cells.push_back(cell);
            const auto target=prediction_begin(cfg_)+cell;if(target>=prediction_end(cfg_))continue;
            const auto base=(size_t)target*cfg_.dendrites_per_neuron;const auto b0=(std::uint16_t)((cell*3U)%cfg_.dendrites_per_neuron),b1=(std::uint16_t)((b0+9U)%cfg_.dendrites_per_neuron);
            dendrite_v_[base+b0]+=1.08F+0.65F*std::min(1.0F,error);dendrite_v_[base+b1]+=0.46F;activate(target);any_error=true;
        }
    }

    for(std::uint32_t cell=0;cell<kV1Plane;++cell){if(coverage[cell]<0.08F)continue;auto& conf=visual_world_prediction_confidence_[cell];const bool known=conf>=0.12F;
        for(std::uint32_t ch=0;ch<kStableFeatureChannels;++ch){const auto i=(size_t)ch*kV1Plane+cell;visual_world_prediction_[i]=known?0.965F*visual_world_prediction_[i]+0.035F*world[i]:world[i];}
        conf=std::min(1.0F,conf+0.34F*std::min(1.0F,coverage[cell]));
    }
    visual_world_prediction_valid_=true;return any_error;
}

'''
s=s[:start]+new_fn+s[end:]
p.write_text(s)

# Replace the diagnostic main with sequential prediction tests. Recognition is
# evaluated as expectation stability: a changed fixation/illumination of the same
# anonymous face should surprise the visual brain less than a near-twin.
p=Path('tests/visual_detail_v2.cpp');s=p.read_text();start=s.index('int main(){');end=s.rindex('}')
main=r'''int main(){
    const auto base_face=face_like(false,0), light_face=face_like(false,8), twin_face=face_like(true,8);
    const std::array<std::pair<float,float>,3> face_scan{{{.47F,.50F},{.53F,.50F},{.50F,.47F}}};
    auto learn_face=[&](shisei::Brain& b){for(int pass=0;pass<2;++pass)for(auto [gx,gy]:face_scan){b.set_gaze(gx,gy);b.present_visual_frame(base_face,82,false);}};

    shisei::Brain same_b(cfg());same_b.initialize();learn_face(same_b);same_b.set_gaze(.51F,.50F);same_b.present_visual_frame(light_face,85,false);auto same_t=same_b.early_vision_telemetry();
    shisei::Brain twin_b(cfg());twin_b.initialize();learn_face(twin_b);twin_b.set_gaze(.51F,.50F);twin_b.present_visual_frame(twin_face,85,false);auto twin_t=twin_b.early_vision_telemetry();
    const float same_error=same_t.prediction_error_energy;const float twin_error=twin_t.prediction_error_energy;
    const auto same_m=uniq(same_t.mismatch_world_cells), twin_m=uniq(twin_t.mismatch_world_cells);
    std::cerr<<"face_prediction same_error="<<same_error<<" twin_error="<<twin_error<<" same_mismatch="<<same_m.size()<<" twin_mismatch="<<twin_m.size()<<std::endl;

    // Five-difference scan. Acquire scene A, measure a control rescan of A, then
    // scan changed scene B. Only neural mismatch locations are clustered.
    shisei::Brain d(cfg());d.initialize();const auto base=five_scene(false),changed=five_scene(true);
    const std::array<std::pair<float,float>,5> scan{{{.27F,.27F},{.74F,.27F},{.50F,.50F},{.27F,.74F},{.74F,.74F}}};
    for(int pass=0;pass<2;++pass)for(auto [gx,gy]:scan){d.set_gaze(gx,gy);d.present_visual_frame(base,78,false);}
    std::vector<uint32_t> control;float control_energy=0;for(auto [gx,gy]:scan){d.set_gaze(gx,gy);d.present_visual_frame(base,78,false);auto t=d.early_vision_telemetry();control.insert(control.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());control_energy+=t.prediction_error_energy;}
    control=uniq(std::move(control));const int control_clusters=clusters(control);
    std::vector<uint32_t> mismatch;std::size_t error_spikes=0;float error_energy=0;for(auto [gx,gy]:scan){d.set_gaze(gx,gy);d.present_visual_frame(changed,78,false);auto t=d.early_vision_telemetry();mismatch.insert(mismatch.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());error_spikes+=t.prediction_error_cells.size();error_energy+=t.prediction_error_energy;}
    mismatch=uniq(std::move(mismatch));const int found=clusters(mismatch);
    std::cerr<<"diff_prediction control_cells="<<control.size()<<" control_clusters="<<control_clusters<<" control_energy="<<control_energy<<" changed_cells="<<mismatch.size()<<" changed_clusters="<<found<<" changed_energy="<<error_energy<<" spikes="<<error_spikes<<std::endl;

    assert(!same_t.world_feature_cells.empty()&&!twin_t.world_feature_cells.empty());
    assert(twin_error > same_error*1.12F + 2.0F);
    assert(twin_m.size() > same_m.size());
    assert(error_spikes>0 && error_energy>control_energy*1.15F);
    assert(found>=5 && found<=8);
    assert(control_clusters < found);

    std::cout<<"visual_detail_v2 ok same_error="<<same_error<<" twin_error="<<twin_error
             <<" control_clusters="<<control_clusters<<" changed_clusters="<<found
             <<" changed_cells="<<mismatch.size()<<" prediction_spikes="<<error_spikes<<'\n';
}
'''
s=s[:start]+main+s[end+1:];p.write_text(s)

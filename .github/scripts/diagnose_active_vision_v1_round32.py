from pathlib import Path

# Round 32 diagnostic only. Test candidate topological reductions from the
# 48x48 simple-cell lattice to the fixed 24x24 complex lattice using the actual
# simple-cell populations produced by the two detail scenes. This lets us choose
# a mapping from evidence instead of repeatedly patching the cortex blind.

p = Path('tests/early_visual_cortex.cpp')
s = p.read_text()
anchor = '''    std::cerr<<"detail_pipeline v1="<<v1_detail_overlap\n             <<" simple="<<simple_detail_overlap\n             <<" complex="<<detail_overlap\n             <<" sizes_v1="<<unique(t0.v1_cells).size()<<"/"<<unique(t1.v1_cells).size()\n             <<" sizes_simple="<<unique(t0.simple_cells).size()<<"/"<<unique(t1.simple_cells).size()\n             <<" sizes_complex="<<unique(t0.complex_cells).size()<<"/"<<unique(t1.complex_cells).size()\n             <<std::endl;\n'''
extra = r'''    constexpr std::uint32_t diag_side=48U, diag_coarse=24U;
    constexpr std::uint32_t diag_plane=diag_side*diag_side;
    constexpr std::uint32_t diag_simple_begin=512U + diag_plane*8U;
    auto reduced = [&](const std::vector<uint32_t>& cells, int mode, bool dilate) {
        std::vector<uint32_t> out;
        for (const auto neuron : unique(cells)) {
            if (neuron < diag_simple_begin) continue;
            const auto rel=neuron-diag_simple_begin;
            const auto ori=rel/diag_plane;
            if (ori>=4U) continue;
            const auto cell=rel%diag_plane;
            const auto x=cell%diag_side;
            const auto y=cell/diag_side;
            int cx=static_cast<int>(x/2U), cy=static_cast<int>(y/2U);
            if (mode==1) {
                cx=std::min<int>(23,cx+static_cast<int>(x&1U));
                cy=std::min<int>(23,cy+static_cast<int>(y&1U));
            } else if (mode==2) {
                cx=std::clamp<int>(cx+((x&1U)?1:0)-((y&1U)?1:0),0,23);
                cy=std::clamp<int>(cy+((y&1U)?1:0),0,23);
            } else if (mode==3) {
                const auto phase=(x&1U)|((y&1U)<<1U);
                if (phase==1U) cx=std::min(23,cx+1);
                else if (phase==2U) cy=std::min(23,cy+1);
                else if (phase==3U) { cx=std::max(0,cx-1); cy=std::min(23,cy+1); }
            } else if (mode==4) {
                // Orientation-aware phase: move odd sub-samples along the
                // preferred axis, retaining phase without a global hash.
                static constexpr int dx[4]={1,1,0,1};
                static constexpr int dy[4]={0,1,1,-1};
                const int phase=((x&1U)^(y&1U))?1:0;
                if (phase) {
                    cx=std::clamp(cx+dx[ori],0,23);
                    cy=std::clamp(cy+dy[ori],0,23);
                }
            }
            auto emit=[&](int ex,int ey){
                if(ex<0||ey<0||ex>=24||ey>=24)return;
                out.push_back(ori*576U+static_cast<std::uint32_t>(ey)*24U+static_cast<std::uint32_t>(ex));
            };
            emit(cx,cy);
            if (dilate) {
                emit(cx-1,cy); emit(cx+1,cy); emit(cx,cy-1); emit(cx,cy+1);
            }
        }
        return unique(std::move(out));
    };
    for(int mode=0;mode<=4;++mode){
        const auto a0=reduced(t0.simple_cells,mode,false);
        const auto a1=reduced(t1.simple_cells,mode,false);
        const auto d0r=reduced(t0.simple_cells,mode,true);
        const auto d1r=reduced(t1.simple_cells,mode,true);
        std::cerr<<"detail_reduce mode="<<mode
                 <<" center="<<jaccard(a0,a1)<<" sizes="<<a0.size()<<"/"<<a1.size()
                 <<" cross="<<jaccard(d0r,d1r)<<" cross_sizes="<<d0r.size()<<"/"<<d1r.size()
                 <<std::endl;
    }
'''
if 'detail_reduce mode=' not in s:
    if anchor not in s:
        raise SystemExit('round32 diagnostic anchor missing')
    s=s.replace(anchor,anchor+extra,1)
p.write_text(s)

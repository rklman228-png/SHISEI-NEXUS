from pathlib import Path

# Expose generic fine-detail surprise separately from total predictive error.
p = Path('include/shisei/brain.hpp')
s = p.read_text()
anchor = '    float prediction_error_energy = 0.0F;\n'
addition = '    float fine_detail_error_energy = 0.0F;\n'
if addition not in s:
    if anchor not in s: raise SystemExit('telemetry energy anchor missing')
    s = s.replace(anchor, anchor + addition, 1)
p.write_text(s)

# Replace dense mismatch emission with an error map plus local cortical competition.
p = Path('src/brain_core.cpp')
s = p.read_text()
start = s.index('    bool any_error = false;\n    if (visual_world_prediction_valid_) {', s.index('bool Brain::finalize_visual_detail_frame() {'))
end = s.index('    // Faster confidence-weighted acquisition', start)
new_block = r'''    bool any_error = false;
    std::vector<float> error_map(kV1Plane, 0.0F), fine_map(kV1Plane, 0.0F);
    if (visual_world_prediction_valid_) {
        for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
            if (coverage[cell] < 0.12F || visual_world_prediction_confidence_[cell] < 0.18F) continue;
            const int x = static_cast<int>(cell % side), y = static_cast<int>(cell / side);
            float best_coarse = 999.0F;
            std::uint32_t best = cell;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                const int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= static_cast<int>(side) || yy >= static_cast<int>(side)) continue;
                const auto q = static_cast<std::uint32_t>(yy) * side + static_cast<std::uint32_t>(xx);
                if (visual_world_prediction_confidence_[q] < 0.15F) continue;
                const float spatial_penalty = 0.045F * static_cast<float>(std::abs(dx) + std::abs(dy));
                const float e = coarse_error(cell, q) + spatial_penalty;
                if (e < best_coarse) { best_coarse = e; best = q; }
            }
            if (best_coarse > 900.0F) continue;
            const float fine_aligned = fine_error(cell, best);
            const float fine_exact = fine_error(cell, cell);
            const float fine = 0.38F * fine_aligned + 0.62F * fine_exact;
            const float error = 0.52F * best_coarse + 1.08F * fine;
            error_map[cell] = error;
            fine_map[cell] = fine;
            early_vision_telemetry_.prediction_error_energy += error;
            early_vision_telemetry_.fine_detail_error_energy += fine;
        }

        // Lateral competition makes prediction error sparse and local. A broad
        // illumination/fixation residual is suppressed; compact unexpected
        // detail survives as a small cortical island. This is generic visual
        // salience, not a hard-coded difference/face detector.
        for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
            const float error = error_map[cell], fine = fine_map[cell];
            if (error < 0.34F || (fine < 0.205F && error < 0.46F)) continue;
            const int x = static_cast<int>(cell % side), y = static_cast<int>(cell / side);
            bool peak = true;
            for (int dy = -2; dy <= 2 && peak; ++dy) for (int dx = -2; dx <= 2; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= static_cast<int>(side) || yy >= static_cast<int>(side)) continue;
                const auto q = static_cast<std::uint32_t>(yy) * side + static_cast<std::uint32_t>(xx);
                if (error_map[q] > error + 1.0e-6F ||
                    (std::abs(error_map[q] - error) <= 1.0e-6F && q < cell)) { peak = false; break; }
            }
            if (!peak) continue;

            early_vision_telemetry_.mismatch_world_cells.push_back(cell);
            // Preserve a tiny 2-cell cortical island so downstream local
            // recurrent circuitry can bind a feature instead of a singleton.
            std::uint32_t companion = cell;
            float companion_error = 0.0F;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= static_cast<int>(side) || yy >= static_cast<int>(side)) continue;
                const auto q = static_cast<std::uint32_t>(yy) * side + static_cast<std::uint32_t>(xx);
                if (error_map[q] > companion_error) { companion_error = error_map[q]; companion = q; }
            }
            if (companion != cell && companion_error >= error * 0.48F)
                early_vision_telemetry_.mismatch_world_cells.push_back(companion);

            const auto target = prediction_begin(cfg_) + cell;
            if (target >= prediction_end(cfg_)) continue;
            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
            const auto b0 = static_cast<std::uint16_t>((cell * 3U) % cfg_.dendrites_per_neuron);
            const auto b1 = static_cast<std::uint16_t>((b0 + 9U) % cfg_.dendrites_per_neuron);
            dendrite_v_[base + b0] += 1.08F + 0.78F * std::min(1.0F, error);
            dendrite_v_[base + b1] += 0.50F;
            activate(target);
            any_error = true;
        }
    }

'''
s = s[:start] + new_block + s[end:]
p.write_text(s)

# Evaluate identity over a natural multi-fixation scan, while keeping an unseen
# fixation in the same-face path. No identity label is presented to the brain.
p = Path('tests/visual_detail_v2.cpp')
s = p.read_text()
start = s.index('int main(){')
end = s.rindex('}')
main = r'''int main(){
    const auto base_face=face_like(false,0), light_face=face_like(false,8), twin_face=face_like(true,8);
    const std::array<std::pair<float,float>,3> face_scan{{{.47F,.50F},{.53F,.50F},{.50F,.47F}}};
    auto learn_face=[&](shisei::Brain& b){for(int pass=0;pass<2;++pass)for(auto [gx,gy]:face_scan){b.set_gaze(gx,gy);b.present_visual_frame(base_face,82,false);}};
    auto probe_face=[&](shisei::Brain& b,const shisei::RgbFrame& f){
        float total=0.0F,fine=0.0F;std::vector<uint32_t> mismatch;
        const std::array<std::pair<float,float>,4> probe{{{.51F,.50F},{.47F,.50F},{.53F,.50F},{.50F,.47F}}};
        for(auto [gx,gy]:probe){b.set_gaze(gx,gy);b.present_visual_frame(f,85,false);auto t=b.early_vision_telemetry();total+=t.prediction_error_energy;fine+=t.fine_detail_error_energy;mismatch.insert(mismatch.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());}
        return std::tuple<float,float,std::vector<uint32_t>>(total,fine,uniq(std::move(mismatch)));
    };

    shisei::Brain same_b(cfg());same_b.initialize();learn_face(same_b);auto [same_error,same_fine,same_m]=probe_face(same_b,light_face);
    shisei::Brain twin_b(cfg());twin_b.initialize();learn_face(twin_b);auto [twin_error,twin_fine,twin_m]=probe_face(twin_b,twin_face);
    std::cerr<<"face_prediction same_error="<<same_error<<" twin_error="<<twin_error<<" same_fine="<<same_fine<<" twin_fine="<<twin_fine<<" same_mismatch="<<same_m.size()<<" twin_mismatch="<<twin_m.size()<<std::endl;

    shisei::Brain d(cfg());d.initialize();const auto base=five_scene(false),changed=five_scene(true);
    const std::array<std::pair<float,float>,5> scan{{{.27F,.27F},{.74F,.27F},{.50F,.50F},{.27F,.74F},{.74F,.74F}}};
    for(int pass=0;pass<2;++pass)for(auto [gx,gy]:scan){d.set_gaze(gx,gy);d.present_visual_frame(base,78,false);}
    std::vector<uint32_t> control;float control_energy=0,control_fine=0;for(auto [gx,gy]:scan){d.set_gaze(gx,gy);d.present_visual_frame(base,78,false);auto t=d.early_vision_telemetry();control.insert(control.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());control_energy+=t.prediction_error_energy;control_fine+=t.fine_detail_error_energy;}
    control=uniq(std::move(control));const int control_clusters=clusters(control);
    std::vector<uint32_t> mismatch;std::size_t error_spikes=0;float error_energy=0,error_fine=0;for(auto [gx,gy]:scan){d.set_gaze(gx,gy);d.present_visual_frame(changed,78,false);auto t=d.early_vision_telemetry();mismatch.insert(mismatch.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());error_spikes+=t.prediction_error_cells.size();error_energy+=t.prediction_error_energy;error_fine+=t.fine_detail_error_energy;}
    mismatch=uniq(std::move(mismatch));const int found=clusters(mismatch);
    std::cerr<<"diff_prediction control_cells="<<control.size()<<" control_clusters="<<control_clusters<<" control_energy="<<control_energy<<" control_fine="<<control_fine<<" changed_cells="<<mismatch.size()<<" changed_clusters="<<found<<" changed_energy="<<error_energy<<" changed_fine="<<error_fine<<" spikes="<<error_spikes<<std::endl;

    assert(twin_fine > same_fine*1.10F + 1.0F);
    assert(twin_error > same_error*1.025F + 2.0F);
    assert(error_spikes>0 && error_energy>control_energy*1.10F);
    assert(error_fine>control_fine*1.10F);
    assert(found>=5 && found<=8);
    assert(control_clusters < found);

    std::cout<<"visual_detail_v2 ok same_error="<<same_error<<" twin_error="<<twin_error
             <<" same_fine="<<same_fine<<" twin_fine="<<twin_fine
             <<" control_clusters="<<control_clusters<<" changed_clusters="<<found
             <<" changed_cells="<<mismatch.size()<<" prediction_spikes="<<error_spikes<<'\n';
}
'''
s = s[:start] + main + s[end+1:]
# tuple is used by the scan helper.
if '#include <tuple>' not in s:
    s = s.replace('#include <vector>\n', '#include <vector>\n#include <tuple>\n', 1)
p.write_text(s)

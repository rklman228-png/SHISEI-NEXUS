from pathlib import Path

# Developmental brain growth v1.
# Existing neuron IDs and synapse indices are immutable. New cortical neurons are
# appended; checkpoint v12 stores the deterministic growth lineage so the old
# birth graph is reconstructed exactly before later growth stages are replayed.

# ---------------- network.hpp ----------------
p=Path('include/shisei/network.hpp'); s=p.read_text()
anchor='''    [[nodiscard]] std::uint32_t sample_target(std::uint32_t src, XorShift64& rng) const noexcept {\n'''
insert=r'''    void grow_to(const BrainConfig& stage_cfg, std::uint64_t stage_seed) {
        if (stage_cfg.neurons <= cfg_.neurons) return;
        if (stage_cfg.fanout != cfg_.fanout ||
            stage_cfg.dendrites_per_neuron != cfg_.dendrites_per_neuron ||
            stage_cfg.max_delay_ms != cfg_.max_delay_ms) {
            throw std::invalid_argument("growth cannot rewrite existing network dimensions");
        }

        const auto old_neurons = cfg_.neurons;
        const auto old_edges = static_cast<std::uint64_t>(edges_.size());
        cfg_ = stage_cfg;
        offsets_.resize(static_cast<std::size_t>(cfg_.neurons) + 1U);
        edges_.resize(static_cast<std::size_t>(cfg_.synapse_count()));

        // A growth stage has its own saved seed. Only appended neurons consume
        // it; no RNG call or edge of the lived core is replayed or rewritten.
        XorShift64 rng(stage_seed);
        std::uint64_t edge = old_edges;
        for (std::uint32_t src = old_neurons; src < cfg_.neurons; ++src) {
            offsets_[src] = edge;
            const bool src_inhibitory = (rng.next() % 100U) < 20U;
            for (std::uint32_t j = 0; j < cfg_.fanout; ++j, ++edge) {
                auto& syn = edges_[static_cast<std::size_t>(edge)];
                syn.target = sample_target(src, rng);
                const int magnitude = 192 + static_cast<int>(rng.next() % 641U);
                syn.weight_q = static_cast<std::int16_t>(src_inhibitory ? -magnitude : magnitude);
                syn.delay_ms = static_cast<std::uint8_t>(1U + (rng.next() % cfg_.max_delay_ms));
                const auto branch = static_cast<std::uint8_t>(rng.next() % cfg_.dendrites_per_neuron);
                syn.meta = static_cast<std::uint8_t>(branch & PackedSynapse::kCompartmentMask);
                if (src_inhibitory) syn.meta |= PackedSynapse::kInhibitory;
                if ((rng.next() % 100U) < 88U) syn.meta |= PackedSynapse::kPlastic;
            }
        }
        offsets_[cfg_.neurons] = edge;
    }

'''
if anchor not in s: raise SystemExit('network insertion anchor missing')
s=s.replace(anchor,insert+anchor,1); p.write_text(s)

# ---------------- brain.hpp ----------------
p=Path('include/shisei/brain.hpp'); s=p.read_text()
anchor='''struct EyeMotorTelemetry {\n'''
insert='''struct GrowthStage {\n    std::uint32_t from_neurons = 0;\n    std::uint32_t to_neurons = 0;\n    std::uint64_t seed = 0;\n};\n\n'''
if anchor not in s: raise SystemExit('growth struct anchor missing')
s=s.replace(anchor,insert+anchor,1)
anchor='''    void load_checkpoint(const std::filesystem::path& path);\n\n    [[nodiscard]] const BrainStats& stats() const noexcept { return stats_; }\n'''
insert='''    void load_checkpoint(const std::filesystem::path& path);\n\n    // Development is allowed to recruit genuinely new neurons. Existing IDs,\n    // memories and synapses are never renumbered.\n    void grow_to(std::uint32_t target_neurons);\n    [[nodiscard]] std::uint32_t motor_begin_id() const noexcept { return motor_begin(); }\n    [[nodiscard]] std::uint32_t growth_base_neurons() const noexcept { return growth_base_neurons_; }\n    [[nodiscard]] const std::vector<GrowthStage>& growth_stages() const noexcept { return growth_stages_; }\n\n    [[nodiscard]] const BrainStats& stats() const noexcept { return stats_; }\n'''
if anchor not in s: raise SystemExit('public growth anchor missing')
s=s.replace(anchor,insert,1)
anchor='''    BrainConfig cfg_;\n    Network network_;\n'''
insert='''    BrainConfig cfg_;\n    Network network_;\n\n    // Stable developmental anatomy. motor_begin_anchor_ prevents appended\n    // cortex from moving an already learned actuator population.\n    std::uint32_t motor_begin_anchor_ = std::numeric_limits<std::uint32_t>::max();\n    std::uint32_t growth_base_neurons_ = 0;\n    std::vector<GrowthStage> growth_stages_;\n'''
if anchor not in s: raise SystemExit('growth member anchor missing')
s=s.replace(anchor,insert,1)
# brain.hpp needs limits for the sentinel.
s=s.replace('#include <filesystem>\n','#include <filesystem>\n#include <limits>\n',1)
p.write_text(s)

# ---------------- brain_core.cpp ----------------
p=Path('src/brain_core.cpp'); s=p.read_text()
anchor='''    configure_vision_anatomy();\n    network_.initialize(cfg_);\n'''
insert='''    motor_begin_anchor_ = cfg_.neurons - std::min(cfg_.motor_neurons, cfg_.neurons);\n    growth_base_neurons_ = cfg_.neurons;\n    growth_stages_.clear();\n\n    configure_vision_anatomy();\n    network_.initialize(cfg_);\n'''
if anchor not in s: raise SystemExit('initialize growth anchor missing')
s=s.replace(anchor,insert,1)
anchor='''void Brain::mark_edge_dirty(std::uint64_t edge_index) {\n'''
grow_fn=r'''void Brain::grow_to(std::uint32_t target_neurons) {
    if (target_neurons <= cfg_.neurons) return;
    if (cfg_.fanout == 0 || cfg_.dendrites_per_neuron == 0) {
        throw std::runtime_error("cannot grow an uninitialized brain");
    }

    const auto old_neurons = cfg_.neurons;
    if (motor_begin_anchor_ == std::numeric_limits<std::uint32_t>::max()) {
        motor_begin_anchor_ = old_neurons - std::min(cfg_.motor_neurons, old_neurons);
    }
    if (growth_base_neurons_ == 0) growth_base_neurons_ = old_neurons;

    BrainConfig next = cfg_;
    next.neurons = target_neurons;
    const std::uint64_t seed = maintenance_rng_.next() ^
        (static_cast<std::uint64_t>(old_neurons) << 32U) ^ target_neurons ^ 0x47524F575448ULL;
    network_.grow_to(next, seed);
    cfg_ = next;

    soma_v_.resize(cfg_.neurons, -65.0F);
    adaptation_.resize(cfg_.neurons, 0.0F);
    calcium_.resize(cfg_.neurons, 0.0F);
    dendrite_v_.resize(static_cast<std::size_t>(cfg_.neurons) * cfg_.dendrites_per_neuron, 0.0F);
    last_spike_ms_.resize(cfg_.neurons, std::numeric_limits<std::uint32_t>::max());
    active_stamp_.resize(cfg_.neurons, 0U);
    recent_inputs_.resize(static_cast<std::size_t>(cfg_.neurons) * kRecentSlots);
    recent_head_.resize(cfg_.neurons, 0U);
    experience_stamp_.resize(cfg_.neurons, 0U);

    dirty_edge_bits_.resize((network_.edges().size() + 7U) / 8U, 0U);

    auto heat = tiers_.states();
    const auto ensembles = std::max<std::uint32_t>(1U, (cfg_.neurons + 255U) / 256U);
    const auto old_heat = static_cast<std::uint32_t>(heat.size());
    heat.resize(ensembles);
    for (std::uint32_t id = old_heat; id < ensembles; ++id) heat[id].id = id;
    tiers_.restore_states(std::move(heat));

    growth_stages_.push_back(GrowthStage{old_neurons, cfg_.neurons, seed});
    stats_.active_neurons = static_cast<std::uint32_t>(active_.size());
}

'''
if anchor not in s: raise SystemExit('grow function anchor missing')
s=s.replace(anchor,grow_fn+anchor,1); p.write_text(s)

# ---------------- brain_motor.cpp ----------------
p=Path('src/brain_motor.cpp'); s=p.read_text()
old='''std::uint32_t Brain::motor_begin() const noexcept {\n    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);\n    return cfg_.neurons - count;\n}\n'''
new='''std::uint32_t Brain::motor_begin() const noexcept {\n    if (motor_begin_anchor_ != std::numeric_limits<std::uint32_t>::max() &&\n        motor_begin_anchor_ < cfg_.neurons) return motor_begin_anchor_;\n    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);\n    return cfg_.neurons - count;\n}\n'''
if old not in s: raise SystemExit('motor begin anchor missing')
s=s.replace(old,new,1)
old='''    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);\n    const auto begin = motor_begin();\n    if (count == 0) return {begin, begin};\n'''
new='''    const auto begin = motor_begin();\n    const auto count = begin < cfg_.neurons ? std::min(cfg_.motor_neurons, cfg_.neurons - begin) : 0U;\n    if (count == 0) return {begin, begin};\n'''
if old not in s: raise SystemExit('motor channel count anchor missing')
s=s.replace(old,new,1)
s=s.replace('if (last <= first) last = std::min(cfg_.neurons, first + 1U);',
            'if (last <= first) last = std::min(begin + count, first + 1U);',1)
old='''    const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);\n    if (count == 0) return;\n    const auto begin = motor_begin();\n    if (neuron < begin || neuron >= cfg_.neurons) return;\n'''
new='''    const auto begin = motor_begin();\n    const auto count = begin < cfg_.neurons ? std::min(cfg_.motor_neurons, cfg_.neurons - begin) : 0U;\n    if (count == 0) return;\n    const auto end = begin + count;\n    if (neuron < begin || neuron >= end) return;\n'''
if old not in s: raise SystemExit('observe motor anchor missing')
s=s.replace(old,new,1); p.write_text(s)

# ---------------- checkpoint.cpp ----------------
p=Path('src/checkpoint.cpp'); s=p.read_text()
s=s.replace("constexpr std::array<char, 8> kMagicV11{'S','H','I','S','E','I','1','1'};",
'''constexpr std::array<char, 8> kMagicV11{'S','H','I','S','E','I','1','1'};\nconstexpr std::array<char, 8> kMagicV12{'S','H','I','S','E','I','1','2'};''',1)
s=s.replace('constexpr std::uint32_t kVersionV11 = 11;',
'''constexpr std::uint32_t kVersionV11 = 11;\nconstexpr std::uint32_t kVersionV12 = 12;''',1)
s=s.replace('o.write(kMagicV11.data(), static_cast<std::streamsize>(kMagicV11.size()));\n    wp(o, kVersionV11);\n    wc(o, cfg_);',
'''o.write(kMagicV12.data(), static_cast<std::streamsize>(kMagicV12.size()));\n    wp(o, kVersionV12);\n    wc(o, cfg_);\n    const auto saved_motor_begin = motor_begin();\n    wp(o, saved_motor_begin);\n    wp(o, growth_base_neurons_ ? growth_base_neurons_ : cfg_.neurons);\n    wp(o, static_cast<std::uint32_t>(growth_stages_.size()));\n    for (const auto& stage : growth_stages_) {\n        wp(o, stage.from_neurons); wp(o, stage.to_neurons); wp(o, stage.seed);\n    }''',1)
s=s.replace('const bool is_v11 = magic == kMagicV11 && version == kVersionV11;\n    const bool has_temporal_state = is_v9 || is_v10 || is_v11;\n    if (!is_v8 && !is_v9 && !is_v10 && !is_v11) {',
'''const bool is_v11 = magic == kMagicV11 && version == kVersionV11;\n    const bool is_v12 = magic == kMagicV12 && version == kVersionV12;\n    const bool has_temporal_state = is_v9 || is_v10 || is_v11 || is_v12;\n    if (!is_v8 && !is_v9 && !is_v10 && !is_v11 && !is_v12) {''',1)
anchor='''    const auto c = rc(i);\n    const auto t = rp<std::uint64_t>(i);\n'''
insert=r'''    const auto c = rc(i);
    std::uint32_t saved_motor_begin = c.neurons - std::min(c.motor_neurons, c.neurons);
    std::uint32_t growth_base = c.neurons;
    std::vector<GrowthStage> growth_stages;
    if (is_v12) {
        saved_motor_begin = rp<std::uint32_t>(i);
        growth_base = rp<std::uint32_t>(i);
        const auto gn = rp<std::uint32_t>(i);
        if (gn > 1024U || growth_base == 0U || growth_base > c.neurons ||
            saved_motor_begin >= c.neurons || saved_motor_begin + c.motor_neurons > c.neurons) {
            throw std::runtime_error("checkpoint growth anatomy invalid");
        }
        growth_stages.reserve(gn);
        auto expected_from = growth_base;
        for (std::uint32_t g = 0; g < gn; ++g) {
            GrowthStage stage;
            stage.from_neurons = rp<std::uint32_t>(i);
            stage.to_neurons = rp<std::uint32_t>(i);
            stage.seed = rp<std::uint64_t>(i);
            if (stage.from_neurons != expected_from || stage.to_neurons <= stage.from_neurons ||
                stage.to_neurons > c.neurons) throw std::runtime_error("bad growth lineage");
            expected_from = stage.to_neurons;
            growth_stages.push_back(stage);
        }
        if ((!growth_stages.empty() && growth_stages.back().to_neurons != c.neurons) ||
            (growth_stages.empty() && growth_base != c.neurons)) {
            throw std::runtime_error("incomplete growth lineage");
        }
    }
    const auto t = rp<std::uint64_t>(i);
'''
if anchor not in s: raise SystemExit('checkpoint growth read anchor missing')
s=s.replace(anchor,insert,1)
s=s.replace('if (is_v10 || is_v11) {','if (is_v10 || is_v11 || is_v12) {',1)
s=s.replace('if (is_v11) {','if (is_v11 || is_v12) {',1)
old='''    cfg_ = c;\n    network_.initialize(cfg_);\n    dirty_edge_bits_.assign((network_.edges().size() + 7U) / 8U, 0);\n'''
new=r'''    cfg_ = c;
    if (is_v12 && !growth_stages.empty()) {
        BrainConfig base_cfg = c;
        base_cfg.neurons = growth_base;
        network_.initialize(base_cfg);
        for (const auto& stage : growth_stages) {
            BrainConfig stage_cfg = c;
            stage_cfg.neurons = stage.to_neurons;
            network_.grow_to(stage_cfg, stage.seed);
        }
    } else {
        network_.initialize(cfg_);
    }
    dirty_edge_bits_.assign((network_.edges().size() + 7U) / 8U, 0);
'''
if old not in s: raise SystemExit('network reconstruct anchor missing')
s=s.replace(old,new,1)
# Assign stable anatomy before any future motor observation.
anchor='''    clock_.restore(t);\n'''
insert='''    motor_begin_anchor_ = saved_motor_begin;\n    growth_base_neurons_ = growth_base;\n    growth_stages_ = growth_stages;\n\n    clock_.restore(t);\n'''
if anchor not in s: raise SystemExit('growth assignment anchor missing')
s=s.replace(anchor,insert,1)
p.write_text(s)

# ---------------- vision_state checkpoint magic ----------------
p=Path('tests/vision_state.cpp'); s=p.read_text()
s=s.replace("const std::array<char,8> expected{'S','H','I','S','E','I','1','1'};assert(magic==expected);",
            "const std::array<char,8> expected{'S','H','I','S','E','I','1','2'};assert(magic==expected);",1)
p.write_text(s)

# ---------------- developmental growth regression ----------------
Path('tests/developmental_growth.cpp').write_text(r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <vector>

int main(){
    auto cfg=shisei::BrainConfig::smoke(); cfg.motor_exploration_permille=0;
    shisei::Brain b(cfg); b.initialize();
    const auto old_n=b.config().neurons, old_motor=b.motor_begin_id();
    const auto old_edges=b.network().edges();
    const auto old_memory=b.memory().size();
    b.grow_to(old_n+2048U);
    assert(b.config().neurons==old_n+2048U);
    assert(b.motor_begin_id()==old_motor);
    assert(b.growth_base_neurons()==old_n);
    assert(b.growth_stages().size()==1U);
    assert(b.network().edges().size()==static_cast<std::size_t>(b.config().synapse_count()));
    assert(b.network().edges().size()>old_edges.size());
    for(std::size_t i=0;i<old_edges.size();++i){
        const auto&a=old_edges[i];const auto&c=b.network().edges()[i];
        assert(a.target==c.target&&a.weight_q==c.weight_q&&a.delay_ms==c.delay_ms&&a.meta==c.meta);
    }
    // New cells are real excitable neurons, while learned motor IDs stay fixed.
    b.stimulate(old_n+257U,22.0F); b.think(8);
    assert(b.motor_begin_id()==old_motor);

    const auto path=std::filesystem::temp_directory_path()/"shisei_growth_v12.chk";
    std::filesystem::remove(path); b.save_checkpoint(path);
    shisei::Brain r(shisei::BrainConfig::smoke()); r.load_checkpoint(path);
    assert(r.config().neurons==b.config().neurons);
    assert(r.motor_begin_id()==old_motor);
    assert(r.growth_base_neurons()==old_n);
    assert(r.growth_stages().size()==1U);
    assert(r.memory().size()==old_memory);
    assert(r.network().edges().size()==b.network().edges().size());
    for(std::size_t i=0;i<r.network().edges().size();++i){
        const auto&a=r.network().edges()[i];const auto&c=b.network().edges()[i];
        assert(a.target==c.target&&a.weight_q==c.weight_q&&a.delay_ms==c.delay_ms&&a.meta==c.meta);
    }
    std::filesystem::remove(path);
    std::cout<<"developmental_growth ok old="<<old_n<<" new="<<r.config().neurons<<" motor_anchor="<<old_motor<<"\n";
}
''')

# ---------------- canonical growth probe ----------------
Path('src/growth_probe.cpp').write_text(r'''#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc,char**argv){
    if(argc!=4){std::cerr<<"usage: shisei_growth_probe INPUT OUTPUT TARGET_NEURONS\n";return 2;}
    const auto target=static_cast<std::uint32_t>(std::stoul(argv[3]));
    std::uint64_t before_ms=0,before_spikes=0;std::size_t before_mem=0;std::uint32_t old_n=0,motor=0;
    {
        shisei::Brain b(shisei::BrainConfig{});b.load_checkpoint(argv[1]);
        old_n=b.config().neurons;motor=b.motor_begin_id();before_ms=b.stats().subjective_ms;before_spikes=b.stats().total_spikes;before_mem=b.memory().size();
        if(target<=old_n)throw std::runtime_error("target must grow brain");
        b.grow_to(target);
        if(b.motor_begin_id()!=motor||b.stats().subjective_ms!=before_ms||b.memory().size()!=before_mem)throw std::runtime_error("continuity changed during growth");
        b.save_checkpoint(argv[2]);
        std::cout<<"grown old_neurons="<<old_n<<" new_neurons="<<b.config().neurons<<" synapses="<<b.config().synapse_count()<<" motor_anchor="<<motor<<" memories="<<before_mem<<" subjective_ms="<<before_ms<<"\n";
    }
    {
        shisei::Brain r(shisei::BrainConfig{});r.load_checkpoint(argv[2]);
        if(r.config().neurons!=target||r.motor_begin_id()!=motor||r.stats().subjective_ms!=before_ms||r.stats().total_spikes!=before_spikes||r.memory().size()!=before_mem)throw std::runtime_error("grown checkpoint continuity failed");
        std::cout<<"reloaded neurons="<<r.config().neurons<<" stages="<<r.growth_stages().size()<<" memories="<<r.memory().size()<<" subjective_ms="<<r.stats().subjective_ms<<"\n";
    }
}
''')

# ---------------- CMake ----------------
p=Path('CMakeLists.txt'); s=p.read_text()
s=s.replace('add_executable(shisei_vision_v4_probe src/vision_v4_probe.cpp)\ntarget_link_libraries(shisei_vision_v4_probe PRIVATE shisei_core)\n',
'''add_executable(shisei_vision_v4_probe src/vision_v4_probe.cpp)\ntarget_link_libraries(shisei_vision_v4_probe PRIVATE shisei_core)\nadd_executable(shisei_growth_probe src/growth_probe.cpp)\ntarget_link_libraries(shisei_growth_probe PRIVATE shisei_core)\n''',1)
s=s.replace('vision vision_state vision_v4 early_visual_cortex)',
            'vision vision_state vision_v4 early_visual_cortex developmental_growth)',1)
p.write_text(s)

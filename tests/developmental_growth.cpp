#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <vector>

// This test intentionally runs on already-materialized source too: growth must
// be deterministic without relying on the staging patch script. It also guards
// the exact mechanism used by canonical developmental migrations.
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

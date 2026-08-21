#include "shisei/brain.hpp"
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

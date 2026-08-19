#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <iostream>
#include <string>
int main(int argc,char**argv){auto cfg=shisei::BrainConfig::smoke();if(argc>1&&std::string(argv[1])=="--100m")cfg=shisei::BrainConfig{};shisei::Brain brain(cfg);brain.initialize();std::cout<<"Shisei neural substrate: "<<cfg.neurons<<" cells, "<<cfg.synapse_count()<<" synapses\n";brain.present_text("Привет, Shisei. Hello, Shisei.",2);brain.sleep(500);std::cout<<"subjective_ms="<<brain.stats().subjective_ms<<" spikes="<<brain.stats().total_spikes<<" memories="<<brain.memory().size()<<" replays="<<brain.stats().memory_replays<<"\n";}

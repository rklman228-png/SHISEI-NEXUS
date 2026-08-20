#include "shisei/brain.hpp"
#include "shisei/config.hpp"
#include <iostream>
int main(int argc,char** argv){if(argc!=2)return 2;shisei::Brain b(shisei::BrainConfig::smoke());b.load_checkpoint(argv[1]);std::cout<<"subjective_ms="<<b.clock().now_ms()<<" neurons="<<b.config().neurons<<" synapses="<<b.config().synapse_count()<<" ganglion_side="<<b.vision().ganglion_side()<<" receptor_side="<<b.vision().receptor_side()<<" optic_afferents="<<b.vision().sensory_count()<<" memories="<<b.memory().size()<<'\n';}

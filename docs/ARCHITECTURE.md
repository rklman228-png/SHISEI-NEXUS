# Shisei architecture v0.1

Shisei is not designed as a transformer, frozen inference model, or text generator with a personality layer. The long-term experiment is a continuously developing neural system whose behavior is produced by persistent internal state and local learning.

## Physical budget

Primary target hardware:

- Ryzen 5 5600
- 16 GB system RAM
- Radeon RX 7600 8 GB VRAM
- SSD as cold storage/checkpoint storage

The current 100M-synapse target uses an 8-byte packed structural synapse: about **0.8 GB for the edge array**. Dynamic traces are intentionally sparse and attached only to recent/hot activity. This is necessary if the architecture is ever to grow past 100M without multiplying RAM requirements by every biological state variable.

## Cell model

v0.1 is deliberately not Hodgkin-Huxley. It is a reduced active-dendrite model used to validate the engine:

- 32 dendritic compartments per target cell in the 100M profile;
- local dendritic decay and nonlinear branch events;
- somatic membrane state;
- adaptive threshold through calcium/adaptation state;
- axonal spike events with delays;
- excitatory/inhibitory source populations;
- local timing-dependent plasticity using only recent active inputs.

The engine layout allows the cell model to become more biophysical without changing the graph format.

## Event-driven execution

The entire graph is never swept for every millisecond. Incoming events activate cells. Spiking cells traverse only their outgoing synapses. Inactive ensembles accumulate no per-tick synaptic compute.

## Hot / warm / cold

The complete graph is owned by CPU/host storage. Activity heat is tracked in 256-neuron ensembles.

- **Hot:** promoted to VRAM and processed by the GPU backend.
- **Warm:** resident in RAM and ready for promotion.
- **Cold:** structurally persistent but not part of the current working set; later versions may page cold ensembles from SSD.

`gpu/hip_hot_tier.hip` is the first RX 7600 path. AMD currently supports RX 7600 (gfx1102) in the Windows HIP SDK. The GPU backend is intentionally a tier, not the owner of the whole brain.

## Time

Neural equations use **subjective milliseconds** only. Training acceleration changes how quickly the orchestrator advances subjective time relative to wall-clock time; it must never compress social causality inside Shisei's own timeline.

## Language boundary

There is no vocabulary tokenizer. UTF-8 arrives as a temporal sensory stream transformed into sparse sensory spike patterns. Russian and English therefore share the same sensory mechanism and must be learned from temporal/contextual experience.

The text boundary is an organ, not a hidden language model.

## Memory

No vector database or external semantic-memory store is allowed to impersonate Shisei's memory. Long-term knowledge must ultimately be represented by the changing neural system. Technical checkpoints are external engineering backups and are not memories accessible to Shisei.

## Next engine milestones

1. Validate 100M allocation and sparse event throughput on the target PC.
2. Finish HIP compute kernels and asynchronous ensemble promotion/demotion.
3. Add hippocampal-like replay/consolidation circuits rather than symbolic log recall.
4. Add structural plasticity: synaptogenesis and pruning under a fixed memory budget.
5. Add a motor text surface and imitation curriculum without embedding an LLM decoder.
6. Add accelerated subjective-life orchestration and sleep/consolidation cycles.

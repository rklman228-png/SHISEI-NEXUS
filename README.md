# Shisei

**Шисэй** is an experimental, continuously developing digital nervous system. The goal is not to build a smaller ChatGPT. The goal is to test how far a persistent, event-driven, biologically inspired network can develop language, memory, preferences, self-modeling and social behavior from experience.

This repository starts from a clean tree. Previous projects are intentionally not part of Shisei.

## First target

- 100,000 cells
- 32 reduced active-dendrite compartments per cell
- 100,000,000 packed synapses
- sparse/event-driven execution
- 16 GB RAM budget
- RX 7600 8 GB as a hot-ensemble accelerator
- SSD reserved for cold structures and technical checkpoints

The packed structural synapse is exactly 8 bytes, so the 100M edge array is ~0.8 GB before allocator/auxiliary state. The expensive dynamic plasticity state is kept only around recent/hot activity instead of blindly attaching dozens of bytes to all 100M edges.

## Build CPU smoke profile

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/shisei
```

The default executable uses a small smoke network so a developer cannot accidentally allocate the full target graph.

To allocate the 100M profile intentionally:

```bash
./build/shisei --target
```

## AMD GPU path

The first GPU backend is in `gpu/hip_hot_tier.hip`. It is deliberately separate from the portable CPU build because AMD's Windows HIP SDK uses its own compiler/tooling. It owns only promoted hot synapses; CPU memory remains the source of truth for the whole graph.

The next GPU milestone is to move event accumulation and active-cell integration kernels into that backend and overlap CPU↔GPU transfers with neural computation.

## Important non-goals

- no Transformer hidden behind the text interface;
- no pretrained LLM used as Shisei's language output;
- no frozen train/inference split;
- no symbolic `emotion = happy` state machine pretending to be consciousness;
- no external memory database pretending to be autobiographical memory.

See `docs/ARCHITECTURE.md` and `docs/DEVELOPMENT_PROTOCOL.md`.

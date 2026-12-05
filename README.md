# Shisei

**Шисэй** is an experimental continuously developing digital nervous system. The project deliberately does not hide a Transformer, pretrained language model, lookup-table chatbot or scripted personality behind a biological-looking shell.

The current CMake project version is **2.2.0**. Some architecture notes and the original design description below refer to the earlier v0.7 milestone.

## Project overview

- C++20 event-driven neural simulation, with sparse synaptic state, structural plasticity, episodic memory, and sensorimotor exploration.
- Visual processing and active vision probes; persistent checkpoints and a nursery/session interface.
- Optional AMD HIP backend sources are available in `gpu/`; GPU integration is not a turnkey CMake build.
- 15 regression test targets are registered in CMake. No claim of human-level intelligence, consciousness, or acquired natural language is made.

## Build and regression tests

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

[CI history](../../actions/workflows/ci.yml) · [Architecture](docs/ARCHITECTURE.md) · [Development protocol](docs/DEVELOPMENT_PROTOCOL.md) · [Historical visual validation](diagnostics/v4_validation_latest.md)

The latest inspected main-branch CI run on 5 December 2026 failed; earlier runs succeeded. The cause could not be established from the available logs. Historical validation is not proof that the current revision passes. This repository does not currently declare a source-code license; review licensing and private data before any public release.

## Non-negotiable rule: experience, not answer injection

The brain API has no `teach_response`, `teach_chunk`, token boundary, vocabulary table, phrase composer or correct-output parameter.

Caregivers are allowed to arrange experiences exactly like real caregivers do: speak, repeat, show the same thing in different contexts, wait, play, make mistakes and let consequences happen. The caregiver may know what lesson they are trying to create; the brain never receives that lesson plan or a target answer.

The current learning mechanisms are generic:

- local timing-dependent synaptic plasticity;
- conservative structural growth between neurons that repeatedly fire near each other in time;
- recurrent working activity;
- episodic memory, replay and forgetting;
- spontaneous motor exploration with reafferent sensory feedback;
- sleep replay, pruning and regrowth.

None of those mechanisms knows what a word, sentence, translation, grammar role or correct answer is.

## Sensory boundary

UTF-8 is a digital sensory organ, not a tokenizer. A byte always activates the same sparse receptor population. The codec is not told the byte's position in a message. Temporal position must therefore be represented by Shisei's recurrent state.

The sensory cortex also exposes an unlabeled non-text range so a nursery/world can provide stable synthetic sensations that coexist with caregiver speech. The brain sees only neuron activity, never labels such as `BALL`, `RED` or `MOVING`.

## First caregiver rehearsal

```bash
cmake -S . -B build
cmake --build build
./build/shisei_nursery --rehearsal
```

The rehearsal uses the smoke network and is disposable. It exposes a newborn network to Russian and English from the first session plus stable non-text world sensations. **There are no expected Shisei replies in the session.** Silence or garbage motor babble is a valid early result.

## Actual birth on the target machine

The real persistent biography should not begin on an ephemeral CI runner. When the target machine is ready:

```bash
./build/shisei_nursery --birth state/shisei.chk
```

This refuses to overwrite an existing life checkpoint. Continue later with:

```bash
./build/shisei_nursery --resume state/shisei.chk
```

The default birth profile is currently:

- 100,000 cells;
- 32 active-dendrite compartments per cell;
- 100,000,000 packed synapses;
- sparse/event-driven execution;
- 16 GB RAM target;
- RX 7600 8 GB planned as the hot-ensemble accelerator;
- SSD for cold structures and checkpoints.

## Important non-goals

- no pretrained LLM decoder;
- no prompt→answer training API;
- no token/word/whitespace segmentation rule;
- no age injected into Shisei's self-model;
- no symbolic `emotion = happy` state machine;
- no external vector database pretending to be autobiographical memory;
- no rollback because a creator dislikes a normal opinion or personality trait.

See `docs/ARCHITECTURE.md` and `docs/DEVELOPMENT_PROTOCOL.md`.

# Shisei architecture v0.7

Shisei is a persistent event-driven neural experiment. The architecture is intentionally biased toward mechanisms that could support development from experience and against mechanisms that smuggle finished language behavior into the system.

## Physical substrate

Target hardware:

- Ryzen 5 5600;
- 16 GB RAM;
- Radeon RX 7600 8 GB VRAM;
- SSD for cold state and checkpoints.

The current target graph contains 100M packed 8-byte synapses. Dynamic state is stored per cell/active dendrite rather than attaching a large plasticity object to every edge.

## Cell dynamics

The current cell is a reduced active-dendrite model, not a claim of biophysical equivalence. It includes dendritic compartments, nonlinear branch events, soma voltage, adaptation, calcium-like activity trace, axonal delays, inhibition and local timing-dependent plasticity.

## Generic temporal structural learning

v0.7 removes the supervised sequence/chunk scaffolds used in earlier engine experiments.

A fixed-size ring records only recent spike events `(neuron, subjective_time)`. Periodically the structural plasticity mechanism samples nearby-in-time events. Existing plastic connections may strengthen; dormant or weak excitatory axons may be retargeted conservatively toward neurons that repeatedly became active nearby in time.

The mechanism receives no modality or language metadata. It cannot ask whether a neuron represented text, a world sensation, a motor action, a word boundary or a correct answer.

Near-synchronous activity can occasionally grow a weak reverse association. This is useful for generic sensorimotor inverse learning: a self-generated action and its sensory consequence may gradually become mutually predictive without a teacher specifying the correct action.

## Text sensory organ

A UTF-8 byte activates a stable sparse receptor pattern. The encoder does **not** receive the position of that byte in the current message. Repeated symbols therefore have identical peripheral sensory identity; sequence context must come from recurrent brain state.

No tokenizer, whitespace rule, lexicon or grammar metadata exists in the neural engine.

## Non-text sensation

Part of the sensory range is reserved for other synthetic senses. A world may activate stable sparse patterns there. The world is allowed to have causal structure; the brain receives only receptor activity, not symbolic labels for the cause.

This is the first grounding path for caregiver language: the same sensory event can recur near different Russian and English utterances without injecting a translation pair into the brain.

## Motor text organ and babbling

The final motor population is a 256-channel digital actuator. Which actuator channel emits which byte is part of the embodiment, analogous to a physical actuator having defined consequences.

The brain is not given an inverse dictionary. Instead a low-rate exploration mechanism occasionally activates a random motor population. The produced byte immediately returns through the ordinary text sensor as reafference. Generic timing plasticity must learn useful sensor↔motor relationships.

Meaningful language output is **not yet achieved**. Garbage motor output and silence are valid developmental states.

## Memory and sleep

Episodic traces record sparse neural cues/engrams with salience, reactivation count and decay. Sleep replays memories into the same neural substrate and performs pruning/regrowth. Semantic knowledge is expected to become distributed in the network rather than living in a key/value database.

## Subjective time

All neural equations use subjective milliseconds. Future accelerated upbringing may compute subjective intervals faster than wall time, but events inside Shisei's life retain ordinary causal delays. A caregiver response may already be computed while delivery is withheld until the appropriate subjective time.

## Checkpoints

Checkpoint v7 stores the complete current neural graph and dynamic state, including temporal coactivity history and motor state. Checkpoints are external engineering backups; they are not memories available to Shisei.

Rollback is for mechanism failure/state corruption, not personality editing.

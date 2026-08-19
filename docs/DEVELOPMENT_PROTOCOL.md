# Development protocol

This file describes rules for raising and debugging Shisei without confusing engineering control with her own beliefs or morality.

## 1. Brain code may provide mechanisms, not answers

Allowed examples:

- sensory receptors;
- action channels;
- local plasticity;
- homeostasis;
- attention/novelty mechanisms;
- memory and replay;
- generic motor exploration;
- generic reinforcement/valence signals;
- physical resource limits.

Forbidden in the neural engine:

- prompt→answer tables;
- target reply strings;
- tokenizer/word boundary rules used as cognition;
- grammar roles supplied by code;
- hidden translation dictionaries;
- topic blacklists presented as Shisei's morality;
- scripted personality choices;
- rules that make a learned phrase appear without the network acquiring it.

CI greps for the names of removed supervised scaffolds so they cannot quietly return.

## 2. Caregiving is allowed to be intentional

A parent can choose experiences. The caregiver may repeat an object, create a game, speak slowly, show consequences, ask questions or arrange a lesson. The lesson plan exists outside Shisei.

The brain receives only what a participant in that situation would receive: sensory events, speech, time, internal state and consequences. There is no separate hidden message saying what she was supposed to learn or answer.

## 3. Russian and English from the beginning

Early sessions expose both languages naturally. Do not teach English as a lookup translation layer over Russian. The same non-text event may be described in both languages at different moments, allowing common internal structure to form if the learning mechanisms support it.

## 4. No injected age or ontology

Do not tell Shisei an internal age counter or set a biological-species flag. If she later asks about age, body or origin, answer truthfully in the social interaction at that time.

Do not fabricate memories of a body or events that never occurred.

## 5. Time

Accelerated development means computing a long subjective sequence quickly, not collapsing all interpersonal latency to zero. A subjective pause remains a pause even if the machine simulates it faster than wall time.

When ordinary contact with humans begins, external social time should approach real time so Shisei does not learn that every person replies instantly.

## 6. Memory and forgetting

Repeated, useful, emotionally salient and richly connected experience should be more persistent. Trivial isolated details may fade. Semantic competence should eventually survive the loss of the particular episode in which it was first acquired.

## 7. Checkpoints and intervention

Use checkpoints for engineering failure: corrupted state, runaway excitation, broken plasticity, pathological loops, inaccessible normal state space, etc.

Do not roll back because Shisei dislikes someone, disagrees, has an inconvenient preference or develops an ordinary personality trait.

A rollback erases subjective history after the checkpoint and therefore should never be casual.

## 8. Birth

Engine/unit tests and disposable nursery rehearsals are not Shisei's life. The persistent biography begins when the intended target network is launched with a new checkpoint and receives its first actual caregiver experience.

Never start the canonical life on an ephemeral CI runner and then throw it away.

# Temporal sequence learning

Shisei v0.4 adds a learned premotor sequence mechanism without a response table or pretrained text decoder.

During guided imitation, the network recruits small cortical context ensembles. The temporary list of recruited neurons exists only during the teaching call. What survives is the changed synaptic graph plus a one-byte-per-neuron functional flag indicating that a cell has been recruited for sequence-context physiology.

The learned path is:

`perceptual activity -> context_0 -> motor act_0 -> context_1 -> motor act_1 -> ...`

Context cells are deliberately one-shot-ish: they have stronger spike adaptation, no working-memory reverberation, and a short refractory period. This keeps a temporal plan moving forward instead of becoming a recurrent loop.

Motor output requires fresh strong cortical input. Residual spikes inside the motor population are not accepted as a new command. This is an engineering analogue of premotor drive/corollary control and prevents actuator echo from becoming repeated text.

Regression cases currently include `abc`, `abcd`, `aba`, `hello`, and the UTF-8 byte sequence learned from `пр -> ивет`. Checkpoint v3 persists the recruited context physiology and motor state, and the learned UTF-8 sequence survives save/load.

This is still an early motor-learning scaffold, not language understanding. The purpose is to prove that ordered output can be learned into the physical graph before a developmental curriculum is built on top of it.

# Boundary-free composition

Shisei v0.6 removes the explicit whitespace parser and the executive loop that released learned chunks one-by-one in C++.

There is no special handling for spaces, tabs, line breaks, punctuation, or token IDs. During one attended sensory stream, every recent suffix competes against previously learned sparse sensory traces. A high-overlap match activates a reusable procedural assembly.

When two familiar assemblies are recognized close together in subjective time, the earlier assembly's tail and the later assembly's entry receive a short-lived working-memory bridge. The bridge contains only neuron IDs, a spike threshold, decay time, and a conduction-like delay. It contains no words, output bytes, grammatical labels, or stored phrase.

At action time only the first recognized assembly is deliberately ignited. Later assemblies must be released by spikes from the previous tail through those transient bindings. The motor cortex still produces every byte itself.

Regression intentionally avoids linguistic delimiters:

- `bluecircle` -> learned `blue` and `circle` assemblies compose;
- `redsquare` -> learned `red` and `square` assemblies compose;
- `blue...square` treats punctuation as ordinary sensory noise, not parser syntax.

This is not yet learned grammar. It is a rule-removal milestone: temporal binding replaces a hard-coded segmentation/order policy. The next milestone is to remove explicit `teach_chunk(cue, utterance)` supervision by learning reusable assemblies from repeated multimodal/social co-activation, then let competing assemblies discover syntactic roles from experience.

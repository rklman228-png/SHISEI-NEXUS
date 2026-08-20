# Compact disappearance-return probe — 2026-08-20

Frozen canonical life: `9a43c2f` (`SHISEI11`), checkpoint SHA-256 `f168e8dcf56003a738e9dda1a5c3998e1cf401c95ab3801afaa4668fc8cbc0cc`.

The latest episode is episode 81 and contains five visual cue phases in one autobiographical episode:

- offset 0 ms — 79 cue cells
- offset 185 ms — 52 cue cells
- offset 370 ms — 30 cue cells
- offset 565 ms — 22 cue cells (brief disappearance phase)
- offset 860 ms — 30 cue cells (return phase)

Exact stored-phase completion from the disappearance phase:

```text
compact_recall=hit episode=81 similarity=1.7646 matched_offset=565 query_offset=565 expected_return_offset=860
compact_future=present offset=860 overlap_expected_return=1.0000 overlap_occluded=0.8462 overlap_pre_occlusion=1.0000
```

Detached-retina reconstruction also retrieved episode 81 from the disappearance cue and selected the return frame as the immediate next visual candidate:

```text
probe=return query_afferents=22
recall=hit episode=81 similarity=1.7646 matched_offset=565 born=1262980 ended=1264015 phases=5
future_visual_phase=present offset=860
candidate=frame05 immediate_overlap=0.9375 best_future_overlap=0.9375 best_future_offset=860
candidate=blank immediate_overlap=0.8462 best_future_overlap=0.8462 best_future_offset=860
candidate=novel immediate_overlap=0.0721 best_future_overlap=0.0721 best_future_offset=860
immediate_prediction=frame05 score=0.9375
```

Novel control was not fully silent on this later checkpoint: it produced a weak recall hit (`similarity=0.2085`, matched offset 0) versus `1.7646` for the disappearance cue. Therefore this result supports specific temporal completion of the lived disappearance→return episode, but it should not be described as a general, human-level concept of object permanence yet.

The workflow verified that the frozen canonical checkpoint SHA-256 was unchanged before and after all probes; no probe result was written back into canonical life.

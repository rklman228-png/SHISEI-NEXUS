# Early Visual Cortex v1 final validation

source_parent=5ebb48e2f5ddd148367a2f004d53ab355aa7dcd4

test_rc=0
```
Internal ctest changing into directory: /home/runner/work/qwenfor/qwenfor/build-final
Test project /home/runner/work/qwenfor/qwenfor/build-final
      Start  1: shisei_smoke
 1/12 Test  #1: shisei_smoke .....................   Passed    0.02 sec
      Start  2: shisei_development
 2/12 Test  #2: shisei_development ...............   Passed    0.70 sec
      Start  3: shisei_sensorimotor
 3/12 Test  #3: shisei_sensorimotor ..............   Passed    0.01 sec
      Start  4: shisei_sensorimotor_scale
 4/12 Test  #4: shisei_sensorimotor_scale ........   Passed    0.04 sec
      Start  5: shisei_motor_repertoire
 5/12 Test  #5: shisei_motor_repertoire ..........   Passed    1.48 sec
      Start  6: shisei_episodic_binding
 6/12 Test  #6: shisei_episodic_binding ..........   Passed    0.00 sec
      Start  7: shisei_temporal_episode
 7/12 Test  #7: shisei_temporal_episode ..........   Passed    0.00 sec
      Start  8: shisei_interference_recall
 8/12 Test  #8: shisei_interference_recall .......   Passed    0.00 sec
      Start  9: shisei_vision
 9/12 Test  #9: shisei_vision ....................   Passed    0.26 sec
      Start 10: shisei_vision_state
10/12 Test #10: shisei_vision_state ..............   Passed    0.03 sec
      Start 11: shisei_vision_v4
11/12 Test #11: shisei_vision_v4 .................   Passed    0.25 sec
      Start 12: shisei_early_visual_cortex
12/12 Test #12: shisei_early_visual_cortex .......   Passed    0.87 sec

100% tests passed, 0 tests failed out of 12

Total Test time (real) =   3.91 sec
```

## Cortex probe
orientation_raw h=[264,141,153,142] v=[136,129,248,125] simple=700/638 complex=719/610
early_visual_cortex ok horizontal=264/153 vertical=136/248 shift_jaccard=0.634312 cross=0.369025 detail_overlap=0.315789 disparity_off=104->167

## Full 100M performance
World: visual frame 192x192 retinal_spikes=19905 active_afferents=13615 gaze=0.500,0.500
subjective_ms=160 spikes=1967 syn_events=49336 memories=1 associations=180 dirty_synapses=3873 babbles=0 replays=0
	Maximum resident set size (kbytes): 830136
	Elapsed (wall clock) time (h:mm:ss or m:ss): 0:01.98

## Canonical life
subjective_ms=1268515 neurons=100000 synapses=100000000 ganglion_side=48 receptor_side=192 optic_afferents=36864 memories=82
canonical_unchanged=true
final_rc=0

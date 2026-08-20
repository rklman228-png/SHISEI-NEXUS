# Early Visual Cortex v1 validation

source_parent=197457136f8689575cf126cda3437444501e7dde

build_test_rc=0
```
Internal ctest changing into directory: /home/runner/work/qwenfor/qwenfor/build
Test project /home/runner/work/qwenfor/qwenfor/build
      Start  1: shisei_smoke
 1/12 Test  #1: shisei_smoke .....................   Passed    0.02 sec
      Start  2: shisei_development
 2/12 Test  #2: shisei_development ...............   Passed    0.61 sec
      Start  3: shisei_sensorimotor
 3/12 Test  #3: shisei_sensorimotor ..............   Passed    0.10 sec
      Start  4: shisei_sensorimotor_scale
 4/12 Test  #4: shisei_sensorimotor_scale ........   Passed    0.04 sec
      Start  5: shisei_motor_repertoire
 5/12 Test  #5: shisei_motor_repertoire ..........   Passed    0.58 sec
      Start  6: shisei_episodic_binding
 6/12 Test  #6: shisei_episodic_binding ..........   Passed    0.00 sec
      Start  7: shisei_temporal_episode
 7/12 Test  #7: shisei_temporal_episode ..........   Passed    0.00 sec
      Start  8: shisei_interference_recall
 8/12 Test  #8: shisei_interference_recall .......   Passed    0.00 sec
      Start  9: shisei_vision
 9/12 Test  #9: shisei_vision ....................   Passed    0.29 sec
      Start 10: shisei_vision_state
10/12 Test #10: shisei_vision_state ..............   Passed    0.04 sec
      Start 11: shisei_vision_v4
11/12 Test #11: shisei_vision_v4 .................   Passed    0.30 sec
      Start 12: shisei_early_visual_cortex
12/12 Test #12: shisei_early_visual_cortex .......   Passed    1.05 sec

100% tests passed, 0 tests failed out of 12

Total Test time (real) =   3.10 sec
```

## Cortex probe
early_visual_cortex ok horizontal=0/0 vertical=0/0 shift_jaccard=0 cross=0 detail_overlap=0 disparity_off=444->23

## Full 100M performance
World: visual frame 192x192 retinal_spikes=17880 active_afferents=12615 gaze=0.500,0.500
subjective_ms=160 spikes=3691 syn_events=236224 memories=1 associations=201 dirty_synapses=28004 babbles=0 replays=0
	Maximum resident set size (kbytes): 833660
	Elapsed (wall clock) time (h:mm:ss or m:ss): 0:02.37

## Canonical life read-only
subjective_ms=1268515 neurons=100000 synapses=100000000 ganglion_side=48 receptor_side=192 optic_afferents=36864 memories=82
canonical_unchanged=true

final_rc=0

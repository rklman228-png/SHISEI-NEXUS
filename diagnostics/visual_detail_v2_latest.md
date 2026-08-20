# Visual Detail Cortex v2 validation

source_parent=ce9c8b4d74f531ad2c384abe0c91a9a9d3ebd267

test_rc=8
```
Internal ctest changing into directory: /home/runner/work/qwenfor/qwenfor/build-vd2
Test project /home/runner/work/qwenfor/qwenfor/build-vd2
      Start  1: shisei_smoke
 1/13 Test  #1: shisei_smoke .....................   Passed    0.02 sec
      Start  2: shisei_development
 2/13 Test  #2: shisei_development ...............   Passed    0.53 sec
      Start  3: shisei_sensorimotor
 3/13 Test  #3: shisei_sensorimotor ..............   Passed    0.01 sec
      Start  4: shisei_sensorimotor_scale
 4/13 Test  #4: shisei_sensorimotor_scale ........   Passed    0.05 sec
      Start  5: shisei_motor_repertoire
 5/13 Test  #5: shisei_motor_repertoire ..........   Passed    0.53 sec
      Start  6: shisei_episodic_binding
 6/13 Test  #6: shisei_episodic_binding ..........   Passed    0.00 sec
      Start  7: shisei_temporal_episode
 7/13 Test  #7: shisei_temporal_episode ..........   Passed    0.00 sec
      Start  8: shisei_interference_recall
 8/13 Test  #8: shisei_interference_recall .......   Passed    0.00 sec
      Start  9: shisei_vision
 9/13 Test  #9: shisei_vision ....................   Passed    0.29 sec
      Start 10: shisei_vision_state
10/13 Test #10: shisei_vision_state ..............   Passed    0.04 sec
      Start 11: shisei_vision_v4
11/13 Test #11: shisei_vision_v4 .................   Passed    0.31 sec
      Start 12: shisei_early_visual_cortex
12/13 Test #12: shisei_early_visual_cortex .......   Passed    1.29 sec
      Start 13: shisei_visual_detail_v2
13/13 Test #13: shisei_visual_detail_v2 ..........Subprocess aborted***Exception:  14.32 sec
face_prediction same_error=144.188 twin_error=142.765 same_mismatch=165 twin_mismatch=162
diff_prediction control_cells=370 control_clusters=6 control_energy=358.28 changed_cells=373 changed_clusters=5 changed_energy=393.622 spikes=496
shisei_visual_detail_v2: /home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:100: int main(): Assertion `twin_error > same_error*1.12F + 2.0F' failed.


92% tests passed, 1 tests failed out of 13

Total Test time (real) =  17.52 sec

The following tests FAILED:
	 13 - shisei_visual_detail_v2 (Subprocess aborted)
Errors while running CTest
[  2%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_core.cpp.o
[  4%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_motor.cpp.o
/home/runner/work/qwenfor/qwenfor/src/brain_core.cpp: In member function ‘bool shisei::Brain::finalize_visual_detail_frame()’:
/home/runner/work/qwenfor/qwenfor/src/brain_core.cpp:428:13: warning: this ‘if’ clause does not guard... [-Wmisleading-indentation]
  428 |             if(forward>900)forward=0;if(reverse>900)reverse=0;const float error=std::max(forward,reverse);
      |             ^~
/home/runner/work/qwenfor/qwenfor/src/brain_core.cpp:428:38: note: ...this statement, but the latter is misleadingly indented as if it were guarded by the ‘if’
  428 |             if(forward>900)forward=0;if(reverse>900)reverse=0;const float error=std::max(forward,reverse);
      |                                      ^~
[  6%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_experience.cpp.o
[  8%] Building CXX object CMakeFiles/shisei_core.dir/src/memory.cpp.o
[ 11%] Building CXX object CMakeFiles/shisei_core.dir/src/checkpoint.cpp.o
[ 13%] Building CXX object CMakeFiles/shisei_core.dir/src/vision.cpp.o
[ 15%] Linking CXX static library libshisei_core.a
[ 15%] Built target shisei_core
[ 17%] Building CXX object CMakeFiles/shisei.dir/src/main.cpp.o
[ 20%] Building CXX object CMakeFiles/shisei_nursery.dir/src/nursery.cpp.o
[ 22%] Linking CXX executable shisei
[ 22%] Built target shisei
[ 24%] Building CXX object CMakeFiles/shisei_motor_probe.dir/src/motor_probe.cpp.o
[ 26%] Linking CXX executable shisei_nursery
[ 26%] Built target shisei_nursery
[ 28%] Building CXX object CMakeFiles/shisei_vision_probe.dir/src/vision_probe.cpp.o
[ 31%] Linking CXX executable shisei_motor_probe
[ 31%] Built target shisei_motor_probe
[ 33%] Building CXX object CMakeFiles/shisei_percept_probe.dir/src/percept_probe.cpp.o
[ 35%] Linking CXX executable shisei_percept_probe
[ 35%] Built target shisei_percept_probe
[ 37%] Building CXX object CMakeFiles/shisei_vision_v4_probe.dir/src/vision_v4_probe.cpp.o
[ 40%] Linking CXX executable shisei_vision_probe
[ 40%] Built target shisei_vision_probe
[ 42%] Building CXX object CMakeFiles/shisei_smoke.dir/tests/smoke.cpp.o
[ 44%] Linking CXX executable shisei_vision_v4_probe
[ 44%] Built target shisei_vision_v4_probe
[ 46%] Building CXX object CMakeFiles/shisei_development.dir/tests/development.cpp.o
[ 48%] Linking CXX executable shisei_smoke
[ 48%] Built target shisei_smoke
[ 51%] Building CXX object CMakeFiles/shisei_sensorimotor.dir/tests/sensorimotor.cpp.o
[ 53%] Linking CXX executable shisei_development
[ 53%] Built target shisei_development
[ 55%] Building CXX object CMakeFiles/shisei_sensorimotor_scale.dir/tests/sensorimotor_scale.cpp.o
[ 57%] Linking CXX executable shisei_sensorimotor
[ 57%] Built target shisei_sensorimotor
[ 60%] Building CXX object CMakeFiles/shisei_motor_repertoire.dir/tests/motor_repertoire.cpp.o
[ 62%] Linking CXX executable shisei_sensorimotor_scale
[ 62%] Built target shisei_sensorimotor_scale
[ 64%] Building CXX object CMakeFiles/shisei_episodic_binding.dir/tests/episodic_binding.cpp.o
[ 66%] Linking CXX executable shisei_motor_repertoire
[ 66%] Built target shisei_motor_repertoire
[ 68%] Building CXX object CMakeFiles/shisei_temporal_episode.dir/tests/temporal_episode.cpp.o
[ 71%] Linking CXX executable shisei_episodic_binding
[ 71%] Built target shisei_episodic_binding
[ 73%] Building CXX object CMakeFiles/shisei_interference_recall.dir/tests/interference_recall.cpp.o
[ 75%] Linking CXX executable shisei_temporal_episode
[ 75%] Built target shisei_temporal_episode
[ 77%] Building CXX object CMakeFiles/shisei_vision.dir/tests/vision.cpp.o
[ 80%] Linking CXX executable shisei_interference_recall
[ 80%] Built target shisei_interference_recall
[ 82%] Building CXX object CMakeFiles/shisei_vision_state.dir/tests/vision_state.cpp.o
[ 84%] Linking CXX executable shisei_vision
[ 84%] Built target shisei_vision
[ 86%] Building CXX object CMakeFiles/shisei_vision_v4.dir/tests/vision_v4.cpp.o
[ 88%] Linking CXX executable shisei_vision_state
[ 88%] Built target shisei_vision_state
[ 91%] Building CXX object CMakeFiles/shisei_early_visual_cortex.dir/tests/early_visual_cortex.cpp.o
[ 93%] Linking CXX executable shisei_vision_v4
[ 93%] Built target shisei_vision_v4
[ 95%] Building CXX object CMakeFiles/shisei_visual_detail_v2.dir/tests/visual_detail_v2.cpp.o
[ 97%] Linking CXX executable shisei_early_visual_cortex
[ 97%] Built target shisei_early_visual_cortex
[100%] Linking CXX executable shisei_visual_detail_v2
[100%] Built target shisei_visual_detail_v2
-- The CXX compiler identification is GNU 13.3.0
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/bin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (1.1s)
-- Generating done (0.0s)
-- Build files have been written to: /home/runner/work/qwenfor/qwenfor/build-vd2
```

## Fine-detail benchmark
face_prediction same_error=144.188 twin_error=142.765 same_mismatch=165 twin_mismatch=162
diff_prediction control_cells=370 control_clusters=6 control_energy=358.28 changed_cells=373 changed_clusters=5 changed_energy=393.622 spikes=496
shisei_visual_detail_v2: /home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:100: int main(): Assertion `twin_error > same_error*1.12F + 2.0F' failed.

final_rc=8

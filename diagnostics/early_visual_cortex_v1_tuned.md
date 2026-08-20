# Early Visual Cortex v1 tuned validation

source_parent=5e784b4f0e823d17c1ced783f8e04068a159a0bc

build_test_rc=8
```
Internal ctest changing into directory: /home/runner/work/qwenfor/qwenfor/build-tuned
Test project /home/runner/work/qwenfor/qwenfor/build-tuned
      Start  1: shisei_smoke
 1/12 Test  #1: shisei_smoke .....................   Passed    0.02 sec
      Start  2: shisei_development
 2/12 Test  #2: shisei_development ...............   Passed    0.73 sec
      Start  3: shisei_sensorimotor
 3/12 Test  #3: shisei_sensorimotor ..............Subprocess aborted***Exception:   0.25 sec
shisei_sensorimotor: /home/runner/work/qwenfor/qwenfor/tests/sensorimotor.cpp:22: int main(): Assertion `!produced.empty()' failed.

      Start  4: shisei_sensorimotor_scale
 4/12 Test  #4: shisei_sensorimotor_scale ........   Passed    0.04 sec
      Start  5: shisei_motor_repertoire
 5/12 Test  #5: shisei_motor_repertoire ..........   Passed    1.81 sec
      Start  6: shisei_episodic_binding
 6/12 Test  #6: shisei_episodic_binding ..........   Passed    0.00 sec
      Start  7: shisei_temporal_episode
 7/12 Test  #7: shisei_temporal_episode ..........   Passed    0.00 sec
      Start  8: shisei_interference_recall
 8/12 Test  #8: shisei_interference_recall .......   Passed    0.00 sec
      Start  9: shisei_vision
 9/12 Test  #9: shisei_vision ....................   Passed    0.25 sec
      Start 10: shisei_vision_state
10/12 Test #10: shisei_vision_state ..............Subprocess aborted***Exception:   0.05 sec
shisei_vision_state: /home/runner/work/qwenfor/qwenfor/tests/vision_state.cpp:30: int main(): Assertion `full.receptor_side()==96' failed.

      Start 11: shisei_vision_v4
11/12 Test #11: shisei_vision_v4 .................   Passed    0.23 sec
      Start 12: shisei_early_visual_cortex
12/12 Test #12: shisei_early_visual_cortex .......Subprocess aborted***Exception:   0.61 sec
shisei_early_visual_cortex: /home/runner/work/qwenfor/qwenfor/tests/early_visual_cortex.cpp:46: int main(): Assertion `vt.orientation_spikes[2] > vt.orientation_spikes[0]' failed.


75% tests passed, 3 tests failed out of 12

Total Test time (real) =   4.18 sec

The following tests FAILED:
	  3 - shisei_sensorimotor (Subprocess aborted)
	 10 - shisei_vision_state (Subprocess aborted)
	 12 - shisei_early_visual_cortex (Subprocess aborted)
Errors while running CTest
[  2%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_core.cpp.o
[  4%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_motor.cpp.o
[  6%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_experience.cpp.o
[  9%] Building CXX object CMakeFiles/shisei_core.dir/src/memory.cpp.o
[ 11%] Building CXX object CMakeFiles/shisei_core.dir/src/checkpoint.cpp.o
[ 13%] Building CXX object CMakeFiles/shisei_core.dir/src/vision.cpp.o
[ 16%] Linking CXX static library libshisei_core.a
[ 16%] Built target shisei_core
[ 18%] Building CXX object CMakeFiles/shisei.dir/src/main.cpp.o
[ 20%] Building CXX object CMakeFiles/shisei_nursery.dir/src/nursery.cpp.o
[ 23%] Linking CXX executable shisei
[ 23%] Built target shisei
[ 25%] Building CXX object CMakeFiles/shisei_motor_probe.dir/src/motor_probe.cpp.o
[ 27%] Linking CXX executable shisei_nursery
[ 27%] Built target shisei_nursery
[ 30%] Building CXX object CMakeFiles/shisei_vision_probe.dir/src/vision_probe.cpp.o
[ 32%] Linking CXX executable shisei_motor_probe
[ 32%] Built target shisei_motor_probe
[ 34%] Building CXX object CMakeFiles/shisei_percept_probe.dir/src/percept_probe.cpp.o
[ 37%] Linking CXX executable shisei_percept_probe
[ 37%] Built target shisei_percept_probe
[ 39%] Building CXX object CMakeFiles/shisei_vision_v4_probe.dir/src/vision_v4_probe.cpp.o
[ 41%] Linking CXX executable shisei_vision_probe
[ 41%] Built target shisei_vision_probe
[ 44%] Building CXX object CMakeFiles/shisei_smoke.dir/tests/smoke.cpp.o
[ 46%] Linking CXX executable shisei_vision_v4_probe
[ 46%] Built target shisei_vision_v4_probe
[ 48%] Building CXX object CMakeFiles/shisei_development.dir/tests/development.cpp.o
[ 51%] Linking CXX executable shisei_smoke
[ 51%] Built target shisei_smoke
[ 53%] Building CXX object CMakeFiles/shisei_sensorimotor.dir/tests/sensorimotor.cpp.o
[ 55%] Linking CXX executable shisei_development
[ 55%] Built target shisei_development
[ 58%] Building CXX object CMakeFiles/shisei_sensorimotor_scale.dir/tests/sensorimotor_scale.cpp.o
[ 60%] Linking CXX executable shisei_sensorimotor
[ 60%] Built target shisei_sensorimotor
[ 62%] Building CXX object CMakeFiles/shisei_motor_repertoire.dir/tests/motor_repertoire.cpp.o
[ 65%] Linking CXX executable shisei_sensorimotor_scale
[ 65%] Built target shisei_sensorimotor_scale
[ 67%] Building CXX object CMakeFiles/shisei_episodic_binding.dir/tests/episodic_binding.cpp.o
[ 69%] Linking CXX executable shisei_motor_repertoire
[ 69%] Built target shisei_motor_repertoire
[ 72%] Building CXX object CMakeFiles/shisei_temporal_episode.dir/tests/temporal_episode.cpp.o
[ 74%] Linking CXX executable shisei_episodic_binding
[ 74%] Built target shisei_episodic_binding
[ 76%] Building CXX object CMakeFiles/shisei_interference_recall.dir/tests/interference_recall.cpp.o
[ 79%] Linking CXX executable shisei_temporal_episode
[ 79%] Built target shisei_temporal_episode
[ 81%] Building CXX object CMakeFiles/shisei_vision.dir/tests/vision.cpp.o
[ 83%] Linking CXX executable shisei_interference_recall
[ 83%] Built target shisei_interference_recall
[ 86%] Building CXX object CMakeFiles/shisei_vision_state.dir/tests/vision_state.cpp.o
[ 88%] Linking CXX executable shisei_vision
[ 88%] Built target shisei_vision
[ 90%] Building CXX object CMakeFiles/shisei_vision_v4.dir/tests/vision_v4.cpp.o
[ 93%] Linking CXX executable shisei_vision_state
[ 93%] Built target shisei_vision_state
[ 95%] Building CXX object CMakeFiles/shisei_early_visual_cortex.dir/tests/early_visual_cortex.cpp.o
[ 97%] Linking CXX executable shisei_vision_v4
[ 97%] Built target shisei_vision_v4
[100%] Linking CXX executable shisei_early_visual_cortex
[100%] Built target shisei_early_visual_cortex
-- The CXX compiler identification is GNU 13.3.0
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/bin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (2.2s)
-- Generating done (0.1s)
-- Build files have been written to: /home/runner/work/qwenfor/qwenfor/build-tuned
```

final_rc=8

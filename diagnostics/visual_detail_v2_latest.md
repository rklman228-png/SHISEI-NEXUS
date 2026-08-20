# Visual Detail Cortex v2 validation

source_parent=23a27a6932c00988027602c5c0992aa9420fe6ca

test_rc=2
```
[  2%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_core.cpp.o
[  4%] Building CXX object CMakeFiles/shisei_core.dir/src/brain_motor.cpp.o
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
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp: In function ‘int main()’:
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:96:48: error: conflicting declaration ‘const std::array<std::pair<float, float>, 5> gaze’
   96 |     const std::array<std::pair<float,float>,5> gaze{{{.27F,.27F},{.74F,.27F},{.50F,.50F},{.27F,.74F},{.74F,.74F}}};
      |                                                ^~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:82:19: note: previous declaration as ‘shisei::Brain gaze’
   82 |     shisei::Brain gaze(cfg());gaze.initialize();gaze.set_gaze(.53F,.50F);gaze.present_visual_frame(face_like(false,0),85,false);auto tg=gaze.early_vision_telemetry();
      |                   ^~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:97:51: error: ‘begin’ was not declared in this scope
   97 |     for(int pass=0;pass<2;++pass)for(auto [gx,gy]:gaze){d.set_gaze(gx,gy);d.present_visual_frame(base,80,false);}
      |                                                   ^~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:97:51: note: suggested alternatives:
In file included from /usr/include/c++/13/vector:69,
                 from /home/runner/work/qwenfor/qwenfor/include/shisei/event_queue.hpp:4,
                 from /home/runner/work/qwenfor/qwenfor/include/shisei/brain.hpp:4,
                 from /home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:1:
/usr/include/c++/13/bits/range_access.h:114:37: note:   ‘std::begin’
  114 |   template<typename _Tp> const _Tp* begin(const valarray<_Tp>&) noexcept;
      |                                     ^~~~~
In file included from /usr/include/c++/13/bits/ranges_util.h:34,
                 from /usr/include/c++/13/tuple:44,
                 from /usr/include/c++/13/bits/uses_allocator_args.h:38,
                 from /usr/include/c++/13/bits/memory_resource.h:41,
                 from /usr/include/c++/13/vector:80:
/usr/include/c++/13/bits/ranges_base.h:489:44: note:   ‘std::ranges::__cust::begin’
  489 |     inline constexpr __cust_access::_Begin begin{};
      |                                            ^~~~~
In file included from /usr/include/c++/13/filesystem:50,
                 from /home/runner/work/qwenfor/qwenfor/include/shisei/vision.hpp:7,
                 from /home/runner/work/qwenfor/qwenfor/include/shisei/brain.hpp:10:
/usr/include/c++/13/bits/fs_dir.h:607:3: note:   ‘std::filesystem::__cxx11::begin’
  607 |   begin(recursive_directory_iterator __iter) noexcept
      |   ^~~~~
In file included from /usr/include/c++/13/bits/stl_iterator_base_types.h:71,
                 from /usr/include/c++/13/bits/stl_algobase.h:65,
                 from /usr/include/c++/13/vector:62:
/usr/include/c++/13/bits/iterator_concepts.h:984:10: note:   ‘std::ranges::__cust_access::begin’
  984 |     void begin(const auto&) = delete;
      |          ^~~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:97:51: error: ‘end’ was not declared in this scope
   97 |     for(int pass=0;pass<2;++pass)for(auto [gx,gy]:gaze){d.set_gaze(gx,gy);d.present_visual_frame(base,80,false);}
      |                                                   ^~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:97:51: note: suggested alternatives:
/usr/include/c++/13/bits/range_access.h:116:37: note:   ‘std::end’
  116 |   template<typename _Tp> const _Tp* end(const valarray<_Tp>&) noexcept;
      |                                     ^~~
/usr/include/c++/13/bits/ranges_base.h:490:42: note:   ‘std::ranges::__cust::end’
  490 |     inline constexpr __cust_access::_End end{};
      |                                          ^~~
/usr/include/c++/13/bits/fs_dir.h:612:3: note:   ‘std::filesystem::__cxx11::end’
  612 |   end(recursive_directory_iterator) noexcept
      |   ^~~
/usr/include/c++/13/bits/ranges_base.h:137:10: note:   ‘std::ranges::__cust_access::end’
  137 |     void end(const auto&) = delete;
      |          ^~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:99:22: error: ‘begin’ was not declared in this scope
   99 |     for(auto [gx,gy]:gaze){d.set_gaze(gx,gy);d.present_visual_frame(changed,80,false);auto t=d.early_vision_telemetry();mismatch.insert(mismatch.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());error_spikes+=t.prediction_error_cells.size();error_energy+=t.prediction_error_energy;}
      |                      ^~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:99:22: note: suggested alternatives:
/usr/include/c++/13/bits/range_access.h:114:37: note:   ‘std::begin’
  114 |   template<typename _Tp> const _Tp* begin(const valarray<_Tp>&) noexcept;
      |                                     ^~~~~
/usr/include/c++/13/bits/ranges_base.h:489:44: note:   ‘std::ranges::__cust::begin’
  489 |     inline constexpr __cust_access::_Begin begin{};
      |                                            ^~~~~
/usr/include/c++/13/bits/fs_dir.h:607:3: note:   ‘std::filesystem::__cxx11::begin’
  607 |   begin(recursive_directory_iterator __iter) noexcept
      |   ^~~~~
/usr/include/c++/13/bits/iterator_concepts.h:984:10: note:   ‘std::ranges::__cust_access::begin’
  984 |     void begin(const auto&) = delete;
      |          ^~~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:99:22: error: ‘end’ was not declared in this scope
   99 |     for(auto [gx,gy]:gaze){d.set_gaze(gx,gy);d.present_visual_frame(changed,80,false);auto t=d.early_vision_telemetry();mismatch.insert(mismatch.end(),t.mismatch_world_cells.begin(),t.mismatch_world_cells.end());error_spikes+=t.prediction_error_cells.size();error_energy+=t.prediction_error_energy;}
      |                      ^~~~
/home/runner/work/qwenfor/qwenfor/tests/visual_detail_v2.cpp:99:22: note: suggested alternatives:
/usr/include/c++/13/bits/range_access.h:116:37: note:   ‘std::end’
  116 |   template<typename _Tp> const _Tp* end(const valarray<_Tp>&) noexcept;
      |                                     ^~~
/usr/include/c++/13/bits/ranges_base.h:490:42: note:   ‘std::ranges::__cust::end’
  490 |     inline constexpr __cust_access::_End end{};
      |                                          ^~~
/usr/include/c++/13/bits/fs_dir.h:612:3: note:   ‘std::filesystem::__cxx11::end’
  612 |   end(recursive_directory_iterator) noexcept
      |   ^~~
/usr/include/c++/13/bits/ranges_base.h:137:10: note:   ‘std::ranges::__cust_access::end’
  137 |     void end(const auto&) = delete;
      |          ^~~
[ 97%] Linking CXX executable shisei_early_visual_cortex
[ 97%] Built target shisei_early_visual_cortex
gmake[2]: *** [CMakeFiles/shisei_visual_detail_v2.dir/build.make:79: CMakeFiles/shisei_visual_detail_v2.dir/tests/visual_detail_v2.cpp.o] Error 1
gmake[1]: *** [CMakeFiles/Makefile2:752: CMakeFiles/shisei_visual_detail_v2.dir/all] Error 2
gmake: *** [Makefile:101: all] Error 2
-- The CXX compiler identification is GNU 13.3.0
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/bin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /home/runner/work/qwenfor/qwenfor/build-vd2
```

final_rc=2

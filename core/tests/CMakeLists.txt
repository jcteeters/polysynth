# GoogleTest suite for the core, pinned by version and SHA-256.
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
  URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(core_tests
  adsr_test.cpp
  analyzer_test.cpp
  chords_test.cpp
  engine_test.cpp
  fft_test.cpp
  lfo_test.cpp
  notes_test.cpp
  oscillator_test.cpp
  scope_test.cpp
  svf_test.cpp
  voice_manager_test.cpp
)
target_link_libraries(core_tests PRIVATE polysynth_core GTest::gtest_main)
if(MINGW)
  # Static MinGW runtime: Windows Defender quarantines the dynamically
  # linked test binary as a false positive on this setup.
  target_link_options(core_tests PRIVATE -static)
endif()

include(GoogleTest)
gtest_discover_tests(core_tests)

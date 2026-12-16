# T-02: playtape-logic, pure C++20 (no OBS, Qt or Win32), buildable on its own on Linux:
#   cmake -S plugins/playtape-core/logic -B build-logic
#   cmake --build build-logic
#   ctest --test-dir build-logic --output-on-failure
# Inside the PlayTape/OBS build it is added by plugins/playtape-core/CMakeLists.txt.
cmake_minimum_required(VERSION 3.20)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(playtape-logic LANGUAGES CXX)
  set(PLAYTAPE_LOGIC_STANDALONE ON)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  enable_testing()
else()
  set(PLAYTAPE_LOGIC_STANDALONE OFF)
endif()

add_library(
  playtape-logic
  STATIC
  include/playtape/logic/aspect_fit.hpp
  include/playtape/logic/capture_deck.hpp
  include/playtape/logic/audio_channels.hpp
  include/playtape/logic/capture_source_plan.hpp
  include/playtape/logic/clip_naming.hpp
  include/playtape/logic/cs2_gsi.hpp
  include/playtape/logic/data_dir.hpp
  include/playtape/logic/disk_space.hpp
  include/playtape/logic/dota2_gsi.hpp
  include/playtape/logic/encoder_selection.hpp
  include/playtape/logic/export_estimate.hpp
  include/playtape/logic/export_recovery.hpp
  include/playtape/logic/ffprobe_output.hpp
  include/playtape/logic/game_identity.hpp
  include/playtape/logic/game_session.hpp
  include/playtape/logic/grid_layout.hpp
  include/playtape/logic/http_request.hpp
  include/playtape/logic/json_value.hpp
  include/playtape/logic/launcher_metadata.hpp
  include/playtape/logic/library_selection.hpp
  include/playtape/logic/obs_video_settings.hpp
  include/playtape/logic/quality_preset.hpp
  include/playtape/logic/highlight_rules.hpp
  include/playtape/logic/recording_math.hpp
  include/playtape/logic/release_info.hpp
  include/playtape/logic/capture_tick.hpp
  include/playtape/logic/editor_keys.hpp
  include/playtape/logic/resolution_choice.hpp
  include/playtape/logic/replay_status.hpp
  include/playtape/logic/session_summary.hpp
  include/playtape/logic/share_export.hpp
  include/playtape/logic/short_clip.hpp
  include/playtape/logic/studio_source.hpp
  include/playtape/logic/ui_tour_fixture.hpp
  include/playtape/logic/user_games.hpp
  include/playtape/logic/vdf_parser.hpp
  include/playtape/logic/version_compare.hpp
  include/playtape/logic/window_string.hpp
  src/aspect_fit.cpp
  src/capture_source_plan.cpp
  src/cs2_gsi.cpp
  src/dota2_gsi.cpp
  src/encoder_selection.cpp
  src/ffprobe_output.cpp
  src/game_identity.cpp
  src/highlight_rules.cpp
  src/http_request.cpp
  src/json_value.cpp
  src/launcher_metadata.cpp
  src/obs_video_settings.cpp
  src/recording_math.cpp
  src/release_info.cpp
  src/capture_tick.cpp
  src/editor_keys.cpp
  src/resolution_choice.cpp
  src/ui_tour_design.cpp
  src/ui_tour_fixture.cpp
  src/vdf_parser.cpp
  src/version_compare.cpp
)
target_include_directories(playtape-logic PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(playtape-logic PUBLIC cxx_std_20)
set_target_properties(playtape-logic PROPERTIES FOLDER plugins/playtape-core)

option(PLAYTAPE_LOGIC_TESTS "Build playtape-logic unit tests" ${PLAYTAPE_LOGIC_STANDALONE})
if(PLAYTAPE_LOGIC_TESTS)
  add_executable(test-playtape-logic tests/test_logic.cpp tests/test_parsers.cpp)
  target_link_libraries(test-playtape-logic PRIVATE playtape-logic)
  target_include_directories(test-playtape-logic PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../tests")
  set_target_properties(test-playtape-logic PROPERTIES FOLDER test)
  if(MSVC)
    # DEV-07: PT_CHECK stringizes its condition (#cond). MSVC's traditional preprocessor turns raw
    # strings with backslashes into a broken literal there (C4129, or C2017 in DEV-06). The
    # conforming preprocessor handles them; C4129 becomes an error so it cannot come back silently.
    target_compile_options(test-playtape-logic PRIVATE /Zc:preprocessor /we4129)
  endif()
  if(PLAYTAPE_LOGIC_STANDALONE)
    add_test(NAME playtape-logic COMMAND test-playtape-logic)
  endif()
endif()

# T-09: libFuzzer for the parsers of outside data (local use, off by default; see fuzz/fuzz_parsers.cpp).
option(PLAYTAPE_LOGIC_FUZZ "Build the libFuzzer target (Clang or MSVC)" OFF)
if(PLAYTAPE_LOGIC_FUZZ)
  # The sources are compiled again so that they are instrumented too.
  add_executable(
    fuzz-playtape-parsers
    fuzz/fuzz_parsers.cpp
    src/cs2_gsi.cpp
    src/ffprobe_output.cpp
    src/http_request.cpp
    src/json_value.cpp
    src/release_info.cpp
  )
  target_include_directories(fuzz-playtape-parsers PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_compile_features(fuzz-playtape-parsers PRIVATE cxx_std_20)
  if(MSVC)
    target_compile_options(fuzz-playtape-parsers PRIVATE /fsanitize=fuzzer /fsanitize=address)
  else()
    target_compile_options(fuzz-playtape-parsers PRIVATE -fsanitize=fuzzer,address,undefined)
    target_link_options(fuzz-playtape-parsers PRIVATE -fsanitize=fuzzer,address,undefined)
  endif()
endif()

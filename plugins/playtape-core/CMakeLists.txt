cmake_minimum_required(VERSION 3.28...3.30)

find_package(Qt6 REQUIRED Widgets Multimedia MultimediaWidgets)
find_package(FFmpeg 8.0 REQUIRED avcodec avformat avutil swscale swresample)

add_library(playtape-core MODULE)
add_library(OBS::playtape-core ALIAS playtape-core)

target_compile_features(playtape-core PRIVATE cxx_std_20)

target_sources(
  playtape-core
  PRIVATE
    plugin_main.cpp
    core/logger.hpp
    core/logger.cpp
    core/config.hpp
    core/config.cpp
    core/game_identity.hpp
    core/game_identity.cpp
    core/game_session.hpp
    core/game_catalog.hpp
    core/game_catalog.cpp
    core/game_discovery_service.hpp
    core/game_discovery_service.cpp
    core/replay_models.hpp
    core/replay_controller.hpp
    core/replay_controller.cpp
    core/service_manager.hpp
    core/service_manager.cpp
    core/game_profile.hpp
    core/game_profile_manager.hpp
    core/game_profile_manager.cpp
    core/capture_state_manager.hpp
    core/capture_state_manager.cpp
    core/audio_manager.hpp
    core/audio_manager.cpp
    core/encoder_manager.hpp
    core/encoder_manager.cpp
    core/clip_export_service.hpp
    core/clip_export_service.cpp
    core/playtape_version.hpp
    core/hotkey_manager.hpp
    core/hotkey_manager.cpp
    core/clip_metadata.hpp
    core/clip_metadata.cpp
    core/clip_index_manager.hpp
    core/clip_index_manager.cpp
    platform/windows/platform_win.hpp
    platform/windows/platform_win.cpp
    platform/windows/game_process_monitor.hpp
    platform/windows/game_process_monitor.cpp
    frontend/obs_frontend_gateway.hpp
    frontend/obs_frontend_gateway.cpp
    frontend/foundation_dock.hpp
    frontend/foundation_dock.cpp
    frontend/workspace_theme.hpp
    frontend/icon_helper.hpp
    frontend/icon_helper.cpp
    frontend/audio_meter_widget.hpp
    frontend/audio_meter_widget.cpp
    frontend/audio_mixer_card.hpp
    frontend/audio_mixer_card.cpp
    frontend/clip_timeline_widget.hpp
    frontend/clip_timeline_widget.cpp
    frontend/native_video_player.hpp
    frontend/native_video_player.cpp
    frontend/clip_editor_widget.hpp
    frontend/clip_editor_widget.cpp
    frontend/clip_card_widget.hpp
    frontend/clip_card_widget.cpp
    frontend/clip_library_widget.hpp
    frontend/clip_library_widget.cpp
    frontend/hotkey_recorder_widget.hpp
    frontend/hotkey_recorder_widget.cpp
    frontend/composition_doctor.hpp
    frontend/composition_doctor.cpp
    frontend/playtape_workspace.hpp
    frontend/playtape_workspace.cpp
)

execute_process(
  COMMAND git rev-parse --short HEAD
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  OUTPUT_VARIABLE PLAYTAPE_GIT_COMMIT
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
if(NOT PLAYTAPE_GIT_COMMIT)
  set(PLAYTAPE_GIT_COMMIT "61c6f8c2b")
endif()

target_compile_definitions(
  playtape-core
  PRIVATE
    PLAYTAPE_GIT_COMMIT="${PLAYTAPE_GIT_COMMIT}"
    PLAYTAPE_BUILD_CONFIG="$<CONFIG>"
)

target_include_directories(
  playtape-core
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(
  playtape-core
  PRIVATE
    OBS::frontend-api
    OBS::libobs
    Qt::Widgets
    Qt::Multimedia
    Qt::MultimediaWidgets
    FFmpeg::avcodec
    FFmpeg::avformat
    FFmpeg::avutil
    FFmpeg::swscale
    FFmpeg::swresample
)

if(OS_WINDOWS)
  configure_file(cmake/windows/obs-module.rc.in playtape-core.rc)
  target_sources(playtape-core PRIVATE playtape-core.rc)
endif()

set_target_properties_obs(
  playtape-core
  PROPERTIES
    FOLDER plugins/playtape-core
    PREFIX ""
    AUTOMOC ON
)

add_executable(
  test-playtape-core
  tests/test_core_foundation.cpp
  tests/test_game_discovery.cpp
  tests/test_replay_controller.cpp
  tests/test_encoder_defaults.cpp
  tests/test_game_profiles.cpp
  tests/test_capture_state.cpp
  tests/test_audio_manager.cpp
  tests/test_clip_editor.cpp
  tests/test_hotkeys_and_reliability.cpp
  tests/test_clip_library.cpp
  core/logger.cpp
  core/config.cpp
  core/game_identity.cpp
  core/game_catalog.cpp
  core/game_discovery_service.cpp
  core/replay_controller.cpp
  core/service_manager.cpp
  core/game_profile_manager.cpp
  core/capture_state_manager.cpp
  core/audio_manager.cpp
  core/encoder_manager.cpp
  core/clip_export_service.cpp
  core/hotkey_manager.cpp
  core/clip_metadata.cpp
  core/clip_index_manager.cpp
  platform/windows/platform_win.cpp
  platform/windows/game_process_monitor.cpp
  frontend/obs_frontend_gateway.cpp
  frontend/native_video_player.cpp
  frontend/composition_doctor.cpp
)

target_compile_features(test-playtape-core PRIVATE cxx_std_20)

target_compile_definitions(
  test-playtape-core
  PRIVATE
    PLAYTAPE_GIT_COMMIT="${PLAYTAPE_GIT_COMMIT}"
    PLAYTAPE_BUILD_CONFIG="$<CONFIG>"
)

target_include_directories(
  test-playtape-core
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(
  test-playtape-core
  PRIVATE
    OBS::frontend-api
    OBS::libobs
    Qt::Core
    Qt::Widgets
    Qt::Multimedia
    Qt::MultimediaWidgets
    FFmpeg::avcodec
    FFmpeg::avformat
    FFmpeg::avutil
    FFmpeg::swscale
    FFmpeg::swresample
)

set_target_properties_obs(
  test-playtape-core
  PROPERTIES
    FOLDER test
    AUTOMOC ON
)

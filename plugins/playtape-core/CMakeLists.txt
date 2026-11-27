cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/playtape-version.cmake")

# T-02: platform-independent logic (also builds standalone on Linux, see logic/CMakeLists.txt)
add_subdirectory(logic)

find_package(Qt6 REQUIRED Widgets Multimedia MultimediaWidgets Network)
find_package(FFmpeg 8.0 REQUIRED avcodec avformat avutil swscale swresample)

add_library(playtape-core MODULE)
add_library(OBS::playtape-core ALIAS playtape-core)

target_compile_features(playtape-core PRIVATE cxx_std_20)

# U-03: screenshot capture suite and --demo-* / --simulate-* flags are developer tools only.
option(PLAYTAPE_DEV_TOOLS "Build PlayTape capture suite and demo flags" OFF)
if(PLAYTAPE_DEV_TOOLS)
  target_sources(playtape-core PRIVATE frontend/capture_suite_m4f3.cpp)
  target_compile_definitions(playtape-core PRIVATE PLAYTAPE_DEV_TOOLS=1)
endif()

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
    core/obs_profile_migration.cpp
    core/main_thread.cpp
    core/service_manager.hpp
    core/service_manager.cpp
    core/game_profile.hpp
    core/game_profile_manager.hpp
    core/game_profile_manager.cpp
    core/capture_state_manager.hpp
    core/window_string.hpp
    core/path_utils.hpp
    core/capture_state_manager.cpp
    core/audio_manager.hpp
    core/audio_manager.cpp
    core/encoder_manager.hpp
    core/encoder_manager.cpp
    core/recording_profile.hpp
    core/recording_profile.cpp
    core/clip_export_service.hpp
    core/clip_export_service.cpp
    core/playtape_version.hpp
    core/hotkey_manager.hpp
    core/hotkey_manager.cpp
    core/clip_metadata.hpp
    core/clip_metadata.cpp
    core/clip_index_manager.hpp
    core/clip_index_manager.cpp
    core/notification_manager.hpp
    core/notification_manager.cpp
    core/diagnostics_service.hpp
    core/diagnostics_service.cpp
    core/recording_diagnostics.hpp
    core/recording_diagnostics.cpp
    core/crash_recovery_manager.hpp
    core/crash_recovery_manager.cpp
    core/diagnostic_bundle_service.hpp
    core/diagnostic_bundle_service.cpp
    core/update_manager.hpp
    core/update_manager.cpp
    core/game_event.hpp
    core/highlight_rules.hpp
    core/highlight_rules.cpp
    core/cs2_gsi_provider.hpp
    core/cs2_gsi_provider.cpp
    core/lol_api_provider.hpp
    core/lol_api_provider.cpp
    core/smart_clip_scheduler.hpp
    core/smart_clip_scheduler.cpp
    core/smart_clip_manager.hpp
    core/smart_clip_manager.cpp
    platform/windows/platform_win.hpp
    platform/windows/platform_win.cpp
    platform/windows/game_process_monitor.hpp
    platform/windows/game_process_monitor.cpp
    platform/windows/autostart_manager.hpp
    platform/windows/autostart_manager.cpp
    platform/windows/single_instance_manager.hpp
    platform/windows/single_instance_manager.cpp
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
    frontend/delete_clip_dialog.hpp
    frontend/delete_clip_dialog.cpp
    frontend/clip_player_dialog.hpp
    frontend/clip_player_dialog.cpp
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
    frontend/about_dialog.hpp
    frontend/about_dialog.cpp
    frontend/tray_manager.hpp
    frontend/tray_manager.cpp
    frontend/diagnostic_export_dialog.hpp
    frontend/diagnostic_export_dialog.cpp
    frontend/crash_details_dialog.hpp
    frontend/crash_details_dialog.cpp
    frontend/no_sources_dialog.hpp
    frontend/no_sources_dialog.cpp
    frontend/studio_test_pattern_canvas.hpp
    frontend/playtape_workspace.hpp
    frontend/playtape_workspace.cpp
)

execute_process(
  COMMAND git rev-parse --short HEAD
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  OUTPUT_VARIABLE PLAYTAPE_GIT_COMMIT
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
  RESULT_VARIABLE _git_rev_res
)
execute_process(
  COMMAND git status --porcelain
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  OUTPUT_VARIABLE _git_status_porcelain
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
if(_git_rev_res EQUAL 0 AND PLAYTAPE_GIT_COMMIT)
  if(_git_status_porcelain)
    set(PLAYTAPE_GIT_DIRTY_STR " (dirty)")
  else()
    set(PLAYTAPE_GIT_DIRTY_STR "")
  endif()
else()
  set(PLAYTAPE_GIT_COMMIT "551f4c538")
  set(PLAYTAPE_GIT_DIRTY_STR "")
endif()

target_compile_definitions(
  playtape-core
  PRIVATE
    PLAYTAPE_GIT_COMMIT="${PLAYTAPE_GIT_COMMIT}"
    PLAYTAPE_GIT_DIRTY_STR="${PLAYTAPE_GIT_DIRTY_STR}"
    PLAYTAPE_BUILD_CONFIG="$<CONFIG>"
    PLAYTAPE_VERSION_STRING="${PLAYTAPE_VERSION_FULL}"
    PLAYTAPE_BUILD_NUMBER=${PLAYTAPE_BUILD_NUMBER}
)

target_include_directories(
  playtape-core
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(
  playtape-core
  PRIVATE
    playtape-logic
    OBS::frontend-api
    OBS::libobs
    Qt::Widgets
    Qt::Multimedia
    Qt::MultimediaWidgets
    Qt::Network
    FFmpeg::avcodec
    FFmpeg::avformat
    FFmpeg::avutil
    FFmpeg::swscale
    FFmpeg::swresample
)

if(OS_WINDOWS)
  configure_file(cmake/windows/obs-module.rc.in playtape-core.rc)
  target_sources(playtape-core PRIVATE playtape-core.rc)
  target_link_libraries(
    playtape-core
    PRIVATE
      wintrust
      crypt32
      dbghelp
      dxgi
  )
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
  tests/test_recording_profiles.cpp
  core/logger.cpp
  core/config.cpp
  core/game_identity.cpp
  core/game_catalog.cpp
  core/game_discovery_service.cpp
  core/replay_controller.cpp
  core/obs_profile_migration.cpp
  core/main_thread.cpp
  core/service_manager.cpp
  core/game_profile_manager.cpp
  core/capture_state_manager.cpp
  core/audio_manager.cpp
  core/encoder_manager.cpp
  core/recording_profile.cpp
  core/clip_export_service.cpp
  core/hotkey_manager.cpp
  core/clip_metadata.cpp
  core/clip_index_manager.cpp
  core/notification_manager.cpp
  platform/windows/platform_win.cpp
  platform/windows/game_process_monitor.cpp
  platform/windows/autostart_manager.cpp
  platform/windows/single_instance_manager.cpp
  frontend/obs_frontend_gateway.cpp
  frontend/native_video_player.cpp
  frontend/composition_doctor.cpp
  frontend/about_dialog.cpp
   tests/test_background_runtime.cpp
  tests/test_diagnostics_and_updates.cpp
  tests/test_smart_clips.cpp
  core/diagnostics_service.cpp
  core/recording_diagnostics.cpp
  core/crash_recovery_manager.cpp
  core/diagnostic_bundle_service.cpp
  core/update_manager.cpp
  core/highlight_rules.cpp
  core/cs2_gsi_provider.cpp
  core/lol_api_provider.cpp
  core/smart_clip_scheduler.cpp
  core/smart_clip_manager.cpp
)

target_compile_features(test-playtape-core PRIVATE cxx_std_20)

target_compile_definitions(
  test-playtape-core
  PRIVATE
    PLAYTAPE_GIT_COMMIT="${PLAYTAPE_GIT_COMMIT}"
    PLAYTAPE_GIT_DIRTY_STR="${PLAYTAPE_GIT_DIRTY_STR}"
    PLAYTAPE_BUILD_CONFIG="$<CONFIG>"
    PLAYTAPE_VERSION_STRING="${PLAYTAPE_VERSION_FULL}"
    PLAYTAPE_BUILD_NUMBER=${PLAYTAPE_BUILD_NUMBER}
)

target_include_directories(
  test-playtape-core
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(
  test-playtape-core
  PRIVATE
    playtape-logic
    OBS::frontend-api
    OBS::libobs
    Qt::Core
    Qt::Widgets
    Qt::Multimedia
    Qt::MultimediaWidgets
    Qt::Network
    FFmpeg::avcodec
    FFmpeg::avformat
    FFmpeg::avutil
    FFmpeg::swscale
    FFmpeg::swresample
)

if(OS_WINDOWS)
  target_link_libraries(
    test-playtape-core
    PRIVATE
      wintrust
      crypt32
      dbghelp
  )
endif()

set_target_properties_obs(
  test-playtape-core
  PROPERTIES
    FOLDER test
    AUTOMOC ON
)

cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/playtape-version.cmake")

# T-02: platform-independent logic (also builds standalone on Linux, see logic/CMakeLists.txt)
add_subdirectory(logic)

find_package(Qt6 REQUIRED Widgets Multimedia MultimediaWidgets Network Svg)
find_package(FFmpeg 8.0 REQUIRED avcodec avformat avutil swscale swresample)

# U-03: screenshot capture suite and --demo-* / --simulate-* flags are developer tools only.
option(PLAYTAPE_DEV_TOOLS "Build PlayTape demo flags and the Composition Doctor" OFF)

# T-03: one static library shared by the plugin and the test executable.
# The plugin adds only plugin_main.cpp (module entry points) on top of it.
add_library(playtape-core-static STATIC)
target_compile_features(playtape-core-static PUBLIC cxx_std_20)

target_sources(
  playtape-core-static
  PRIVATE
    core/logger.hpp
    core/logger.cpp
    core/config.hpp
    core/config.cpp
    core/game_identity.hpp
    core/game_session.hpp
    core/game_catalog.hpp
    core/game_catalog.cpp
    core/xbox_game_manifest.hpp
    core/xbox_game_manifest.cpp
    core/game_discovery_service.hpp
    core/game_discovery_service.cpp
    core/replay_models.hpp
    core/replay_controller.hpp
    core/replay_decisions.hpp
    core/replay_controller.cpp
    core/replay_controller_config.cpp
    core/replay_controller_events.cpp
    core/replay_decisions.cpp
    core/obs_profile_migration.cpp
    core/main_thread.cpp
    core/service_manager.hpp
    core/service_manager.cpp
    core/game_profile.hpp
    core/game_profile_manager.hpp
    core/game_profile_manager.cpp
    core/game_profile_storage.hpp
    core/game_profile_storage.cpp
    core/game_profile_match.hpp
    core/game_profile_match.cpp
    core/capture_state_manager.hpp
    core/window_string.hpp
    core/path_utils.hpp
    core/capture_scene_utils.cpp
    core/capture_state_manager.cpp
    core/capture_state_scene.cpp
    core/audio_manager.hpp
    core/audio_manager.cpp
    core/audio_manager_filters.cpp
    core/audio_manager_sources.cpp
    core/encoder_manager.hpp
    core/encoder_manager.cpp
    core/recording_profile.hpp
    core/recording_profile.cpp
    core/display_detection.cpp
    core/clip_export_service.hpp
    core/clip_export_service.cpp
    core/playtape_version.hpp
    core/hotkey_manager.hpp
    core/hotkey_manager.cpp
    core/clip_metadata.hpp
    core/clip_metadata.cpp
    core/clip_index_manager.hpp
    core/clip_index_manager.cpp
    core/clip_index_cleanup.cpp
    core/clip_index_recycle.cpp
    core/clip_index_scan.cpp
    core/clip_index_thumbnails.cpp
    core/ui_tour_fixture.hpp
    core/ui_tour_fixture.cpp
    core/notification_manager.hpp
    core/notification_manager.cpp
    core/clip_save_pipeline.hpp
    core/clip_save_pipeline.cpp
    core/app_paths.hpp
    core/app_paths.cpp
    core/diagnostics_service.hpp
    core/diagnostics_service.cpp
    core/recording_diagnostics.hpp
    core/recording_diagnostics.cpp
    core/crash_recovery_manager.hpp
    core/crash_recovery_manager.cpp
    core/diagnostic_bundle_service.hpp
    core/diagnostic_bundle_service.cpp
    core/release_check.hpp
    core/release_check.cpp
    core/game_event.hpp
    core/highlight_rules.hpp
    core/highlight_rules.cpp
    core/cs2_gsi_provider.hpp
    core/cs2_gsi_provider.cpp
    core/dota2_gsi_provider.hpp
    core/dota2_gsi_provider.cpp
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
    frontend/workspace_theme.cpp
    frontend/workspace_window_frame.cpp
    frontend/workspace_window_frame.hpp
    frontend/theme/playtape_theme.qrc
    frontend/icon_helper.hpp
    frontend/icon_helper.cpp
    frontend/audio_meter_widget.hpp
    frontend/audio_meter_widget.cpp
    frontend/audio_mixer_card.hpp
    frontend/mixer_channel_strip.hpp
    frontend/mixer_side_panel.hpp
    frontend/pt_style.hpp
    frontend/audio_mixer_card.cpp
    frontend/mixer_channel_strip.cpp
    frontend/mixer_side_panel.cpp
    frontend/clip_timeline_widget.hpp
    frontend/clip_timeline_widget.cpp
    frontend/native_video_player.hpp
    frontend/native_video_player.cpp
    frontend/native_video_player_open.cpp
    frontend/native_video_player_pipeline.cpp
    frontend/native_video_player_internal.hpp
    frontend/delete_clip_dialog.hpp
    frontend/delete_clip_dialog.cpp
    frontend/clip_player_view.hpp
    frontend/clip_player_view.cpp
    frontend/clip_player_view_build.cpp
    frontend/clip_player_view_fullscreen.cpp
    frontend/seek_slider.hpp
    frontend/toggle_switch.hpp
    frontend/clip_editor_widget.hpp
    frontend/clip_editor_widget.cpp
    frontend/clip_editor_widget_build.cpp
    frontend/clip_editor_widget_export.cpp
    frontend/clip_editor_widget_inspector.cpp
    frontend/clip_cover.hpp
    frontend/capture_view.hpp
    frontend/workspace_capture.cpp
    frontend/views/clip_text.hpp
    frontend/views/dashboard_widgets.hpp
    frontend/views/dashboard_widgets.cpp
    frontend/views/session_panel.hpp
    frontend/views/session_panel.cpp
    frontend/views/empty_library.hpp
    frontend/views/empty_library.cpp
    frontend/views/dashboard_view.hpp
    frontend/views/dashboard_view.cpp
    frontend/keycaps.hpp
    frontend/buffer_tape.hpp
    frontend/buffer_tape.cpp
    frontend/capture_deck.hpp
    frontend/capture_deck.cpp
    frontend/clip_card_widget.hpp
    frontend/clip_item_widget.hpp
    frontend/clip_item_widget.cpp
    frontend/clip_card_widget.cpp
    frontend/clip_list_row.hpp
    frontend/clip_list_row.cpp
    frontend/clip_preview_cache.hpp
    frontend/clip_preview_cache.cpp
    frontend/clip_library_widget.hpp
    frontend/clip_library_widget.cpp
    frontend/clip_library_widget_build.cpp
    frontend/clip_library_widget_grid.cpp
    frontend/clip_library_widget_selection.cpp
    frontend/clip_library_widget_demo.cpp
    frontend/clip_library_internal.hpp
    frontend/hotkey_recorder_widget.hpp
    frontend/hotkey_recorder_widget.cpp
    frontend/about_dialog.hpp
    frontend/about_dialog.cpp
    frontend/startup_recovery_window.hpp
    frontend/startup_recovery_window.cpp
    frontend/playtape_main_window.hpp
    frontend/playtape_main_window.cpp
    frontend/source_properties_dialog.hpp
    frontend/source_properties_dialog.cpp
    frontend/source_filters_dialog.hpp
    frontend/source_filters_dialog.cpp
    frontend/window_caption_buttons.hpp
    frontend/window_caption_buttons.cpp
    frontend/tray_manager.hpp
    frontend/tray_manager.cpp
    frontend/diagnostic_export_dialog.hpp
    frontend/diagnostic_export_dialog.cpp
    frontend/crash_details_dialog.hpp
    frontend/crash_details_dialog.cpp
    frontend/no_sources_dialog.hpp
    frontend/no_sources_dialog.cpp
    frontend/studio_test_pattern_canvas.hpp
    frontend/tr_text.hpp
    frontend/views/settings/diagnostics_page.hpp
    frontend/views/settings/diagnostics_page.cpp
    frontend/views/settings/audio_page.hpp
    frontend/views/settings/audio_page.cpp
    frontend/views/settings/application_page.hpp
    frontend/views/settings/application_page.cpp
    frontend/views/settings/hotkeys_page.hpp
    frontend/views/settings/hotkeys_page.cpp
    frontend/views/settings/smart_clips_page.hpp
    frontend/views/settings/smart_clips_page.cpp
    frontend/views/settings/recording_draft.hpp
    frontend/views/settings/recording_combo_util.hpp
    frontend/views/settings/recording_page.hpp
    frontend/views/settings/recording_page.cpp
    frontend/views/settings/recording_page_build.cpp
    frontend/views/settings/recording_page_folder.cpp
    frontend/views/settings/recording_page_load.cpp
    frontend/views/settings/recording_page_apply.cpp
    frontend/views/clips_view.hpp
    frontend/views/clips_view.cpp
    frontend/views/project_links_footer.hpp
    frontend/views/project_links_footer.cpp
    frontend/views/games_view.hpp
    frontend/views/games_view.cpp
    frontend/views/selected_source_card.hpp
    frontend/views/selected_source_card.cpp
    frontend/views/studio_view.hpp
    frontend/views/studio_view.cpp
    frontend/views/studio_view_layers.cpp
    frontend/views/studio_view_top.cpp
    frontend/views/studio_source_actions.cpp
    frontend/views/studio_scene_dialog.hpp
    frontend/views/studio_scene_dialog.cpp
    frontend/playtape_workspace.hpp
    frontend/playtape_workspace.cpp
    frontend/workspace_hotkeys.hpp
    frontend/workspace_hotkeys.cpp
    frontend/workspace_first_run.cpp
    frontend/workspace_startup.cpp
    frontend/workspace_mode.cpp
    frontend/workspace_status.cpp
    frontend/workspace_navigation.cpp
    frontend/workspace_scenes.cpp
    frontend/workspace_chrome.cpp
    frontend/workspace_views.cpp
    frontend/workspace_notifications.cpp
    frontend/workspace_power_save.cpp
    frontend/minimize_power_save.hpp
    frontend/minimize_power_save.cpp
    frontend/output_error_text.hpp
    frontend/output_error_text.cpp
    frontend/ui_tour.hpp
    frontend/ui_tour.cpp
    frontend/overlay_toast.hpp
    frontend/overlay_toast.cpp
    frontend/first_run_wizard.hpp
    frontend/first_run_wizard.cpp
    frontend/short_clip_trimmer.hpp
    frontend/short_clip_trimmer.cpp
    frontend/game_icon_cache.hpp
    frontend/game_icon_cache.cpp
)

if(PLAYTAPE_DEV_TOOLS)
  # DEV-01: developer-only tools (demo flags, Composition Doctor). Screenshots: --ui-tour (all builds).
  target_sources(playtape-core-static PRIVATE frontend/composition_doctor.hpp frontend/composition_doctor.cpp)
  target_compile_definitions(playtape-core-static PUBLIC PLAYTAPE_DEV_TOOLS=1)
endif()

# UX-14: commit, dirty flag and commit date are generated at build time (the old configure-time
# values went stale until CMake re-ran, and __DATE__ is "1" under /Brepro).
set(PLAYTAPE_GITINFO_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
add_custom_target(
  playtape-gitinfo
  COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUT=${PLAYTAPE_GITINFO_DIR}/playtape_gitinfo.h -P
          ${CMAKE_CURRENT_SOURCE_DIR}/cmake/gitinfo.cmake
  BYPRODUCTS ${PLAYTAPE_GITINFO_DIR}/playtape_gitinfo.h
  COMMENT "PlayTape git info"
  VERBATIM
)
add_dependencies(playtape-core-static playtape-gitinfo)
target_include_directories(playtape-core-static PUBLIC ${PLAYTAPE_GITINFO_DIR})

target_compile_definitions(
  playtape-core-static
  PUBLIC
    PLAYTAPE_BUILD_CONFIG="$<CONFIG>"
    PLAYTAPE_VERSION_STRING="${PLAYTAPE_VERSION_FULL}"
    PLAYTAPE_BUILD_NUMBER=${PLAYTAPE_BUILD_NUMBER}
)

target_include_directories(
  playtape-core-static
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(
  playtape-core-static
  PUBLIC
    playtape-logic
    OBS::frontend-api
    OBS::libobs
    Qt::Widgets
    Qt::Multimedia
    Qt::MultimediaWidgets
    Qt::Network
    Qt::Svg
    FFmpeg::avcodec
    FFmpeg::avformat
    FFmpeg::avutil
    FFmpeg::swscale
    FFmpeg::swresample
)

if(OS_WINDOWS)
  target_link_libraries(
    playtape-core-static
    PUBLIC
      wintrust
      crypt32
      dbghelp
      dxgi
      dwmapi
      comctl32
  )
endif()

# WIN-04: PlayTape-owned source Properties dialog hosts the OBS properties widgets.
# PRIVATE keeps the interface sources (shared/properties-view) out of the plugin module
# and the test executable, which would otherwise compile and link them twice.
target_link_libraries(playtape-core-static PRIVATE OBS::properties-view)

set_target_properties(
  playtape-core-static
  PROPERTIES
    FOLDER plugins/playtape-core
    AUTOMOC ON
    AUTORCC ON
    POSITION_INDEPENDENT_CODE ON
)

# ---------------------------------------------------------------------------
# Plugin module: entry points only; everything else comes from the static lib.
# ---------------------------------------------------------------------------
add_library(playtape-core MODULE plugin_main.cpp)
add_library(OBS::playtape-core ALIAS playtape-core)

target_link_libraries(playtape-core PRIVATE playtape-core-static)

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

# REL-04: HTTPS (update check) needs a Qt TLS backend next to the executable. OBS only deploys the
# Qt plugins it uses itself, so ship Qt's Schannel backend (Windows' own TLS stack) as bin/64bit/tls.
if(OS_WINDOWS AND TARGET Qt6::QSchannelBackendPlugin)
  add_custom_command(
    TARGET playtape-core
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${OBS_OUTPUT_DIR}/$<CONFIG>/${OBS_EXECUTABLE_DESTINATION}/tls"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:Qt6::QSchannelBackendPlugin>"
      "${OBS_OUTPUT_DIR}/$<CONFIG>/${OBS_EXECUTABLE_DESTINATION}/tls/"
    COMMENT "Deploy Qt TLS backend (Schannel) for HTTPS"
    VERBATIM
  )
elseif(OS_WINDOWS)
  message(WARNING "PlayTape: Qt6::QSchannelBackendPlugin not found, HTTPS update checks will fail")
endif()

# REL-09: the PlayTape module uses Qt Multimedia, which OBS does not deploy for its own frontend.
# Copy it next to PlayTape.exe so a clean install and the headless test runner can load the plugin.
if(OS_WINDOWS)
  foreach(qt_dependency Qt6::Multimedia Qt6::MultimediaWidgets)
    if(TARGET ${qt_dependency})
      add_custom_command(
        TARGET playtape-core
        POST_BUILD
        COMMAND
          "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:${qt_dependency}>"
          "${OBS_OUTPUT_DIR}/$<CONFIG>/${OBS_EXECUTABLE_DESTINATION}/"
        COMMENT "Deploy ${qt_dependency} for PlayTape"
        VERBATIM
      )
    endif()
  endforeach()
endif()

# ---------------------------------------------------------------------------
# Tests: same static library as the plugin, so both always see the same code.
# ---------------------------------------------------------------------------
add_executable(
  test-playtape-core
  tests/test_core_foundation.cpp
  tests/test_game_discovery.cpp
  tests/test_replay_controller.cpp
  tests/test_replay_decisions.cpp
  tests/test_encoder_defaults.cpp
  tests/test_game_profiles.cpp
  tests/test_capture_state.cpp
  tests/test_audio_manager.cpp
  tests/test_clip_editor.cpp
  tests/test_hotkeys_and_reliability.cpp
  tests/test_clip_library.cpp
  tests/test_clip_save_pipeline.cpp
  tests/test_recording_profiles.cpp
  tests/test_background_runtime.cpp
  tests/test_diagnostics_and_updates.cpp
  tests/test_smart_clips.cpp
  tests/test_native_video_player.cpp
  tests/test_start_page.cpp
  tests/test_startup_splash.cpp
)

target_link_libraries(test-playtape-core PRIVATE playtape-core-static)

set_target_properties_obs(
  test-playtape-core
  PROPERTIES
    FOLDER test
    AUTOMOC ON
)

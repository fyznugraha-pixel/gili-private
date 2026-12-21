cmake_minimum_required(VERSION 3.24)
project(gili_taskbar LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/W4 /utf-8 /EHsc /bigobj /permissive-)
    add_compile_definitions(
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        WINVER=0x0A00
        _WIN32_WINNT=0x0A00
    )
endif()

add_library(gili_taskbar_core STATIC
    src/core/crash_guard.cpp
    src/core/json_lite.cpp
    src/core/glass_math.cpp
    src/core/dock_modules.cpp
    src/ipc/protocol.cpp
    src/anim/spring.cpp
    src/layout/dock_layout.cpp
    src/layout/dock_morph.cpp
    src/flyouts/flyout_math.cpp
    src/notch/notch_geometry.cpp
    src/notch/notch_ipc.cpp
    src/notch/notch_ai_markdown.cpp
    src/notch/notch_media_math.cpp
    src/notch/notch_lyrics_inflate.cpp
    src/notch/notch_lyrics_parsers.cpp
    src/notch/notch_quick_nlp.cpp
    src/standby/standby_ipc.cpp
    src/standby/standby_wheel_gesture.cpp
)

target_include_directories(gili_taskbar_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(gili_taskbar_core PUBLIC
    user32
)

add_library(gili_native_render STATIC
    src/ipc/pipe_client.cpp
    src/win32/monitor_manager.cpp
    src/win32/capture_detector.cpp
    src/render/concave_ears.cpp
    src/render/backdrop_capture.cpp
    src/render/window_backdrop_compositor.cpp
    src/render/liquid_glass_shader.cpp
    src/render/dcomp_host.cpp
    src/render/icon_cache.cpp
)

target_link_libraries(gili_native_render PUBLIC
    gili_taskbar_core
    d3d11
    d3dcompiler
    dxgi
    d2d1
    dwrite
    dcomp
    dwmapi
    coremessaging
    shcore
    windowscodecs
    winhttp
    runtimeobject
    user32
    gdi32
    shell32
    ole32
    uuid
)

add_library(gili_ui_runtime STATIC
    src/sidecar_app.cpp
    src/win32/dock_window.cpp
    src/win32/standalone_apps.cpp
    src/render/surface_glass.cpp
    src/notch/notch_idle_glyphs.cpp
    src/notch/notch_idle_item_glyphs.cpp
    src/notch/notch_idle_styles.cpp
    src/notch/notch_idle_media_pills.cpp
    src/notch/notch_idle_toasts.cpp
    src/notch/notch_quick_capture.cpp
    src/notch/notch_notif_banner.cpp
    src/notch/notch_greeting_video.cpp
    src/notch/notch_lucide_icons.cpp
    src/notch/notch_app_logos.cpp
    src/notch/notch_panel_frame.cpp
    src/notch/notch_lyrics_renderer.cpp
    src/notch/notch_lyrics_providers.cpp
    src/notch/notch_lyrics_fetcher.cpp
    src/notch/notch_smtc_monitor.cpp
    src/notch/notch_artwork_fetcher.cpp
    src/notch/notch_media_artwork.cpp
    src/notch/notch_media_queue_view.cpp
    src/notch/notch_media_panel.cpp
    src/notch/notch_control_submenus.cpp
    src/notch/notch_control_panel.cpp
    src/notch/notch_todo_calendar.cpp
    src/notch/notch_todo_panel.cpp
    src/notch/notch_pomodoro_panel.cpp
    src/notch/notch_drop_target.cpp
    src/notch/notch_dropshelf_panel.cpp
    src/notch/notch_sysmon_panel.cpp
    src/notch/notch_volume_mixer_panel.cpp
    src/notch/notch_notif_panel.cpp
    src/notch/notch_notes_panel.cpp
    src/notch/notch_clipboard_panel.cpp
    src/notch/notch_water_panel.cpp
    src/notch/notch_water_subviews.cpp
    src/notch/notch_prayer_celestial.cpp
    src/notch/notch_prayer_panel.cpp
    src/notch/notch_prayer_subviews.cpp
    src/notch/notch_ai_chat_panel.cpp
    src/notch/notch_settings_color_picker.cpp
    src/notch/notch_settings_panel.cpp
    src/notch/notch_liquid_glass.cpp
    src/notch/notch_backdrop_luma.cpp
    src/notch/notch_window.cpp
    src/widgets/core_widgets.cpp
    src/widgets/clock_widget.cpp
    src/widgets/start_icon_glyphs.cpp
    src/widgets/module_visuals.cpp
    src/widgets/module_visuals_media.cpp
    src/widgets/module_batch_1.cpp
    src/widgets/module_batch_2.cpp
    src/widgets/module_batch_3.cpp
    src/widgets/module_batch_4.cpp
    src/widgets/module_batch_5.cpp
    src/widgets/module_widgets.cpp
    src/widgets/overlay_popups.cpp
    src/flyouts/flyout_ui.cpp
    src/flyouts/flyout_os_scanner.cpp
    src/flyouts/flyout_tray.cpp
    src/flyouts/flyout_volume.cpp
    src/flyouts/flyout_quick_settings.cpp
    src/flyouts/flyout_quick_settings_styles.cpp
    src/flyouts/flyout_notif_calendar.cpp
    src/flyouts/flyout_start.cpp
    src/flyouts/flyout_search.cpp
    src/flyouts/flyout_search_styles.cpp
    src/flyouts/flyout_ipc.cpp
    src/flyouts/flyout_window.cpp
    src/popovers/popover_common.cpp
    src/popovers/popover_batch_1.cpp
    src/popovers/popover_batch_2.cpp
    src/popovers/popover_batch_3.cpp
    src/popovers/popover_batch_4.cpp
    src/popovers/popover_batch_5.cpp
    src/popovers/popover_router.cpp
    src/standby/standby_render_common.cpp
    src/standby/standby_weather_icons.cpp
    src/standby/standby_widgets_left.cpp
    src/standby/standby_widgets_right.cpp
    src/standby/standby_clock_view.cpp
    src/standby/standby_media_view.cpp
    src/standby/standby_weather_view.cpp
    src/standby/standby_window.cpp
)

target_link_libraries(gili_ui_runtime PUBLIC
    gili_taskbar_core
    gili_native_render
    winmm
    mfplat
    mfreadwrite
    mfuuid
)

add_executable(gili-taskbar WIN32
    src/main.cpp
)

target_link_libraries(gili-taskbar PRIVATE
    gili_ui_runtime
)

target_link_options(gili-taskbar PRIVATE
    /SUBSYSTEM:WINDOWS
    /ENTRY:wWinMainCRTStartup
)

add_library(gili_ui SHARED
    src/gili_ui_dll.cpp
)

target_link_libraries(gili_ui PRIVATE
    gili_ui_runtime
)

add_executable(gili_taskbar_tests
    tests/unit_tests.cpp
)

target_link_libraries(gili_taskbar_tests PRIVATE
    gili_taskbar_core
)

add_executable(gili_module_autotest
    tests/module_render_autotest.cpp
    src/widgets/module_visuals.cpp
    src/widgets/module_visuals_media.cpp
    src/widgets/module_batch_1.cpp
    src/widgets/module_batch_2.cpp
    src/widgets/module_batch_3.cpp
    src/widgets/module_batch_4.cpp
    src/widgets/module_batch_5.cpp
    src/widgets/module_widgets.cpp
    src/render/icon_cache.cpp
    src/flyouts/flyout_ui.cpp
    src/flyouts/flyout_start.cpp
    src/flyouts/flyout_search.cpp
    src/flyouts/flyout_search_styles.cpp
    src/notch/notch_app_logos.cpp
    src/notch/notch_idle_glyphs.cpp
    src/notch/notch_idle_toasts.cpp
    src/notch/notch_lucide_icons.cpp
    src/notch/notch_notif_banner.cpp
    src/notch/notch_prayer_celestial.cpp
    src/notch/notch_prayer_panel.cpp
    src/notch/notch_prayer_subviews.cpp
    src/notch/notch_quick_capture.cpp
    src/popovers/popover_common.cpp
    src/popovers/popover_batch_1.cpp
    src/popovers/popover_batch_2.cpp
    src/popovers/popover_batch_3.cpp
    src/popovers/popover_batch_4.cpp
    src/popovers/popover_batch_5.cpp
    src/popovers/popover_router.cpp
    src/standby/standby_render_common.cpp
    src/standby/standby_weather_icons.cpp
)

target_link_libraries(gili_module_autotest PRIVATE
    gili_taskbar_core
    d2d1
    dwrite
    windowscodecs
    shell32
    user32
    gdi32
    ole32
    uuid
    shell32
    user32
    ole32
    uuid
)

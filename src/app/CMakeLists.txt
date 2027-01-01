find_package(Threads REQUIRED)

option(AIWATCH_PROFILE "Collect display timing on the UI thread" OFF)
if(AIWATCH_PROFILE)
    target_sources(aiwatch_ui PRIVATE display_profile.c)
    target_compile_definitions(aiwatch_ui PRIVATE AIWATCH_PROFILE=1)
endif()

option(AIWATCH_MENU_PREVIEW "Enable optional sample entries in the isolated P6.3 UI" OFF)
if(AIWATCH_MENU_PREVIEW)
    target_compile_definitions(aiwatch_ui PRIVATE AIWATCH_MENU_PREVIEW=1)
endif()

target_sources(aiwatch_ui PRIVATE
    app.c
    data_manager.c
    alarm_manager.c
    display_port.c
    heart_rate_round.c
    health_readout.c
    lvgl_loop.c
    motion_monitor.c
    screen_idle.c
    system_monitor.c
    touch_port.c
    voice_round.c
)

target_link_libraries(aiwatch_ui PRIVATE Threads::Threads)

# 真实 LVGL 和显示端口，LCD 与数据库为测试替身，测试时无需停服务。
add_executable(display_swipe_test EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/display_swipe_test.c"
    display_port.c
    ../ui/components/p6_art.c
    ../ui/screens/apps_screen.c
    ../ui/screens/apps_layout.c
    ../ui/components/p6_controls.c
    ../ui/components/health_history.c
    ../ui/screens/heart_rate_screen.c
    ../ui/screens/motion_screen.c
    ../ui/screens/stats_screen.c
    ../ui/components/clock_controls.c
    ../ui/components/pager.c
    ../services/statistics/statistics_service.c
)
target_compile_definitions(display_swipe_test PRIVATE AIWATCH_MENU_PREVIEW=1)
add_executable(screen_idle_test EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/screen_idle_test.c"
    display_port.c
    screen_idle.c
    ../ui/components/p6_art.c
    ../ui/screens/watchface.c
)

add_executable(motion_screen_test EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/motion_screen_test.c"
    ../ui/components/p6_controls.c
    ../ui/screens/motion_screen.c
    ../ui/components/p6_art.c
)

add_executable(heart_rate_screen_test EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/heart_rate_screen_test.c"
    ../ui/components/p6_controls.c
    ../ui/components/health_history.c
    health_readout.c
    ../ui/screens/heart_rate_screen.c
    ../ui/components/p6_art.c
)

add_executable(stats_screen_test EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/stats_screen_test.c"
    ../ui/components/health_history.c
    ../ui/components/p6_controls.c
    ../ui/components/p6_art.c
    ../ui/components/pager.c
    ../ui/screens/stats_screen.c
    ../services/statistics/statistics_service.c
)

foreach(test_target IN ITEMS display_swipe_test screen_idle_test motion_screen_test heart_rate_screen_test stats_screen_test)
    set_target_properties(${test_target} PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
    )
    target_include_directories(${test_target} PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_compile_options(${test_target} PRIVATE -Wall -Wextra)
    target_link_libraries(${test_target} PRIVATE lvgl::lvgl m)
endforeach()

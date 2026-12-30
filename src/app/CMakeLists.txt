find_package(Threads REQUIRED)

option(AIWATCH_PROFILE "Collect display timing on the UI thread" OFF)
if(AIWATCH_PROFILE)
    target_sources(aiwatch_ui PRIVATE display_profile.c)
    target_compile_definitions(aiwatch_ui PRIVATE AIWATCH_PROFILE=1)
endif()

target_sources(aiwatch_ui PRIVATE
    app.c
    data_manager.c
    alarm_manager.c
    display_port.c
    heart_rate_round.c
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
    ../ui/screens/apps_screen.c
    ../ui/screens/stats_screen.c
    ../ui/components/clock_controls.c
    ../ui/components/pager.c
    ../services/statistics/statistics_service.c
)
set_target_properties(display_swipe_test PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
target_include_directories(display_swipe_test PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_options(display_swipe_test PRIVATE -Wall -Wextra)
target_link_libraries(display_swipe_test PRIVATE lvgl::lvgl m)

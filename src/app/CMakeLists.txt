find_package(Threads REQUIRED)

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

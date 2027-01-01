# 优先使用系统开发包。板上仅有运行库时可使用同版本的本地头文件。
find_path(SQLite3_INCLUDE_DIR NAMES sqlite3.h PATHS "${PROJECT_SOURCE_DIR}/build/sqlite-headers")
find_library(SQLite3_LIBRARY NAMES sqlite3 libsqlite3.so.0)
find_package(SQLite3 3.24 REQUIRED)

target_sources(aiwatch_ui PRIVATE
    alarm/alarm_service.c
    audio/audio_capture.c
    audio/audio_playback.c
    audio/audio_volume.c
    audio/audio_wav.c
    blood_oxygen/blood_oxygen_service.c
    blood_oxygen/blood_oxygen_reference.c
    blood_oxygen/rd117/algorithm.c
    heart_rate/heart_rate_service.c
    motion/motion_service.c
    qa/qa_service.c
    statistics/statistics_service.c
    storage/storage_service.c
    stopwatch/stopwatch_service.c
    system/system_metrics.c
    time/time_service.c
    timer/timer_service.c
    tts/tts_service.c
)
target_link_libraries(aiwatch_ui PRIVATE m SQLite::SQLite3)

find_package(Threads REQUIRED)
add_executable(storage_test EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/storage_service_test.c"
    "${PROJECT_SOURCE_DIR}/src/app/data_manager.c"
    storage/storage_service.c
    statistics/statistics_service.c
)
set_target_properties(storage_test PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
target_include_directories(storage_test PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_options(storage_test PRIVATE -Wall -Wextra)
target_link_libraries(storage_test PRIVATE SQLite::SQLite3 Threads::Threads)

add_executable(system_test EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/system_test.c"
    "${PROJECT_SOURCE_DIR}/src/app/system_monitor.c"
    system/system_metrics.c
)
set_target_properties(system_test PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
target_include_directories(system_test PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_options(system_test PRIVATE -Wall -Wextra)
target_link_libraries(system_test PRIVATE Threads::Threads)

set(AIWATCH_VOSK_DIR "" CACHE PATH "Directory containing vosk_api.h and libvosk.so")

# 配置了 Vosk 库目录时，把离线转写服务编入 aiwatch_ui。
if(AIWATCH_VOSK_DIR)
    if(NOT EXISTS "${AIWATCH_VOSK_DIR}/vosk_api.h" OR
       NOT EXISTS "${AIWATCH_VOSK_DIR}/libvosk.so")
        message(FATAL_ERROR "AIWATCH_VOSK_DIR must contain vosk_api.h and libvosk.so")
    endif()

    pkg_check_modules(JSON_C REQUIRED IMPORTED_TARGET json-c)

    add_library(Vosk::Vosk SHARED IMPORTED)
    set_target_properties(Vosk::Vosk PROPERTIES
        IMPORTED_LOCATION "${AIWATCH_VOSK_DIR}/libvosk.so"
        IMPORTED_NO_SONAME TRUE
        INTERFACE_INCLUDE_DIRECTORIES "${AIWATCH_VOSK_DIR}"
    )
    target_sources(aiwatch_ui PRIVATE asr/asr_service.c)
    target_compile_definitions(aiwatch_ui PRIVATE AIWATCH_HAVE_VOSK=1)
    target_link_libraries(aiwatch_ui PRIVATE Vosk::Vosk PkgConfig::JSON_C)
endif()

# 仅由 P6.2 独立检查构建，不链接到开机程序。
add_executable(p62_demo EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/p62_demo.c"
    storage/storage_service.c
    statistics/statistics_service.c
)
set_target_properties(p62_demo PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
target_include_directories(p62_demo PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_options(p62_demo PRIVATE -Wall -Wextra)
target_link_libraries(p62_demo PRIVATE SQLite::SQLite3)

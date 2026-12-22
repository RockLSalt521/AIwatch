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
    stopwatch/stopwatch_service.c
    time/time_service.c
    timer/timer_service.c
    tts/tts_service.c
)
target_link_libraries(aiwatch_ui PRIVATE m)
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

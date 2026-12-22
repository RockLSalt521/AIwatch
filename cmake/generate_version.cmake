# 每次构建都从源码目录读取版本，避免切换提交后继续使用配置阶段的旧值。
set(revision "unknown")
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../.git")
    find_program(GIT_EXECUTABLE git REQUIRED)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short=7 HEAD
        OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" --no-optional-locks status --porcelain --untracked-files=normal
        OUTPUT_VARIABLE changes
        COMMAND_ERROR_IS_FATAL ANY
    )
    if(NOT changes STREQUAL "")
        string(APPEND revision "-dirty")
    endif()
endif()

# 日期和时间取自同一时刻，Info 与命令行共用这份头文件。
string(TIMESTAMP built "%Y-%m-%d %H:%M:%S")
string(SUBSTRING "${built}" 0 10 build_date)
string(SUBSTRING "${built}" 11 8 build_time)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")
file(CONFIGURE OUTPUT "${OUTPUT_DIR}/aiwatch_version.h" CONTENT [=[
#ifndef AIWATCH_VERSION_H
#define AIWATCH_VERSION_H

#define AIWATCH_GIT_VERSION "@revision@"
#define AIWATCH_BUILD_DATE "@build_date@"
#define AIWATCH_BUILD_TIME "@build_time@"

#endif
]=] @ONLY)

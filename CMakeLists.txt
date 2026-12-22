cmake_minimum_required(VERSION 3.21)
project(AIWatch LANGUAGES C CXX ASM)

add_executable(aiwatch src/main.c)

set_target_properties(aiwatch PROPERTIES
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

target_compile_options(aiwatch PRIVATE -Wall -Wextra)

include(FetchContent)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h"
    CACHE PATH "AIWatch LVGL configuration")
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "Build LVGL examples")
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "Build LVGL demos")
set(CONFIG_LV_USE_THORVG OFF CACHE BOOL "Enable LVGL vector rendering")

FetchContent_Declare(lvgl
    URL https://github.com/lvgl/lvgl/releases/download/v9.6.0/lvgl-v9.6.0-lite.zip
    URL_HASH SHA256=3cbb7ddbedeb1672ad04908afe8ae290561d625d9307ea6a875d3863dae348ae
)
set(CONFIG_LV_USE_FREETYPE ON CACHE BOOL "Enable LVGL FreeType support")
FetchContent_MakeAvailable(lvgl)
target_compile_definitions(lvgl PUBLIC
    CONFIG_LV_USE_FREETYPE=$<BOOL:${CONFIG_LV_USE_FREETYPE}>
)

add_executable(aiwatch_ui src/lcd.c)
target_include_directories(aiwatch_ui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

# 仅构建 aiwatch_ui 时生成版本，确保并行编译前头文件已经就绪。
set(AIWATCH_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
add_custom_target(aiwatch_version
    COMMAND "${CMAKE_COMMAND}" "-DOUTPUT_DIR=${AIWATCH_GENERATED_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/generate_version.cmake"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    BYPRODUCTS "${AIWATCH_GENERATED_DIR}/aiwatch_version.h"
    VERBATIM
)
add_dependencies(aiwatch_ui aiwatch_version)
target_include_directories(aiwatch_ui PRIVATE "${AIWATCH_GENERATED_DIR}")

find_package(PkgConfig REQUIRED)

add_subdirectory(src/app)
add_subdirectory(src/services)
add_subdirectory(src/drivers)
add_subdirectory(src/ui)

set_target_properties(aiwatch_ui PROPERTIES
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

target_compile_options(aiwatch_ui PRIVATE -Wall -Wextra)
find_package(ALSA REQUIRED)
pkg_check_modules(SNDFILE REQUIRED IMPORTED_TARGET sndfile)

target_link_libraries(aiwatch_ui PRIVATE
    lvgl::lvgl
    wiringPi
    ALSA::ALSA
    PkgConfig::SNDFILE
)
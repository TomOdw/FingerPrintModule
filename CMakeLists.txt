# CMakeLists.txt — Root build file for the FingerPrintModule (fpm)
#
# Defines the fpm static library from src/ and, when fpm is the top-level
# project, also builds the interactive test application in test/.
#
# Build instructions:
#   mkdir build && cd build
#   cmake ..
#   cmake --build .
#
# To select a different sensor driver (default: r503):
#   cmake .. -DFPM_SENSOR=r503

cmake_minimum_required(VERSION 3.14)

project(fpm C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ── Sensor selection ──────────────────────────────────────────────────────────

set(FPM_SENSOR "r503" CACHE STRING "Sensor driver to compile (currently only r503)")

if(FPM_SENSOR STREQUAL "r503")
  add_subdirectory(sub/r503)
  set(FPM_SENSOR_SRC src/sensor_driver_r503.c)
  set(FPM_SENSOR_LIB r503)
else()
  message(FATAL_ERROR "Unknown FPM_SENSOR value: '${FPM_SENSOR}'. Supported: r503")
endif()

# ── fpm library ───────────────────────────────────────────────────────────────

add_library(fpm STATIC
  src/fpm.c
  ${FPM_SENSOR_SRC}
)

target_include_directories(fpm PUBLIC src)
target_link_libraries(fpm PRIVATE ${FPM_SENSOR_LIB})
target_compile_options(fpm PRIVATE -Wall -Wextra -Wpedantic)

# ── Test application (only when fpm is the top-level project) ─────────────────

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
  add_subdirectory(test)
endif()

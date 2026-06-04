# CMakeLists.txt — Test application for the FingerPrint Module (fpm) library
#
# Builds an interactive CLI executable that lets the tester exercise all
# fpm library operations against a real GROW R503 sensor connected over UART.
#
# Usage:
#   ./fpm_test [serial-port]
#   e.g. ./fpm_test /dev/ttyUSB0

add_executable(fpm_test
  main.c
)

target_link_libraries(fpm_test PRIVATE fpm)
target_compile_options(fpm_test PRIVATE -Wall -Wextra -Wpedantic)

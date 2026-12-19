cmake_minimum_required(VERSION 3.16) # the Pi's Raspbian Buster has 3.16

# CMake 4 no longer picks a macOS SDK by default. The compiler shim finds one
# on its own, but tools reading compile_commands.json (clang-tidy in the
# pre-push hook) need it spelled out, or they can't find the standard headers.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin" AND NOT DEFINED CMAKE_OSX_SYSROOT)
    set(CMAKE_OSX_SYSROOT macosx CACHE STRING "The macOS SDK")
endif()

# gina -- tools for the Goat Story Gina Smart coffee maker.
#
# gina-console is a full-screen terminal brew display: live weight from the
# Gina over Bluetooth, a brew timer, a colour against the target, and brew
# profiles. It is built the way the bullet roasting console is, on that
# repo's termio and textkit libraries.
project(gina LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()
add_subdirectory(console)
add_subdirectory(scale/tests/host) # the scale's weighing, tested on the host

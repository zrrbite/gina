cmake_minimum_required(VERSION 3.20)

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

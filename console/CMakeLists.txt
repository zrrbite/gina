# gina-console and the brewing core under it.
#
#   core/  gina_core: the brewing logic, plain C++17 with no OS dependencies,
#          so it can move into the STM32 display's firmware unchanged.

# -- the core --------------------------------------------------------------------
add_library(gina_core STATIC
    core/src/decode.cpp
    core/src/deglitch.cpp
    core/src/session.cpp
    core/src/zone.cpp
    core/src/profile.cpp
    core/src/settings.cpp
    core/src/command.cpp
    core/src/capture.cpp
)
target_include_directories(gina_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core/include)
target_compile_options(gina_core PRIVATE -Wall -Wextra)

foreach(suite decode deglitch session zone profile settings command capture)
    add_executable(gina-test-${suite} core/tests/test_${suite}.cpp)
    target_compile_options(gina-test-${suite} PRIVATE -Wall -Wextra)
    target_link_libraries(gina-test-${suite} PRIVATE gina_core)
    add_test(NAME core_${suite} COMMAND gina-test-${suite})
endforeach()

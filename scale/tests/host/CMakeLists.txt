# The scale's pure logic (scale/src: the weighing, the frame), tested on the
# host like gina's core. These files have no Zephyr headers, so the same
# sources build here and in the firmware.

set(SCALE_SRC ${CMAKE_SOURCE_DIR}/scale/src)

add_library(scale_logic STATIC
    ${SCALE_SRC}/weigh.c
    ${SCALE_SRC}/frame.c
)
target_include_directories(scale_logic PUBLIC ${SCALE_SRC})
set_target_properties(scale_logic PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_compile_options(scale_logic PRIVATE -Wall -Wextra)

foreach(suite weigh frame)
    add_executable(scale-test-${suite} test_${suite}.c)
    set_target_properties(scale-test-${suite} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    target_compile_options(scale-test-${suite} PRIVATE -Wall -Wextra)
    target_link_libraries(scale-test-${suite} PRIVATE scale_logic m)
    add_test(NAME scale_${suite} COMMAND scale-test-${suite})
endforeach()

# gina-console and the brewing core under it.
#
#   core/  gina_core: the brewing logic, plain C++17 with no OS dependencies,
#          so it can move into the STM32 display's firmware unchanged.
#   app/   gina-console: the terminal, the Bluetooth link, the screens.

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
    core/src/idle.cpp
    core/src/sleep.cpp
    core/src/tap.cpp
    core/src/history.cpp
    core/src/battery.cpp
    core/src/pourgoal.cpp
    core/src/scales.cpp
    core/src/pourstart.cpp
    core/src/guide.cpp
    core/src/recipe.cpp
    core/src/calibration.cpp
    core/src/hold.cpp
    core/src/nearby.cpp
    core/src/live.cpp
)
target_include_directories(gina_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core/include)
target_compile_options(gina_core PRIVATE -Wall -Wextra)

foreach(suite battery scales decode deglitch session zone profile settings command capture idle sleep tap history pourgoal pourstart guide recipe calibration hold nearby live)
    add_executable(gina-test-${suite} core/tests/test_${suite}.cpp)
    target_compile_options(gina-test-${suite} PRIVATE -Wall -Wextra)
    target_link_libraries(gina-test-${suite} PRIVATE gina_core)
    add_test(NAME core_${suite} COMMAND gina-test-${suite})
endforeach()

# -- the kitchen ------------------------------------------------------------------
# kitchen_core: what the console does that isn't coffee: the timers, the
# recipes (sourdough, pizza), the music, the weather and the proofing box. Plain C++17, tested the same way.
add_library(kitchen_core STATIC
    kitchen/src/timers.cpp
    kitchen/src/timerlog.cpp
    kitchen/src/inbox.cpp
    kitchen/src/ntfy.cpp
    kitchen/src/recipe.cpp
    kitchen/src/sourdough.cpp
    kitchen/src/pizza.cpp
    kitchen/src/voice.cpp
    kitchen/src/music.cpp
    kitchen/src/ask.cpp
    kitchen/src/weather.cpp
    kitchen/src/proofing.cpp
    kitchen/src/doughs.cpp
)
target_include_directories(kitchen_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/kitchen/include)
target_compile_options(kitchen_core PRIVATE -Wall -Wextra)

foreach(suite timers timerlog inbox ntfy recipe sourdough pizza voice music weather proofing doughs)
    add_executable(kitchen-test-${suite} kitchen/tests/test_${suite}.cpp)
    target_compile_options(kitchen-test-${suite} PRIVATE -Wall -Wextra)
    target_include_directories(kitchen-test-${suite} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core/tests)
    target_link_libraries(kitchen-test-${suite} PRIVATE kitchen_core)
    add_test(NAME kitchen_${suite} COMMAND kitchen-test-${suite})
endforeach()

# The iPhone app's way into the kitchen (ios/GinaKit): compiled here too, so a
# change to the kitchen that would break the app shows at once.
add_library(ios_ckitchen OBJECT ${PROJECT_SOURCE_DIR}/ios/GinaKit/Sources/CKitchen/ckitchen.cpp)
target_include_directories(ios_ckitchen PRIVATE
    ${PROJECT_SOURCE_DIR}/ios/GinaKit/Sources/CKitchen/include)
target_compile_options(ios_ckitchen PRIVATE -Wall -Wextra)
target_link_libraries(ios_ckitchen PRIVATE kitchen_core)
add_library(ios_cbrew OBJECT ${PROJECT_SOURCE_DIR}/ios/GinaKit/Sources/CBrew/cbrew.cpp)
target_include_directories(ios_cbrew PRIVATE
    ${PROJECT_SOURCE_DIR}/ios/GinaKit/Sources/CBrew/include)
target_compile_options(ios_cbrew PRIVATE -Wall -Wextra)
target_link_libraries(ios_cbrew PRIVATE gina_core)

# -- the Python tools' own checks ------------------------------------------------
# Each tool the console runs has a --selftest: fakes for the speakers, the
# weather service and the proofing box, nothing played and nobody asked.
find_package(Python3 3.7 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    foreach(tool sonos_chime sonos_music weather proofing timer_page doughs)
        add_test(NAME tools_${tool}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/${tool}.py --selftest)
        set_tests_properties(tools_${tool} PROPERTIES
            ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1" TIMEOUT 60)
    endforeach()
    # It times itself, so not beside others.
    set_tests_properties(tools_sonos_chime PROPERTIES RUN_SERIAL TRUE)
else()
    message(STATUS "No Python 3.7 or later: the tools' self-tests are left out")
endif()

# -- without the console ---------------------------------------------------------
# What is above needs nothing but a compiler and Python, so GitHub can check it
# (.github/workflows/tests.yml). The console and its suites need bullet-ble.
option(GINA_CONSOLE "Build gina-console, which needs a bullet-ble checkout" ON)
if(NOT GINA_CONSOLE)
    message(STATUS "Without gina-console: the core, the kitchen and the tools' self-tests only")
    return()
endif()

# -- termio and textkit, from a local bullet-ble checkout ------------------------
# They live in the private bullet-ble repo. Building them from its working tree
# keeps their source out of this public one; whether they get their own public
# repos is still open. Only the library sources are compiled, not their suites.
set(GINA_BULLET_DIR "${CMAKE_SOURCE_DIR}/../bullet-ble.git" CACHE PATH
    "A bullet-ble checkout, for its termio and textkit libraries")
if(NOT EXISTS "${GINA_BULLET_DIR}/term/include/termio/term.hpp")
    message(FATAL_ERROR
        "gina-console needs termio and textkit from bullet-ble, looked in "
        "${GINA_BULLET_DIR}. Set -DGINA_BULLET_DIR=<path to bullet-ble>.")
endif()

add_library(gina_termio STATIC
    ${GINA_BULLET_DIR}/term/src/present.cpp
    ${GINA_BULLET_DIR}/term/src/io.cpp
    ${GINA_BULLET_DIR}/term/src/term.cpp
)
target_include_directories(gina_termio PUBLIC ${GINA_BULLET_DIR}/term/include)
if(NOT APPLE)
    # glibc's struct termio collides with termio's namespace; see the shim.
    set_source_files_properties(${GINA_BULLET_DIR}/term/src/term.cpp PROPERTIES
        COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/app/linux/termio_glibc_shim.h")
endif()

add_library(gina_textkit STATIC
    ${GINA_BULLET_DIR}/text/src/row.cpp
    ${GINA_BULLET_DIR}/text/src/panel.cpp
    ${GINA_BULLET_DIR}/text/src/figures.cpp
    ${GINA_BULLET_DIR}/text/src/keys.cpp
)
target_include_directories(gina_textkit PUBLIC ${GINA_BULLET_DIR}/text/include)

# -- the screens: pure, so they get tests ----------------------------------------
add_library(gina_screen STATIC
    app/screen.cpp
    app/catchgame.cpp
    app/huge.cpp
    app/fireworks.cpp
    app/newyear.cpp
    app/saver.cpp
    app/mouse.cpp
    app/keyinput.cpp
    app/roll.cpp
    app/savefile.cpp
    app/backlight.cpp
    app/touchscreen.cpp
)
target_include_directories(gina_screen PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_compile_options(gina_screen PRIVATE -Wall -Wextra)
target_link_libraries(gina_screen PUBLIC gina_core kitchen_core gina_textkit)

# The Attribute Protocol, for the Linux Bluetooth link: pure, so tested anywhere.
add_library(gina_att STATIC app/att.cpp app/adv.cpp app/links.cpp)
target_include_directories(gina_att PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_compile_options(gina_att PRIVATE -Wall -Wextra)
add_executable(gina-test-att app/tests/test_att.cpp)
target_compile_options(gina-test-att PRIVATE -Wall -Wextra)
target_link_libraries(gina-test-att PRIVATE gina_att)
add_test(NAME app_att COMMAND gina-test-att)
add_executable(gina-test-adv app/tests/test_adv.cpp)
target_compile_options(gina-test-adv PRIVATE -Wall -Wextra)
target_link_libraries(gina-test-adv PRIVATE gina_att)
add_test(NAME app_adv COMMAND gina-test-adv)
add_executable(gina-test-links app/tests/test_links.cpp)
target_compile_options(gina-test-links PRIVATE -Wall -Wextra)
target_link_libraries(gina-test-links PRIVATE gina_att)
add_test(NAME app_links COMMAND gina-test-links)

foreach(suite screen mouse keyinput roll savefile backlight huge fireworks saver catchgame newyear)
    add_executable(gina-test-${suite} app/tests/test_${suite}.cpp)
    target_compile_options(gina-test-${suite} PRIVATE -Wall -Wextra)
    target_link_libraries(gina-test-${suite} PRIVATE gina_screen)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
        target_link_libraries(gina-test-${suite} PRIVATE stdc++fs)
    endif()
    add_test(NAME app_${suite} COMMAND gina-test-${suite})
endforeach()

# -- gina-console ----------------------------------------------------------------
find_package(Threads REQUIRED)
add_executable(gina-console
    app/main.cpp
    app/demo_source.cpp
    app/replay_source.cpp
)
target_compile_options(gina-console PRIVATE -Wall -Wextra)
# Where tools/sonos_chime.py is, for the chime when a timer ends.
target_compile_definitions(gina-console PRIVATE GINA_TOOLS_DIR="${PROJECT_SOURCE_DIR}/tools")
target_link_libraries(gina-console PRIVATE gina_screen gina_termio)
# std::filesystem lives in a separate library before GCC 9 (the Pi has 8.3).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
    target_link_libraries(gina-console PRIVATE stdc++fs)
endif()

if(NOT APPLE)
    # Linux: GATT over an L2CAP socket, needing only the kernel's Bluetooth
    # headers (libbluetooth-dev's), not BlueZ's D-Bus API.
    target_sources(gina-console PRIVATE app/ble_source_linux.cpp)
    target_link_libraries(gina-console PRIVATE gina_att Threads::Threads)
    return()
endif()

target_sources(gina-console PRIVATE app/ble_source_mac.mm)
set_source_files_properties(app/ble_source_mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
target_link_libraries(gina-console PRIVATE "-framework Foundation" "-framework CoreBluetooth")

# macOS kills (SIGABRT) any process that touches CoreBluetooth without saying
# why. A command-line tool has no bundle, so the reason is embedded in the
# executable itself. Same fix as bullet-ble's.
set(GINA_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/app/Info.plist")
target_link_options(gina-console PRIVATE "-Wl,-sectcreate,__TEXT,__info_plist,${GINA_INFO_PLIST}")
set_property(TARGET gina-console APPEND PROPERTY LINK_DEPENDS "${GINA_INFO_PLIST}")

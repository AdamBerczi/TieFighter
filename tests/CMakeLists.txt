cmake_minimum_required(VERSION 3.23)
project(opentie_input_tests C)
enable_testing()
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
add_executable(flight_controls_test
    flight_controls_test.c
    headless_stubs.c
    ${ROOT}/src/tie_runtime/input/keyboard_flight.c
    ${ROOT}/src/tie_runtime/input/keyboard_mapping.c
    ${ROOT}/src/tie_runtime/input/actions.c
    ${ROOT}/src/tie_runtime/input/mouse_flight.c
    ${ROOT}/src/tie_runtime/input/input.c
    ${ROOT}/src/tie_runtime/hooks/axis_input.c
    ${ROOT}/src/tie_runtime/runtime/replay_format.c
    ${ROOT}/src/tie/feinput.c)
target_include_directories(flight_controls_test PRIVATE
    ${ROOT}/src ${ROOT}/aeron/include ${ROOT}/src/landru/include ${ROOT}/src/imuse/include)
target_compile_definitions(flight_controls_test PRIVATE TIE_MODERN)
set_target_properties(flight_controls_test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(NOT MSVC)
    target_compile_options(flight_controls_test PRIVATE -Wall -Wextra -UNDEBUG -ffunction-sections -fdata-sections)
    if(APPLE)
        target_link_options(flight_controls_test PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(flight_controls_test PRIVATE -Wl,--gc-sections)
        target_link_libraries(flight_controls_test PRIVATE m)
    endif()
else()
    target_compile_options(flight_controls_test PRIVATE /UNDEBUG /Gy /Gw)
    target_link_options(flight_controls_test PRIVATE /OPT:REF)
endif()
add_test(NAME flight_controls COMMAND flight_controls_test)

add_executable(keyboard_capture_test keyboard_capture_test.c)
target_include_directories(keyboard_capture_test PRIVATE ${ROOT}/aeron/include)
set_target_properties(keyboard_capture_test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(MSVC)
    target_compile_options(keyboard_capture_test PRIVATE /UNDEBUG /Gy /Gw)
    target_link_options(keyboard_capture_test PRIVATE /OPT:REF)
else()
    target_compile_options(keyboard_capture_test PRIVATE -Wall -Wextra -UNDEBUG -ffunction-sections -fdata-sections)
    if(APPLE)
        target_link_options(keyboard_capture_test PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(keyboard_capture_test PRIVATE -Wl,--gc-sections)
    endif()
endif()
add_test(NAME keyboard_capture COMMAND keyboard_capture_test)

add_executable(quicksave_file_test quicksave_file_test.c
    ${ROOT}/src/tie_runtime/storage/quicksave_file.c)
target_include_directories(quicksave_file_test PRIVATE ${ROOT}/src)

add_executable(quicksave_runtime_test quicksave_runtime_test.c
    ${ROOT}/src/landru/memhdl.c
    ${ROOT}/src/tie_runtime/runtime/quicksave.c
    ${ROOT}/src/tie_runtime/storage/quicksave_file.c
    ${ROOT}/src/tie_runtime/storage/mission_records.c
    ${ROOT}/src/tie_runtime/timing/flight_checkpoint.c)
target_include_directories(quicksave_runtime_test PRIVATE
    ${ROOT}/src ${ROOT}/aeron/include ${ROOT}/src/landru/include ${ROOT}/src/imuse/include)
target_compile_definitions(quicksave_runtime_test PRIVATE TIE_MODERN)
foreach(test_target quicksave_file_test quicksave_runtime_test)
    set_target_properties(${test_target} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    if(MSVC)
        target_compile_options(${test_target} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${test_target} PRIVATE -Wall -Wextra -UNDEBUG)
    endif()
endforeach()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/save-test-data")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/save-restart-test-data")
add_test(NAME quicksave_file COMMAND quicksave_file_test)
add_test(NAME quicksave_write COMMAND quicksave_runtime_test write)
add_test(NAME quicksave_restart_resume COMMAND quicksave_runtime_test read)
add_test(NAME quicksave_mission_restart COMMAND quicksave_runtime_test restart)
set_tests_properties(quicksave_mission_restart PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/save-restart-test-data")
set_tests_properties(quicksave_write PROPERTIES FIXTURES_SETUP quicksave_disk)
set_tests_properties(quicksave_restart_resume PROPERTIES FIXTURES_REQUIRED quicksave_disk)
set_tests_properties(quicksave_write quicksave_restart_resume PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/save-test-data")

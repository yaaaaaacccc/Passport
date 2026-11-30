cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(ontime-commute)

# IDF registers the bin step with a deferred call. Defer ours too so it
# runs after ontime-commute.bin exists and can print the factory remainder.
function(_ontime_factory_report)
    add_custom_command(
        TARGET ${CMAKE_PROJECT_NAME}.elf POST_BUILD
        COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/print_factory_fit.py
                ${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin
        COMMENT "Factory partition remaining space"
        VERBATIM
    )
endfunction()
cmake_language(DEFER CALL _ontime_factory_report)

cmake_minimum_required(VERSION 3.19)
project(pipeline_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_FLAGS   "${CMAKE_C_FLAGS}   -g -fsanitize=address,undefined")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=address,undefined")

# ---------------------------------------------------------------------------
# 1. Bring in the Check unit-test framework
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
        check
        GIT_REPOSITORY  https://github.com/libcheck/check.git
        GIT_TAG         0.15.2          #   (mid-2025)
)
FetchContent_MakeAvailable(check)

enable_testing()

# ---------------------------------------------------------------------------
# 2. Common/static library shared by plug-ins *and* the unit-tests
# ---------------------------------------------------------------------------
add_library(plugin_core STATIC
        plugins/plugin_common.c
        plugins/sync/monitor.c
        plugins/sync/consumer_producer.c)

# It will also be linked into shared libraries, so make it PIC
set_target_properties(plugin_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Everybody needs the headers that live inside the repo itself
target_include_directories(plugin_core
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(plugin_core PUBLIC pthread)

# ---------------------------------------------------------------------------
# 3. Build each plug-in as “output/<name>.so” (MODULE → .so on macOS too)
# ---------------------------------------------------------------------------
function(add_plugin name)
    add_library(${name} MODULE plugins/${name}.c)
    target_link_libraries(${name} PRIVATE plugin_core pthread)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    set_target_properties(${name} PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/output
            PREFIX ""  SUFFIX ".so")
endfunction()

add_plugin(logger)
add_plugin(expander)
add_plugin(flipper)
add_plugin(rotator)
add_plugin(typewriter)

add_plugin(uppercaser)

# ---------------------------------------------------------------------------
# 4. Host executable (needed by test_pipeline_integration)
# ---------------------------------------------------------------------------
# main.c lives one directory up from this testing CMakeLists; adjust if you
# copied it elsewhere.
add_executable(analyzer main.c)

# We share all support code with the plug‑ins
target_link_libraries(analyzer
        PRIVATE
        plugin_core               # queue / monitor / printer
        dl pthread)


target_include_directories(analyzer
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/..)    # helpers/ and plugins/ headers

# Place the binary where the integration test expects it: ./output/analyzer
set_target_properties(analyzer PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/output)

# Ensure the .so plug‑ins are built first so `analyzer` can dlopen() them
add_dependencies(analyzer
        logger uppercaser rotator flipper expander typewriter)

# ---------------------------------------------------------------------------
# 4. One test executable per *.c file under tests/
# ---------------------------------------------------------------------------
file(GLOB TEST_SOURCES tests/*.c)

foreach(src ${TEST_SOURCES})
    get_filename_component(test_name ${src} NAME_WE)
    add_executable(${test_name} ${src})
    target_link_libraries(${test_name}
            PRIVATE check plugin_core pthread dl)
    target_include_directories(${test_name}
            PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME ${test_name} COMMAND ${test_name} -q)
endforeach()



# ---------------------------------------------------------------------------
# 5. Sanitizers (optional but recommended)
# ---------------------------------------------------------------------------
option(USE_SANITIZER "Enable Address/Thread sanitizers" ON)

if(USE_SANITIZER AND (CMAKE_C_COMPILER_ID MATCHES "Clang|GNU"))
    add_compile_options(-fsanitize=address -g)
    add_link_options   (-fsanitize=address)
endif()

# ---------------------------------------------------------------------------
# Default build type = Debug if none given
# ---------------------------------------------------------------------------
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

file(TOUCH "${CMAKE_BINARY_DIR}/analyzer.log")


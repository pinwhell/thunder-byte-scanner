cmake_minimum_required(VERSION 3.16)

project(thunder_byte_scanner LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TBS_BUILD_SHARED "Build shared library for FFI bindings" ON)
option(TBS_BUILD_TESTS "Build unit and integration tests" ON)
option(TBS_BUILD_EXAMPLES "Build example programs" ON)
option(TBS_BUILD_BENCHMARKS "Build benchmark programs" ON)

set(TBS_SOURCES
    src/core/tbs_scanner.c
    src/core/tbs_target.c
    src/core/tbs_scan.c
    src/core/tbs_status.c
    src/pattern/tbs_parser.c
    src/pattern/tbs_pattern.c
    src/pattern/tbs_normalize.c
    src/pattern/tbs_classify.c
    src/engine/tbs_engine.c
    src/engine/tbs_scheduler.c
    src/engine/tbs_filter.c
    src/engine/tbs_verify.c
    src/engine/tbs_match.c
    src/backend/tbs_backend.c
    src/backend/tbs_cpu.c
    src/backend/tbs_scalar.c
    src/backend/tbs_sse42.c
    src/backend/tbs_avx2.c
    src/backend/tbs_avx512.c
    src/memory/tbs_memory.c
    src/memory/tbs_buffer.c
)

add_library(tbs STATIC ${TBS_SOURCES})
add_library(tbs::tbs ALIAS tbs)

target_include_directories(tbs
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/internal
)

if(MSVC)
    target_compile_options(tbs PRIVATE /W4)
else()
    target_compile_options(tbs PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(TBS_BUILD_SHARED)
    add_library(tbs_shared SHARED ${TBS_SOURCES})
    add_library(tbs::shared ALIAS tbs_shared)

    set_target_properties(tbs_shared PROPERTIES
        OUTPUT_NAME thunder_byte_scanner
    )

    target_compile_definitions(tbs_shared PRIVATE TBS_BUILDING_SHARED)

    target_include_directories(tbs_shared
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include>
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src/internal
    )

    if(MSVC)
        target_compile_options(tbs_shared PRIVATE /W4)
    else()
        target_compile_options(tbs_shared PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|i[3-6]86|x86)$")
    if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
        set_source_files_properties(src/backend/tbs_avx2.c PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
        set_source_files_properties(src/backend/tbs_avx512.c PROPERTIES COMPILE_OPTIONS "/arch:AVX512")
    else()
        set_source_files_properties(src/backend/tbs_sse42.c PROPERTIES COMPILE_OPTIONS "-msse4.2")
        set_source_files_properties(src/backend/tbs_avx2.c PROPERTIES COMPILE_OPTIONS "-mavx2")
        set_source_files_properties(src/backend/tbs_avx512.c PROPERTIES COMPILE_OPTIONS "-mavx512f;-mavx512bw")
    endif()
endif()

if(TBS_BUILD_EXAMPLES)
    add_executable(tbs_example examples/example.c)
    target_link_libraries(tbs_example PRIVATE tbs::tbs)

    add_executable(tbs_example_cpp examples/example_cpp.cpp)
    target_link_libraries(tbs_example_cpp PRIVATE tbs::tbs)
    if(MSVC)
        target_compile_options(tbs_example_cpp PRIVATE /W4)
    else()
        target_compile_options(tbs_example_cpp PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(TBS_BUILD_TESTS)
    enable_testing()

    set(TBS_TEST_NAMES
        test_parser
        test_patterns
        test_regions
        test_scalar
        test_simd
        test_matches
        test_backends
        test_memory
        test_api
    )

    foreach(test_name IN LISTS TBS_TEST_NAMES)
        add_executable(${test_name} tests/${test_name}.c)
        target_link_libraries(${test_name} PRIVATE tbs::tbs)
        target_include_directories(${test_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/internal)
        if(MSVC)
            target_compile_options(${test_name} PRIVATE /W4)
        else()
            target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
        add_test(NAME ${test_name} COMMAND ${test_name})
    endforeach()

    add_executable(test_cpp tests/test_cpp.cpp)
    target_link_libraries(test_cpp PRIVATE tbs::tbs)
    if(MSVC)
        target_compile_options(test_cpp PRIVATE /W4)
    else()
        target_compile_options(test_cpp PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME test_cpp COMMAND test_cpp)
endif()

if(TBS_BUILD_BENCHMARKS)
    set(TBS_BENCH_NAMES
        benchmark_single
        benchmark_multi
        benchmark_regions
        benchmark_backends
    )

    foreach(bench_name IN LISTS TBS_BENCH_NAMES)
        add_executable(${bench_name} benchmarks/${bench_name}.c)
        target_link_libraries(${bench_name} PRIVATE tbs::tbs)
        if(MSVC)
            target_compile_options(${bench_name} PRIVATE /W4)
        else()
            target_compile_options(${bench_name} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endforeach()
endif()

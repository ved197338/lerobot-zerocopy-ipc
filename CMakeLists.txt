cmake_minimum_required(VERSION 3.20)
project(lerobot_zerocopy_ipc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(BUILD_PYTHON_BINDINGS "Build pybind11 Python extension" ON)
option(BUILD_TESTS "Build C++ unit tests" ON)
option(BUILD_BENCHMARKS "Build C++ microbenchmarks" ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    add_compile_options(-Wall -Wextra -Wpedantic -O3 -ffast-math)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        add_compile_options(-march=native)
    endif()
endif()

include_directories(include)

file(GLOB IPC_SOURCES
    src/stats.cpp
    src/memory_map.cpp
    src/sync_primitive.cpp
    src/ring_buffer.cpp
    src/publisher.cpp
    src/subscriber.cpp
    src/channel_manager.cpp
)

add_library(lerobot_ipc_core STATIC ${IPC_SOURCES})
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(lerobot_ipc_core PUBLIC pthread rt)
else()
    target_link_libraries(lerobot_ipc_core PUBLIC pthread)
endif()

if(BUILD_PYTHON_BINDINGS)
    find_package(Python 3.8 COMPONENTS Interpreter Development REQUIRED)
    execute_process(
        COMMAND "${Python_EXECUTABLE}" -m pybind11 --cmake
        OUTPUT_VARIABLE pybind11_DIR
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(pybind11_DIR)
        list(APPEND CMAKE_PREFIX_PATH "${pybind11_DIR}")
    endif()

    find_package(pybind11 CONFIG QUIET)
    if(NOT pybind11_FOUND)
        execute_process(
            COMMAND "${Python_EXECUTABLE}" -c "import pybind11; print(pybind11.get_cmake_dir())"
            OUTPUT_VARIABLE pybind11_CMAKE_DIR
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        list(APPEND CMAKE_PREFIX_PATH "${pybind11_CMAKE_DIR}")
        find_package(pybind11 CONFIG REQUIRED)
    endif()

    pybind11_add_module(_lerobot_ipc_cpp src/pybind_wrapper.cpp)
    target_link_libraries(_lerobot_ipc_cpp PRIVATE lerobot_ipc_core)
    set_target_properties(_lerobot_ipc_cpp PROPERTIES
        OUTPUT_NAME "_lerobot_ipc_cpp"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/python/lerobot_ipc"
    )
endif()

if(BUILD_TESTS)
    enable_testing()
    
    add_executable(test_memory_map tests/cpp/test_memory_map.cpp)
    target_link_libraries(test_memory_map PRIVATE lerobot_ipc_core)

    add_executable(test_ring_buffer tests/cpp/test_ring_buffer.cpp)
    target_link_libraries(test_ring_buffer PRIVATE lerobot_ipc_core)

    add_executable(test_pub_sub tests/cpp/test_publisher_subscriber.cpp)
    target_link_libraries(test_pub_sub PRIVATE lerobot_ipc_core)

    add_executable(test_concurrency tests/cpp/test_concurrency.cpp)
    target_link_libraries(test_concurrency PRIVATE lerobot_ipc_core)

    add_test(NAME TestMemoryMap COMMAND test_memory_map)
    add_test(NAME TestRingBuffer COMMAND test_ring_buffer)
    add_test(NAME TestPubSub COMMAND test_pub_sub)
    add_test(NAME TestConcurrency COMMAND test_concurrency)
endif()

if(BUILD_BENCHMARKS)
    add_executable(bench_throughput benchmarks/cpp/bench_throughput.cpp)
    target_link_libraries(bench_throughput PRIVATE lerobot_ipc_core)
endif()

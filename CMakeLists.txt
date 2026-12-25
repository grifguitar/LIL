cmake_minimum_required(VERSION 3.25)
project(LIL LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
option(LIL_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(LIL_ENABLE_COVERAGE "Instrument LIL sources for LLVM source-based coverage" OFF)

set(stx_include "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stx-btree/include")
if(NOT EXISTS "${stx_include}/stx/btree.h")
    message(FATAL_ERROR "STX headers are missing. Run git submodule update --init --checkout")
endif()

add_library(lil STATIC
    src/core/lil.cpp
    src/core/btree/btree_index.cpp
    src/core/map/map_index.cpp
    src/core/student/my_index.cpp)
target_include_directories(lil PUBLIC src/public PRIVATE src/core)
target_include_directories(lil SYSTEM PRIVATE "${stx_include}")

include(cmake/Tools.cmake)
lil_configure_target(lil)

set(lil_indexes map student btree)
if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    include(cmake/Alex.cmake)
    list(APPEND lil_indexes alex)
endif()
list(JOIN lil_indexes "," index_list)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/indexes.txt" CONTENT "${index_list}\n")
message(STATUS "Indexes: ${index_list}")

add_library(lil_bench OBJECT
    src/bench/cli.cpp
    src/bench/report.cpp
    src/bench/generators.cpp
    src/bench/keyset.cpp
    src/bench/sosd.cpp
    src/bench/workload.cpp
    src/bench/measurement.cpp
    src/bench/benchmark.cpp
    src/bench/process.cpp)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS resources/help.txt)
file(READ resources/help.txt help_text)
file(CONFIGURE OUTPUT help.hpp CONTENT [=[constexpr auto HELP_TEXT = R"help(@help_text@)help";]=] @ONLY)
target_include_directories(lil_bench PUBLIC src/bench PRIVATE resources "${CMAKE_CURRENT_BINARY_DIR}")
set(LIL_DATA_DIR "${PROJECT_SOURCE_DIR}/data" CACHE PATH "Directory containing SOSD datasets")
target_compile_definitions(lil_bench PRIVATE LIL_DEFAULT_DATA_DIR="${LIL_DATA_DIR}")
target_link_libraries(lil_bench PUBLIC lil)
lil_configure_target(lil_bench)

add_executable(lil_benchmark src/bench/main.cpp)
target_link_libraries(lil_benchmark PRIVATE lil_bench)
lil_configure_target(lil_benchmark)

if(BUILD_TESTING)
    include(cmake/Tests.cmake)
endif()

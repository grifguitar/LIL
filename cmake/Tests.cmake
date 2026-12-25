include(FetchContent)
set(BUILD_GMOCK OFF)
set(INSTALL_GTEST OFF)

set(dependencies_dir "${PROJECT_SOURCE_DIR}/build/deps")
set(gtest_dir "${dependencies_dir}/googletest-1.17.0")
set(FETCHCONTENT_SOURCE_DIR_GOOGLETEST "" CACHE PATH "Use local GoogleTest sources")
if(NOT FETCHCONTENT_SOURCE_DIR_GOOGLETEST AND EXISTS "${gtest_dir}/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_GOOGLETEST "${gtest_dir}")
endif()
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/52eb8108c5bdec04579160ae17225d66034bd723.tar.gz
    URL_HASH SHA256=745c55415660044610f7fcd3af7a6420d5de16a7dbb9ebfe2e131275676232be
    DOWNLOAD_DIR "${dependencies_dir}"
    DOWNLOAD_NAME googletest-1.17.0.tar.gz
    SOURCE_DIR "${gtest_dir}"
    SYSTEM)
FetchContent_MakeAvailable(googletest)

add_executable(lil_tests tests/index.cpp tests/stress.cpp tests/benchmark.cpp tests/sosd.cpp)
target_link_libraries(lil_tests PRIVATE lil_bench GTest::gtest_main)
lil_configure_target(lil_tests)

include(GoogleTest)
gtest_discover_tests(lil_tests NO_PRETTY_VALUES DISCOVERY_TIMEOUT 30)

if(LIL_ENABLE_SANITIZERS)
    add_executable(lil_lsan_probe EXCLUDE_FROM_ALL tests/lsan_probe.cpp)
    target_link_libraries(lil_lsan_probe PRIVATE lil)
    lil_configure_target(lil_lsan_probe)
    add_custom_target(check-lsan
        COMMAND "${CMAKE_COMMAND}" "-DPROBE=$<TARGET_FILE:lil_lsan_probe>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_lsan.cmake"
        VERBATIM)
endif()

set(cli_args -k uniform32,linear32,uniform64,normal64,lognormal64,linear64
    -i "${index_list}" -w uniform,zipf,xy99 --size 400 --queries 1000)
add_test(NAME Cli.Find COMMAND lil_benchmark ${cli_args})
add_test(NAME Cli.LowerBound COMMAND lil_benchmark ${cli_args} --lower-bound)
add_test(NAME Cli.MixedFind COMMAND lil_benchmark ${cli_args} --mixed)
add_test(NAME Cli.MixedLowerBound COMMAND lil_benchmark ${cli_args} --mixed --lower-bound)

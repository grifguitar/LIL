function(lil_configure_target target)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wdelete-non-virtual-dtor -Werror)
    if(NOT CMAKE_CROSSCOMPILING AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$" AND NOT CMAKE_OSX_ARCHITECTURES)
        target_compile_options(${target} PRIVATE -march=native)
    endif()
    if(LIL_ENABLE_SANITIZERS)
        target_compile_options(${target} PRIVATE -g
            -fsanitize=address,undefined,vptr,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer)
    endif()
    if(LIL_ENABLE_COVERAGE)
        target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endfunction()

if(LIL_ENABLE_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang|GNU)$")
        message(FATAL_ERROR "LIL sanitizers require Clang or GCC with ASan and UBSan")
    endif()
    target_link_options(lil INTERFACE -fsanitize=address,undefined,vptr,float-cast-overflow)
endif()

if(LIL_ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
        message(FATAL_ERROR "LIL_ENABLE_COVERAGE requires Clang")
    endif()
    target_link_options(lil INTERFACE -fprofile-instr-generate)
endif()

find_program(LIL_CLANG_FORMAT NAMES clang-format-22 clang-format)
if(LIL_CLANG_FORMAT)
    file(GLOB_RECURSE format_sources CONFIGURE_DEPENDS
        src/*.hpp src/*.cpp tests/*.hpp tests/*.cpp)
    set(checked_sources ${format_sources})
    list(FILTER checked_sources EXCLUDE REGEX "/src/core/student/my_index.cpp$")
    add_custom_target(format-check
        COMMAND "${LIL_CLANG_FORMAT}" --style=file --dry-run --Werror ${checked_sources}
        COMMAND "${LIL_CLANG_FORMAT}" --style=file --dry-run "${PROJECT_SOURCE_DIR}/src/core/student/my_index.cpp"
        VERBATIM)
    add_custom_target(format
        COMMAND "${LIL_CLANG_FORMAT}" --style=file -i ${format_sources}
        VERBATIM)
endif()

set(alex_core "${CMAKE_CURRENT_SOURCE_DIR}/third_party/alex/src/core")
if(NOT EXISTS "${alex_core}/alex.h")
    message(FATAL_ERROR "ALEX headers are missing. Run git submodule update --init --checkout")
endif()

find_package(Git REQUIRED)
set(alex_patches
    "${CMAKE_CURRENT_LIST_DIR}/patches/alex.patch"
    "${CMAKE_CURRENT_LIST_DIR}/patches/alex-portable.patch")
set(alex_build "${CMAKE_CURRENT_BINARY_DIR}/alex")
file(GLOB alex_headers CONFIGURE_DEPENDS "${alex_core}/*.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${alex_patches} ${alex_headers})
file(MAKE_DIRECTORY "${alex_build}/stage")
foreach(header IN LISTS alex_headers)
    get_filename_component(name "${header}" NAME)
    configure_file("${header}" "${alex_build}/stage/${name}" COPYONLY)
endforeach()
foreach(patch IN LISTS alex_patches)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" apply --no-index --whitespace=nowarn "${patch}"
        WORKING_DIRECTORY "${alex_build}/stage"
        COMMAND_ERROR_IS_FATAL ANY)
endforeach()
foreach(header IN LISTS alex_headers)
    get_filename_component(name "${header}" NAME)
    file(COPY_FILE "${alex_build}/stage/${name}" "${alex_build}/${name}" ONLY_IF_DIFFERENT)
endforeach()
target_sources(lil PRIVATE src/core/alex/alex_index.cpp)
target_include_directories(lil SYSTEM PRIVATE "${alex_build}")
target_compile_definitions(lil PRIVATE LIL_HAS_ALEX=1)

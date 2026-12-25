set(ENV{LSAN_OPTIONS} "exitcode=23")
execute_process(
    COMMAND "${PROBE}"
    RESULT_VARIABLE result
    ERROR_VARIABLE report
    TIMEOUT 30)

if(NOT result STREQUAL "23"
        OR NOT report MATCHES "LeakSanitizer: detected memory leaks"
        OR NOT report MATCHES "Direct leak of 64 byte")
    message(FATAL_ERROR "Expected LeakSanitizer to detect a 64-byte leak (exit 23). Got ${result}.\n${report}")
endif()
message(STATUS "LeakSanitizer detected the 64-byte control leak")

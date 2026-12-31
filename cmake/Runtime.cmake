# Puts files beside a program after it is linked. Programs of one folder often
# share them, so the copies of a parallel build take turns.
if(CMAKE_SCRIPT_MODE_FILE)
    # cmake -DTO=folder -DLOCK=file -P Runtime.cmake file...
    set(files)
    math(EXPR last "${CMAKE_ARGC} - 1")
    foreach(i RANGE 5 ${last})
        list(APPEND files "${CMAKE_ARGV${i}}")
    endforeach()
    file(LOCK "${LOCK}" GUARD PROCESS TIMEOUT 120)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${files} "${TO}" COMMAND_ERROR_IS_FATAL ANY)
    return()
endif()

set(DEF_RUNTIME_SCRIPT "${CMAKE_CURRENT_LIST_FILE}" CACHE INTERNAL "")
function(def_runtime target)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND "${CMAKE_COMMAND}"
        "-DTO=$<TARGET_FILE_DIR:${target}>" "-DLOCK=${CMAKE_BINARY_DIR}/def-runtime.lock"
        -P "${DEF_RUNTIME_SCRIPT}" ${ARGN} VERBATIM)
endfunction()

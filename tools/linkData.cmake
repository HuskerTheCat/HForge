# usage: cmake -DOUT=<exe folder> -DSRC=<repo folder> -P linkData.cmake
# links the repo's data folders next to a dev build of the exe
foreach(dir instruments samples synths loops plugins lib)
    if(NOT IS_DIRECTORY ${OUT}/${dir})
        file(MAKE_DIRECTORY ${SRC}/${dir})
        file(TO_NATIVE_PATH ${OUT}/${dir} link)
        file(TO_NATIVE_PATH ${SRC}/${dir} target)
        execute_process(COMMAND cmd /c mklink /J ${link} ${target}
            RESULT_VARIABLE failed OUTPUT_QUIET)
        if(failed)
            message(FATAL_ERROR "couldn't link ${link} to ${target}")
        endif()
    endif()
endforeach()
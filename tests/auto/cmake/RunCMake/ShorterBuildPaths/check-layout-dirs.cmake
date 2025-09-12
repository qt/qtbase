# Checks that the object files of each target are placed in the target support dir computed by Qt.
file(STRINGS "${RunCMake_TEST_BINARY_DIR}/qt_support_dirs.txt" lines)
foreach(line IN LISTS lines)
    list(GET line 0 target)
    list(GET line 1 support_dir)
    file(GLOB_RECURSE object_files "${support_dir}/*.o" "${support_dir}/*.obj")
    if(NOT object_files)
        string(APPEND RunCMake_TEST_FAILED
            "Expected object files of '${target}' in '${support_dir}'.\n")
    endif()
endforeach()

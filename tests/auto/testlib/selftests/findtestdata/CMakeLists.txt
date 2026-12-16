# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## findtestdata Binary:
#####################################################################

qt_internal_add_executable(findtestdata
    NO_INSTALL
    EXCEPTIONS
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    SOURCES
        findtestdata.cpp
    LIBRARIES
        Qt::Test
)

# Resources:
set(findtestdata_resource_files
    "qt.conf"
)

qt_internal_add_resource(findtestdata "findtestdata"
    PREFIX
        "/qt/etc/"
    FILES
        ${findtestdata_resource_files}
)

set_source_files_properties(data/resource.txt PROPERTIES
    QT_RESOURCE_ALIAS "../resdata/resource.txt")
set_source_files_properties(data/resource_deep.txt PROPERTIES
    QT_RESOURCE_ALIAS "../../../resdata/deep/resource.txt")

qt_internal_add_resource(findtestdata "findtestdata_data"
    PREFIX
        "/"
    FILES
        data/resource.txt
        data/resource_deep.txt
)


## Scopes:
#####################################################################

qt_internal_apply_testlib_coverage_options(findtestdata)

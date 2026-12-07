# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## tst_qclipboard Test:
#####################################################################

if(MACOS)
    enable_language(OBJCXX)
    set_source_files_properties(../tst_qclipboard.cpp PROPERTIES LANGUAGE OBJCXX)
endif()

qt_internal_add_test(tst_qclipboard
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../"
    SOURCES
        ../tst_qclipboard.cpp
    LIBRARIES
        Qt::Gui
        Qt::GuiPrivate
)

## Scopes:
#####################################################################

qt_internal_extend_target(tst_qclipboard CONDITION MACOS
    LIBRARIES
        ${FWAppKit}
)

# TEST_HELPER_INSTALLS = "../copier/copier" "../paster/paster"

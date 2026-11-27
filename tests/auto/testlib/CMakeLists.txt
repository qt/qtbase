# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

add_subdirectory(blacklistrules)
add_subdirectory(initmain)
add_subdirectory(outformat)
add_subdirectory(qeventspy)
add_subdirectory(qsignalspy)
add_subdirectory(tostring)

# QTBUG-88507
if(QT_FEATURE_process AND NOT ANDROID AND NOT OHOS)
    add_subdirectory(selftests)
endif()
if(TARGET Qt::Widgets)
    add_subdirectory(qabstractitemmodeltester)
endif()

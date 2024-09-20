# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## tst_qguiapplication Test:
#####################################################################

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qguiapplication LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

if (WIN32)
    set(target_version "1.2.3.4")
else()
    set(target_version "1.2.3")
endif()

# Resources:
set(tst_qguiapplication_resource_files
    "icons/appicon.png"
    "icons/usericon.png"
)

qt_internal_add_test(tst_qguiapplication
    VERSION ${target_version}
    RUN_SERIAL
    SOURCES
        ../../../corelib/kernel/qcoreapplication/tst_qcoreapplication.cpp ../../../corelib/kernel/qcoreapplication/tst_qcoreapplication.h
        tst_qguiapplication.cpp
    DEFINES
        QT_QGUIAPPLICATIONTEST=1
    INCLUDE_DIRECTORIES
        ../../../corelib/kernel/qcoreapplication
    LIBRARIES
        Qt::CorePrivate
        Qt::GuiPrivate
    TESTDATA ${tst_qguiapplication_resource_files}
    BUILTIN_TESTDATA
    # Fails in CI when functions run in separate processes (first processEvents() call
    # doesn't deliver everything); cause not yet understood.
    DISABLE_TESTCASE_DISCOVERY
)

# The Windows platform plugin loads the IDI_ICON1 resource for its window classes
qt_internal_extend_target(tst_qguiapplication CONDITION WIN32
    SOURCES
        tst_qguiapplication.rc
)

if (ANDROID)
    set_property(TARGET tst_qguiapplication PROPERTY QT_ANDROID_VERSION_NAME ${target_version})
endif()
if (APPLE)
    set_target_properties(tst_qguiapplication PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_VERSION "${target_version}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.2"
    )
endif()

qt_internal_add_test(tst_static_qguiapplication
    SOURCES
        ../../../corelib/kernel/qcoreapplication/tst_static_qcoreapplication.cpp
        ../../../corelib/kernel/qcoreapplication/maybeshow.h
    LIBRARIES
        Qt::CorePrivate
        Qt::Gui
)

if(QT_FEATURE_process)
    qt_internal_add_executable(apphelper_gui
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/"
        SOURCES
            ../../../corelib/kernel/qcoreapplication/apphelper.cpp
            ../../../corelib/kernel/qcoreapplication/maybeshow.h
        LIBRARIES
            Qt::CorePrivate
            Qt::Gui
    )
    set_target_properties(apphelper_gui PROPERTIES OUTPUT_NAME apphelper)

    add_dependencies(tst_qguiapplication
        apphelper_gui
    )

    if(QT_FEATURE_library)
        qt_internal_add_cmake_library(apphelper_gui_plugin
            MODULE
            SOURCES
                ../../../corelib/kernel/qcoreapplication/apphelper_plugin.cpp
            NO_PCH_SOURCES
                ../../../corelib/kernel/qcoreapplication/apphelper_plugin.cpp
            LIBRARIES
                Qt::Gui
        )
        set_target_properties(apphelper_gui_plugin PROPERTIES DEBUG_POSTFIX "")
        qt_autogen_tools_initial_setup(apphelper_gui_plugin)
        add_dependencies(apphelper_gui apphelper_gui_plugin)
    endif()
endif()

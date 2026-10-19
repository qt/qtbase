# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# We need to include the features of a few modules before they are actually declared.
# The feature values are used as conditions for deciding whether bundled 3rd party libraries
# should be built.
# The order of evaluation matters.
qt_feature_evaluate_features("${CMAKE_CURRENT_SOURCE_DIR}/corelib/configure.cmake")
if(QT_FEATURE_network)
    qt_feature_evaluate_features("${CMAKE_CURRENT_SOURCE_DIR}/network/configure.cmake")
endif()
if(QT_FEATURE_gui)
    qt_feature_evaluate_features("${CMAKE_CURRENT_SOURCE_DIR}/gui/configure.cmake")
endif()

add_subdirectory(tools/syncqt)

function(find_or_build_bootstrap_names)
    if (QT_WILL_BUILD_TOOLS)
        add_subdirectory(tools/bootstrap)  # bootstrap library
    endif()
    add_subdirectory(tools/moc)
    add_subdirectory(tools/rcc)
    add_subdirectory(tools/tracepointgen)
    add_subdirectory(tools/tracegen)
    add_subdirectory(tools/cmake_automoc_parser)
endfunction()

find_or_build_bootstrap_names()

add_subdirectory(entrypoint)

# These 3rd party libraries need to be built before corelib, because corelib
# does qt_find_package for them.
if(QT_FEATURE_regularexpression AND NOT QT_FEATURE_system_pcre2)
    add_subdirectory(3rdparty/pcre2)
endif()
qt_install_3rdparty_library_wrap_config_extra_file(BundledPcre2)

if(NOT QT_FEATURE_system_zlib)
    add_subdirectory(3rdparty/zlib)
endif()
qt_install_3rdparty_library_wrap_config_extra_file(BundledZLIB)

add_subdirectory(corelib)

# Needs to be after corelib, because some of them reference Core.
add_subdirectory(3rdparty)

add_subdirectory(android)

if (QT_FEATURE_concurrent)
    add_subdirectory(concurrent)
endif()
if (QT_FEATURE_sql)
    add_subdirectory(sql)
endif()
if (QT_FEATURE_network)
    add_subdirectory(network)
    if (ANDROID)
        add_subdirectory(network/android/jar)
    endif()
endif()
if (QT_FEATURE_xml)
    add_subdirectory(xml)
endif()

if (QT_FEATURE_dbus)
    add_subdirectory(dbus)
endif()

add_subdirectory(tools)

# QtCore builds without the xmlstream features, but these components use them unconditionally.
# Tools taken from a host Qt do not count.
set(xmlstreamreader_users rcc uic qvkgen qtwaylandscanner androiddeployqt androidtestrunner)
set(xmlstreamwriter_users uic windeployqt)
foreach(feature IN ITEMS xmlstreamreader xmlstreamwriter)
    if(QT_FEATURE_${feature})
        continue()
    endif()
    set(xmlstream_users "")
    foreach(tool IN LISTS ${feature}_users)
        qt_get_tool_target_name(tool_target ${tool})
        if(TARGET ${tool_target})
            list(APPEND xmlstream_users ${tool})
        endif()
    endforeach()
    if(feature STREQUAL "xmlstreamreader")
        if(QT_FEATURE_xml)
            list(APPEND xmlstream_users "Qt XML")
        endif()
        if(QT_FEATURE_dbus)
            list(APPEND xmlstream_users "Qt D-Bus")
        endif()
    endif()
    if(xmlstream_users)
        list(JOIN xmlstream_users ", " xmlstream_users)
        qt_configure_add_report_entry(
            TYPE ERROR
            MESSAGE "Qt requires the ${feature} feature because the following components are \
built and use it: ${xmlstream_users}."
        )
    endif()
endforeach()

if(QT_FEATURE_gui)
    add_subdirectory(gui)

    if(QT_FEATURE_opengl AND QT_FEATURE_opengl_module)
        add_subdirectory(opengl)
    endif()

    if(QT_FEATURE_widgets)
        add_subdirectory(widgets)
        if(QT_FEATURE_opengl AND QT_FEATURE_opengl_module)
            add_subdirectory(openglwidgets)
        endif()
    endif()
    add_subdirectory(platformsupport)
endif()
if (QT_FEATURE_testlib)
    add_subdirectory(testinternal)
    add_subdirectory(testlib)
endif()
if(QT_FEATURE_printsupport)
   add_subdirectory(printsupport)
endif()
add_subdirectory(plugins)

if(OHOS)
    add_subdirectory(harmonyos)
endif()

# Included either from the top-level directory or from a subdirectory, so the sources are
# referenced relative to this file.
set(src_dir "${CMAKE_CURRENT_LIST_DIR}")

# Each library adds a resource, which creates a resource object library when the library is
# static. All middle libraries link to the base library and to Qt, so the base library and the
# static Qt libraries are mentioned multiple times on the link line of the executable.
qt_add_library(base ${LIB_TYPE} ${src_dir}/base.cpp ${src_dir}/libs.h)
target_compile_definitions(base PRIVATE BUILD_BASE)
target_link_libraries(base PRIVATE Qt6::Core)
qt_add_resources(base "base_res" PREFIX "/base"
    BASE "${src_dir}" FILES "${src_dir}/base.txt")

qt_add_library(mid_a ${LIB_TYPE} ${src_dir}/mid_a.cpp ${src_dir}/libs.h)
target_compile_definitions(mid_a PRIVATE BUILD_MID_A)
target_link_libraries(mid_a PRIVATE base Qt6::Core)
qt_add_resources(mid_a "mid_a_res" PREFIX "/mid_a"
    BASE "${src_dir}" FILES "${src_dir}/mid_a.txt")

# mid_b and mid_c depend on each other, which is only possible with static libraries. CMake
# repeats them on the link line, so that linkers which process archives in order, like GNU ld,
# can resolve the symbols. Depending on the policies and the linker, the repeats are removed.
qt_add_library(mid_b STATIC
    ${src_dir}/mid_b.cpp ${src_dir}/mid_b_helper.cpp ${src_dir}/libs.h)
qt_add_library(mid_c STATIC
    ${src_dir}/mid_c.cpp ${src_dir}/mid_c_helper.cpp ${src_dir}/libs.h)
target_link_libraries(mid_b PRIVATE mid_c base Qt6::Core)
target_link_libraries(mid_c PRIVATE mid_b base Qt6::Core)
qt_add_resources(mid_b "mid_b_res" PREFIX "/mid_b"
    BASE "${src_dir}" FILES "${src_dir}/mid_b.txt")
qt_add_resources(mid_c "mid_c_res" PREFIX "/mid_c"
    BASE "${src_dir}" FILES "${src_dir}/mid_c.txt")

# Similar to a qml module: a plugin that links to a backing library and has its own resources.
# The plugin is static in a static Qt build, in which case it also gets a plugin initializer
# object library, which is linked to the executable together with the plugin.
qt_add_plugin(test_plugin CLASS_NAME TestPlugin
    ${src_dir}/testplugin.cpp ${src_dir}/testplugin.h ${src_dir}/libs.h)
target_link_libraries(test_plugin PRIVATE mid_b base Qt6::Core)
qt_add_resources(test_plugin "plugin_res" PREFIX "/plugin"
    BASE "${src_dir}" FILES "${src_dir}/plugin.txt")

# The libraries are listed before the libraries that depend on them, and mid_c before mid_b, so
# that CMake has to repeat them after their users for linkers that process archives in order.
qt_add_executable(app ${src_dir}/main.cpp ${src_dir}/libs.h)
target_link_libraries(app PRIVATE Qt6::Core base mid_c mid_b mid_a)
qt_add_resources(app "app_res" PREFIX "/app"
    BASE "${src_dir}" FILES "${src_dir}/app.txt")

get_target_property(plugin_type test_plugin TYPE)
if(plugin_type STREQUAL "STATIC_LIBRARY")
    target_link_libraries(app PRIVATE test_plugin)
else()
    add_dependencies(app test_plugin)
    target_compile_definitions(app PRIVATE "TEST_PLUGIN_PATH=\"$<TARGET_FILE:test_plugin>\"")
endif()

# Runs the executable when building the run_app target. On Windows, the Qt DLLs need to be found
# via PATH.
set(run_env "")
if(WIN32 AND QT6_IS_SHARED_LIBS_BUILD)
    file(TO_NATIVE_PATH "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" qt_bin_dir)
    set(run_env "${CMAKE_COMMAND}" -E env --modify "PATH=path_list_prepend:${qt_bin_dir}" --)
endif()
add_custom_target(run_app
    COMMAND ${run_env} "$<TARGET_FILE:app>"
    DEPENDS app
    VERBATIM
)

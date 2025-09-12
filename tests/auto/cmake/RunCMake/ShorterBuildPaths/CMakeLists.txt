cmake_minimum_required(VERSION 3.16)
project(${RunCMake_TEST} LANGUAGES CXX)

find_package(Qt6 REQUIRED Core)

set(CMAKE_CXX_STANDARD 17)

qt_standard_project_setup()

qt_add_executable(MetaTypeTest
    MetaType.cpp
    MetaType.h
    main.cpp
)
target_include_directories(MetaTypeTest PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
qt_extract_metatypes(MetaTypeTest)
target_link_libraries(MetaTypeTest PRIVATE Qt6::Core)
install(TARGETS MetaTypeTest RUNTIME DESTINATION bin)

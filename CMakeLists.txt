cmake_minimum_required(VERSION 3.16)
project(PeatNanoLauncher VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

qt_add_executable(PeatNanoLauncher
    main.cpp
    MainWindow.h
    MainWindow.cpp
    MainWindow.ui
)

target_link_libraries(PeatNanoLauncher PRIVATE Qt6::Widgets Qt6::Network)
install(TARGETS PeatNanoLauncher RUNTIME DESTINATION bin)

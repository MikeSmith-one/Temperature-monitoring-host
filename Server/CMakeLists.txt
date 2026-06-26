cmake_minimum_required(VERSION 3.16)
project(Server LANGUAGES CXX)

include(qt.cmake)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
find_package(Qt${QT_VERSION_MAJOR}
    COMPONENTS
        Core
        Network
        SerialBus
)
qt_standard_project_setup()

set(PROJECT_SOURCES
    main.cpp
    FileServer.h
    FileServer.cpp
    Modbus.h
    Modbus.cpp
)

qt_add_executable(${PROJECT_NAME} ${PROJECT_SOURCES})

target_link_libraries(${PROJECT_NAME}
    PUBLIC
        Qt::Core
        Qt::Network
        Qt::SerialBus
)


cmake_minimum_required(VERSION 3.16)
project(bos-window-controls LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg)

add_library(bos-window-controls STATIC
    bos_window_controls.cpp
    bos_window_controls.h
    bos_resources.qrc
)
target_include_directories(bos-window-controls PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(bos-window-controls PUBLIC Qt6::Widgets Qt6::Svg)

option(BOS_BUILD_EXAMPLE "Bangun aplikasi contoh" ON)
if(BOS_BUILD_EXAMPLE)
    add_executable(bos-example example/main.cpp)
    target_link_libraries(bos-example PRIVATE bos-window-controls)
endif()

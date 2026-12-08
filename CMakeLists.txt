cmake_minimum_required(VERSION 3.21)
project(LexiBox VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Widgets)

add_library(lexibox_core src/flashcards.cpp src/flashcards.h)
target_include_directories(lexibox_core PUBLIC src)
target_link_libraries(lexibox_core PUBLIC Qt6::Core)

add_library(lexibox_widgets src/mainwindow.cpp src/mainwindow.h)
target_link_libraries(lexibox_widgets PUBLIC lexibox_core Qt6::Widgets)

add_executable(lexibox src/main.cpp)
target_link_libraries(lexibox PRIVATE lexibox_widgets)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_executable(lexibox_tests tests/test_flashcards.cpp)
    target_link_libraries(lexibox_tests PRIVATE lexibox_core Qt6::Test)
    add_test(NAME flashcards COMMAND lexibox_tests)

    add_executable(lexibox_gui_tests tests/test_mainwindow.cpp)
    target_link_libraries(lexibox_gui_tests PRIVATE lexibox_widgets Qt6::Test)
    add_test(NAME interface COMMAND lexibox_gui_tests)
    set_tests_properties(interface PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    set_tests_properties(flashcards interface PROPERTIES TIMEOUT 30)
endif()

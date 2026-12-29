cmake_minimum_required(VERSION 3.21)
project(AsmadeLightboardControl VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(lightboard_protocol STATIC src/lightboardprotocol.cpp)
target_include_directories(lightboard_protocol PUBLIC src)

find_package(Qt5 5.14 REQUIRED COMPONENTS Core Widgets SerialPort)
set(CMAKE_AUTOMOC ON)
add_library(board_session STATIC src/boardsession.cpp)
target_link_libraries(board_session PUBLIC lightboard_protocol Qt5::Core)
add_library(simulated_board STATIC src/simulatedboard.cpp)
target_link_libraries(simulated_board PUBLIC lightboard_protocol Qt5::Core)

add_library(control_panel STATIC
    src/channelstrip.cpp src/controlpanel.cpp src/panellayout.cpp
    src/serialconnection.cpp src/temperatureview.cpp src/temperaturemode.cpp
    src/diagnosticview.cpp src/statusmonitor.cpp)
target_link_libraries(control_panel PUBLIC
    board_session simulated_board Qt5::Widgets Qt5::SerialPort)
add_executable(AsmadeLightboard WIN32 src/main.cpp)
target_link_libraries(AsmadeLightboard PRIVATE control_panel)
if(WIN32)
    enable_language(RC)
    configure_file(src/version.rc.in version.rc @ONLY)
    target_sources(AsmadeLightboard PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/version.rc")
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt5 5.14 REQUIRED COMPONENTS Test)
    add_executable(lightboard_protocol_test tests/lightboardprotocoltest.cpp)
    target_link_libraries(lightboard_protocol_test PRIVATE lightboard_protocol)
    add_test(NAME lightboard_protocol COMMAND lightboard_protocol_test)

    add_executable(board_session_test tests/boardsessiontest.cpp)
    target_link_libraries(board_session_test PRIVATE board_session Qt5::Test)
    add_test(NAME board_session COMMAND board_session_test)

    add_executable(simulated_board_test tests/simulatedboardtest.cpp)
    target_link_libraries(simulated_board_test PRIVATE
        board_session simulated_board Qt5::Test)
    add_test(NAME simulated_board COMMAND simulated_board_test)

    add_executable(control_panel_test tests/controlpaneltest.cpp)
    target_link_libraries(control_panel_test PRIVATE control_panel Qt5::Test)
    add_test(NAME control_panel COMMAND control_panel_test)
    set_tests_properties(control_panel PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

cmake_minimum_required(VERSION 3.21)
project(AsmadeLightboardControl VERSION 0.1.0 LANGUAGES CXX)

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

include(CTest)
if(BUILD_TESTING)
    add_executable(lightboard_protocol_test tests/lightboardprotocoltest.cpp)
    target_link_libraries(lightboard_protocol_test PRIVATE lightboard_protocol)
    add_test(NAME lightboard_protocol COMMAND lightboard_protocol_test)
endif()

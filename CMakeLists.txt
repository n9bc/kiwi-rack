cmake_minimum_required(VERSION 3.21)
project(KiwiRack VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
# The engine and the window side by side, so the window finds the engine to start it.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network WebSockets Test)

enable_testing()

add_subdirectory(third_party/wdsp)
add_subdirectory(engine)
option(KIWIRACK_FRONTEND "Build the Nice Rack Front End" ON)
if(KIWIRACK_FRONTEND)
    add_subdirectory(frontend)
endif()

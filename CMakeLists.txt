cmake_minimum_required(VERSION 3.23)

project(
    system-processes
    VERSION 0.0.1
    LANGUAGES CXX
)

include_directories(
    ${PROJECT_SOURCE_DIR}/include
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_COMPILER_WARNING_AS_ERROR ON)

find_package(Threads REQUIRED)

add_executable(${PROJECT_NAME}
    src/main.cpp
    src/geometry.cpp
    src/monte_carlo.cpp
    src/calculations.cpp
)
target_link_libraries(${PROJECT_NAME} PRIVATE Threads::Threads)

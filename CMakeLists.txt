cmake_minimum_required(VERSION 3.10)
project(OpenGL_Assignment3)

set(CMAKE_CXX_STANDARD 17)

# Пути для Homebrew (Mac M1/M2/M3)
include_directories(/opt/homebrew/include)
link_directories(/opt/homebrew/lib)

find_package(OpenGL REQUIRED)

add_executable(Assignment3 src/main.cpp)

target_link_libraries(Assignment3
    OpenGL::GL
    glfw
    glew
)


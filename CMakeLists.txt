cmake_minimum_required(VERSION 3.20)
project(astrlxz_checker LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(astrlxz_checker WIN32 main.cpp)
target_compile_definitions(astrlxz_checker PRIVATE UNICODE _UNICODE)
target_link_libraries(astrlxz_checker PRIVATE user32 gdi32 dwmapi)

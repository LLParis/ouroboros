cmake_minimum_required(VERSION 3.20)
project(Consumer LANGUAGES CXX)

add_subdirectory(.. engine_tree)

add_executable(test_hidden test_hidden.cpp)
target_include_directories(test_hidden PRIVATE ../tests)
target_link_libraries(test_hidden PRIVATE engine)

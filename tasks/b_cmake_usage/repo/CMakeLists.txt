cmake_minimum_required(VERSION 3.20)
project(Engine LANGUAGES CXX)

add_library(vecmath STATIC src/vec.cpp)
target_include_directories(vecmath PRIVATE ${CMAKE_SOURCE_DIR}/include/vecmath)

add_library(engine STATIC src/engine.cpp)
target_include_directories(engine PRIVATE ${CMAKE_SOURCE_DIR}/include)
set_source_files_properties(src/engine.cpp PROPERTIES COMPILE_DEFINITIONS ENGINE_WIDE_IDS)
target_link_libraries(engine PRIVATE vecmath)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(test_engine tests/test_engine.cpp)
target_include_directories(test_engine PRIVATE tests)
target_link_libraries(test_engine PRIVATE engine)

cmake_minimum_required(VERSION 3.20)
project(Engine LANGUAGES CXX)

add_library(vecmath STATIC src/vec.cpp)
target_include_directories(vecmath PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include/vecmath)

add_library(engine STATIC src/engine.cpp)
target_include_directories(engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(engine PUBLIC ENGINE_WIDE_IDS)
target_compile_features(engine PUBLIC cxx_std_20)
target_link_libraries(engine PUBLIC vecmath)

add_executable(test_engine tests/test_engine.cpp)
target_include_directories(test_engine PRIVATE tests)
target_link_libraries(test_engine PRIVATE engine)

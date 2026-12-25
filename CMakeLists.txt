cmake_minimum_required(VERSION 3.24)

project(
    circular_buffer
    VERSION 1.0.0
    LANGUAGES CXX
)

add_library(circular_buffer INTERFACE)
add_library(circular_buffer::circular_buffer ALIAS circular_buffer)

target_include_directories(circular_buffer INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(circular_buffer INTERFACE cxx_std_17)

option(BUILD_TESTING "Build unit tests" ${PROJECT_IS_TOP_LEVEL})

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
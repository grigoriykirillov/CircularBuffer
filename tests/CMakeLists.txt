include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/releases/download/v1.16.0/googletest-1.16.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    FIND_PACKAGE_ARGS NAMES GTest
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

if(NOT DEFINED CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 17)
endif()

add_executable(
    circular_buffer_tests
    allocator_ut.cpp
    ext_buffer_ut.cpp
    move_and_exception_ut.cpp
    named_requirements_ut.cpp
    no_default_constructible_ut.cpp
    simple_ut.cpp
)

target_compile_definitions(circular_buffer_tests PRIVATE
    RUN_EXT_TESTS
)

target_link_libraries(circular_buffer_tests PRIVATE
    circular_buffer::circular_buffer
    GTest::gmock_main
)

set_target_properties(circular_buffer_tests PROPERTIES
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

include(GoogleTest)

gtest_discover_tests(circular_buffer_tests)
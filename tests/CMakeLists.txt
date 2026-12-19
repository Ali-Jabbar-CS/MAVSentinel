include(FetchContent)

set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
)
FetchContent_MakeAvailable(googletest)

add_executable(mavsentinel_tests
    test_version.cpp
)

target_link_libraries(mavsentinel_tests
    PRIVATE
        mavsentinel_core
        GTest::gtest_main
)

target_compile_options(mavsentinel_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
)

include(GoogleTest)
gtest_discover_tests(mavsentinel_tests)

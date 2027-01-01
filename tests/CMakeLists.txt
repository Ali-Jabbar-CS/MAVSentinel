include(FetchContent)

set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
)
FetchContent_MakeAvailable(googletest)

add_executable(mavsentinel_tests
    test_version.cpp
    test_endian.cpp
    test_pcap.cpp
    test_frame.cpp
    test_crc.cpp
    test_messages.cpp
    test_udp_socket.cpp
    test_link_monitor.cpp
    test_gps_monitor.cpp
    test_ground_station.cpp
    test_link_health.cpp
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

target_compile_definitions(mavsentinel_tests
    PRIVATE
        MAVSENTINEL_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)

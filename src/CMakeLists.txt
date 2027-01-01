add_library(mavsentinel_core
    STATIC
        version.cpp
        pcap.cpp
        frame.cpp
        crc.cpp
        messages.cpp
        udp_socket.cpp
        link_monitor.cpp
        gps_monitor.cpp
        ground_station.cpp
        link_health.cpp
)


target_include_directories(mavsentinel_core
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(mavsentinel_core
    PUBLIC
        cxx_std_23
)

target_compile_options(mavsentinel_core
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
)



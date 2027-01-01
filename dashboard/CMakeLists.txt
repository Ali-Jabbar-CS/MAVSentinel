find_package(glfw3 3.3 REQUIRED)
find_package(OpenGL REQUIRED)

include(FetchContent)
FetchContent_Declare(imgui
    URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui SYSTEM
    PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui
    PUBLIC
        glfw
        OpenGL::GL
)

add_executable(mavsentinel_dashboard
    main.cpp
    panels.cpp
)
target_link_libraries(mavsentinel_dashboard
    PRIVATE
        mavsentinel_core
        imgui
)
target_compile_definitions(mavsentinel_dashboard
    PRIVATE
        MAVSENTINEL_FONT="${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf"
)
target_compile_options(mavsentinel_dashboard
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
)

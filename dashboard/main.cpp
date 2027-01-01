#include "panels.hpp"

#include <mavsentinel/ground_station.hpp>
#include <mavsentinel/udp_socket.hpp>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <print>

namespace {

constexpr std::uint16_t kGcsPort = 14550;
constexpr int kMaxDatagramsPerDraw = 500;

constexpr Theme kDarkOps{
    .background = IM_COL32(10, 14, 20, 255),
    .panel = IM_COL32(18, 24, 33, 255),
    .grid = IM_COL32(40, 52, 68, 255),
    .text = IM_COL32(230, 237, 243, 255),
    .muted = IM_COL32(125, 140, 158, 255),
    .accent = IM_COL32(56, 189, 248, 255),
    .good = IM_COL32(52, 211, 153, 255),
    .warn = IM_COL32(245, 184, 65, 255),
    .bad = IM_COL32(248, 81, 73, 255),
    .sky = IM_COL32(37, 99, 155, 255),
    .ground = IM_COL32(110, 74, 42, 255),
};

std::uint64_t now_us() {
  const auto since_epoch = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(since_epoch)
          .count());
}

bool drain(mavsentinel::UdpSocket &socket,
           mavsentinel::GroundStation &station) {
  for (int i = 0; i < kMaxDatagramsPerDraw; ++i) {
    const auto datagram = socket.receive();
    if (!datagram) {
      std::println(stderr, "error: {}", datagram.error());
      std::println(stderr, "Is another MAVSentinel window or terminal open?");
      return false;
    }
    if (datagram->empty()) {
      break;
    }
    station.ingest(*datagram, now_us());
  }
  return true;
}

} // namespace

int main() {
  glfwSetErrorCallback([](int code, const char *text) {
    std::println(stderr, "glfw error {}: {}", code, text);
  });
#ifdef GLFW_PLATFORM_X11
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
  if (!glfwInit()) {
    return 1;
  }
  GLFWwindow *window =
      glfwCreateWindow(1280, 720, "MAVSentinel", nullptr, nullptr);
  if (window == nullptr) {
    glfwTerminate();
    return 1;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::GetIO().Fonts->AddFontFromFileTTF(MAVSENTINEL_FONT, 16.0f);
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init();

  auto socket =
      mavsentinel::UdpSocket::bind(kGcsPort, std::chrono::milliseconds{1});
  if (!socket) {
    std::println(stderr, "error: {}", socket.error());
    return 1;
  }

  mavsentinel::GroundStation station;
  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();
    if (!drain(*socket, station)) {
      break;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    station.tick(now_us());
    draw_dashboard(station, now_us(), kDarkOps);
    ImGui::Render();

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}

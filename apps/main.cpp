#include <mavsentinel/frame.hpp>
#include <mavsentinel/messages.hpp>
#include <mavsentinel/udp_socket.hpp>
#include <mavsentinel/version.hpp>

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <numbers>
#include <optional>
#include <print>
#include <variant>

namespace {

constexpr std::uint16_t kGcsPort = 14550;
constexpr float kRadToDeg = 180.0f / std::numbers::pi_v<float>;
constexpr std::uint8_t kModeFlagArmed = 0x80;

volatile std::sig_atomic_t g_stop = 0;

void handle_sigint(int) { g_stop = 1; }

struct Snapshot {
  std::size_t frames = 0;
  std::optional<mavsentinel::Heartbeat> heartbeat;
  std::optional<mavsentinel::Attitude> attitude;
  std::optional<mavsentinel::GlobalPositionInt> position;
};

void print_status(const Snapshot &s, const mavsentinel::FrameParser &parser) {
  std::print("frames {:6}  crc_err {:3}  ", s.frames, parser.crc_errors());
  if (s.heartbeat) {
    const bool armed = (s.heartbeat->base_mode & kModeFlagArmed) != 0;
    std::print("{:8}  ", armed ? "ARMED" : "DISARMED");
  }
  if (s.attitude) {
    std::print("roll {:+6.2f}°  pitch {:+6.2f}°  yaw {:+7.2f}°  ",
               s.attitude->roll * kRadToDeg, s.attitude->pitch * kRadToDeg,
               s.attitude->yaw * kRadToDeg);
  }
  if (s.position) {
    std::print("lat {:.6f}  lon {:.6f}  alt {:.1f} m", s.position->lat_deg(),
               s.position->lon_deg(), s.position->alt_m());
  }
  std::println("");
}

} // namespace

int main() {
  std::signal(SIGINT, handle_sigint);

  auto socket =
      mavsentinel::UdpSocket::bind(kGcsPort, std::chrono::milliseconds{200});
  if (!socket) {
    std::println(stderr, "error: {}", socket.error());
    return 1;
  }
  std::println("mavsentinel {} listening on UDP {} (Ctrl+C to stop)",
               mavsentinel::version(), kGcsPort);

  mavsentinel::FrameParser parser;
  Snapshot snapshot;
  auto next_print = std::chrono::steady_clock::now() + std::chrono::seconds{1};

  while (!g_stop) {
    const auto datagram = socket->receive();
    if (!datagram) {
      std::println(stderr, "error: {}", datagram.error());
      return 1;
    }

    for (const auto &frame : parser.feed(*datagram)) {
      ++snapshot.frames;
      const auto message = mavsentinel::decode_message(frame);
      if (!message) {
        continue;
      }
      if (const auto *hb = std::get_if<mavsentinel::Heartbeat>(&*message)) {
        snapshot.heartbeat = *hb;
      } else if (const auto *att =
                     std::get_if<mavsentinel::Attitude>(&*message)) {
        snapshot.attitude = *att;
      } else if (const auto *pos =
                     std::get_if<mavsentinel::GlobalPositionInt>(&*message)) {
        snapshot.position = *pos;
      }
    }

    if (std::chrono::steady_clock::now() >= next_print) {
      print_status(snapshot, parser);
      next_print += std::chrono::seconds{1};
    }
  }

  std::println("\nstopped after {} frames", snapshot.frames);
  return 0;
}

#include <mavsentinel/frame.hpp>
#include <mavsentinel/gps_monitor.hpp>
#include <mavsentinel/link_monitor.hpp>
#include <mavsentinel/messages.hpp>
#include <mavsentinel/udp_socket.hpp>
#include <mavsentinel/version.hpp>

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <map>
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

std::uint64_t now_us() {
  const auto since_epoch = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(since_epoch)
          .count());
}

struct Snapshot {
  std::size_t frames = 0;
  std::optional<mavsentinel::Heartbeat> heartbeat;
  std::optional<mavsentinel::Attitude> attitude;
  std::optional<mavsentinel::GlobalPositionInt> position;
};

void report(const mavsentinel::Observation &obs) {
  using mavsentinel::LinkEvent;
  switch (obs.event) {
  case LinkEvent::FirstFrame:
    std::println("[link] new source sysid {} compid {}", obs.sysid, obs.compid);
    break;
  case LinkEvent::Resumed:
    std::println("[link] sysid {} compid {} resumed after silence", obs.sysid,
                 obs.compid);
    break;
  case LinkEvent::Backward:
    std::println("[ALERT] sysid {} compid {} seq {} is {} behind: replayed or "
                 "spoofed frame?",
                 obs.sysid, obs.compid, obs.seq, obs.distance);
    break;
  default:
    break;
  }
}

void report_gps(std::uint8_t sysid, const mavsentinel::GpsObservation &obs) {
  using mavsentinel::GpsEvent;
  switch (obs.event) {
  case GpsEvent::ImpossibleJump:
    std::println("[ALERT] sysid {} position jumped {:.0f} m, limit {:.0f} m: "
                 "forged telemetry?",
                 sysid, obs.distance_m, obs.limit_m);
    break;
  case GpsEvent::SourceMismatch:
    std::println("[ALERT] sysid {} raw GPS is {:.0f} m from the drone's own "
                 "estimate, limit {:.0f} m: GPS spoofing?",
                 sysid, obs.distance_m, obs.limit_m);
    break;
  default:
    break;
  }
}

void print_status(const Snapshot &s, const mavsentinel::FrameParser &parser,
                  const mavsentinel::LinkMonitor &monitor) {
  const auto &link = monitor.stats();
  std::print("frames {:6}  crc_err {:2}  gaps {:2}  lost {:3}  back {:2}  ",
             s.frames, parser.crc_errors(), link.gaps, link.frames_lost,
             link.backward);
  if (monitor.is_silent(now_us())) {
    std::println("LINK LOST");
    return;
  }
  if (s.heartbeat) {
    const bool armed = (s.heartbeat->base_mode & kModeFlagArmed) != 0;
    std::print("{:8}  ", armed ? "ARMED" : "DISARMED");
  }
  if (s.attitude) {
    std::print("roll {:+6.2f}°  pitch {:+6.2f}°  ",
               s.attitude->roll * kRadToDeg, s.attitude->pitch * kRadToDeg);
  }
  if (s.position) {
    std::print("alt {:.1f} m", s.position->alt_m());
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
  mavsentinel::LinkMonitor monitor;
  std::map<std::uint8_t, mavsentinel::GpsMonitor> gps;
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
      report(monitor.observe(frame, now_us()));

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
        const auto obs = gps[frame.sysid].observe_estimate(*pos, now_us());
        report_gps(frame.sysid, obs);
        if (obs.trusted()) {
          snapshot.position = *pos;
        }
      } else if (const auto *raw =
                     std::get_if<mavsentinel::GpsRawInt>(&*message)) {
        report_gps(frame.sysid, gps[frame.sysid].observe_raw(*raw, now_us()));
      }
    }

    if (std::chrono::steady_clock::now() >= next_print) {
      print_status(snapshot, parser, monitor);
      next_print += std::chrono::seconds{1};
    }
  }

  std::println("\nstopped after {} frames", snapshot.frames);
  return 0;
}

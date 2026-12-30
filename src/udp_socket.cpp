#include <mavsentinel/udp_socket.hpp>

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <utility>

namespace mavsentinel {

std::expected<UdpSocket, std::string>
UdpSocket::bind(std::uint16_t port, std::chrono::milliseconds timeout) {
  const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0) {
    return std::unexpected(std::string{"socket: "} + std::strerror(errno));
  }
  UdpSocket sock{fd};

  const auto secs = std::chrono::duration_cast<std::chrono::seconds>(timeout);
  const timeval tv{
      .tv_sec = static_cast<time_t>(secs.count()),
      .tv_usec = static_cast<suseconds_t>((timeout - secs).count() * 1000),
  };
  if (::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
    return std::unexpected(std::string{"setsockopt: "} + std::strerror(errno));
  }

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  if (::bind(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) < 0) {
    return std::unexpected("bind port " + std::to_string(port) + ": " +
                           std::strerror(errno));
  }
  return sock;
}

UdpSocket::UdpSocket(UdpSocket &&other) noexcept
    : fd_(std::exchange(other.fd_, -1)) {}

UdpSocket &UdpSocket::operator=(UdpSocket &&other) noexcept {
  if (this != &other) {
    if (fd_ >= 0) {
      ::close(fd_);
    }
    fd_ = std::exchange(other.fd_, -1);
  }
  return *this;
}

UdpSocket::~UdpSocket() {
  if (fd_ >= 0) {
    ::close(fd_);
  }
}

std::expected<std::vector<std::uint8_t>, std::string> UdpSocket::receive() {
  std::vector<std::uint8_t> buffer(65535);
  const ssize_t n = ::recv(fd_, buffer.data(), buffer.size(), 0);
  if (n < 0) {
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
      return std::vector<std::uint8_t>{};
    }
    return std::unexpected(std::string{"recv: "} + std::strerror(errno));
  }
  buffer.resize(static_cast<std::size_t>(n));
  return buffer;
}

} // namespace mavsentinel

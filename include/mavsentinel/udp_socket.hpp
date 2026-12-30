#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace mavsentinel {

class UdpSocket {
public:
  static std::expected<UdpSocket, std::string>
  bind(std::uint16_t port, std::chrono::milliseconds timeout);

  UdpSocket(const UdpSocket &) = delete;
  UdpSocket &operator=(const UdpSocket &) = delete;
  UdpSocket(UdpSocket &&other) noexcept;
  UdpSocket &operator=(UdpSocket &&other) noexcept;
  ~UdpSocket();

  std::expected<std::vector<std::uint8_t>, std::string> receive();

private:
  explicit UdpSocket(int fd) noexcept : fd_(fd) {}
  int fd_ = -1;
};

} // namespace mavsentinel

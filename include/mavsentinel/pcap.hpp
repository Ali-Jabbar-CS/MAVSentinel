#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace mavsentinel {

struct UdpDatagram {
  std::uint64_t timestamp_us{};
  std::uint64_t src_port{};
  std::uint64_t dst_port{};
  std::vector<std::uint8_t> payload;
};

std::expected<std::vector<UdpDatagram>, std::string>
read_pcap_udp(const std::filesystem::path &path);

} // namespace mavsentinel

#include <mavsentinel/endian.hpp>
#include <mavsentinel/pcap.hpp>

#include <cstddef>
#include <fstream>
#include <optional>
#include <span>
#include <system_error>
#include <utility>

namespace mavsentinel {
namespace {

constexpr std::uint32_t kPcapMagicMicros = 0xa1b2c3d4;
constexpr std::uint32_t kLinkTypeEthernet = 1;
constexpr std::size_t kGlobalHeaderSize = 24;
constexpr std::size_t kRecordHeaderSize = 16;
constexpr std::size_t kEthernetHeaderSize = 14;
constexpr std::uint16_t kEtherTypeIpv4 = 0x0800;
constexpr std::size_t kMinIpv4HeaderSize = 20;
constexpr std::uint8_t kIpProtocolUdp = 17;
constexpr std::size_t kUdpHeaderSize = 8;

template <std::integral T>
T le_at(std::span<const std::uint8_t> data, std::size_t offset) {
  return read_le<T>(data.subspan(offset).first<sizeof(T)>());
}

template <std::integral T>
T be_at(std::span<const std::uint8_t> data, std::size_t offset) {
  return read_be<T>(data.subspan(offset).first<sizeof(T)>());
}

std::optional<UdpDatagram>
parse_ethernet_udp(std::span<const std::uint8_t> frame) {
  if (frame.size() < kEthernetHeaderSize ||
      be_at<std::uint16_t>(frame, 12) != kEtherTypeIpv4) {
    return std::nullopt;
  }

  const auto ip = frame.subspan(kEthernetHeaderSize);
  if (ip.size() < kMinIpv4HeaderSize) {
    return std::nullopt;
  }

  const std::size_t ip_header_size = (ip[0] & 0x0fu) * 4u;
  if (ip_header_size < kMinIpv4HeaderSize ||
      ip.size() < ip_header_size + kUdpHeaderSize || ip[9] != kIpProtocolUdp) {
    return std::nullopt;
  }

  const auto udp = ip.subspan(ip_header_size);
  const std::size_t udp_length = be_at<std::uint16_t>(udp, 4);
  if (udp_length < kUdpHeaderSize || udp_length > udp.size()) {
    return std::nullopt;
  }

  const auto payload = udp.subspan(kUdpHeaderSize, udp_length - kUdpHeaderSize);
  return UdpDatagram{
      .timestamp_us = 0,
      .src_port = be_at<std::uint16_t>(udp, 0),
      .dst_port = be_at<std::uint16_t>(udp, 2),
      .payload = {payload.begin(), payload.end()},
  };
}

} // namespace

std::expected<std::vector<UdpDatagram>, std::string>
read_pcap_udp(const std::filesystem::path &path) {
  std::error_code ec;
  const auto file_size = std::filesystem::file_size(path, ec);
  if (ec) {
    return std::unexpected("cannot read " + path.string() + ": " +
                           ec.message());
  }

  std::vector<std::uint8_t> bytes(file_size);
  std::ifstream file(path, std::ios::binary);
  if (!file.read(reinterpret_cast<char *>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()))) {
    return std::unexpected("failed to read " + path.string());
  }

  const std::span<const std::uint8_t> data{bytes};
  if (data.size() < kGlobalHeaderSize ||
      le_at<std::uint32_t>(data, 0) != kPcapMagicMicros) {
    return std::unexpected("not a little-endian microsecond pcap file");
  }
  if (le_at<std::uint32_t>(data, 20) != kLinkTypeEthernet) {
    return std::unexpected("unsupported link type, expected Ethernet");
  }

  std::vector<UdpDatagram> datagrams;
  std::size_t offset = kGlobalHeaderSize;
  while (offset + kRecordHeaderSize <= data.size()) {
    const auto ts_sec = le_at<std::uint32_t>(data, offset);
    const auto ts_usec = le_at<std::uint32_t>(data, offset + 4);
    const auto captured = le_at<std::uint32_t>(data, offset + 8);
    offset += kRecordHeaderSize;

    if (captured > data.size() - offset) {
      return std::unexpected("truncated packet record");
    }
    if (auto datagram = parse_ethernet_udp(data.subspan(offset, captured))) {
      datagram->timestamp_us = std::uint64_t{ts_sec} * 1'000'000 + ts_usec;
      datagrams.push_back(std::move(*datagram));
    }
    offset += captured;
  }
  return datagrams;
}

} // namespace mavsentinel

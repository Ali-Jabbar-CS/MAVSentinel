#include <gtest/gtest.h>
#include <mavsentinel/udp_socket.hpp>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <vector>

using mavsentinel::UdpSocket;

namespace {

void send_to_localhost(std::uint16_t port,
                       const std::vector<std::uint8_t> &bytes) {
  const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
  ASSERT_GE(fd, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  const auto sent =
      ::sendto(fd, bytes.data(), bytes.size(), 0,
               reinterpret_cast<const sockaddr *>(&addr), sizeof(addr));
  EXPECT_EQ(sent, static_cast<ssize_t>(bytes.size()));
  ::close(fd);
}

} // namespace

TEST(UdpSocket, ReceivesDatagramSentToItself) {
  auto sock = UdpSocket::bind(47998, std::chrono::milliseconds{500});
  ASSERT_TRUE(sock.has_value()) << sock.error();

  const std::vector<std::uint8_t> bytes{0xfd, 0x09, 0x00, 0x00, 0x2a};
  send_to_localhost(47998, bytes);

  const auto received = sock->receive();
  ASSERT_TRUE(received.has_value()) << received.error();
  EXPECT_EQ(*received, bytes);
}

TEST(UdpSocket, ReceiveTimesOutWithEmptyResult) {
  auto sock = UdpSocket::bind(47999, std::chrono::milliseconds{50});
  ASSERT_TRUE(sock.has_value()) << sock.error();

  const auto received = sock->receive();
  ASSERT_TRUE(received.has_value()) << received.error();
  EXPECT_TRUE(received->empty());
}

TEST(UdpSocket, SecondBindToSamePortFails) {
  auto first = UdpSocket::bind(47997, std::chrono::milliseconds{50});
  ASSERT_TRUE(first.has_value()) << first.error();

  const auto second = UdpSocket::bind(47997, std::chrono::milliseconds{50});
  EXPECT_FALSE(second.has_value());
}

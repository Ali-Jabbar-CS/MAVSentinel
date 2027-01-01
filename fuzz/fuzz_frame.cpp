#include <mavsentinel/frame.hpp>
#include <mavsentinel/ground_station.hpp>
#include <mavsentinel/messages.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data,
                                      std::size_t size) {
  const std::span<const std::uint8_t> input{data, size};

  mavsentinel::GroundStation station;
  station.ingest(input, 0);
  station.ingest(input, 20'000);

  if (input.empty()) {
    return 0;
  }
  constexpr std::array<std::uint32_t, 5> kDecodedIds{0, 24, 30, 33, 74};
  const auto payload = input.subspan(1, std::min<std::size_t>(size - 1, 255));

  mavsentinel::Frame frame;
  frame.msgid = kDecodedIds[input.front() % kDecodedIds.size()];
  frame.payload.assign(payload.begin(), payload.end());
  mavsentinel::decode_message(frame);
  return 0;
}

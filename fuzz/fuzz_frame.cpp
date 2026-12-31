#include <mavsentinel/frame.hpp>
#include <mavsentinel/messages.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data,
                                      std::size_t size) {
  mavsentinel::FrameParser parser;
  parser.feed(std::span<const std::uint8_t>{data, size});
  for (const auto &frame : parser.feed({})) {
    mavsentinel::decode_message(frame);
  }
  return 0;
}

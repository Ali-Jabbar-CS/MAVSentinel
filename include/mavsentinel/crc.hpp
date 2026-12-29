#pragma once

#include <cstdint>
#include <optional>
#include <span>

namespace mavsentinel {

std::uint16_t crc_accumulate(std::uint8_t byte, std::uint16_t crc) noexcept;

std::uint16_t frame_crc(std::span<const std::uint8_t> header_and_payload,
                        std::uint8_t crc_extra) noexcept;

std::optional<std::uint8_t> crc_extra_for(std::uint32_t msgid) noexcept;

} // namespace mavsentinel

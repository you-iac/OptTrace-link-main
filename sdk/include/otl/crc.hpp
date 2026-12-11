#pragma once

#include <cstddef>
#include <cstdint>

namespace otl {

// CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, no reflection, xorout 0.
std::uint16_t crc16_ccitt_false(const std::uint8_t* data, std::size_t len);

// CRC-32C (Castagnoli): reflected poly 0x82F63B78, init/xorout 0xFFFFFFFF.
std::uint32_t crc32c(const std::uint8_t* data, std::size_t len);

}  // namespace otl

#include "otl/protocol.hpp"

#include <algorithm>
#include <cstring>

#include "otl/crc.hpp"

namespace otl {
namespace {

std::uint32_t read_u32_le(const std::uint8_t* p) {
  return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

void append_u32_le(std::vector<std::uint8_t>& out, std::uint32_t value) {
  out.push_back(static_cast<std::uint8_t>(value & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
}

}  // namespace

std::vector<std::uint8_t> encode_frame(std::uint32_t id, const std::vector<std::uint8_t>& tp) {
  if (tp.empty() || tp.size() > kMaxTpSegment) {
    throw std::invalid_argument("TP segment must be 1..64 bytes");
  }
  if ((id & 0xE0000000u) != 0) {
    throw std::invalid_argument("ID uses bits above 28");
  }

  std::vector<std::uint8_t> frame;
  frame.reserve(kFrameOverhead + tp.size());
  frame.push_back(kSof0);
  frame.push_back(kSof1);
  frame.push_back(kFrameVersion);
  append_u32_le(frame, id);
  frame.push_back(static_cast<std::uint8_t>(tp.size()));
  frame.insert(frame.end(), tp.begin(), tp.end());

  const std::uint16_t crc =
      crc16_ccitt_false(frame.data() + 2, frame.size() - 2);  // VER..TP
  frame.push_back(static_cast<std::uint8_t>(crc & 0xFF));
  frame.push_back(static_cast<std::uint8_t>((crc >> 8) & 0xFF));
  return frame;
}

otl::optional<Frame> decode_frame(const std::uint8_t* data, std::size_t len) {
  if (data == nullptr || len < kFrameOverhead) {
    return otl::nullopt;
  }
  if (data[0] != kSof0 || data[1] != kSof1 || data[2] != kFrameVersion) {
    return otl::nullopt;
  }
  const std::uint8_t tp_len = data[7];
  if (tp_len < 1 || tp_len > kMaxTpSegment) {
    return otl::nullopt;
  }
  if (len != kFrameOverhead + tp_len) {
    return otl::nullopt;
  }
  const std::uint32_t id = read_u32_le(data + 3);
  if ((id & 0xE0000000u) != 0) {
    return otl::nullopt;
  }
  const std::uint16_t expected =
      static_cast<std::uint16_t>(data[8 + tp_len]) |
      (static_cast<std::uint16_t>(data[8 + tp_len + 1]) << 8);
  const std::uint16_t actual = crc16_ccitt_false(data + 2, 6 + tp_len);  // VER..TP
  if (expected != actual) {
    return otl::nullopt;
  }
  Frame frame;
  frame.id = id;
  frame.version = data[2];
  frame.tp.assign(data + 8, data + 8 + tp_len);
  return frame;
}

TpFrame parse_tp(const std::vector<std::uint8_t>& tp) {
  TpFrame out;
  if (tp.empty()) {
    return out;
  }
  const std::uint8_t pci = tp[0];
  if (pci <= 0x0F) {
    out.type = TpFrame::Type::Single;
    if (pci == 0x00) {
      if (tp.size() < 2) {
        out.type = TpFrame::Type::Invalid;
        return out;
      }
      const std::uint8_t length = tp[1];
      if (length > 62 || tp.size() != static_cast<std::size_t>(2 + length)) {
        out.type = TpFrame::Type::Invalid;
        return out;
      }
      out.data.assign(tp.begin() + 2, tp.end());
    } else {
      const std::uint8_t length = pci;
      if (tp.size() != static_cast<std::size_t>(1 + length)) {
        out.type = TpFrame::Type::Invalid;
        return out;
      }
      out.data.assign(tp.begin() + 1, tp.end());
    }
    return out;
  }
  if (pci == 0x10) {
    if (tp.size() < 6 || tp.size() > kMaxTpSegment) {
      out.type = TpFrame::Type::Invalid;
      return out;
    }
    out.type = TpFrame::Type::First;
    out.total_length = read_u32_le(tp.data() + 1);
    if (out.total_length == 0 || out.total_length > kMaxMessageSize) {
      out.type = TpFrame::Type::Invalid;
      return out;
    }
    out.data.assign(tp.begin() + 5, tp.end());
    return out;
  }
  if ((pci & 0xF0) == 0x20) {
    out.type = TpFrame::Type::Consecutive;
    out.sequence = static_cast<std::uint8_t>(pci & 0x0F);
    out.data.assign(tp.begin() + 1, tp.end());
    return out;
  }
  if ((pci & 0xF0) == 0x30) {
    if (tp.size() < 3) {
      out.type = TpFrame::Type::Invalid;
      return out;
    }
    out.type = TpFrame::Type::FlowControl;
    out.flow_status = static_cast<std::uint8_t>(pci & 0x0F);
    out.block_size = tp[1];
    out.stmin = tp[2];
    return out;
  }
  return out;  // Invalid
}

std::vector<std::vector<std::uint8_t>> segment_message(const std::vector<std::uint8_t>& message) {
  if (message.size() > kMaxMessageSize) {
    throw std::length_error("message exceeds kMaxMessageSize");
  }
  std::vector<std::vector<std::uint8_t>> segments;
  if (message.empty()) {
    segments.push_back({0x00, 0x00});
    return segments;
  }
  if (message.size() <= 7) {
    std::vector<std::uint8_t> sf;
    sf.reserve(1 + message.size());
    sf.push_back(static_cast<std::uint8_t>(message.size()));
    sf.insert(sf.end(), message.begin(), message.end());
    segments.push_back(std::move(sf));
    return segments;
  }
  if (message.size() <= 62) {
    std::vector<std::uint8_t> sf;
    sf.reserve(2 + message.size());
    sf.push_back(0x00);
    sf.push_back(static_cast<std::uint8_t>(message.size()));
    sf.insert(sf.end(), message.begin(), message.end());
    segments.push_back(std::move(sf));
    return segments;
  }

  constexpr std::size_t first_chunk = kMaxTpSegment - 5;  // 59
  constexpr std::size_t next_chunk = kMaxTpSegment - 1;   // 63
  std::vector<std::uint8_t> ff;
  ff.reserve(kMaxTpSegment);
  ff.push_back(0x10);
  append_u32_le(ff, static_cast<std::uint32_t>(message.size()));
  ff.insert(ff.end(), message.begin(), message.begin() + first_chunk);
  segments.push_back(std::move(ff));

  std::size_t offset = first_chunk;
  std::uint8_t sequence = 1;
  while (offset < message.size()) {
    const std::size_t chunk = std::min(next_chunk, message.size() - offset);
    std::vector<std::uint8_t> cf;
    cf.reserve(1 + chunk);
    cf.push_back(static_cast<std::uint8_t>(0x20 | (sequence & 0x0F)));
    cf.insert(cf.end(), message.begin() + offset, message.begin() + offset + chunk);
    segments.push_back(std::move(cf));
    offset += chunk;
    sequence = static_cast<std::uint8_t>((sequence + 1) & 0x0F);
  }
  return segments;
}

std::vector<std::uint8_t> make_flow_control(std::uint8_t status, std::uint8_t block_size,
                                            std::uint8_t stmin) {
  return {static_cast<std::uint8_t>(0x30 | (status & 0x0F)), block_size, stmin};
}

std::vector<std::uint8_t> encode_bp_frame(const BpFrame& frame) {
  if (frame.data.size() > kBpMaxData) {
    throw std::invalid_argument("BP data exceeds 4096 bytes");
  }
  std::vector<std::uint8_t> out;
  out.reserve(kBpOverhead + frame.data.size());
  out.push_back(kSof0);
  out.push_back(kBpSof1);
  out.push_back(frame.version);
  out.push_back(frame.node);
  out.push_back(static_cast<std::uint8_t>(frame.type));
  out.push_back(static_cast<std::uint8_t>(frame.data.size() & 0xFF));
  out.push_back(static_cast<std::uint8_t>((frame.data.size() >> 8) & 0xFF));
  append_u32_le(out, frame.transfer_id);
  append_u32_le(out, frame.sequence);
  out.insert(out.end(), frame.data.begin(), frame.data.end());
  const std::uint32_t crc = crc32c(out.data() + 2, out.size() - 2);
  append_u32_le(out, crc);
  return out;
}

otl::optional<BpFrame> decode_bp_frame(const std::uint8_t* data, std::size_t len) {
  if (data == nullptr || len < kBpOverhead) return otl::nullopt;
  if (data[0] != kSof0 || data[1] != kBpSof1) return otl::nullopt;
  if (data[2] != kFrameVersion) return otl::nullopt;
  const std::uint16_t payload_len = static_cast<std::uint16_t>(data[5]) |
                                    (static_cast<std::uint16_t>(data[6]) << 8);
  if (payload_len > kBpMaxData) return otl::nullopt;
  if (len != kBpOverhead + payload_len) return otl::nullopt;
  const std::uint32_t expected = read_u32_le(data + len - 4);
  const std::uint32_t actual = crc32c(data + 2, len - 6);
  if (expected != actual) return otl::nullopt;
  BpFrame frame;
  frame.version = data[2];
  frame.node = data[3];
  frame.type = static_cast<BpType>(data[4]);
  frame.transfer_id = read_u32_le(data + 7);
  frame.sequence = read_u32_le(data + 11);
  frame.data.assign(data + 15, data + 15 + payload_len);
  return frame;
}

}  // namespace otl

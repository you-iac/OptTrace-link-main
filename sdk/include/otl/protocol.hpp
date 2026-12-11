#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "otl/optional.hpp"

namespace otl {

constexpr std::uint8_t kSof0 = 0xA5;
constexpr std::uint8_t kSof1 = 0x5A;
constexpr std::uint8_t kBpSof1 = 0x5B;
constexpr std::size_t kBpOverhead = 19;
constexpr std::size_t kBpMaxData = 4096;
constexpr std::uint8_t kFrameVersion = 0x01;
constexpr std::size_t kMaxTpSegment = 64;
constexpr std::size_t kFrameOverhead = 10;  // SOF(2) + VER(1) + ID(4) + LEN(1) + CRC(2)
constexpr std::uint32_t kMaxMessageSize = 1024 * 1024;

// Service codes.
constexpr std::uint8_t kSvcMgmt = 0x01;
constexpr std::uint8_t kSvcRead = 0x02;
constexpr std::uint8_t kSvcWrite = 0x03;
constexpr std::uint8_t kSvcAction = 0x04;
constexpr std::uint8_t kSvcEvent = 0x05;
constexpr std::uint8_t kSvcTelemetry = 0x06;
constexpr std::uint8_t kSvcLog = 0x08;

// Result codes.
constexpr std::uint8_t kResultOk = 0x00;
constexpr std::uint8_t kResultAccepted = 0x01;
constexpr std::uint8_t kResultInvalid = 0x02;
constexpr std::uint8_t kResultState = 0x03;
constexpr std::uint8_t kResultUnsupported = 0x04;
constexpr std::uint8_t kResultBusy = 0x05;
constexpr std::uint8_t kResultDenied = 0x06;
constexpr std::uint8_t kResultFailed = 0x07;

inline std::uint32_t make_id(std::uint8_t pri, std::uint8_t dir, std::uint8_t svc,
                             std::uint8_t grp, std::uint8_t obj, std::uint8_t node) {
  return (static_cast<std::uint32_t>(pri & 0x07) << 26) |
         (static_cast<std::uint32_t>(dir & 0x01) << 25) |
         (static_cast<std::uint32_t>(svc & 0x1F) << 20) |
         (static_cast<std::uint32_t>(grp & 0x0F) << 16) |
         (static_cast<std::uint32_t>(obj & 0xFF) << 8) |
         static_cast<std::uint32_t>(node & 0xFF);
}

inline std::uint8_t id_pri(std::uint32_t id) { return static_cast<std::uint8_t>((id >> 26) & 0x07); }
inline std::uint8_t id_dir(std::uint32_t id) { return static_cast<std::uint8_t>((id >> 25) & 0x01); }
inline std::uint8_t id_svc(std::uint32_t id) { return static_cast<std::uint8_t>((id >> 20) & 0x1F); }
inline std::uint8_t id_grp(std::uint32_t id) { return static_cast<std::uint8_t>((id >> 16) & 0x0F); }
inline std::uint8_t id_obj(std::uint32_t id) { return static_cast<std::uint8_t>((id >> 8) & 0xFF); }
inline std::uint8_t id_node(std::uint32_t id) { return static_cast<std::uint8_t>(id & 0xFF); }

struct Frame {
  std::uint32_t id = 0;
  std::uint8_t version = kFrameVersion;
  std::vector<std::uint8_t> tp;
};

// Encode a complete CP frame. Throws std::invalid_argument on bad input.
std::vector<std::uint8_t> encode_frame(std::uint32_t id, const std::vector<std::uint8_t>& tp);

// Decode one complete CP frame. Returns otl::nullopt on any validation failure.
otl::optional<Frame> decode_frame(const std::uint8_t* data, std::size_t len);

struct TpFrame {
  enum class Type { Invalid, Single, First, Consecutive, FlowControl };
  Type type = Type::Invalid;
  std::uint8_t sequence = 0;      // CF sequence
  std::uint8_t flow_status = 0;   // FC status
  std::uint8_t block_size = 0;    // FC block size
  std::uint8_t stmin = 0;         // FC STmin
  std::uint32_t total_length = 0; // FF total application length
  std::vector<std::uint8_t> data;
};

TpFrame parse_tp(const std::vector<std::uint8_t>& tp);

// Segment an application message into TP segments (each 1..64 bytes).
std::vector<std::vector<std::uint8_t>> segment_message(const std::vector<std::uint8_t>& message);

std::vector<std::uint8_t> make_flow_control(std::uint8_t status, std::uint8_t block_size,
                                            std::uint8_t stmin);

enum class BpType : std::uint8_t {
  Open = 0x01,
  OpenAck = 0x02,
  Data = 0x03,
  Close = 0x04,
  CloseAck = 0x05,
  Abort = 0x06,
  Error = 0x07,
};

struct BpFrame {
  std::uint8_t version = kFrameVersion;
  std::uint8_t node = 0;
  BpType type = BpType::Open;
  std::uint32_t transfer_id = 0;
  std::uint32_t sequence = 0;
  std::vector<std::uint8_t> data;
};

std::vector<std::uint8_t> encode_bp_frame(const BpFrame& frame);
otl::optional<BpFrame> decode_bp_frame(const std::uint8_t* data, std::size_t len);

}  // namespace otl

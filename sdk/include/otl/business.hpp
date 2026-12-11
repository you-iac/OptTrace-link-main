#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace otl {

struct StartResult {
  std::uint32_t task_id = 0;
  std::uint32_t session_id = 0;
  std::uint32_t params_hash = 0;
};

struct ActiveTask {
  std::uint32_t task_id = 0;
  std::uint32_t session_id = 0;
  std::uint8_t state = 0;
  std::uint64_t started_utc_ns = 0;
  std::uint32_t params_hash = 0;
};

struct StorageInfo {
  std::uint64_t total_bytes = 0;
  std::uint64_t free_bytes = 0;
  std::uint8_t state = 0;
};

struct FormatProgress {
  std::uint8_t state = 0;
  std::uint8_t percent = 0;
  std::uint32_t eta_s = 0;
};

struct TimeInfo {
  std::uint64_t utc_ns = 0;
  std::uint64_t mono_ns = 0;
  std::uint8_t sync_state = 0;
  std::uint32_t uncertainty_ns = 0;
};

struct LicenseStatus {
  std::uint8_t state = 0;
  std::uint8_t flags = 0;
  std::uint16_t detail = 0;
  std::uint32_t expiry_utc = 0;
  std::string info;
};

struct Limits {
  std::uint32_t max_tp_message = 0;
  std::uint32_t max_read_len = 0;
  std::uint16_t max_chunk = 0;
  std::uint8_t max_transfers = 0;
  std::uint8_t max_subscriptions = 0;
  std::uint16_t dedup_window_ms = 0;
  std::uint8_t tp_seg_max = 0;
  std::uint8_t reserved = 0;
};

}  // namespace otl

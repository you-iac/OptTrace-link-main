#include <cstdint>
#include <cstdio>
#include <vector>

#include "otl/huafei.hpp"
#include "otl/huafei_mock.hpp"

namespace {

bool check(const std::vector<std::uint8_t>& actual,
           const std::vector<std::uint8_t>& expected) {
  if (actual == expected) return true;
  std::printf("frame mismatch\n");
  return false;
}

}  // namespace

int main() {
  // Reference: START_PROJ padded to 5-byte payload.
  const std::vector<std::uint8_t> start_expected = {0xFF, 0x5A, 0x5B, 0x5C, 0x06, 0x00,
                                                    0x11, 0x00, 0x00, 0x00, 0x00, 0x11};
  if (!check(otl::encode_huafei_frame(0x11, {}), start_expected)) return 1;

  // Reference: GET_NEED_SPACE(1800) -> payload 15 08 07 00 00, sum 0x24.
  const std::vector<std::uint8_t> space_expected = {0xFF, 0x5A, 0x5B, 0x5C, 0x06, 0x00,
                                                    0x15, 0x08, 0x07, 0x00, 0x00, 0x24};
  if (!check(otl::encode_huafei_frame(0x15, {0x08, 0x07, 0x00, 0x00}), space_expected)) return 1;

  std::vector<std::uint8_t> buffer = start_expected;
  otl::HuafeiFrame frame;
  std::vector<std::uint8_t> raw_frame;
  if (!otl::decode_huafei_frame(buffer, frame, &raw_frame) || frame.func != 0x11 ||
      !buffer.empty() || raw_frame != start_expected) {
    return 1;
  }

  std::string error;
  auto mock = otl::HuafeiMockDevice::bind(0, &error);
  if (!mock) {
    std::printf("Huafei mock bind failed: %s\n", error.c_str());
    return 1;
  }
  auto client = otl::HuafeiClient::connect("127.0.0.1", mock->local_port(), &error);
  if (!client) {
    std::printf("Huafei connect failed: %s\n", error.c_str());
    return 1;
  }
  int tx_frames = 0;
  int rx_frames = 0;
  bool framed = true;
  client->set_raw_frame_hook([&](bool tx, const std::uint8_t* data, std::size_t len) {
    if (len < 6 || data[0] != 0xFF || data[1] != 0x5A || data[2] != 0x5B ||
        data[3] != 0x5C) {
      framed = false;
      return;
    }
    const std::size_t total = 6 + static_cast<std::size_t>(data[4]) +
                              (static_cast<std::size_t>(data[5]) << 8);
    if (total != len) framed = false;
    if (tx) ++tx_frames; else ++rx_frames;
  });
  if (!client->start(&error)) {
    std::printf("Huafei start failed: %s\n", error.c_str());
    return 1;
  }
  if (tx_frames == 0 || rx_frames == 0 || !framed) {
    std::printf("Huafei raw hook test failed\n");
    return 1;
  }
  client->close();

  std::printf("Huafei frame test: ok\n");
  return 0;
}

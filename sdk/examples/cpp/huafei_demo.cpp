// Huafei legacy protocol example (dual-stack SDK).
#include <iostream>
#include <stdexcept>

#include "otl/huafei.hpp"
#include "otl/huafei_mock.hpp"

int main() {
  try {
    std::string error;
    auto device = otl::HuafeiMockDevice::bind(0, &error);
    if (!device) throw std::runtime_error(error);

    auto camera = otl::HuafeiClient::connect("127.0.0.1", device->local_port(), &error);
    if (!camera) throw std::runtime_error(error);

    otl::HuafeiHeartbeat heartbeat;
    if (camera->poll_heartbeat(&heartbeat, 1000, &error) != 1) {
      throw std::runtime_error("heartbeat failed: " + error);
    }
    std::cout << "heartbeat total=" << heartbeat.total_mb
              << " free=" << heartbeat.free_mb
              << " project=" << static_cast<unsigned>(heartbeat.project_status) << "\n";

    if (!camera->start(&error)) throw std::runtime_error("start failed: " + error);
    if (!camera->set_flight_height(120, &error)) {
      throw std::runtime_error("set height failed: " + error);
    }

    std::uint32_t need_mb = 0;
    if (!camera->get_need_space(60, &need_mb, &error)) {
      throw std::runtime_error("need space failed: " + error);
    }
    std::cout << "need_space_60s=" << need_mb << " MB\n";

    std::uint32_t video_type = 0;
    if (!camera->set_video_type(2, &error) || !camera->get_video_type(&video_type, &error)) {
      throw std::runtime_error("video type failed: " + error);
    }
    std::cout << "video_type=" << video_type << "\n";

    if (!camera->auto_calibration(&error) || !camera->format_ssd(&error)) {
      throw std::runtime_error("calibration/format failed: " + error);
    }
    if (!camera->send_gps(1794363258ULL, 116.4, 39.9, 100.0, 1.0, 2.0, 3.0, &error)) {
      throw std::runtime_error("gps failed: " + error);
    }
    if (!camera->stop(&error)) throw std::runtime_error("stop failed: " + error);
    camera->close();
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "Huafei example failed: " << error.what() << "\n";
    return 1;
  }
}

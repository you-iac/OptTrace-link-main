// OTL SDK C++ example. Uses typed Client business methods only.
#include <cstdint>
#include <iostream>
#include <stdexcept>

#include "otl/client.hpp"
#include "otl/mock_device.hpp"

int main() {
  using namespace otl;
  try {
    auto pair = make_loopback_pair();
    MockDevice device(pair.second, 1);
    device.start();
    Client client(pair.first, 1);

    const Identity identity = client.identify();
    std::cout << "identity: node=" << static_cast<unsigned>(identity.node_id)
              << " vendor=" << identity.vendor << " product=" << identity.product
              << "\n";

    std::cout << "exposure: " << client.get_exposure_us() << " us\n";
    if (client.set_exposure_us(1234).result != kResultOk) {
      throw std::runtime_error("set exposure failed");
    }

    std::cout << "frame rate: " << client.get_frame_rate_x100() / 100.0 << " fps\n";
    std::cout << "device state: " << static_cast<unsigned>(client.get_device_state()) << "\n";

    client.hello(0x12345678);
    const StartResult started = client.start_acquisition(0, "demo_line_scan");
    std::cout << "start: task=0x" << std::hex << started.task_id << " session=0x"
              << started.session_id << std::dec << "\n";

    const ActiveTask active = client.get_active_task();
    std::cout << "active: task=0x" << std::hex << active.task_id << std::dec
              << " state=" << static_cast<unsigned>(active.state) << "\n";

    if (client.stop_acquisition().result != kResultAccepted) {
      throw std::runtime_error("stop rejected");
    }

    for (int i = 0; i < 5; ++i) {
      auto event = client.poll_event(500);
      if (!event) continue;
      std::cout << "event: seq=" << event->seq << " code=0x" << std::hex << event->code
                << std::dec << "\n";
      if (event->code == 0x0010) break;
    }

    auto telemetry = client.poll_telemetry(1000);
    if (telemetry) {
      std::cout << "telemetry: seq=" << telemetry->seq << "\n";
    }

    std::cout << "defined devices: " << client.get_device_count() << "\n";
    const auto motor = client.get_device_descriptor(1);
    std::cout << "device[1]: " << motor.name << " type=0x" << std::hex << motor.device_type
              << std::dec << "\n";

    device.stop();
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "example failed: " << error.what() << "\n";
    return 1;
  }
}

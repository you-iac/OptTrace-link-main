#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>

#include "otl/client.hpp"
#include "otl/link.hpp"
#include "otl/mock_device.hpp"

namespace {

bool near(float a, float b, float epsilon = 1e-4f) {
  return std::fabs(a - b) <= epsilon;
}

}  // namespace

int main() {
  using namespace otl;
  auto pair = make_loopback_pair();
  auto device = std::make_shared<MockDevice>(pair.second, 1, 0);
  device->start();
  Client client(pair.first, 1);

  bool ok = true;
  try {
    const Identity identity = client.identify();
    if (identity.vendor != "OPT" || identity.product != "2PE" ||
        identity.serial != "DEMO000000") {
      ok = false;
    }
    if (client.get_vendor_name() != "OPT" || client.get_product_name() != "2PE" ||
        client.get_serial_string() != "DEMO000000") {
      ok = false;
    }
    const LicenseStatus license = client.get_license_status();
    if (license.state != 0 || !client.is_authorized() || license.info.empty()) ok = false;
    device->set_identity_strings("0123456789ABCDEF", "FEDCBA9876543210",
                                 "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF");
    int raw_tx = 0;
    int raw_rx = 0;
    bool raw_prefix = true;
    client.set_raw_frame_hook([&](bool tx, const std::uint8_t* data, std::size_t len) {
      if (len < 2 || data[0] != 0xA5 || data[1] != 0x5A) raw_prefix = false;
      if (tx) ++raw_tx; else ++raw_rx;
    });
    (void)client.identify();
    if (raw_tx == 0 || raw_rx == 0 || !raw_prefix) ok = false;
    client.set_raw_frame_hook(nullptr);
    const Identity wide = client.identify();
    if (wide.vendor != "0123456789ABCDEF" || wide.product != "FEDCBA9876543210" ||
        wide.serial.size() != 64) {
      ok = false;
    }

    {
      const auto dictionary = client.get_dictionary();
      if (!dictionary.crc_valid || dictionary.count == 0) ok = false;
      const auto descriptor = client.get_descriptor(0x0201, 0);
      if (descriptor.addr != 0x0201) ok = false;
      const auto sessions = client.list_sessions();
      if (sessions.empty()) ok = false;
      else {
        const auto files = client.list_files(sessions[0].session_id);
        if (files.size() != 2) ok = false;
        const auto head = client.read_file(sessions[0].session_id, 2, 1, 3);
        if (head != std::vector<std::uint8_t>{1, 2, 3}) ok = false;
      }
      const auto sources = client.get_preview_sources();
      if (sources.size() != 3) ok = false;
      const auto state = client.get_preview_state();
      if (state.source != 0) ok = false;
      const auto profiles = client.get_preview_profiles();
      if (profiles.empty() || profiles[0].width == 0) ok = false;
    }

    client.hello(0x00000031);
    if (client.get_device_alias() != "OptTrace mock") ok = false;
    if (client.set_device_alias("extended-camera").result != kResultOk) ok = false;
    if (client.get_device_alias() != "extended-camera") ok = false;
    if (client.get_mount_path() != "/media/nvme") ok = false;

    if (client.get_line_period_us() != 10000) ok = false;
    if (client.set_line_period_us(5000).result != kResultOk) ok = false;
    if (client.get_line_period_us() != 5000) ok = false;

    if (client.get_frame_rate_x100() != 1000) ok = false;
    if (client.set_frame_rate_x100(3000).result != kResultOk) ok = false;
    if (client.get_frame_rate_x100() != 3000) ok = false;

    if (client.get_timing_mode() != 0) ok = false;
    if (client.set_timing_mode(1).result != kResultOk) ok = false;
    if (client.get_timing_mode() != 1) ok = false;

    objects::AutoExposure ae;
    ae.enable = 1;
    ae.mode = 1;
    ae.target_luma = 600;
    ae.roi = {10, 20, 300, 200};
    ae.min_exposure_us = 100;
    ae.max_exposure_us = 8000;
    if (client.set_auto_exposure(ae).result != kResultOk) ok = false;
    const auto ae_read = client.get_auto_exposure();
    if (ae_read.enable != 1 || ae_read.target_luma != 600 || ae_read.roi.width != 300) {
      ok = false;
    }
    if (client.auto_exposure_once(100).result != kResultOk) ok = false;
    const auto ae_state = client.get_auto_exposure_state();
    if (ae_state.state != 2 || ae_state.applied_exposure_us != 7500) ok = false;

    const auto focus = client.autofocus(0, {0, 0, 0, 0}, 500);
    if (focus.job_id != 1 || focus.position != 120 || !near(focus.score, 0.92f)) ok = false;

    objects::CaptureProfile capture;
    capture.scan_mode = 1;
    capture.scan_half_angle_deg = 20;
    capture.duration_s = 1800;
    capture.flags = 1;
    if (client.set_capture_profile(capture).result != kResultOk) ok = false;
    const auto capture_read = client.get_capture_profile();
    if (capture_read.scan_mode != 1 || capture_read.scan_half_angle_deg != 20 ||
        capture_read.flags != 1) {
      ok = false;
    }

    const auto position = client.get_position();
    if (position.fix_type != 4 || !near(position.altitude_m, 100.0f)) ok = false;
    const auto attitude = client.get_attitude();
    if (!near(attitude.yaw_deg, 90.0f)) ok = false;
    const auto flight = client.get_flight_status();
    if (flight.flight_status != 2 || !near(flight.height_m, 120.0f)) ok = false;
    const auto sync = client.get_time_sync_status();
    if (sync.pps_state != 1 || sync.uncertainty_ns != 500) ok = false;

    if (client.get_rgb_focus() != 50) ok = false;
    if (client.set_rgb_focus(80).result != kResultOk) ok = false;
    if (client.get_rgb_focus() != 80) ok = false;
    if (client.set_rgb_ev_x10(-5).result != kResultOk) ok = false;
    if (client.get_rgb_ev_x10() != -5) ok = false;
    if (client.set_lens_focal_mm(35.0f).result != kResultOk) ok = false;
    if (!near(client.get_lens_focal_mm(), 35.0f)) ok = false;

    if (client.get_storage_target() != 0) ok = false;
    if (client.set_storage_target(1).result != kResultOk) ok = false;
    if (client.get_storage_target() != 1) ok = false;

    const auto gimbal = client.get_gimbal_state();
    if (gimbal.mode != 1 || !near(gimbal.pitch_deg, 0.0f)) ok = false;
    const auto limits = client.get_gimbal_limits();
    if (!near(limits.pitch_min_deg, -90.0f)) ok = false;

    objects::GimbalControl control;
    control.mode = 0;
    control.axis_mask = 0x07;
    control.pitch_deg = 10.0f;
    control.roll_deg = 2.0f;
    control.yaw_deg = 45.0f;
    if (client.gimbal_control(control).result != kResultAccepted) ok = false;
    const auto moved = client.get_gimbal_state();
    if (!near(moved.pitch_deg, 10.0f) || !near(moved.yaw_deg, 45.0f)) ok = false;
    if (client.gimbal_reset(0).result != kResultOk) ok = false;
    if (client.get_gimbal_state().reset_state != 2) ok = false;

    objects::GimbalSweepStart sweep;
    sweep.axis = 0;
    sweep.half_angle_deg = 20;
    sweep.period_ms = 2000;
    sweep.speed_dps = 30;
    sweep.count = 0;
    if (client.gimbal_sweep_start(sweep).result != kResultAccepted) ok = false;
    if (client.get_gimbal_sweep_status().state != 1) ok = false;
    if (client.gimbal_sweep_stop().result != kResultOk) ok = false;
    if (client.get_gimbal_sweep_status().state != 2) ok = false;

    const std::uint32_t copy_job = client.copy_session(0x0000A001, "copy_01", 0x4F544C21);
    if (copy_job != 1) ok = false;
    const auto copy = client.get_copy_progress(copy_job);
    if (copy.job_id != 1 || copy.bytes_total != 1024) ok = false;

    const auto power = client.get_power_status();
    if (power.input_voltage_mv != 24000 || power.input_current_ma != 1500) ok = false;
    const auto cpu = client.get_cpu_status();
    if (cpu.cpu_temp_c_x10 != 380 || cpu.cpu_freq_mhz != 1800) ok = false;
    if (client.shutdown(0).result != kResultOk) ok = false;

    if (client.get_device_count() != 3) ok = false;
    const auto device_ids = client.list_device_ids();
    if (device_ids.size() != 3 || device_ids[0] != 1 || device_ids[1] != 2 ||
        device_ids[2] != 3) {
      ok = false;
    }
    const auto motor_desc = client.get_device_descriptor(1);
    if (motor_desc.device_type != device::kTypeRotaryMotor || motor_desc.channel_count != 3 ||
        motor_desc.name != "pan_motor") {
      ok = false;
    }
    const auto channel_ids = client.list_channel_ids(1);
    if (channel_ids.size() != 3 || channel_ids[0] != 1 || channel_ids[2] != 3) ok = false;

    const std::uint32_t motor_uid = device::make_uid(1, 1, 1);
    const auto axis = client.get_channel_descriptor(motor_uid);
    if (axis.kind != device::kKindMotorAxis || axis.unit != device::kUnitDeg ||
        axis.name != "angle") {
      ok = false;
    }
    if (client.move_angle(motor_uid, 90.0f, 30.0f, 60.0f, 0).result != kResultAccepted) {
      ok = false;
    }
    const auto motor = client.get_motor_status(motor_uid);
    if (!near(motor.position, 90.0f) || motor.encoder_valid != 1) ok = false;
    const auto encoder = client.read_encoder(device::make_uid(1, 1, 2));
    if (encoder.count != 9000) ok = false;
    if (client.home_motor(motor_uid, 2).result != kResultAccepted) ok = false;
    if (client.stop_motor(motor_uid, 1).result != kResultAccepted) ok = false;

    const std::uint32_t linear_uid = device::make_uid(1, 3, 1);
    if (client.move_travel(linear_uid, 50.0f, 10.0f, 20.0f, 0).result != kResultAccepted) {
      ok = false;
    }
    if (!near(client.get_motor_status(linear_uid).position, 50.0f)) ok = false;

    const std::uint32_t relay_uid = device::make_uid(1, 2, 1);
    if (client.control_bool(relay_uid, true).result != kResultOk) ok = false;
    if (!client.read_sensor_bool(device::make_uid(1, 2, 3))) ok = false;
    if (!near(client.read_sensor_numeric(device::make_uid(1, 2, 4)), 12.0f)) ok = false;
    if (client.control_numeric(device::make_uid(1, 2, 2), 5.0f).result != kResultOk) {
      ok = false;
    }
    const auto device_status = client.get_device_status(relay_uid);
    if (device_status.state != 0 || device_status.error_code != 0) ok = false;

    device::PeriodicStart periodic;
    periodic.profile = device::kPeriodicSweep;
    periodic.period_ms = 2000;
    periodic.count = 0;
    periodic.p1 = -20.0f;
    periodic.p2 = 20.0f;
    periodic.speed = 30.0f;
    periodic.accel = 60.0f;
    if (client.start_periodic(motor_uid, periodic).result != kResultAccepted) ok = false;
    if (client.get_periodic_status(motor_uid).state != 1) ok = false;
    if (client.stop_periodic(motor_uid).result != kResultOk) ok = false;
    if (client.get_periodic_status(motor_uid).state != 2) ok = false;
  } catch (const std::exception& error) {
    std::cerr << "objects test exception: " << error.what() << "\n";
    ok = false;
  }

  device->stop();
  if (!ok) {
    std::cerr << "objects test failed\n";
    return 1;
  }
  std::cout << "objects test: camera, telemetry, gimbal, copy, power, device control ok\n";
  return 0;
}

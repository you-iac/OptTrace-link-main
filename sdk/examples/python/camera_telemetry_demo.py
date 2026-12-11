"""OTL SDK v0.7 camera timing/AE/autofocus demo (loopback mock)."""

from otl_sdk import AutoExposure, CaptureProfile, Client, GimbalControl, GimbalSweepStart


def main() -> None:
    with Client.loopback() as client:
        client.hello()
        print("alias:", client.get_device_alias())
        print("mount:", client.get_mount_path())

        print("line period:", client.get_line_period_us(), "us")
        client.set_line_period_us(5000)
        client.set_frame_rate_x100(3000)
        client.set_timing_mode(1)
        print("frame rate:", client.get_frame_rate_x100() / 100.0, "fps")
        print("timing mode:", client.get_timing_mode())

        ae = AutoExposure(
            enable=1,
            mode=1,
            metering=3,
            flags=4,
            target_luma=600,
            roi=(10, 20, 300, 200),
            min_exposure_us=100,
            max_exposure_us=8000,
            max_gain_x100=1200,
            speed=2,
        )
        client.set_auto_exposure(ae)
        print("AE:", client.get_auto_exposure())
        client.auto_exposure_once(100)
        print("AE state:", client.get_auto_exposure_state())

        focus = client.autofocus(0, (0, 0, 0, 0), 500)
        print("focus:", focus)

        profile = CaptureProfile(1, 0, 1, 20, 1800, 50, 25)
        client.set_capture_profile(profile)
        print("capture:", client.get_capture_profile())

        print("position:", client.get_position())
        print("attitude:", client.get_attitude())
        print("flight:", client.get_flight_status())
        print("time sync:", client.get_time_sync_status())

        client.set_rgb_focus(80)
        print("RGB focus:", client.get_rgb_focus(), "lens:", client.get_lens_focal_mm())
        client.set_storage_target(1)

        print("gimbal:", client.get_gimbal_state())
        print("gimbal limits:", client.get_gimbal_limits())
        client.gimbal_control(GimbalControl(0, 0x07, 10.0, 2.0, 45.0))
        client.gimbal_reset(0)
        client.gimbal_sweep_start(GimbalSweepStart(0, 20, 2000, 30, 0))
        print("sweep:", client.get_gimbal_sweep_status())
        client.gimbal_sweep_stop()

        job = client.copy_session(0x0000A001, "copy_01", 0x4F544C21)
        print("copy:", client.get_copy_progress(job))
        print("power:", client.get_power_status())
        print("cpu:", client.get_cpu_status())
        client.shutdown(0)


if __name__ == "__main__":
    main()

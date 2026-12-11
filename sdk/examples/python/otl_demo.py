#!/usr/bin/env python3
"""OTL SDK Python example using typed business APIs only."""

from __future__ import annotations

import sys

from otl_sdk import Client, OtlError, architecture, pointer_bits


def main() -> int:
    print(f"OTL SDK target: {architecture()} ({pointer_bits()}-bit)")
    try:
        with Client.loopback() as camera:
            identity = camera.identify()
            print(
                "identity: node={} vendor={} product={}".format(
                    identity.node_id, identity.vendor, identity.product
                )
            )

            print("exposure:", camera.get_exposure_us(), "us")
            print("set exposure:", camera.set_exposure_us(1234).result)
            print("frame rate:", camera.get_frame_rate_x100() / 100.0, "fps")
            print("device state:", camera.get_device_state())

            camera.hello(0x12345678)
            started = camera.start_acquisition(0, "demo_line_scan")
            print(
                "start: task=0x{:08X} session=0x{:08X}".format(
                    started.task_id, started.session_id
                )
            )
            active = camera.get_active_task()
            print("active: task=0x{:08X} state={}".format(active.task_id, active.state))
            print("stop:", camera.stop_acquisition().result)

            for _ in range(5):
                event = camera.poll_event(500)
                if event is None:
                    continue
                print(f"event: seq={event.seq} code=0x{event.code:04X}")
                if event.code == 0x0010:
                    break

            telemetry = camera.poll_telemetry(1000)
            if telemetry is not None:
                print(f"telemetry: seq={telemetry.seq}")

            print("defined devices:", camera.get_device_count())
            descriptor = camera.get_device_descriptor(1)
            print("device[1]:", descriptor.name, hex(descriptor.device_type))
        return 0
    except OtlError as error:
        print(f"OTL error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())

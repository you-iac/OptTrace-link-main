#!/usr/bin/env python3
"""Huafei legacy protocol example (dual-stack SDK).

Run with:
    $env:PYTHONPATH = "sdk/python"       # PowerShell
    export PYTHONPATH=sdk/python         # Linux/macOS
    python sdk/examples/python/huafei_demo.py
"""
from __future__ import annotations

import sys

from otl_sdk import HuafeiClient, MockHuafeiDevice, OtlError


def main() -> int:
    try:
        with MockHuafeiDevice() as device:
            with HuafeiClient.connect("127.0.0.1", device.port) as camera:
                heartbeat = camera.poll_heartbeat(1000)
                print(f"heartbeat: {heartbeat}")

                print("start:", camera.start())
                print("set height:", camera.set_flight_height(120))
                print("need space:", camera.get_need_space(60), "MB")
                print("get video:", camera.get_video_type())
                print("set video:", camera.set_video_type(2))
                print("get video:", camera.get_video_type())
                print("calibration:", camera.auto_calibration())
                print("format:", camera.format_ssd())
                print("gps:", camera.send_gps(
                    1794363258, 116.4, 39.9, 100.0, 1.0, 2.0, 3.0
                ))
                print("stop:", camera.stop())
        return 0
    except OtlError as error:
        print(f"OTL error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())

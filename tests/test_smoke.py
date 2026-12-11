from __future__ import annotations

import sys
import socket
import struct
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "sdk" / "python"))

from otl_sdk import (  # noqa: E402
    AutoExposure,
    CaptureProfile,
    Client,
    GimbalControl,
    GimbalSweepStart,
    PeriodicStart,
    device_uid,
    HuafeiClient,
    MockHuafeiDevice,
    architecture,
    discover,
    pointer_bits,
    MockDevice,
    OtlError,
    bp_read,
    crc16,
    crc32c,
    decode_frame,
    encode_frame,
    tp_segment,
    encode_frame,
    tp_segment,
    tp_segment_count,
)

KNOWN_READ_VENDOR_FRAME = bytes.fromhex(
    "A5 5A 01 01 10 20 0C 04 03 35 00 00 71 01"
)


def _rtsp_exchange(sock: socket.socket, request: str) -> str:
    sock.sendall(request.encode("ascii"))
    data = b""
    while b"\r\n\r\n" not in data:
        chunk = sock.recv(4096)
        if not chunk:
            break
        data += chunk
    header, _, body = data.partition(b"\r\n\r\n")
    length = 0
    for line in header.split(b"\r\n"):
        if line.lower().startswith(b"content-length:"):
            length = int(line.split(b":", 1)[1].strip())
    while len(body) < length:
        body += sock.recv(4096)
    return (header + b"\r\n\r\n" + body).decode("utf-8", "replace")


class ProtocolCodecTests(unittest.TestCase):
    def test_crc_vectors(self) -> None:
        self.assertEqual(crc16(b"123456789"), 0x29B1)
        self.assertEqual(crc32c(b"123456789"), 0xE3069283)
        self.assertEqual(crc16(b""), 0xFFFF)
        self.assertEqual(crc32c(b""), 0x00000000)

    def test_frame_roundtrip_matches_protocol_example(self) -> None:
        frame = encode_frame(0x0C201001, bytes.fromhex("03 35 00 00"))
        self.assertEqual(frame, KNOWN_READ_VENDOR_FRAME)
        decoded = decode_frame(frame)
        self.assertEqual(decoded.id, 0x0C201001)
        self.assertEqual(decoded.version, 1)
        self.assertEqual(decoded.tp, bytes.fromhex("03 35 00 00"))

    def test_frame_crc_rejects_corruption(self) -> None:
        frame = bytearray(encode_frame(0x04100101, bytes.fromhex("03 34 12 00")))
        frame[-1] ^= 0xFF
        with self.assertRaises(OtlError):
            decode_frame(bytes(frame))

    def test_tp_single_frames(self) -> None:
        self.assertEqual(tp_segment(b"", 0), b"\x00\x00")
        self.assertEqual(tp_segment(b"1234567", 0), b"\x07" + b"1234567")
        self.assertEqual(tp_segment(b"12345678", 0), b"\x00\x08" + b"12345678")
        payload = bytes(range(62))
        self.assertEqual(tp_segment(payload, 0), b"\x00\x3e" + payload)

    def test_tp_multiframe_shape(self) -> None:
        payload = bytes(range(70))
        count = tp_segment_count(len(payload))
        self.assertEqual(count, 2)
        first = tp_segment(payload, 0)
        second = tp_segment(payload, 1)
        self.assertEqual(first[0], 0x10)
        self.assertEqual(int.from_bytes(first[1:5], "little"), 70)
        self.assertEqual(len(first), 64)
        self.assertEqual(second[0], 0x21)
        self.assertEqual(first[5:] + second[1:], payload)


class TransportSmokeTests(unittest.TestCase):
    def test_architecture_metadata(self) -> None:
        self.assertIn(architecture(), {"x86", "amd64", "arm64", "armhf", "unknown"})
        self.assertIn(pointer_bits(), {32, 64})

    def setUp(self) -> None:
        self.client = Client.loopback()
        self.addCleanup(self.client.close)

    def test_dictionary_and_descriptor_typed(self) -> None:
        dictionary = self.client.get_dictionary()
        self.assertGreater(dictionary.count, 0)
        self.assertTrue(dictionary.crc_valid)
        descriptor = self.client.get_descriptor(0x0201)
        self.assertEqual(descriptor.addr, 0x0201)
        raw = self.client.read(0x01, 0x05, 0, struct.pack("<HB", 0x0201, 0)).data
        self.assertEqual(len(raw), 32)
        with self.assertRaises(OtlError):
            self.client.get_descriptor(0x0BFF)

    def test_sessions_files_typed(self) -> None:
        sessions = self.client.list_sessions()
        self.assertEqual(len(sessions), 1)
        sid = sessions[0].session_id
        described = self.client.describe_session(sid)
        self.assertEqual(described.session_id, sid)
        files = self.client.list_files(sid)
        self.assertEqual([f.name for f in files], ["Log/gps_info.csv", "raw.bin"])
        self.assertEqual(self.client.read_file(sid, 2, 1, 3), b"\x01\x02\x03")

    def test_preview_metadata_typed(self) -> None:
        sources = self.client.get_preview_sources()
        self.assertEqual([s.name for s in sources], ["hyperspectral", "rgb", "waterfall"])
        state = self.client.get_preview_state()
        self.assertEqual(state.source, 0)
        profiles = self.client.get_preview_profiles()
        self.assertGreaterEqual(len(profiles), 1)
        self.assertGreater(profiles[0].width, 0)

    def test_identify(self) -> None:
        identity = self.client.identify()
        self.assertEqual(identity.node_id, 1)
        self.assertEqual(identity.vendor_id, 0x0001)
        self.assertEqual(identity.product_id, 0x0100)
        self.assertEqual(identity.serial_number, 0x0000A1B2)
        self.assertEqual(identity.fw_version, 0x00000102)
        self.assertEqual(identity.protocol_version, 0x0100)
        self.assertEqual(identity.dictionary_revision, 1)
        self.assertEqual(identity.vendor, "OPT")
        self.assertEqual(identity.product, "2PE")
        self.assertEqual(identity.serial, "DEMO000000")
        self.assertEqual(len(identity.serial), 10)
        self.assertEqual(self.client.get_vendor_name(), "OPT")
        self.assertEqual(self.client.get_product_name(), "2PE")
        self.assertEqual(self.client.get_serial_string(), identity.serial)

    def test_read_write_exposure(self) -> None:
        initial = self.client.read(0x2, 0x01)
        self.assertEqual(initial.result, 0)
        self.assertEqual(int.from_bytes(initial.data, "little"), 5000)

        written = self.client.write(0x2, 0x01, 0, (1234).to_bytes(4, "little"))
        self.assertEqual(written.result, 0)

        readback = self.client.read(0x2, 0x01)
        self.assertEqual(readback.result, 0)
        self.assertEqual(int.from_bytes(readback.data, "little"), 1234)

    def test_unknown_object_is_unsupported(self) -> None:
        response = self.client.read(0x9, 0x7F)
        self.assertEqual(response.result, 4)
        self.assertEqual(response.data, b"")

    def test_large_write_and_read_use_tp(self) -> None:
        payload = bytes((index * 7 + 1) & 0xFF for index in range(300))
        written = self.client.write(0x2, 0x06, 0, payload)
        self.assertEqual(written.result, 0)
        readback = self.client.read(0x2, 0x06)
        self.assertEqual(readback.result, 0)
        self.assertEqual(readback.data, payload)

    def test_dictionary_read_reassembles_tp(self) -> None:
        response = self.client.read(0x1, 0x04)
        self.assertEqual(response.result, 0)
        count = int.from_bytes(response.data[0:2], "little")
        revision = int.from_bytes(response.data[2:4], "little")
        stored_crc = int.from_bytes(response.data[4:8], "little")
        self.assertEqual(revision, 1)
        self.assertGreaterEqual(count, 20)
        self.assertEqual(len(response.data), 8 + count * 32)
        self.assertEqual(crc32c(response.data[8:]), stored_crc)

    def test_start_stop_event(self) -> None:
        self.client.hello(0x12345678)
        started = self.client.action(0x3, 0x01, 0, b"\x00\x00")
        self.assertEqual(started.result, 1)
        self.assertEqual(int.from_bytes(started.data[0:4], "little"), 1)
        self.assertEqual(int.from_bytes(started.data[4:8], "little"), 0xA001)

        stopped = self.client.action(0x3, 0x02, 0, b"\x00")
        self.assertEqual(stopped.result, 1)

        event = None
        for _ in range(5):
            event = self.client.poll_event(500)
            if event is not None and event.code == 0x0010:
                break
        self.assertIsNotNone(event)
        assert event is not None
        self.assertEqual(event.code, 0x0010)
        self.assertEqual(event.event_class, 0)
        self.assertEqual(event.src_grp, 3)
        self.assertEqual(event.src_obj, 1)
        self.assertEqual(len(event.data), 38)
        self.assertEqual(event.data[0], 1)  # job_kind task
        self.assertEqual(int.from_bytes(event.data[1:5], "little"), 1)  # job_id
        self.assertEqual(int.from_bytes(event.data[5:9], "little"), 1)  # task_id
        self.assertEqual(int.from_bytes(event.data[9:13], "little"), 0xA001)
        self.assertEqual(event.data[13], 0)  # result
        self.assertEqual(int.from_bytes(event.data[18:22], "little"), 1200)

    def test_large_tp_uses_block_flow_control(self) -> None:
        self.client.hello(0x00000002)
        payload = bytes((index * 11 + 7) & 0xFF for index in range(1000))
        self.assertEqual(self.client.write(0x2, 0x06, 0, payload).result, 0)
        self.assertEqual(self.client.read(0x2, 0x06).data, payload)

    def test_tid_dedup_does_not_restart_action(self) -> None:
        self.client.hello(0x00000004)
        started = self.client.request_tid(0x04, 0x3, 0x01, 0, 0x7777, b"\x00\x00")
        self.assertEqual(started.result, 1)
        stopped = self.client.action(0x3, 0x02, 0, b"\x00")
        self.assertEqual(stopped.result, 1)
        state = self.client.read(0x0, 0x03)
        self.assertEqual(int.from_bytes(state.data, "little"), 2)
        duplicate = self.client.request_tid(0x04, 0x3, 0x01, 0, 0x7777, b"\x00\x00")
        self.assertEqual(duplicate.result, 1)
        state_after = self.client.read(0x0, 0x03)
        self.assertEqual(int.from_bytes(state_after.data, "little"), 2)

    def test_hello_enables_page1_telemetry(self) -> None:
        self.client.hello(0x00000003)
        granted = self.client.subscribe(1, 100, 0)
        self.assertEqual(granted, 100)
        telemetry = None
        for _ in range(5):
            telemetry = self.client.poll_telemetry(500)
            if telemetry is not None:
                break
        self.assertIsNotNone(telemetry)
        assert telemetry is not None
        self.assertGreaterEqual(telemetry.seq, 0)

    def test_virtual_serial_transport(self) -> None:
        with Client.virtual_serial() as client:
            self.assertEqual(client.identify().vendor_id, 1)
            client.hello(0x00000007)
            self.assertEqual(client.read(0x2, 0x01).result, 0)
            self.assertEqual(client.write(0x2, 0x01, 0, (4321).to_bytes(4, "little")).result, 0)
            self.assertEqual(int.from_bytes(client.read(0x2, 0x01).data, "little"), 4321)

            payload = bytes((index * 5 + 3) & 0xFF for index in range(1000))
            self.assertEqual(client.write(0x2, 0x06, 0, payload).result, 0)
            self.assertEqual(client.read(0x2, 0x06).data, payload)

            started = client.action(0x3, 0x01, 0, b"\x00\x00")
            self.assertEqual(started.result, 1)
            self.assertEqual(client.action(0x3, 0x02, 0, b"\x00").result, 1)
            event = None
            for _ in range(5):
                event = client.poll_event(500)
                if event is not None and event.code == 0x0010:
                    break
            self.assertIsNotNone(event)
            self.assertIsNotNone(client.poll_telemetry(1000))

    def test_serial_config_objects(self) -> None:
        with Client.virtual_serial() as client:
            self.assertEqual(client.get_cp_link_select(), 0x03)
            self.assertEqual(client.get_serial_baud(), 115200)
            self.assertEqual(client.get_serial_format(), 0x03)
            self.assertEqual(client.get_serial_status(), 0x01)
            self.assertEqual(client.get_cp_link_active(), 0x02)
            self.assertEqual(client.get_serial_port(), "virtual")

            self.assertEqual(client.set_serial_baud(921600).result, 0)
            self.assertEqual(client.get_serial_baud(), 921600)
            self.assertEqual(client.set_serial_port("/dev/pts/5").result, 0)
            self.assertEqual(client.get_serial_port(), "/dev/pts/5")

    def test_serial_open_invalid_path(self) -> None:
        with self.assertRaises(OtlError):
            Client.serial("this-port-does-not-exist")

    def test_request_timeout(self) -> None:
        with MockDevice(port=0) as device:
            device.silent_once()
            with Client.tcp("127.0.0.1", device.port) as client:
                with self.assertRaises(OtlError):
                    client.request_tid(0x02, 0x2, 0x01, 0, 0x1234, b"", 100)

    def test_tcp_auto_reconnect_on_request(self) -> None:
        with MockDevice(port=0) as device:
            with Client.tcp("127.0.0.1", device.port) as client:
                client.hello(0x00000006)
                self.assertEqual(client.identify().vendor_id, 1)
                device.drop_client()
                self.assertEqual(client.identify().vendor_id, 1)

    def test_tcp_reconnect_reestablishes_hello(self) -> None:
        with MockDevice(port=0) as device:
            with Client.tcp("127.0.0.1", device.port) as client:
                client.hello(0x00000005)
                self.assertEqual(client.identify().vendor_id, 1)
                device.drop_client()
                client.reconnect()
                self.assertEqual(client.identify().vendor_id, 1)

    def test_rtsp_control_handshake(self) -> None:
        with MockDevice(port=0) as device:
            self.assertGreater(device.rtsp_port, 0)
            url = f"rtsp://127.0.0.1:{device.rtsp_port}/OptTrace"
            with socket.create_connection(("127.0.0.1", device.rtsp_port), timeout=2.0) as sock:
                options = _rtsp_exchange(
                    sock, f"OPTIONS {url} RTSP/1.0\r\nCSeq: 1\r\n\r\n"
                )
                self.assertIn("200 OK", options)
                self.assertIn("Public:", options)
                describe = _rtsp_exchange(
                    sock, f"DESCRIBE {url} RTSP/1.0\r\nCSeq: 2\r\nAccept: application/sdp\r\n\r\n"
                )
                self.assertIn("application/sdp", describe)
                self.assertIn("m=video", describe)
                setup = _rtsp_exchange(
                    sock,
                    f"SETUP {url}/track1 RTSP/1.0\r\nCSeq: 3\r\n"
                    "Transport: RTP/AVP/TCP;unicast;interleaved=0-1\r\n\r\n",
                )
                self.assertIn("Session:", setup)
                play = _rtsp_exchange(
                    sock, f"PLAY {url} RTSP/1.0\r\nCSeq: 4\r\nSession: 12345678\r\n\r\n"
                )
                self.assertIn("RTP-Info:", play)
                teardown = _rtsp_exchange(
                    sock, f"TEARDOWN {url} RTSP/1.0\r\nCSeq: 5\r\nSession: 12345678\r\n\r\n"
                )
                self.assertIn("200 OK", teardown)

    def test_huafei_dual_stack(self) -> None:
        with MockHuafeiDevice() as device:
            with HuafeiClient.connect("127.0.0.1", device.port) as client:
                heartbeat = client.poll_heartbeat(1000)
                self.assertIsNotNone(heartbeat)
                self.assertEqual(heartbeat.total_mb, 100000)
                self.assertEqual(heartbeat.free_mb, 50000)
                self.assertEqual(heartbeat.project_status, 0)

                self.assertTrue(client.start())
                heartbeat = client.poll_heartbeat(1000)
                self.assertIsNotNone(heartbeat)
                self.assertEqual(heartbeat.project_status, 1)

                self.assertTrue(client.set_flight_height(123))
                self.assertEqual(client.get_need_space(60), 120)
                self.assertEqual(client.get_video_type(), 0)
                self.assertTrue(client.set_video_type(2))
                self.assertEqual(client.get_video_type(), 2)
                self.assertTrue(client.auto_calibration())
                self.assertTrue(client.format_ssd())
                self.assertTrue(client.send_gps(1794363258, 116.4, 39.9, 100.0, 1.0, 2.0, 3.0))
                self.assertTrue(client.stop())

                with self.assertRaises(OtlError):
                    client.abort()

    def test_otl_huafei_dual_stack(self) -> None:
        with Client.loopback() as otl_client, MockHuafeiDevice() as huafei:
            self.assertEqual(otl_client.identify().vendor_id, 1)
            with HuafeiClient.connect("127.0.0.1", huafei.port) as camera:
                self.assertTrue(camera.start())
                self.assertTrue(camera.set_video_type(1))
                self.assertEqual(camera.get_video_type(), 1)
                self.assertTrue(camera.stop())

    def test_udp_discovery_client(self) -> None:
        with MockDevice(port=0) as device:
            self.assertGreater(device.udp_port, 0)
            devices = discover("127.0.0.1", device.udp_port, 500)
            self.assertEqual(len(devices), 1)
            self.assertEqual(devices[0].node_id, 1)
            self.assertEqual(devices[0].vendor_id, 0x0001)
            self.assertEqual(devices[0].address, "127.0.0.1")
            self.assertEqual(devices[0].port, device.udp_port)

    def test_udp_discovery_identifies_device(self) -> None:
        with MockDevice(port=0) as device:
            self.assertGreater(device.udp_port, 0)
            request_id = (1 << 26) | (1 << 20) | (1 << 8)  # PRI=1, MGMT identify, NODE=0
            frame = encode_frame(request_id, tp_segment(b"\x00\x00\x00", 0))
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
                sock.settimeout(1.0)
                sock.sendto(frame, ("127.0.0.1", device.udp_port))
                response, _ = sock.recvfrom(2048)
            decoded = decode_frame(response)
            self.assertEqual((decoded.id >> 25) & 1, 1)
            self.assertEqual(decoded.tp[0], 0)
            payload = decoded.tp[2:]
            self.assertEqual(payload[3], 0)  # RESULT=OK
            self.assertEqual(payload[4], 1)  # node

    def test_bp_read_uses_separate_tcp_connection(self) -> None:
        with MockDevice(port=0) as device:
            self.assertGreater(device.bp_port, 0)
            data = bp_read("127.0.0.1", device.bp_port, 0x0000A001, 1, 0, 1000)
            expected = bytes((index * 7 + 1) & 0xFF for index in range(1000))
            self.assertEqual(data, expected)
            self.assertEqual(len(bp_read("127.0.0.1", device.bp_port, 0x0000A001, 1, 0, 0)), 4096)

    def test_c_mock_identity_strings(self) -> None:
        vendor = "0123456789ABCDEF"
        product = "FEDCBA9876543210"
        serial = "0123456789ABCDEF" * 4
        with MockDevice(port=0) as device:
            device.set_identity_strings(vendor, product, serial)
            with Client.tcp("127.0.0.1", device.port) as client:
                identity = client.identify()
                self.assertEqual(identity.vendor, vendor)
                self.assertEqual(identity.product, product)
                self.assertEqual(identity.serial, serial)
                self.assertEqual(len(identity.serial), 64)
                self.assertEqual(client.get_vendor_name(), vendor)
                self.assertEqual(client.get_serial_string(), serial)

    def test_tcp_transport_smoke(self) -> None:
        with MockDevice(port=0) as device:
            self.assertGreater(device.port, 0)
            with Client.tcp("127.0.0.1", device.port) as client:
                identity = client.identify()
                self.assertEqual(identity.vendor_id, 1)
                response = client.read(0x2, 0x01)
                self.assertEqual(response.result, 0)
                self.assertEqual(int.from_bytes(response.data, "little"), 5000)

                payload = bytes((index * 3 + 2) & 0xFF for index in range(300))
                self.assertEqual(client.write(0x2, 0x06, 0, payload).result, 0)
                self.assertEqual(client.read(0x2, 0x06).data, payload)


class ExtendedObjectsTests(unittest.TestCase):
    def test_camera_timing_exposure_focus_and_telemetry(self) -> None:
        with Client.loopback() as client:
            client.hello(0x00000031)
            self.assertEqual(client.get_device_alias(), "OptTrace mock")
            self.assertEqual(client.set_device_alias("extended-camera").result, 0)
            self.assertEqual(client.get_device_alias(), "extended-camera")
            self.assertEqual(client.get_mount_path(), "/media/nvme")

            self.assertEqual(client.get_line_period_us(), 10000)
            self.assertEqual(client.set_line_period_us(5000).result, 0)
            self.assertEqual(client.get_line_period_us(), 5000)

            self.assertEqual(client.get_frame_rate_x100(), 1000)
            self.assertEqual(client.set_frame_rate_x100(3000).result, 0)
            self.assertEqual(client.get_frame_rate_x100(), 3000)

            self.assertEqual(client.get_timing_mode(), 0)
            self.assertEqual(client.set_timing_mode(1).result, 0)
            self.assertEqual(client.get_timing_mode(), 1)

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
            self.assertEqual(client.set_auto_exposure(ae).result, 0)
            self.assertEqual(client.get_auto_exposure(), ae)

            self.assertEqual(client.auto_exposure_once(100).result, 0)
            state = client.get_auto_exposure_state()
            self.assertEqual(state.state, 2)
            self.assertEqual(state.applied_exposure_us, 7500)

            focus = client.autofocus(0, (0, 0, 0, 0), 500)
            self.assertEqual(focus.job_id, 1)
            self.assertEqual(focus.position, 120)
            self.assertAlmostEqual(focus.score, 0.92, places=5)

            profile = CaptureProfile(
                scan_mode=1,
                scan_axis=0,
                flags=1,
                scan_half_angle_deg=20,
                duration_s=1800,
                flight_speed_dm_s=50,
                lens_focal_mm=25,
            )
            self.assertEqual(client.set_capture_profile(profile).result, 0)
            self.assertEqual(client.get_capture_profile(), profile)

            position = client.get_position()
            self.assertEqual(position.fix_type, 4)
            self.assertAlmostEqual(position.latitude_deg, 39.9)
            self.assertAlmostEqual(position.altitude_m, 100.0)
            attitude = client.get_attitude()
            self.assertAlmostEqual(attitude.yaw_deg, 90.0)
            flight = client.get_flight_status()
            self.assertEqual(flight.flight_status, 2)
            self.assertAlmostEqual(flight.height_m, 120.0)
            sync = client.get_time_sync_status()
            self.assertEqual(sync.pps_state, 1)
            self.assertEqual(sync.uncertainty_ns, 500)

            self.assertEqual(client.get_rgb_focus(), 50)
            self.assertEqual(client.set_rgb_focus(80).result, 0)
            self.assertEqual(client.get_rgb_focus(), 80)
            self.assertEqual(client.set_rgb_ev_x10(-5).result, 0)
            self.assertEqual(client.get_rgb_ev_x10(), -5)
            self.assertEqual(client.set_lens_focal_mm(35.0).result, 0)
            self.assertAlmostEqual(client.get_lens_focal_mm(), 35.0)

            self.assertEqual(client.get_storage_target(), 0)
            self.assertEqual(client.set_storage_target(1).result, 0)
            self.assertEqual(client.get_storage_target(), 1)

            gimbal = client.get_gimbal_state()
            self.assertEqual(gimbal.mode, 1)
            limits = client.get_gimbal_limits()
            self.assertAlmostEqual(limits.pitch_min_deg, -90.0)
            control = GimbalControl(0, 0x07, 10.0, 2.0, 45.0, 0)
            self.assertEqual(client.gimbal_control(control).result, 1)
            self.assertAlmostEqual(client.get_gimbal_state().pitch_deg, 10.0)
            self.assertEqual(client.gimbal_reset(0).result, 0)
            self.assertEqual(client.get_gimbal_state().reset_state, 2)

            sweep = GimbalSweepStart(0, 20, 2000, 30, 0)
            self.assertEqual(client.gimbal_sweep_start(sweep).result, 1)
            self.assertEqual(client.get_gimbal_sweep_status().state, 1)
            self.assertEqual(client.gimbal_sweep_stop().result, 0)
            self.assertEqual(client.get_gimbal_sweep_status().state, 2)

            job = client.copy_session(0x0000A001, "copy_01", 0x4F544C21)
            self.assertEqual(job, 1)
            progress = client.get_copy_progress(job)
            self.assertEqual(progress.job_id, 1)
            self.assertEqual(progress.bytes_total, 1024)

            power = client.get_power_status()
            self.assertEqual(power.input_voltage_mv, 24000)
            self.assertEqual(power.input_current_ma, 1500)
            self.assertEqual(power.board_temp_c_x10, 420)
            cpu = client.get_cpu_status()
            self.assertEqual(cpu.cpu_temp_c_x10, 380)
            self.assertEqual(cpu.cpu_freq_mhz, 1800)
            self.assertEqual(client.shutdown(0).result, 0)

            self.assertEqual(client.get_device_count(), 3)
            self.assertEqual(client.list_device_ids(), [1, 2, 3])
            motor_desc = client.get_device_descriptor(1)
            self.assertEqual(motor_desc.device_type, 0x0101)
            self.assertEqual(motor_desc.name, "pan_motor")
            self.assertEqual(client.list_channel_ids(1), [1, 2, 3])
            motor_uid = device_uid(1, 1, 1)
            axis = client.get_channel_descriptor(motor_uid)
            self.assertEqual(axis.kind, 1)
            self.assertEqual(axis.unit, 1)
            self.assertEqual(axis.name, "angle")

            self.assertEqual(client.move_angle(motor_uid, 90.0, 30.0, 60.0).result, 1)
            motor = client.get_motor_status(motor_uid)
            self.assertAlmostEqual(motor.position, 90.0)
            self.assertEqual(motor.encoder_valid, 1)
            encoder = client.read_encoder(device_uid(1, 1, 2))
            self.assertEqual(encoder.count, 9000)
            self.assertEqual(client.home_motor(motor_uid).result, 1)
            self.assertEqual(client.stop_motor(motor_uid, 1).result, 1)

            linear_uid = device_uid(1, 3, 1)
            self.assertEqual(client.move_travel(linear_uid, 50.0, 10.0, 20.0).result, 1)
            self.assertAlmostEqual(client.get_motor_status(linear_uid).position, 50.0)

            relay_uid = device_uid(1, 2, 1)
            self.assertEqual(client.control_bool(relay_uid, True).result, 0)
            self.assertTrue(client.read_sensor_bool(device_uid(1, 2, 3)))
            self.assertAlmostEqual(client.read_sensor_numeric(device_uid(1, 2, 4)), 12.0)
            self.assertEqual(client.control_numeric(device_uid(1, 2, 2), 5.0).result, 0)
            self.assertEqual(client.get_device_status(relay_uid).state, 0)

            periodic = PeriodicStart(1, 2000, 0, 0, -20.0, 20.0, 30.0, 60.0)
            self.assertEqual(client.start_periodic(motor_uid, periodic).result, 1)
            self.assertEqual(client.get_periodic_status(motor_uid).state, 1)
            self.assertEqual(client.stop_periodic(motor_uid).result, 0)
            self.assertEqual(client.get_periodic_status(motor_uid).state, 2)

    def test_storage_time_preview_limits_and_session_delete(self) -> None:
        with Client.loopback() as client:
            self.assertEqual(client.get_total_bytes(), 32 * 1024**3)
            self.assertEqual(client.get_free_bytes(), 8 * 1024**3)
            self.assertEqual(client.estimate_space(60, 0), 60 * 1024**2)

            self.assertEqual(client.format_storage().result, 1)
            progress = client.get_format_progress()
            self.assertEqual(progress.state, 1)

            now = client.get_time_now()
            self.assertGreater(now.utc_ns, 0)
            self.assertEqual(client.set_time(now.utc_ns + 1000, 100), now.utc_ns + 1000)
            self.assertEqual(client.get_time_now().utc_ns, now.utc_ns + 1000)

            self.assertEqual(client.get_preview_source(), 0)
            self.assertEqual(client.set_preview_source(1).result, 0)
            self.assertEqual(client.get_preview_source(), 1)
            self.assertTrue(client.get_preview_uri().startswith("rtsp://"))
            stream_id = client.preview_start(1)
            self.assertEqual(stream_id, 1)
            self.assertEqual(client.preview_stop(stream_id).result, 0)
            self.assertEqual(client.calibrate(0, 0).result, 1)

            license_status = client.get_license_status()
            self.assertEqual(license_status.state, 0)
            self.assertTrue(license_status.info)
            self.assertTrue(client.is_authorized())

            self.assertEqual(client.get_capability_bitmap(), 0x30707F)
            limits = client.get_limits()
            self.assertEqual(limits.max_tp_message, 1024 * 1024)
            self.assertEqual(limits.tp_seg_max, 64)

            self.assertEqual(client.delete_session(1).result, 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)

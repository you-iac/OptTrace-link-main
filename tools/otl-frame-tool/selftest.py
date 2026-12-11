"""无 GUI 自检：验证协议原语、流式拆帧与模拟设备回环。

用法：python selftest.py
"""
from __future__ import annotations

import os
import socket
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from otl_frame_tool import protocol as p  # noqa: E402
from otl_frame_tool.framer import StreamFramer  # noqa: E402
from otl_frame_tool.mock import MOCK_IDENTITY, MockDevice  # noqa: E402

PASSED = 0


def check(name: str, condition: bool, detail: str = "") -> None:
    global PASSED
    if condition:
        PASSED += 1
        print(f"  PASS  {name}")
    else:
        print(f"  FAIL  {name}  {detail}")
        raise SystemExit(1)


def test_crc() -> None:
    print("CRC：")
    check("crc16('123456789') == 0x29B1", p.crc16_ccitt_false(b"123456789") == 0x29B1,
          hex(p.crc16_ccitt_false(b"123456789")))
    check("crc32c('123456789') == 0xE3069283", p.crc32c(b"123456789") == 0xE3069283,
          hex(p.crc32c(b"123456789")))


def test_frame_roundtrip() -> None:
    print("组帧/解帧：")
    frame_id = p.make_id(1, 0, p.SVC_MGMT, 0x00, 0x01, 1)
    check("make_id == 0x04100101", frame_id == 0x04100101, hex(frame_id))
    wire = p.encode_frame(frame_id, bytes([0x03, 0x00, 0x10, 0x00]))
    check("identify 帧 14 字节", len(wire) == 14, f"len={len(wire)}")
    check("identify 帧字节序列", wire.hex(" ").upper() == "A5 5A 01 01 01 10 04 04 03 00 10 00 FF 02",
          wire.hex(" ").upper())
    frame = p.decode_frame(wire)
    check("decode 成功", frame is not None)
    check("decode id 一致", frame.id == frame_id, hex(frame.id))
    check("decode tp 一致", frame.tp == bytes([0x03, 0x00, 0x10, 0x00]))
    broken = bytearray(wire)
    broken[-1] ^= 0xFF
    check("CRC 破坏后 decode 失败", p.decode_frame(bytes(broken)) is None)
    crc = p.frame_crc_fields(bytes(broken))
    check("CRC 字段提取", crc is not None and crc[0] != crc[1], str(crc))


def test_segmentation() -> None:
    print("TP 分段：")
    check("空消息 → 1 段 [00 00]", p.segment_message(b"") == [bytes([0x00, 0x00])])
    check("3 字节 → 短 SF", p.segment_message(b"\x01\x02\x03") == [bytes([0x03, 1, 2, 3])])
    check("62 字节 → 长 SF", len(p.segment_message(bytes(range(62)))) == 1)
    message = bytes(range(200))
    segments = p.segment_message(message)
    first = p.parse_tp(segments[0])
    check("200 字节 → FF + 3 CF", len(segments) == 4 and first.type == p.TP_FIRST,
          f"segments={len(segments)}")
    check("FF total_length == 200", first.total_length == 200)
    reassembled = first.data
    for segment in segments[1:]:
        info = p.parse_tp(segment)
        check("CF 类型正确", info.type == p.TP_CONSECUTIVE)
        reassembled += info.data
    check("重组 == 原消息", reassembled == message)
    check("FC 帧", p.parse_tp(p.make_flow_control(0, 5, 1)).type == p.TP_FLOW_CONTROL)


def test_framer() -> None:
    print("流式拆帧：")
    wire = p.encode_frame(p.make_id(1, 0, p.SVC_MGMT, 0, 1, 1), bytes([0x03, 0x00, 0x10, 0x00]))
    framer = StreamFramer()
    check("空输入无输出", framer.feed(b"") == [])
    byte_framer = StreamFramer()
    out: list[bytes] = []
    for i in range(len(wire)):
        out.extend(byte_framer.feed(wire[i:i + 1]))
    check("逐字节喂入最终输出 1 帧", len(out) == 1 and out[0] == wire,
          f"out={len(out)}")
    check("垃圾字节后重新同步", framer.feed(b"\x00\x01\x02\x03" + wire) == [wire])
    check("半帧不输出", framer.feed(wire[:7]) == [])
    check("补全后输出", framer.feed(wire[7:]) == [wire])


def test_mock_roundtrip() -> None:
    print("模拟设备回环：")
    mock = MockDevice()
    received: list[bytes] = []
    sent: list[bytes] = []
    mock.on_frame_received = lambda raw, _source, _destination: received.append(raw)
    mock.on_frame_sent = lambda raw, _source, _destination: sent.append(raw)
    port = mock.start(0)
    try:
        sock = socket.create_connection(("127.0.0.1", port), timeout=2)
        sock.settimeout(2)
        frame_id = p.make_id(1, 0, p.SVC_MGMT, 0x00, 0x01, 1)
        request = p.encode_frame(frame_id, bytes([0x03, 0x00, 0x10, 0x00]))
        sock.sendall(request)
        deadline = time.time() + 2
        data = b""
        while time.time() < deadline:
            try:
                chunk = sock.recv(4096)
            except socket.timeout:
                break
            if not chunk:
                break
            data += chunk
            if len(data) >= 31:
                break
        sock.close()
        check("收到应答", len(data) > 0, f"len={len(data)}")
        frame = p.decode_frame(data) if len(data) >= 10 else None
        check("应答帧 CRC 通过", frame is not None)
        check("应答 DIR=1 且 ID 匹配", frame is not None and frame.id == frame_id ^ (1 << 25),
              hex(frame.id) if frame else "None")
        tp = p.parse_tp(frame.tp) if frame else None
        check("应答是 SF", tp is not None and tp.type == p.TP_SINGLE)
        message = tp.data if tp else b""
        check("result == OK", len(message) >= 4 and message[3] == p.RESULT_OK)
        check("identity 17 字节", len(message) >= 21 and message[4:] == MOCK_IDENTITY)
        node, vendor, product, serial, fw, proto, dict_rev = struct.unpack("<BHHIIHH", message[4:21])
        check("identity 字段", (node, vendor, product, serial, fw, proto, dict_rev)
              == (1, 0x1234, 0x0002, 1, 0x00010002, 0x0700, 1), f"node={node} vendor={vendor:x}")
    finally:
        mock.stop()


def test_mock_telemetry() -> None:
    print("模拟设备遥测：")
    mock = MockDevice()
    port = mock.start(0)
    try:
        sock = socket.create_connection(("127.0.0.1", port), timeout=2)
        sock.settimeout(0.5)
        framer = StreamFramer()
        # hello（MGMT 0x05, epoch=0x4F544C01, tid=0x1000）
        hello_msg = bytes([0x00, 0x10, 0x00]) + bytes([0x01, 0x4C, 0x54, 0x4F])
        fid = p.make_id(1, 0, p.SVC_MGMT, 0x00, 0x05, 1)
        sock.sendall(p.encode_frame(fid, p.segment_message(hello_msg)[0]))
        frames: list[bytes] = []
        deadline = time.time() + 2.8
        while time.time() < deadline:
            try:
                chunk = sock.recv(4096)
            except socket.timeout:
                continue
            if not chunk:
                break
            frames.extend(framer.feed(chunk))
        telemetry = [f for f in frames
                     if p.decode_frame(f) and p.id_svc(p.decode_frame(f).id) == p.SVC_TELEMETRY]
        check("hello 后 2.8s 内收到 ≥2 帧 TELEMETRY", len(telemetry) >= 2, f"count={len(telemetry)}")
        t0 = p.decode_frame(telemetry[0]) if telemetry else None
        check("TELEMETRY 字段 PRI=5 DIR=1 GRP=4 OBJ=0x10",
              t0 is not None and (p.id_pri(t0.id), p.id_dir(t0.id), p.id_grp(t0.id), p.id_obj(t0.id))
              == (5, 1, 0x4, 0x10))
        # subscribe 关闭页 1
        sub_msg = bytes([0x01, 0x10, 0x00]) + bytes([0x01, 0x00, 0x00, 0x00, 0x00])
        fid2 = p.make_id(1, 0, p.SVC_MGMT, 0x00, 0x04, 1)
        sock.sendall(p.encode_frame(fid2, p.segment_message(sub_msg)[0]))
        framer.clear()
        frames2: list[bytes] = []
        deadline = time.time() + 2.2
        while time.time() < deadline:
            try:
                chunk = sock.recv(4096)
            except socket.timeout:
                continue
            if not chunk:
                break
            frames2.extend(framer.feed(chunk))
        t2 = [f for f in frames2
              if p.decode_frame(f) and p.id_svc(p.decode_frame(f).id) == p.SVC_TELEMETRY]
        check("subscribe(page=1, period=0) 后停发", len(t2) == 0, f"count={len(t2)}")
        resp = [f for f in frames2
                if p.decode_frame(f) and p.id_dir(p.decode_frame(f).id) == 1
                and p.id_obj(p.decode_frame(f).id) == 0x04]
        msg = p.parse_tp(p.decode_frame(resp[-1]).tp).data if resp else b""
        check("subscribe 应答 result=OK", len(msg) >= 4 and msg[3] == p.RESULT_OK,
              f"result={msg[3] if len(msg) >= 4 else '?'}")
        sock.close()
    finally:
        mock.stop()


def main() -> None:
    print("OTL 帧工具自检（不依赖 Qt / 不需要硬件）")
    test_crc()
    test_frame_roundtrip()
    test_segmentation()
    test_framer()
    test_mock_roundtrip()
    test_mock_telemetry()
    print(f"\n全部通过（{PASSED} 项）")


if __name__ == "__main__":
    main()

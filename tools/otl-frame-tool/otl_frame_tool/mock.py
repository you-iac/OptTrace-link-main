"""本机模拟设备（TCP 监听）：用于无硬件时自测工具。

行为对齐 sdk/src/mock_device.cpp 的核心逻辑：
- MGMT 0x00/0x01（identify）返回固定身份（17 字节）；
- MGMT 0x00/0x05（hello）置 helloed，启用遥测页 1（周期 1000 ms，与协议一致），
  应答 [node(1), epoch_echo(4)]；
- hello 后每秒发送 TELEMETRY（SVC=0x06, GRP=0x4, OBJ=0x10, PRI=5, DIR=1），
  载荷镜像 C++ mock：seq/flags/device_state/task_state/task_id/存储空间/温度/错误计数/uptime；
- MGMT 0x00/0x04（subscribe）：page=1 且 period=0 关闭遥测，period≠0 调整周期
  （协议允许 100..60000 ms，本模拟不做范围校验）；page=0 同样关闭；应答授予的周期；
- 其他请求返回 Unsupported(0x04)。
- 应答 payload = [tid(2 LE), sub, result] + data，用 segment_message 组帧，长消息自动 FF/CF 分片。
"""
from __future__ import annotations

import socket
import struct
import threading
import time
from dataclasses import dataclass, field
from typing import Callable

from . import protocol as p
from .framer import StreamFramer
from .models import Endpoint
from .transport import FrameCallback

# 固定模拟身份：node=1, vendor=0x1234, product=0x0002, serial=1, fw=0x00010002,
# protocol=0x0700（v0.7）, dictionary_revision=1
MOCK_IDENTITY = struct.pack("<BHHIIHH", 1, 0x1234, 0x0002, 1, 0x00010002, 0x0700, 0x0001)


@dataclass
class _ConnectionState:
    """每条连接的 hello/遥测订阅状态（对齐 C++ mock 的成员变量）。"""
    local: Endpoint
    remote: Endpoint
    node: int = 1
    helloed: bool = False
    page1_enabled: bool = False
    page1_period_ms: int = 1000
    telemetry_seq: int = 0
    last_telemetry: float = 0.0
    stop: threading.Event = field(default_factory=threading.Event)
    send_lock: threading.Lock = field(default_factory=threading.Lock)


class MockDevice:
    """TCP 模拟设备。回调运行在各自线程中，UI 层自行转 Qt 信号。"""

    def __init__(self, node: int = 1) -> None:
        self._listener: socket.socket | None = None
        self._stop = threading.Event()
        self._connections: list[tuple[socket.socket, threading.Thread]] = []
        self.node = node
        self.port = 0
        self.on_frame_received: FrameCallback | None = None
        self.on_frame_sent: FrameCallback | None = None
        self.on_status: Callable[[str], None] | None = None

    @property
    def running(self) -> bool:
        return self._listener is not None

    def start(self, port: int = 19000) -> int:
        """启动监听，返回实际端口。"""
        if self._listener is not None:
            self.stop()
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            listener.bind(("0.0.0.0", port))
            listener.listen(4)
            listener.settimeout(0.5)
        except OSError:
            listener.close()
            raise
        self._listener = listener
        self.port = listener.getsockname()[1]
        self._stop.clear()
        threading.Thread(target=self._accept_loop, args=(listener,),
                         name="otl-mock-accept", daemon=True).start()
        if self.on_status:
            self.on_status(f"模拟设备已启动 127.0.0.1:{self.port}")
        return self.port

    def stop(self) -> None:
        self._stop.set()
        listener, self._listener = self._listener, None
        if listener is not None:
            listener.close()
        for sock, _thread in list(self._connections):
            try:
                sock.close()
            except OSError:
                pass
        self._connections.clear()

    def _accept_loop(self, listener: socket.socket) -> None:
        while self._listener is listener:
            try:
                conn, remote = listener.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            if self._listener is not listener:
                conn.close()
                return
            state = _ConnectionState(local=conn.getsockname(), remote=remote, node=self.node)
            conn.settimeout(0.5)
            thread = threading.Thread(
                target=self._serve_connection, args=(conn, state), name="otl-mock-conn", daemon=True
            )
            self._connections.append((conn, thread))
            thread.start()

    def _serve_connection(self, conn: socket.socket, state: _ConnectionState) -> None:
        threading.Thread(
            target=self._telemetry_loop, args=(conn, state), name="otl-mock-telemetry", daemon=True
        ).start()
        framer = StreamFramer()
        try:
            while not self._stop.is_set():
                try:
                    chunk = conn.recv(4096)
                except socket.timeout:
                    continue
                except OSError:
                    break
                if not chunk:
                    break
                for raw in framer.feed(chunk):
                    if self.on_frame_received:
                        self.on_frame_received(raw, state.remote, state.local)
                    self._handle_frame(conn, state, raw)
        finally:
            state.stop.set()
            conn.close()
            for item in list(self._connections):
                if item[0] is conn:
                    try:
                        self._connections.remove(item)
                    except ValueError:
                        pass

    # ---------- 遥测 ----------
    def _telemetry_loop(self, conn: socket.socket, state: _ConnectionState) -> None:
        """对齐 C++ emit_telemetry：hello 且页 1 启用时按周期发遥测。"""
        while not state.stop.is_set():
            if state.helloed and state.page1_enabled:
                now = time.monotonic()
                if now - state.last_telemetry >= state.page1_period_ms / 1000.0:
                    state.last_telemetry = now
                    self._send_telemetry(conn, state)
            state.stop.wait(0.05)

    def _send_telemetry(self, conn: socket.socket, state: _ConnectionState) -> None:
        device_state = 0
        flags = 0
        task_state = 2 if device_state == 3 else 0
        payload = struct.pack("<H", state.telemetry_seq) + bytes([flags, device_state, task_state])
        state.telemetry_seq = (state.telemetry_seq + 1) & 0xFFFF
        payload += struct.pack("<I", 0)                       # task_id
        payload += struct.pack("<QQ", 64 * 1024 ** 3, 32 * 1024 ** 3)  # 存储空间
        payload += struct.pack("<HH", 420, 0)                 # 42.0 C, error_count
        payload += struct.pack("<I", 1234)                    # uptime_ms
        telemetry_id = p.make_id(5, 1, p.SVC_TELEMETRY, 0x4, 0x10, state.node)
        for segment in p.segment_message(payload):
            wire = p.encode_frame(telemetry_id, segment)
            if not self._sendall(conn, state, wire):
                return

    def _sendall(self, conn: socket.socket, state: _ConnectionState, data: bytes) -> bool:
        with state.send_lock:
            try:
                conn.sendall(data)
            except OSError:
                state.stop.set()
                return False
        if self.on_frame_sent:
            self.on_frame_sent(data, state.local, state.remote)
        return True

    # ---------- 帧处理 ----------
    def _handle_frame(self, conn: socket.socket, state: _ConnectionState, raw: bytes) -> None:
        frame = p.decode_frame(raw)
        if frame is None:
            return  # 校验失败的帧不回（模拟设备丢弃）
        if p.id_dir(frame.id) == 1:
            return  # 已是应答帧，忽略
        response = self._build_response(state, frame)
        for segment in p.segment_message(response):
            wire = p.encode_frame(frame.id ^ (1 << 25), segment)
            if not self._sendall(conn, state, wire):
                return

    def _build_response(self, state: _ConnectionState, frame: p.Frame) -> bytes:
        tp = p.parse_tp(frame.tp)
        message = tp.data if tp is not None else b""
        if len(message) < 3:
            return bytes([0x00, 0x00, 0x00, p.RESULT_INVALID])
        tid_lo, tid_hi, sub = message[0], message[1], message[2]
        args = message[3:]
        head = bytes([tid_lo, tid_hi, sub])
        svc = p.id_svc(frame.id)
        grp = p.id_grp(frame.id)
        obj = p.id_obj(frame.id)
        if svc == p.SVC_MGMT and grp == 0x00 and obj == 0x01:
            return head + bytes([p.RESULT_OK]) + MOCK_IDENTITY
        if svc == p.SVC_MGMT and grp == 0x00 and obj == 0x05:
            epoch = args[:4].ljust(4, b"\x00")
            state.helloed = True
            state.page1_enabled = True
            state.page1_period_ms = 1000
            state.last_telemetry = time.monotonic()  # 对齐 C++：hello 时刻起算
            return head + bytes([p.RESULT_OK]) + bytes([state.node]) + epoch
        if svc == p.SVC_MGMT and grp == 0x00 and obj == 0x04 and len(args) >= 5:
            page = args[0]
            period = args[1] | (args[2] << 8)
            if page == 0:
                state.page1_enabled = False
            elif page == 1:
                state.page1_enabled = period != 0
                if period != 0:
                    state.page1_period_ms = period
            return head + bytes([p.RESULT_OK]) + struct.pack("<H", state.page1_period_ms)
        return head + bytes([p.RESULT_UNSUPPORTED])

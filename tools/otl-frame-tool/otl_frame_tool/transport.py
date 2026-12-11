"""TCP/UDP 收发，回调携带帧实际使用的源端点和目的端点。"""
from __future__ import annotations

import socket
import threading
from typing import Callable

from .framer import StreamFramer
from .models import Endpoint

FrameCallback = Callable[[bytes, Endpoint, Endpoint], None]


class TcpTransport:
    """TCP 控制连接，按字节流拆出完整帧。"""

    def __init__(self) -> None:
        self._sock: socket.socket | None = None
        self._socket_lock = threading.Lock()
        self.local_endpoint: Endpoint | None = None
        self.remote_endpoint: Endpoint | None = None
        self.on_frame: FrameCallback | None = None
        self.on_status: Callable[[str], None] | None = None
        self.on_disconnected: Callable[[str], None] | None = None

    @property
    def connected(self) -> bool:
        return self._sock is not None

    def connect(self, host: str, port: int) -> None:
        self.close()
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            sock.settimeout(5.0)
            sock.connect((host, port))
            sock.settimeout(0.5)
            local = sock.getsockname()
            remote = sock.getpeername()
        except OSError:
            sock.close()
            raise
        with self._socket_lock:
            self.local_endpoint = local
            self.remote_endpoint = remote
            self._sock = sock
        threading.Thread(target=self._recv_loop, args=(sock, local, remote),
                         name="otl-tcp-rx", daemon=True).start()

    def send(self, data: bytes) -> bool:
        sock = self._sock
        if sock is None:
            return False
        try:
            sock.sendall(data)
            return True
        except OSError as error:
            if self.on_status:
                self.on_status(f"TCP 发送失败: {error}")
            return False

    def close(self) -> None:
        with self._socket_lock:
            sock, self._sock = self._sock, None
        if sock is not None:
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            sock.close()

    def _recv_loop(self, sock: socket.socket, local: Endpoint, remote: Endpoint) -> None:
        framer = StreamFramer()
        while self._sock is sock:
            try:
                chunk = sock.recv(4096)
            except socket.timeout:
                continue
            except OSError as error:
                self._receive_stopped(sock, f"TCP 连接断开: {error}")
                return
            if not chunk:
                self._receive_stopped(sock, "对端关闭了连接")
                return
            for frame in framer.feed(chunk):
                if self._sock is sock and self.on_frame:
                    self.on_frame(frame, remote, local)

    def _receive_stopped(self, sock: socket.socket, reason: str) -> None:
        with self._socket_lock:
            if self._sock is not sock:
                return
            self._sock = None
        sock.close()
        if self.on_disconnected:
            self.on_disconnected(reason)


class UdpTransport:
    """UDP 一次收发一个数据报，回复地址以实际报文来源为准。"""

    def __init__(self) -> None:
        self._sock: socket.socket | None = None
        self._socket_lock = threading.Lock()
        self.local_endpoint: Endpoint | None = None
        self.remote_endpoint: Endpoint | None = None
        self.on_frame: FrameCallback | None = None
        self.on_status: Callable[[str], None] | None = None
        self.on_disconnected: Callable[[str], None] | None = None

    @property
    def connected(self) -> bool:
        return self._sock is not None

    def connect(self, host: str, port: int, local_ip: str | None = None) -> None:
        self.close()
        remote = (socket.gethostbyname(host), port)
        if local_ip is None:
            # 只查询系统为目标选择的源地址，实际套接字仍以 sendto/recvfrom 收发。
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as route:
                route.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
                route.connect(remote)
                local_ip = route.getsockname()[0]
        if local_ip == "0.0.0.0":
            raise OSError("无法确定本地 IPv4，请选择网卡")
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            sock.bind((local_ip, 0))
            sock.settimeout(0.5)
            local = sock.getsockname()
        except OSError:
            sock.close()
            raise
        with self._socket_lock:
            self.local_endpoint = local
            self.remote_endpoint = remote
            self._sock = sock
        threading.Thread(target=self._recv_loop, args=(sock, local),
                         name="otl-udp-rx", daemon=True).start()

    def send(self, data: bytes) -> bool:
        sock = self._sock
        remote = self.remote_endpoint
        if sock is None or remote is None:
            return False
        try:
            sock.sendto(data, remote)
            return True
        except OSError as error:
            if self.on_status:
                self.on_status(f"UDP 发送失败: {error}")
            return False

    def close(self) -> None:
        with self._socket_lock:
            sock, self._sock = self._sock, None
        if sock is not None:
            sock.close()

    def _recv_loop(self, sock: socket.socket, local: Endpoint) -> None:
        while self._sock is sock:
            try:
                data, remote = sock.recvfrom(65535)
            except socket.timeout:
                continue
            except ConnectionResetError:
                # Windows 可能把 ICMP 端口不可达通知给 UDP 套接字，后续仍可收包。
                if self._sock is sock and self.on_status:
                    self.on_status("UDP 收到端口不可达通知，请检查设备监听端口")
                continue
            except OSError as error:
                with self._socket_lock:
                    if self._sock is not sock:
                        return
                    self._sock = None
                sock.close()
                if self.on_disconnected:
                    self.on_disconnected(f"UDP 套接字关闭: {error}")
                return
            if self._sock is sock and self.on_frame:
                self.on_frame(data, remote, local)

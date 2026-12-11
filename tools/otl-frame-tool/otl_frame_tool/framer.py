"""TCP 流式拆帧（镜像 sdk/src/link.cpp 的 extract_stream_frame）。

在字节流中同步到 SOF（A5 5A / A5 5B），按 LEN 提取完整帧，垃圾字节丢弃，
尾部保留一个可能的 0xA5 前缀等待后续数据。
"""
from __future__ import annotations

from . import protocol as p


class StreamFramer:
    """把 TCP/串口字节流切成完整帧（CP 帧或 BP 帧）。"""

    def __init__(self) -> None:
        self._buffer = bytearray()

    def feed(self, data: bytes) -> list[bytes]:
        """喂入一段字节，返回其中拆出的所有完整帧。"""
        self._buffer.extend(data)
        out: list[bytes] = []
        while True:
            size = len(self._buffer)
            start = 0
            while start + 1 < size:
                if self._buffer[start] == p.SOF0 and self._buffer[start + 1] in (p.SOF1, p.BP_SOF1):
                    break
                start += 1
            if start + 1 >= size:
                # 没有完整 SOF：只保留尾部一个 0xA5 前缀
                if self._buffer and self._buffer[-1] == p.SOF0:
                    del self._buffer[:-1]
                else:
                    self._buffer.clear()
                return out
            if start > 0:
                del self._buffer[:start]

            if self._buffer[0] == p.SOF0 and self._buffer[1] == p.SOF1:
                # CP 帧：SOF(2)+VER+ID(4)+LEN(1)+TP+CRC(2)
                if len(self._buffer) < 8:
                    return out
                tp_len = self._buffer[7]
                if tp_len < 1 or tp_len > p.MAX_TP_SEGMENT:
                    del self._buffer[0]
                    continue
                total = p.FRAME_OVERHEAD + tp_len
                if len(self._buffer) < total:
                    return out
                out.append(bytes(self._buffer[:total]))
                del self._buffer[:total]
                continue

            # BP 帧：SOF(2)+VER+NODE+TYPE+LEN(2)+...
            if len(self._buffer) < 7:
                return out
            payload_len = self._buffer[5] | (self._buffer[6] << 8)
            if payload_len > 4096:
                del self._buffer[0]
                continue
            total = 19 + payload_len
            if len(self._buffer) < total:
                return out
            out.append(bytes(self._buffer[:total]))
            del self._buffer[:total]
        return out

    def clear(self) -> None:
        self._buffer.clear()

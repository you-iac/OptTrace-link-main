"""OTL/1 协议原语（纯 Python，镜像 C++ SDK）。

字段定义、字节序与 C++ 实现保持一致：
- 常量：sdk/include/otl/protocol.hpp
- 组帧/解帧/TP：sdk/src/protocol.cpp
- CRC：sdk/src/crc.cpp

权威实现是 C++ SDK；本模块只供帧工具独立运行（不依赖 otl_sdk.dll）。
若需与 SDK 比对，可在 sdk/python/otl_sdk 包中用 encode_frame/decode_frame/crc16 做交叉验证。
"""
from __future__ import annotations

import struct
from dataclasses import dataclass

# ---- 帧常量（protocol.hpp）----
SOF0 = 0xA5
SOF1 = 0x5A          # CP 帧第二 SOF
BP_SOF1 = 0x5B       # BP 帧第二 SOF
FRAME_VERSION = 0x01
MAX_TP_SEGMENT = 64
FRAME_OVERHEAD = 10  # SOF(2)+VER(1)+ID(4)+LEN(1)+CRC(2)
MAX_MESSAGE_SIZE = 1024 * 1024

# ---- 服务码 ----
SVC_MGMT = 0x01
SVC_READ = 0x02
SVC_WRITE = 0x03
SVC_ACTION = 0x04
SVC_EVENT = 0x05
SVC_TELEMETRY = 0x06
SVC_LOG = 0x08
SVC_NAMES = {
    SVC_MGMT: "MGMT",
    SVC_READ: "READ",
    SVC_WRITE: "WRITE",
    SVC_ACTION: "ACTION",
    SVC_EVENT: "EVENT",
    SVC_TELEMETRY: "TELEMETRY",
    SVC_LOG: "LOG",
}

# ---- 结果码 ----
RESULT_OK = 0x00
RESULT_ACCEPTED = 0x01
RESULT_INVALID = 0x02
RESULT_STATE = 0x03
RESULT_UNSUPPORTED = 0x04
RESULT_BUSY = 0x05
RESULT_DENIED = 0x06
RESULT_FAILED = 0x07
RESULT_NAMES = {
    RESULT_OK: "OK",
    RESULT_ACCEPTED: "Accepted",
    RESULT_INVALID: "Invalid",
    RESULT_STATE: "State",
    RESULT_UNSUPPORTED: "Unsupported",
    RESULT_BUSY: "Busy",
    RESULT_DENIED: "Denied",
    RESULT_FAILED: "Failed",
}

# ---- TP 帧类型 ----
TP_SINGLE = "SF"          # 单帧
TP_FIRST = "FF"           # 首帧
TP_CONSECUTIVE = "CF"     # 连续帧
TP_FLOW_CONTROL = "FC"    # 流控
TP_INVALID = "INVALID"
TP_TYPE_NAMES = {
    TP_SINGLE: "单帧 SF",
    TP_FIRST: "首帧 FF",
    TP_CONSECUTIVE: "连续帧 CF",
    TP_FLOW_CONTROL: "流控 FC",
    TP_INVALID: "无效",
}
FC_STATUS_NAMES = {0: "Continue 继续", 1: "Wait 等待", 2: "Overflow 溢出"}


def crc16_ccitt_false(data: bytes) -> int:
    """CRC-16/CCITT-FALSE：初值 0xFFFF，多项式 0x1021，不反转，不异或输出。"""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def crc32c(data: bytes) -> int:
    """CRC-32C（Castagnoli）：初值 0xFFFFFFFF，多项式 0x82F63B78（反转）。"""
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0x82F63B78 if crc & 1 else crc >> 1
    return crc ^ 0xFFFFFFFF


# ---- 帧 ID ----
def make_id(pri: int, direction: int, svc: int, grp: int, obj: int, node: int) -> int:
    return ((pri & 0x07) << 26) | ((direction & 0x01) << 25) | ((svc & 0x1F) << 20) | \
        ((grp & 0x0F) << 16) | ((obj & 0xFF) << 8) | (node & 0xFF)


def id_pri(frame_id: int) -> int:
    return (frame_id >> 26) & 0x07


def id_dir(frame_id: int) -> int:
    return (frame_id >> 25) & 0x01


def id_svc(frame_id: int) -> int:
    return (frame_id >> 20) & 0x1F


def id_grp(frame_id: int) -> int:
    return (frame_id >> 16) & 0x0F


def id_obj(frame_id: int) -> int:
    return (frame_id >> 8) & 0xFF


def id_node(frame_id: int) -> int:
    return frame_id & 0xFF


@dataclass(frozen=True)
class Frame:
    id: int
    version: int
    tp: bytes


def encode_frame(frame_id: int, tp: bytes) -> bytes:
    """TP 段 → 完整帧：SOF(2)+VER+ID(4)+LEN+TP+CRC16(2)。"""
    if not tp or len(tp) > MAX_TP_SEGMENT:
        raise ValueError(f"TP segment must be 1..{MAX_TP_SEGMENT} bytes")
    if frame_id & 0xE0000000:
        raise ValueError("ID uses bits above 28")
    body = bytes([FRAME_VERSION]) + struct.pack("<I", frame_id) + bytes([len(tp)]) + tp
    crc = crc16_ccitt_false(body)
    return bytes([SOF0, SOF1]) + body + struct.pack("<H", crc)


def decode_frame(data: bytes) -> Frame | None:
    """完整帧 → Frame；SOF/版本/长度/CRC 任一不符返回 None。"""
    if len(data) < FRAME_OVERHEAD:
        return None
    if data[0] != SOF0 or data[1] != SOF1 or data[2] != FRAME_VERSION:
        return None
    tp_len = data[7]
    if tp_len < 1 or tp_len > MAX_TP_SEGMENT:
        return None
    if len(data) != FRAME_OVERHEAD + tp_len:
        return None
    frame_id = struct.unpack_from("<I", data, 3)[0]
    if frame_id & 0xE0000000:
        return None
    expected = struct.unpack_from("<H", data, 8 + tp_len)[0]
    actual = crc16_ccitt_false(data[2:8 + tp_len])
    if expected != actual:
        return None
    return Frame(id=frame_id, version=data[2], tp=bytes(data[8:8 + tp_len]))


def frame_crc_fields(data: bytes) -> tuple[int, int] | None:
    """取帧尾 CRC：返回 (期望值, 按 VER..TP 计算值)；结构不符返回 None。

    decode_frame 校验失败时用它在 UI 中显示「CRC 不符」的细节。
    """
    if len(data) < FRAME_OVERHEAD or data[0] != SOF0 or data[1] != SOF1 or data[2] != FRAME_VERSION:
        return None
    tp_len = data[7]
    if tp_len < 1 or tp_len > MAX_TP_SEGMENT or len(data) < FRAME_OVERHEAD + tp_len:
        return None
    expected = struct.unpack_from("<H", data, 8 + tp_len)[0]
    actual = crc16_ccitt_false(data[2:8 + tp_len])
    return expected, actual


@dataclass(frozen=True)
class TpInfo:
    type: str
    data: bytes = b""
    total_length: int = 0   # FF
    seq: int = 0            # CF
    status: int = 0         # FC
    block_size: int = 0     # FC
    stmin: int = 0          # FC


def parse_tp(tp: bytes) -> TpInfo | None:
    """解析 TP 段首字节（PCI）为 SF/FF/CF/FC；格式不符返回 None。"""
    if not tp:
        return None
    pci = tp[0]
    if pci <= 0x0F:
        if pci == 0x00:
            if len(tp) < 2:
                return None
            length = tp[1]
            if length > 62 or len(tp) != 2 + length:
                return None
            return TpInfo(TP_SINGLE, data=bytes(tp[2:]))
        length = pci
        if len(tp) != 1 + length:
            return None
        return TpInfo(TP_SINGLE, data=bytes(tp[1:]))
    if pci == 0x10:
        if len(tp) < 6:
            return None
        total = struct.unpack_from("<I", tp, 1)[0]
        if total == 0 or total > MAX_MESSAGE_SIZE:
            return None
        return TpInfo(TP_FIRST, data=bytes(tp[5:]), total_length=total)
    if pci & 0xF0 == 0x20:
        return TpInfo(TP_CONSECUTIVE, data=bytes(tp[1:]), seq=pci & 0x0F)
    if pci & 0xF0 == 0x30:
        if len(tp) < 3:
            return None
        return TpInfo(TP_FLOW_CONTROL, status=pci & 0x0F, block_size=tp[1], stmin=tp[2])
    return None


def segment_message(message: bytes) -> list[bytes]:
    """消息 → TP 段列表（SF 或 FF+CF，与 segment_message 一致）。"""
    if len(message) > MAX_MESSAGE_SIZE:
        raise ValueError(f"message exceeds {MAX_MESSAGE_SIZE} bytes")
    if not message:
        return [bytes([0x00, 0x00])]
    if len(message) <= 7:
        return [bytes([len(message)]) + message]
    if len(message) <= 62:
        return [bytes([0x00, len(message)]) + message]
    first_chunk = MAX_TP_SEGMENT - 5   # 59
    next_chunk = MAX_TP_SEGMENT - 1    # 63
    segments = [bytes([0x10]) + struct.pack("<I", len(message)) + message[:first_chunk]]
    offset = first_chunk
    seq = 1
    while offset < len(message):
        chunk = min(next_chunk, len(message) - offset)
        segments.append(bytes([0x20 | (seq & 0x0F)]) + message[offset:offset + chunk])
        offset += chunk
        seq = (seq + 1) & 0x0F
    return segments


def make_flow_control(status: int, block_size: int, stmin: int) -> bytes:
    return bytes([0x30 | (status & 0x0F), block_size & 0xFF, stmin & 0xFF])


# ---- BP 帧（A5 5B）----
@dataclass(frozen=True)
class BpFrame:
    version: int
    node: int
    type: int
    transfer_id: int
    sequence: int
    data: bytes


def decode_bp_frame(data: bytes) -> BpFrame | None:
    """BP 帧解码：SOF(A5 5B)+VER+NODE+TYPE+LEN(2)+TRANSFER_ID(4)+SEQ(4)+DATA+CRC32C(4)。"""
    if len(data) < 19:
        return None
    if data[0] != SOF0 or data[1] != BP_SOF1 or data[2] != FRAME_VERSION:
        return None
    payload_len = struct.unpack_from("<H", data, 5)[0]
    if payload_len > 4096 or len(data) != 19 + payload_len:
        return None
    expected = struct.unpack_from("<I", data, len(data) - 4)[0]
    actual = crc32c(data[2:len(data) - 4])
    if expected != actual:
        return None
    return BpFrame(
        version=data[2],
        node=data[3],
        type=data[4],
        transfer_id=struct.unpack_from("<I", data, 7)[0],
        sequence=struct.unpack_from("<I", data, 11)[0],
        data=bytes(data[15:15 + payload_len]),
    )

"""把协议字段组织成与线帧结构对应的详情树。"""
from __future__ import annotations

import struct
import time
from dataclasses import dataclass, field

from . import protocol as p

Endpoint = tuple[str, int]

_DEVICE_STATES = (
    "INIT", "SELF_TEST", "IDLE", "ACQUIRING", "STOPPING", "FAULT", "MAINTENANCE", "SLEEP",
)
_TASK_STATES = ("NONE", "STARTING", "RUNNING", "STOPPING", "COMPLETED", "FAILED", "ABORTED")
_PAGE1_DATA = struct.Struct("<BBIQQhHI")


def endpoint_text(endpoint: Endpoint | None) -> str:
    return f"{endpoint[0]}:{endpoint[1]}" if endpoint is not None else "—"


def _hex(value: int, width: int = 2) -> str:
    return f"0x{value:0{width}X}"


@dataclass
class DetailField:
    name: str
    value: str = ""
    meaning: str = ""
    children: list[DetailField] = field(default_factory=list)


@dataclass
class PacketRecord:
    index: int
    direction: str            # "TX" 发送 / "RX" 接收
    transport: str            # "TCP" / "UDP" / "模拟"
    raw: bytes
    source: Endpoint | None = None
    destination: Endpoint | None = None
    kind: str = ""            # "CP帧" / "BP帧" / "原始字节"
    ok: bool = False
    error: str = ""
    crc_ok: bool = False
    crc_expected: int = 0
    crc_actual: int = 0
    frame_id: int = 0
    svc: int = 0
    grp: int = 0
    obj: int = 0
    node: int = 0
    direction_bit: int = 0
    pri: int = 0
    tp_type: str = ""
    tp_len: int = 0
    detail: DetailField | None = None

    @property
    def timestamp(self) -> str:
        return time.strftime("%H:%M:%S", time.localtime(self._wall)) + f".{int(self._wall_ms % 1000):03d}"

    @property
    def svc_name(self) -> str:
        return p.SVC_NAMES.get(self.svc, f"0x{self.svc:02X}")

    @property
    def summary(self) -> str:
        if self.kind == "CP帧":
            if self.ok:
                return f"{self.svc_name} GRP={self.grp} OBJ={self.obj} NODE={self.node} {p.TP_TYPE_NAMES.get(self.tp_type, self.tp_type)}"
            return self.error
        if self.kind == "BP帧":
            return "BP 数据帧" if self.ok else self.error
        return self.error or "原始字节"


def _raw_field(name: str, data: bytes, children: list[DetailField] | None = None) -> DetailField:
    return DetailField(name, data.hex(" ").upper(), f"{len(data)} 字节", children or [])


def _state_text(value: int, names: tuple[str, ...]) -> str:
    return names[value] if value < len(names) else "未知状态"


def _telemetry_data(record: PacketRecord, payload: bytes) -> DetailField:
    data = _raw_field("data", payload)
    if (record.grp, record.obj) != (0x04, 0x10):
        return data
    if len(payload) < _PAGE1_DATA.size:
        data.meaning += f"，页 1 需要 {_PAGE1_DATA.size} 字节"
        return data
    device, task, task_id, total, free, temperature, errors, uptime = _PAGE1_DATA.unpack_from(payload)
    data.children = [
        DetailField("device_state", str(device), _state_text(device, _DEVICE_STATES)),
        DetailField("task_state", str(task), _state_text(task, _TASK_STATES)),
        DetailField("task_id", str(task_id), "采集任务 ID"),
        DetailField("storage_total_bytes", f"{total / 2**30:.4g} GiB", f"{total:,} 字节"),
        DetailField("storage_free_bytes", f"{free / 2**30:.4g} GiB", f"{free:,} 字节"),
        DetailField("temperature_0_1c", f"{temperature / 10:.1f} °C", "设备温度"),
        DetailField("error_count", str(errors), "累计错误数"),
        DetailField("uptime_ms", f"{uptime} ms", "上电后运行时长"),
    ]
    if len(payload) > _PAGE1_DATA.size:
        data.children.append(_raw_field("扩展字节", payload[_PAGE1_DATA.size:]))
    return data


def _identity_fields(data: bytes) -> list[DetailField]:
    node, vendor, product, serial, fw, proto, dict_rev = struct.unpack_from("<BHHIIHH", data)
    return [
        DetailField("node_id", str(node)),
        DetailField("vendor_id", _hex(vendor, 4)),
        DetailField("product_id", _hex(product, 4)),
        DetailField("serial", str(serial)),
        DetailField("fw_version", _hex(fw, 8)),
        DetailField("protocol", _hex(proto, 4)),
        DetailField("dict_rev", _hex(dict_rev, 4)),
    ]


def _message_detail(record: PacketRecord, data: bytes) -> DetailField:
    message = DetailField(f"消息（{record.svc_name}）", f"{len(data)} 字节")
    if len(data) < 3:
        message.meaning = "消息头长度不足"
        message.children.append(_raw_field("data", data))
        return message

    sequence, tag = struct.unpack_from("<HB", data)
    if record.svc == p.SVC_TELEMETRY:
        message.children = [
            DetailField("seq", str(sequence), "遥测序号"),
            DetailField("flags", _hex(tag), "状态标志"),
            _telemetry_data(record, data[3:]),
        ]
        return message

    if record.svc == p.SVC_EVENT:
        if len(data) < 7:
            message.meaning = "事件头长度不足"
            message.children.append(_raw_field("data", data))
            return message
        code, source_group, source_object = struct.unpack_from("<HBB", data, 3)
        message.children = [
            DetailField("seq", str(sequence), "事件序号"),
            DetailField("event_class", _hex(tag), "事件类"),
            DetailField("code", _hex(code, 4), "事件码"),
            DetailField("src_grp", _hex(source_group), "来源组"),
            DetailField("src_obj", _hex(source_object), "来源对象"),
            _raw_field("data", data[7:]),
        ]
        return message

    message.children = [
        DetailField("tid", _hex(sequence, 4), f"事务号 {sequence}"),
        DetailField("sub", _hex(tag), "子对象"),
    ]
    if record.direction_bit == 0:
        message.children.append(_raw_field("args", data[3:]))
        return message
    if len(data) < 4:
        message.children.append(DetailField("result", "—", "应答缺少结果码"))
        return message

    result = data[3]
    tail = data[4:]
    message.children.append(DetailField("result", _hex(result), p.RESULT_NAMES.get(result, "未知结果码")))
    identity = None
    if (record.svc, record.grp, record.obj) == (p.SVC_MGMT, 0, 1) and len(tail) >= 17:
        identity = _identity_fields(tail)
    message.children.append(_raw_field("data", tail, identity))
    return message


def _tp_detail(record: PacketRecord, segment: bytes) -> DetailField:
    tp = p.parse_tp(segment)
    if tp is None:
        record.tp_type = p.TP_INVALID
        return DetailField("TP 段", f"{len(segment)} 字节", "TP 格式无法解析",
                           [_raw_field("原始字节", segment)])

    record.tp_type = tp.type
    kind = p.TP_TYPE_NAMES.get(tp.type, tp.type)
    fields = [DetailField("PCI", _hex(segment[0]), kind)]
    if tp.type == p.TP_SINGLE:
        fields.append(DetailField("data_len", str(len(tp.data)), "单帧携带的消息字节"))
        fields.append(_message_detail(record, tp.data))
    elif tp.type == p.TP_FIRST:
        fields.append(DetailField("total_length", str(tp.total_length), "整条消息字节数"))
        fields.append(_raw_field("首段数据", tp.data))
    elif tp.type == p.TP_CONSECUTIVE:
        fields.append(DetailField("sequence", str(tp.seq), "连续帧序号 0..15"))
        fields.append(_raw_field("本段数据", tp.data))
    elif tp.type == p.TP_FLOW_CONTROL:
        fields.extend([
            DetailField("status", str(tp.status), p.FC_STATUS_NAMES.get(tp.status, "未知")),
            DetailField("block_size", str(tp.block_size), "块大小（0 为不限）"),
            DetailField("stmin", str(tp.stmin), "最小段间隔的编码值"),
        ])
    return DetailField("TP 段", f"{kind} · {len(segment)} 字节", children=fields)


def _decode_id(record: PacketRecord, frame_id: int) -> DetailField:
    record.frame_id = frame_id
    record.svc = p.id_svc(frame_id)
    record.grp = p.id_grp(frame_id)
    record.obj = p.id_obj(frame_id)
    record.node = p.id_node(frame_id)
    record.pri = p.id_pri(frame_id)
    record.direction_bit = p.id_dir(frame_id)
    direction = "设备 → 主机" if record.direction_bit else "主机 → 设备"
    return DetailField("ID", _hex(frame_id, 8), "帧标识（小端）", [
        DetailField("PRI", str(record.pri), "优先级 0..7"),
        DetailField("DIR", str(record.direction_bit), direction),
        DetailField("SVC", _hex(record.svc), record.svc_name),
        DetailField("GRP", _hex(record.grp), "对象组"),
        DetailField("OBJ", _hex(record.obj), "对象"),
        DetailField("NODE", str(record.node), "节点号"),
    ])


def _cp_header(record: PacketRecord, frame_id: int) -> list[DetailField]:
    raw = record.raw
    return [
        DetailField("SOF", raw[:2].hex(" ").upper(), "帧起始标志"),
        DetailField("VER", _hex(raw[2]), "帧版本"),
        _decode_id(record, frame_id),
        DetailField("TP_LEN", str(record.tp_len), f"TP 段长度（≤{p.MAX_TP_SEGMENT}）"),
    ]


def make_record(
    direction: str,
    transport: str,
    raw: bytes,
    index: int,
    source: Endpoint | None = None,
    destination: Endpoint | None = None,
) -> PacketRecord:
    """解析原始字节并构建可展开的帧结构。"""
    record = PacketRecord(index=index, direction=direction, transport=transport, raw=raw,
                          source=source, destination=destination)
    record._wall = time.time()  # noqa: SLF001
    record._wall_ms = record._wall * 1000  # noqa: SLF001
    frame = p.decode_frame(raw)
    if frame is not None:
        record.kind = "CP帧"
        record.ok = record.crc_ok = True
        record.tp_len = len(frame.tp)
        header = _cp_header(record, frame.id)
        crc = struct.unpack_from("<H", raw, 8 + record.tp_len)[0]
        record.detail = DetailField("CP 帧", f"{len(raw)} 字节", children=[
            *header,
            _tp_detail(record, frame.tp),
            DetailField("CRC", _hex(crc, 4), "CRC-16/CCITT-FALSE 校验通过"),
        ])
        return record

    bp = p.decode_bp_frame(raw)
    if bp is not None:
        record.kind = "BP帧"
        record.ok = record.crc_ok = True
        record.frame_id = bp.transfer_id
        record.node = bp.node
        record.detail = DetailField("BP 帧", f"{len(raw)} 字节", children=[
            DetailField("SOF", raw[:2].hex(" ").upper(), "BP 帧起始标志"),
            DetailField("VER", _hex(bp.version), "帧版本"),
            DetailField("NODE", str(bp.node), "节点号"),
            DetailField("TYPE", _hex(bp.type), "BP 帧类型"),
            DetailField("LEN", str(len(bp.data)), "数据长度"),
            DetailField("TRANSFER_ID", _hex(bp.transfer_id, 8), "传输标识"),
            DetailField("SEQ", str(bp.sequence), "序列号"),
            _raw_field("DATA", bp.data),
            DetailField("CRC", _hex(p.crc32c(raw[2:-4]), 8), "CRC-32C 校验通过"),
        ])
        return record

    record.kind = "原始字节"
    record.error = "不是合法 CP/BP 帧"
    crc = p.frame_crc_fields(raw)
    if crc is None:
        record.detail = _raw_field("原始字节", raw)
        return record

    expected, actual = crc
    record.crc_expected = expected
    record.crc_actual = actual
    record.crc_ok = expected == actual
    record.tp_len = raw[7]
    record.error = "帧结构异常" if record.crc_ok else "CRC 校验失败"
    tp_end = 8 + record.tp_len
    record.detail = DetailField("CP 帧（异常）", f"{len(raw)} 字节", record.error, [
        *_cp_header(record, struct.unpack_from("<I", raw, 3)[0]),
        _raw_field("TP 段", raw[8:tp_end]),
        DetailField("CRC", f"帧内 {_hex(expected, 4)} / 计算 {_hex(actual, 4)}", record.error),
    ])
    if len(raw) > tp_end + 2:
        record.detail.children.append(_raw_field("帧后额外字节", raw[tp_end + 2:]))
    return record

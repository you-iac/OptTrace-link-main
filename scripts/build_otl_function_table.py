from __future__ import annotations

import sys

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.utils import get_column_letter

OUT = sys.argv[1] if len(sys.argv) > 1 else r"I:\Code\OptTrace-link\DOC\references\无人机与高光谱载荷通信V1.4-OTL-SDK0.8.0-功能表.xlsx"

NAVY = "1F4E79"
BLUE = "2F5597"
LIGHT_BLUE = "D9E2F3"
REQUEST_FILL = "DDEBF7"
SUCCESS_FILL = "C6EFCE"
FAIL_FILL = "FFC7CE"
GROUP_FILL = "F2F2F2"
NOTE_FILL = "FFF2CC"
WHITE = "FFFFFF"
GREY = "666666"
RED = "9C0006"
GREEN = "006100"

FONT_NAME = "Microsoft YaHei"
THIN = Side(style="thin", color="B4C6E7")
BORDER = Border(left=THIN, right=THIN, top=THIN, bottom=THIN)

TITLE_FONT = Font(name=FONT_NAME, size=18, bold=True, color=WHITE)
SUBTITLE_FONT = Font(name=FONT_NAME, size=10, color=WHITE)
SECTION_FONT = Font(name=FONT_NAME, size=11, bold=True, color=NAVY)
HEADER_FONT = Font(name=FONT_NAME, size=10, bold=True, color=WHITE)
BODY_FONT = Font(name=FONT_NAME, size=9, color="222222")
SMALL_FONT = Font(name=FONT_NAME, size=8, color="222222")
NOTE_FONT = Font(name=FONT_NAME, size=9, color=RED)
BOLD_FONT = Font(name=FONT_NAME, size=10, bold=True, color="222222")
GREEN_FONT = Font(name=FONT_NAME, size=9, bold=True, color=GREEN)
RED_FONT = Font(name=FONT_NAME, size=9, bold=True, color=RED)
GREY_FONT = Font(name=FONT_NAME, size=8, color=GREY)

CENTER = Alignment(horizontal="center", vertical="center", wrap_text=True)
LEFT = Alignment(horizontal="left", vertical="center", wrap_text=True)
LEFT_TOP = Alignment(horizontal="left", vertical="top", wrap_text=True)


def fill(color: str) -> PatternFill:
    return PatternFill("solid", fgColor=color)


def merge_cell(ws, cell_range: str, value, font=BODY_FONT, fill_color=None,
               align=LEFT, border=True):
    ws.merge_cells(cell_range)
    cell = ws[cell_range.split(":")[0]]
    cell.value = value
    cell.font = font
    cell.alignment = align
    if fill_color:
        cell.fill = fill(fill_color)
    if border:
        cell.border = BORDER
    return cell


def set_row_height(ws, row: int, height: float):
    ws.row_dimensions[row].height = height


wb = Workbook()
wb.properties.title = "无人机与高光谱载荷通信（OTL/1 功能总表）"
wb.properties.subject = "SDK v0.8.0，目标协议 OTL/1 v0.6；参考 V1.4 格式列出全部请求/应答功能"
wb.properties.creator = "OptTrace-link"

MGMT = [
    ("身份查询 identify", "0x01", "", "node(1), vendor(2), product(2), serial(4), fw(4), proto(2), dict(2)",
     "广播/单播；UDP 发现也使用此命令"),
    ("时间设置 time.set", "0x02", "utc_ns(u64), uncertainty_ns(u32)", "applied_utc_ns(u64)", "写入设备 UTC 时间"),
    ("复位 reset", "0x03", "mode(u8)", "无应答（设备/连接复位）", "复位后重新连接"),
    ("订阅 subscribe", "0x04", "page(u8), period_ms(u16), ttl_s(u16)", "granted_period_ms(u16)", "页 0 取消；页 1 默认"),
    ("建立控制 hello", "0x05", "client_epoch(u32)", "node(u8), epoch(u32)", "启用页 1 遥测/事件"),
    ("配置保存 config.save", "0x06", "", "无应答", "持久化当前配置"),
    ("配置恢复 config.reset", "0x07", "", "无应答", "恢复默认配置"),
    ("故障清除 fault.clear", "0x08", "", "无应答", "清除锁存故障"),
    ("时间探测 time.probe", "0x09", "host_t1_ns(u64)", "device_rx_ns(u64), device_tx_ns(u64), uncertainty_ns(u32)",
     "往返时延/时间同步探测"),
]

# grp, obj, name, type, access, level, args, response, description
OBJECTS = [
    # GRP0 system/identity
    (0x0, 0x01, "节点号 node_id", "u8", "RW", "A", "node_id(u8)", "node_id(u8)", "1..254；复位生效"),
    (0x0, 0x02, "设备类型 device_type", "u16", "R", "A", "", "device_type(u16)", "设备类型由设备文档定义"),
    (0x0, 0x03, "设备状态 device_state", "u8", "R", "A", "", "device_state(u8)", "设备状态机"),
    (0x0, 0x04, "运行时间 uptime_ms", "u32", "R", "A", "", "uptime_ms(u32)", "上电后毫秒"),
    (0x0, 0x10, "厂商标识 vendor_id", "u16", "R", "A", "", "vendor_id(u16)", "厂商标识"),
    (0x0, 0x11, "产品标识 product_id", "u16", "R", "A", "", "product_id(u16)", "产品标识"),
    (0x0, 0x12, "序列号 serial_number", "u32", "R", "A", "", "serial_number(u32)", "设备序列号"),
    (0x0, 0x13, "硬件版本 hw_version", "u16", "R", "A", "", "hw_version(u16)", "硬件版本"),
    (0x0, 0x14, "固件版本 fw_version", "u32", "R", "A", "", "fw_version(u32)", "major + minor<<8 + patch<<16"),
    (0x0, 0x15, "协议版本 protocol_version", "u16", "R", "A", "", "protocol_version(u16)", "major<<8 + minor"),
    (0x0, 0x16, "字典版本 dictionary_revision", "u16", "R", "A", "", "dictionary_revision(u16)", "对象字典修订号"),
    (0x0, 0x17, "配置 CRC config_crc", "u32", "R", "B", "", "config_crc(u32)", "持久化配置 CRC-32C"),
    (0x0, 0x18, "复位原因 reset_cause", "u8", "R", "B", "", "reset_cause(u8)", "复位原因，设备定义"),
    (0x0, 0x19, "能力哈希 capabilities_hash", "u32", "R", "A", "", "capabilities_hash(u32)", "能力位+字典哈希"),
    (0x0, 0x1A, "CP 链路选择 cp_link_select", "u8", "RW", "B", "select(u8)", "select(u8)", "bit0 串口/以太网；复位生效"),
    (0x0, 0x1B, "串口路径 serial_port", "string", "RW", "C", "path(UTF-8)", "path(UTF-8)", "COM/tty/虚拟串口，最长128B"),
    (0x0, 0x1C, "串口波特率 serial_baud", "u32", "RW", "C", "baud(u32)", "baud(u32)", "默认115200，9600..4000000"),
    (0x0, 0x1D, "串口格式 serial_format", "u8", "RW", "C", "format(u8)", "format(u8)", "默认0x03=8N1无流控"),
    (0x0, 0x1E, "串口状态 serial_status", "u8", "R", "B", "", "serial_status(u8)", "0关闭/1打开/2错误/3未配置"),
    (0x0, 0x1F, "CP 实际承载 cp_link_active", "u8", "R", "B", "", "cp_link_active(u8)", "0以太网/1硬件串口/2虚拟串口"),
    # GRP1 capability/dictionary
    (0x1, 0x01, "能力位图 capability_bitmap", "u64", "R", "A", "", "capability_bitmap(u64)", "能力位；bit24=CP串口"),
    (0x1, 0x02, "一致性等级 conformance_level", "u8", "R", "A", "", "conformance_level(u8)", "1..4"),
    (0x1, 0x03, "限制 limits", "struct", "R", "A", "", "limits(16B)", "TP/BP/订阅/去重限制"),
    (0x1, 0x04, "对象字典 dictionary", "bytes", "R", "A", "", "dictionary(NB)", "count/revision/CRC32C/描述符"),
    (0x1, 0x05, "单条描述符 descriptor", "struct", "R", "A", "addr(u16), sub(u8)", "descriptor(32B)", "按地址查询描述符"),
    (0x1, 0x06, "单位位图 supported_units", "bytes", "R", "B", "", "units(bitmap)", "可选单位支持"),
    # GRP2 parameters
    (0x2, 0x01, "曝光 exposure_us", "u32", "RW", "B", "exposure_us(u32)", "exposure_us(u32)", "曝光时间，微秒"),
    (0x2, 0x02, "行周期 line_period_us", "u32", "RW", "B", "line_period_us(u32)", "line_period_us(u32)", "行/帧周期，微秒"),
    (0x2, 0x03, "增益 gain_db", "f32", "RW", "B", "gain_db(f32)", "gain_db(f32)", "增益，dB"),
    (0x2, 0x04, "合并 binning", "struct", "RW", "B", "binning(struct)", "binning(struct)", "x/y 合并"),
    (0x2, 0x05, "ROI roi", "struct", "RW", "B", "roi(struct)", "roi(struct)", "x0/y0/w/h"),
    (0x2, 0x06, "波段选择 band_mask", "bytes", "RW", "B", "band_mask(bytes)", "band_mask(bytes)", "波段位图"),
    (0x2, 0x07, "触发模式 trigger_mode", "enum", "RW", "B", "trigger_mode(u8)", "trigger_mode(u8)", "0自由/1外触发/2软触发"),
    (0x2, 0x08, "输出模式 output_mode", "enum", "RW", "B", "output_mode(u8)", "output_mode(u8)", "DN/辐亮度/反射率/厂商"),
    (0x2, 0x09, "数据格式 data_format", "enum", "RW", "C", "data_format(u8)", "data_format(u8)", "BSQ/BIL/BIP/厂商"),
    (0x2, 0x0A, "焦点位置 focus_position", "i32", "RW", "C", "focus_position(i32)", "focus_position(i32)", "设备定义"),
    # GRP3 task/actions
    (0x3, 0x01, "开始采集 acquire.start", "action", "A", "A",
     "mode(u8), name_len(u8), name", "task_id(4), session_id(4), params_hash(4)", "完成事件 0x0010 / 失败 0x0401"),
    (0x3, 0x02, "正常停止 acquire.stop", "action", "A", "A", "mode(u8)", "task_id(4)", "完成事件 0x0011"),
    (0x3, 0x03, "中断采集 acquire.abort", "action", "A", "B", "reason(u8)", "task_id(4)", "完成事件 0x0012；保留数据"),
    (0x3, 0x04, "删除会话 session.delete", "action", "A", "B",
     "session_id(4), confirm(4)", "job_id(4)", "完成事件 0x0020；需确认令牌"),
    (0x3, 0x05, "自动标定 calibrate", "action", "A", "B", "type(u8), mode(u8)", "job_id(4)", "完成事件 0x0021"),
    (0x3, 0x06, "软件触发 trigger", "action", "A", "B", "count(u8)", "无（同步完成）", "同步动作"),
    (0x3, 0x10, "活动任务 active_task", "struct", "R", "A", "", "task_id/session/state/start/params_hash", "当前任务"),
    (0x3, 0x11, "任务配置 task_config", "bytes", "RW", "C", "task_config(bytes)", "task_config(bytes)", "任务参数快照/预设"),
    # GRP4 state/telemetry/error
    (0x4, 0x01, "遥测配置 telemetry_config", "array", "R", "B", "", "telemetry_subscription[]", "遥测订阅数组"),
    (0x4, 0x02, "事件配置 event_config", "struct", "RW", "B", "event_config(struct)", "event_config(struct)", "事件门控配置"),
    (0x4, 0x03, "最近错误 error_last", "struct", "R", "A", "", "error_record", "最近一次错误"),
    (0x4, 0x04, "错误历史 error_history", "array", "R", "B", "", "error_record[]", "错误记录数组"),
    (0x4, 0x05, "统计 statistics", "struct", "R", "B", "", "statistics", "链路/采集统计"),
    (0x4, 0x10, "遥测页1 basic", "struct", "R", "A", "", "33B page1", "TELEM 页1；poll_telemetry"),
    (0x4, 0x11, "遥测页2 storage", "struct", "R", "B", "", "page2", "存储页"),
    (0x4, 0x12, "遥测页3 acquisition", "struct", "R", "B", "", "page3", "采集页"),
    (0x4, 0x13, "遥测页4 link", "struct", "R", "B", "", "page4", "链路页"),
    (0x4, 0x14, "遥测页5 preview", "struct", "R", "B", "", "page5", "预览页"),
    (0x4, 0x15, "遥测页6 time", "struct", "R", "B", "", "page6", "时间页"),
    # GRP5 storage
    (0x5, 0x01, "总容量 total_bytes", "u64", "R", "B", "", "total_bytes(u64)", "介质总容量"),
    (0x5, 0x02, "可用容量 free_bytes", "u64", "R", "B", "", "free_bytes(u64)", "介质可用容量"),
    (0x5, 0x03, "存储状态 storage_state", "enum", "R", "B", "", "storage_state(u8)", "0正常/1满/2格式化/3故障/4只读/5未挂载"),
    (0x5, 0x04, "空间估算 estimate", "u64", "R", "B", "runtime_s(u32), mode(u8)", "need_bytes(u64)", "按运行时长估算"),
    (0x5, 0x05, "格式化 storage.format", "action", "A", "B",
     "target(u8), quick(u8), confirm(u32)", "job_id(4)", "破坏性；事件 0x0024/0x0023/0x0022"),
    (0x5, 0x06, "格式化进度 format_progress", "struct", "R", "B", "", "format_progress", "进度/剩余时间"),
    (0x5, 0x07, "介质信息 media_info", "struct", "R", "C", "", "media_info", "类型/文件系统/序列号"),
    # GRP6 time/metadata
    (0x6, 0x01, "设备时间 time_now", "struct", "R", "B", "", "utc/mono/sync/uncertainty", "当前时间"),
    (0x6, 0x03, "元数据注入 metadata_inject", "struct", "W", "B", "metadata(50B)", "无", "GPS/姿态/精度/来源"),
    (0x6, 0x04, "高度基准 altitude_ref_m", "f32", "RW", "B", "altitude_ref_m(f32)", "altitude_ref_m(f32)", "米"),
    (0x6, 0x05, "元数据状态 metadata_state", "struct", "R", "B", "", "metadata_state", "最近注入时间/来源/有效位"),
    (0x6, 0x06, "时间配置 time_config", "struct", "RW", "C", "time_config(struct)", "time_config(struct)", "同步模式/周期"),
    # GRP7 preview
    (0x7, 0x01, "预览源列表 preview_sources", "array", "R", "B", "", "preview_source[]", "可用来源"),
    (0x7, 0x02, "预览源 preview_source", "u8", "RW", "B", "source(u8)", "source(u8)", "0高光谱/1RGB/2瀑布/3处理图"),
    (0x7, 0x03, "预览状态 preview_state", "struct", "R", "B", "", "preview_state", "stream/state/source/fps/age"),
    (0x7, 0x04, "预览档位 preview_profiles", "array", "R", "B", "", "preview_profile[]", "可用档位"),
    (0x7, 0x05, "预览启动 preview.start", "action", "A", "B",
     "source(u8), profile(u8), transport(u8)", "stream_id(4)", "完成事件 0x0030"),
    (0x7, 0x06, "预览停止 preview.stop", "action", "A", "B", "stream_id(4)", "无", "完成事件 0x0031"),
    (0x7, 0x07, "预览地址 preview_uri", "string", "R", "B", "", "rtsp_uri(string)", "默认 rtsp://<ip>:8554/OptTrace"),
    # GRP8 data/files
    (0x8, 0x01, "会话列表 sessions", "array", "R", "C", "", "session_entry[]", "会话数组"),
    (0x8, 0x02, "会话描述 session_describe", "struct", "R", "C", "session_id(u32)", "session_describe", "数据描述"),
    (0x8, 0x03, "文件列表 file_list", "array", "R", "C", "session_id(u32)", "file_entry[]", "文件数组"),
    (0x8, 0x04, "范围读文件 file_read", "bytes", "R", "C",
     "session_id(u32), file_id(u16), offset(u64), length(u32)", "bytes", "长读用 BP 9101"),
    (0x8, 0x05, "清单 manifest", "string", "R", "C", "session_id(u32)", "JSON", "波段/单位/文件清单"),
    # GRPA diagnostics
    (0xA, 0x01, "日志级别 log_level", "enum", "RW", "C", "log_level(u8)", "log_level(u8)", "0..3"),
    (0xA, 0x02, "自检 self_test", "action", "A", "C", "", "无", "完成事件 0x0090"),
]

# Build function groups.
functions = []
for name, obj, args, resp, desc in MGMT:
    functions.append({
        "section": "MGMT",
        "name": name,
        "svc": "MGMT",
        "address": f"0x00:{obj}",
        "args": args,
        "resp": resp,
        "desc": desc,
        "type": "MGMT",
        "level": "A",
    })

read_count = 0
write_count = 0
action_count = 0
for grp, obj, name, typ, access, level, args, resp, desc in OBJECTS:
    address = f"0x{grp:X}:0x{obj:02X}"
    if access == "A":
        action_count += 1
        functions.append({
            "section": "ACTION", "name": name, "svc": "ACTION", "address": address,
            "args": args, "resp": resp, "desc": desc, "type": typ, "level": level,
        })
        continue
    read_arg_addresses = {"0x1:0x05", "0x5:0x04", "0x8:0x02", "0x8:0x03", "0x8:0x04", "0x8:0x05"}
    if "R" in access:
        read_count += 1
        functions.append({
            "section": "READ", "name": name, "svc": "READ", "address": address,
            "args": args if address in read_arg_addresses else "",
            "resp": resp, "desc": desc, "type": typ, "level": level,
        })
    if "W" in access:
        write_count += 1
        functions.append({
            "section": "WRITE", "name": name, "svc": "WRITE", "address": address,
            "args": args, "resp": "", "desc": desc, "type": typ, "level": level,
        })

# Keep one section block per service, even for RW objects that produce both READ and WRITE.
_ordered = []
for _section in ("MGMT", "READ", "WRITE", "ACTION"):
    _ordered.extend([item for item in functions if item["section"] == _section])
functions = _ordered

# ---------------------------------------------------------------------------
# Sheet 1: function table
# ---------------------------------------------------------------------------
ws = wb.active
ws.title = "功能总表"
ws.sheet_view.showGridLines = False
ws.sheet_properties.tabColor = "1F4E79"
widths = [28, 15, 13, 17, 25, 70, 13, 42]
for index, width in enumerate(widths, start=1):
    ws.column_dimensions[get_column_letter(index)].width = width

merge_cell(ws, "A1:H1", "无人机与高光谱载荷通信（OTL/1 功能总表）", TITLE_FONT, NAVY, CENTER)
set_row_height(ws, 1, 32)
merge_cell(ws, "A2:H2",
           "参考 V1.4 表格式 ｜ SDK v0.8.0 ｜ 协议 OTL/1 v0.6 ｜ 覆盖 MGMT、READ、WRITE、ACTION 当前定义的标准功能",
           SUBTITLE_FONT, BLUE, LEFT)
set_row_height(ws, 2, 24)
merge_cell(
    ws, "A3:H3",
    "注：1Byte=8bits。LEN 是 TP 段长度，整帧长度=10+LEN；示例固定 TID=0x1234、SUB=0x00。"
    "数据列中的 | 用于分隔 TID/SUB/参数，不是线上字节。成功=RESULT 0（ACTION 为1），失败=RESULT 非0。",
    NOTE_FONT, NOTE_FILL, LEFT_TOP,
)
set_row_height(ws, 3, 38)
merge_cell(
    ws, "A4:H4",
    "本表只列“主机→设备请求”和“设备→主机应答”；失败不是独立方向，使用同一应答帧的 RESULT 非 0 表示。"
    "失败模板：LEN=0x04，TID/SUB/RESULT=34 12 00 07 | RESULT=FAILED；成功模板：34 12 00 00（ACTION 为 34 12 00 01）。",
    NOTE_FONT, "E2EFDA", LEFT_TOP,
)
set_row_height(ws, 4, 40)

HEADER_ROW = 5
headers = ["功能", "方向", "数据头", "数据包长度", "功能码 / OTL 地址", "数据 int（小端）", "校验和", "类型/等级/说明"]
for index, value in enumerate(headers, start=1):
    cell = ws.cell(row=HEADER_ROW, column=index, value=value)
    cell.font = HEADER_FONT
    cell.fill = fill(BLUE)
    cell.alignment = CENTER
    cell.border = BORDER
set_row_height(ws, HEADER_ROW, 32)
ws.freeze_panes = f"A{HEADER_ROW + 1}"

section_names = {
    "MGMT": f"一、MGMT 管理功能（{len(MGMT)} 项）",
    "READ": f"二、READ 读对象（{read_count} 项）",
    "WRITE": f"三、WRITE 写对象（{write_count} 项）",
    "ACTION": f"四、ACTION 动作（{action_count} 项）",
}

row = HEADER_ROW + 1
current_section = None
for fn in functions:
    if fn["section"] != current_section:
        current_section = fn["section"]
        merge_cell(ws, f"A{row}:H{row}", section_names[current_section], SECTION_FONT, LIGHT_BLUE, LEFT)
        set_row_height(ws, row, 24)
        row += 1

    start = row
    end = row + 1
    group_fill = GROUP_FILL
    merge_cell(ws, f"A{start}:A{end}", fn["name"], BOLD_FONT, group_fill, LEFT)
    merge_cell(ws, f"E{start}:E{end}", f"{fn['svc']}\n{fn['address']}", BOLD_FONT, group_fill, CENTER)
    meta = f"{fn['type']} · {fn['level']} · {fn['desc']}"
    merge_cell(ws, f"H{start}:H{end}", meta, GREY_FONT, group_fill, LEFT)
    merge_cell(ws, f"C{start}:C{end}", "0xA5 0x5A", BODY_FONT, group_fill, CENTER)
    merge_cell(ws, f"G{start}:G{end}", "CRC16\n2B LE", BODY_FONT, group_fill, CENTER)

    req_len = "LEN=0x03" if not fn["args"] else "LEN=0x03+args"
    req_data = "34 12 00" + (f" | {fn['args']}" if fn["args"] else "")
    success = fn["resp"]
    no_response = success in ("无应答", "无应答（设备/连接复位）", "无（同步完成）", "无")
    section = fn["section"]

    if section == "MGMT":
        if no_response:
            succ_len, succ_data = "—", "无应答"
        else:
            succ_len, succ_data = "LEN=0x04+resp", f"34 12 00 00 | {success}"
    elif section == "WRITE":
        succ_len, succ_data = "LEN=0x04", "34 12 00 00"
    elif section == "ACTION":
        if no_response:
            succ_len, succ_data = "LEN=0x04", "34 12 00 01 | ACCEPTED"
        else:
            succ_len, succ_data = "LEN=0x04+resp", f"34 12 00 01 | {success}"
    else:  # READ
        succ_len, succ_data = "LEN=0x04+resp", f"34 12 00 00 | {success}"

    rows = [
        ("主机→设备", req_len, req_data, REQUEST_FILL, BODY_FONT),
        ("设备→主机", succ_len, succ_data, SUCCESS_FILL, GREEN_FONT),
    ]
    for offset, (direction, length, data, color, font) in enumerate(rows):
        r = start + offset
        values = {
            2: direction,
            4: length,
            6: data,
        }
        for col, value in values.items():
            cell = ws.cell(row=r, column=col, value=value)
            cell.font = font
            cell.fill = fill(color)
            cell.alignment = CENTER if col in (2, 4) else LEFT
            cell.border = BORDER
        for col in (1, 3, 5, 7, 8):
            cell = ws.cell(row=r, column=col)
            cell.fill = fill(group_fill)
            cell.border = BORDER
        set_row_height(ws, r, 38)
    row = end + 1

# Footer note
row += 1
merge_cell(ws, f"A{row}:H{row}",
           "说明：READ/WRITE 的 args/resp 为字段语义，实际字节以描述符类型和设备文档为准；"
           "ACTION 的成功应答为 RESULT=1（ACCEPTED），完成/失败看事件或状态对象。",
           NOTE_FONT, NOTE_FILL, LEFT_TOP)
set_row_height(ws, row, 38)

ws.print_title_rows = f"1:{HEADER_ROW}"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 2: events and telemetry
# ---------------------------------------------------------------------------
ws = wb.create_sheet("事件遥测")
ws.sheet_view.showGridLines = False
ws.sheet_properties.tabColor = "C55A11"
widths2 = [14, 10, 30, 18, 58, 30]
for index, width in enumerate(widths2, start=1):
    ws.column_dimensions[get_column_letter(index)].width = width

merge_cell(ws, "A1:F1", "OTL/1 事件、遥测与日志", TITLE_FONT, NAVY, CENTER)
set_row_height(ws, 1, 32)
merge_cell(ws, "A2:F2", "设备主动上报，不是请求/应答；EVENT/TELEM/LOG 不带 TID。", SUBTITLE_FONT, BLUE, LEFT)
set_row_height(ws, 2, 24)
merge_cell(ws, "A3:F3", "事件码、页号和 data 布局为 OTL/1 v0.6 标准定义；厂商自定义码单列。", NOTE_FONT, NOTE_FILL, LEFT_TOP)
set_row_height(ws, 3, 28)

row = 5
merge_cell(ws, f"A{row}:F{row}", "一、EVENT（SVC=0x05，GRP=0x04）", SECTION_FONT, LIGHT_BLUE, LEFT)
set_row_height(ws, row, 24)
row += 1
event_headers = ["事件码", "class", "名称", "方向", "data 布局", "说明"]
for index, value in enumerate(event_headers, start=1):
    cell = ws.cell(row=row, column=index, value=value)
    cell.font = HEADER_FONT
    cell.fill = fill(BLUE)
    cell.alignment = CENTER
    cell.border = BORDER
set_row_height(ws, row, 28)
row += 1

events = [
    ("0x0010", 0, "task.completed", "公共完成头 + frames(4),dropped(4),bytes(8),duration_ms(4)", "采集完成"),
    ("0x0011", 0, "task.stopped", "同上", "正常停止"),
    ("0x0012", 0, "task.aborted", "同上", "中断"),
    ("0x0020", 0, "session.deleted", "公共完成头", "会话删除"),
    ("0x0021", 0, "calibration.done", "公共完成头", "标定完成"),
    ("0x0022", 0, "format.done", "公共完成头", "格式化完成"),
    ("0x0023", 0, "format.progress", "percent(1), eta_s(4)", "格式化进度"),
    ("0x0024", 0, "format.started", "无", "格式化开始"),
    ("0x0030", 0, "preview.started", "公共完成头", "预览启动"),
    ("0x0031", 0, "preview.stopped", "公共完成头", "预览停止"),
    ("0x0090", 0, "self_test.done", "公共完成头 + failed_item(2)", "自检完成"),
    ("0x0101", 1, "storage.low", "sub(1), flags(1), detail(4)", "存储空间低"),
    ("0x0102", 1, "metadata.stale", "sub(1), flags(1), detail(4)", "元数据过期"),
    ("0x0103", 1, "preview.stall", "sub(1), flags(1), detail(4)", "预览停滞"),
    ("0x0104", 1, "temperature.high", "sub(1), flags(1), detail(4)", "温度高"),
    ("0x0201", 2, "param.range", "sub(1), flags(1), detail(4)", "参数越界"),
    ("0x0202", 2, "param.readonly", "sub(1), flags(1), detail(4)", "只读参数"),
    ("0x0203", 2, "param.unsupported", "sub(1), flags(1), detail(4)", "参数不支持"),
    ("0x0301", 2, "storage.full", "sub(1), flags(1), detail(4)", "存储满"),
    ("0x0302", 2, "storage.io", "sub(1), flags(1), detail(4)", "存储 IO 错误"),
    ("0x0303", 2, "storage.not_ready", "sub(1), flags(1), detail(4)", "存储未就绪"),
    ("0x0401", 2, "acquisition.failed", "公共完成头 + 采集统计", "采集失败"),
    ("0x0402", 2, "acquisition.dropped", "sub(1), flags(1), detail(4)", "采集丢帧"),
    ("0x0403", 2, "acquisition.state", "sub(1), flags(1), detail(4)", "采集状态错误"),
    ("0x0501", 2, "link.crc", "sub(1), flags(1), detail(4)", "链路 CRC"),
    ("0x0502", 2, "link.frame", "sub(1), flags(1), detail(4)", "链路帧错误"),
    ("0x0503", 2, "link.tp_timeout", "sub(1), flags(1), detail(4)", "TP 超时"),
    ("0x0504", 2, "protocol.service_unsupported", "sub(1), flags(1), detail(4)", "服务不支持"),
    ("0x0505", 2, "protocol.object_unsupported", "sub(1), flags(1), detail(4)", "对象不支持"),
    ("0x0506", 2, "protocol.version_conflict", "sub(1), flags(1), detail(4)", "版本冲突"),
    ("0x0601", 2, "preview.source", "sub(1), flags(1), detail(4)", "预览源错误"),
    ("0x0602", 2, "preview.start_failed", "sub(1), flags(1), detail(4)", "预览启动失败"),
    ("0x0603", 2, "preview.interrupted", "sub(1), flags(1), detail(4)", "预览中断"),
    ("0x0701", 2, "time.sync_failed", "sub(1), flags(1), detail(4)", "时间同步失败"),
    ("0x0801", 2, "hardware.sensor", "sub(1), flags(1), detail(4)", "传感器硬件错误"),
    ("0x0802", 2, "hardware.over_temperature", "sub(1), flags(1), detail(4)", "硬件过温"),
    ("0x0901", 2, "internal.error", "sub(1), flags(1), detail(4)", "内部错误"),
    ("0xFF00..0xFFFF", "厂商", "vendor", "厂商定义", "厂商自定义"),
]
for code, cls, name, layout, desc in events:
    values = [code, str(cls), name, "设备→主机", layout, desc]
    for index, value in enumerate(values, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if index in (1, 2, 4) else LEFT
        cell.border = BORDER
        cell.fill = fill(WHITE if row % 2 == 0 else GROUP_FILL)
    set_row_height(ws, row, 26)
    row += 1

row += 1
merge_cell(ws, f"A{row}:F{row}", "二、TELEMETRY（SVC=0x06）", SECTION_FONT, LIGHT_BLUE, LEFT)
set_row_height(ws, row, 24)
row += 1
for index, value in enumerate(["页", "OBJ", "名称", "方向", "数据布局", "周期/说明"], start=1):
    cell = ws.cell(row=row, column=index, value=value)
    cell.font = HEADER_FONT
    cell.fill = fill(BLUE)
    cell.alignment = CENTER
    cell.border = BORDER
set_row_height(ws, row, 28)
row += 1
telemetry = [
    ("1", "0x10", "telemetry.basic", "seq(2),flags(1),state(1),task_state(1),task_id(4),total(8),free(8),temp(2),err(2),uptime(4)", "默认 1000ms；hello 后启用"),
    ("2", "0x11", "telemetry.storage", "seq(2),flags(1),storage_state(1),total(8),free(8),write_kib_s(4),sessions(2),last_error(2)", "订阅后发送"),
    ("3", "0x12", "telemetry.acquisition", "seq(2),flags(1),task_id(4),session_id(4),state(1),frames(4),dropped(4),bytes(8),elapsed_ms(4),fps_x10(2),bands(2)", "订阅后发送"),
    ("4", "0x13", "telemetry.link", "seq(2),flags(1),rx(4),tx(4),crc(2),tp_aborts(2),resets(2),link_state(1),last_rx_age(2)", "订阅后发送"),
    ("5", "0x14", "telemetry.preview", "seq(2),flags(1),stream_id(4),source(1),state(1),fps_x10(2),last_frame_age(2),dropped(4)", "订阅后发送"),
    ("6", "0x15", "telemetry.time", "seq(2),flags(1),sync_state(1),utc_ns(8),mono_ns(8),uncertainty(4),drift_ppb(4)", "订阅后发送"),
]
for page, obj, name, layout, desc in telemetry:
    values = [page, obj, name, "设备→主机", layout, desc]
    for index, value in enumerate(values, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if index in (1, 2, 4) else LEFT
        cell.border = BORDER
        cell.fill = fill(WHITE if row % 2 == 0 else GROUP_FILL)
    set_row_height(ws, row, 34)
    row += 1

row += 1
merge_cell(ws, f"A{row}:F{row}", "三、LOG（SVC=0x08）", SECTION_FONT, LIGHT_BLUE, LEFT)
set_row_height(ws, row, 24)
row += 1
merge_cell(ws, f"A{row}:F{row}",
           "LOG：设备→主机文本日志；当前 SDK 未单独封装。事件码/遥测页是标准功能，厂商事件码 0xFF00..0xFFFF 单独定义。",
           BODY_FONT, GROUP_FILL, LEFT_TOP)
set_row_height(ws, row, 34)

ws.print_title_rows = "1:3"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 3: other interfaces
# ---------------------------------------------------------------------------
ws = wb.create_sheet("其他接口")
ws.sheet_view.showGridLines = False
ws.sheet_properties.tabColor = "548235"
widths3 = [22, 18, 18, 60]
for index, width in enumerate(widths3, start=1):
    ws.column_dimensions[get_column_letter(index)].width = width

merge_cell(ws, "A1:D1", "OTL/1 其他已定义接口（BP / 发现 / RTSP）", TITLE_FONT, NAVY, CENTER)
set_row_height(ws, 1, 32)
merge_cell(ws, "A2:D2", "这些不是 CP 的 SVC 功能，不与 TID/TP 共用连接。", SUBTITLE_FONT, BLUE, LEFT)
set_row_height(ws, 2, 24)

row = 4
merge_cell(ws, f"A{row}:D{row}", "一、BP 批量面（TCP 9101，A5 5B）", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
for index, value in enumerate(["TYPE", "名称", "方向", "DATA"], start=1):
    cell = ws.cell(row=row, column=index, value=value)
    cell.font = HEADER_FONT
    cell.fill = fill(BLUE)
    cell.alignment = CENTER
    cell.border = BORDER
row += 1
bp = [
    ("0x01", "OPEN", "主机→设备", "direction(1)=0, session_id(4), file_id(2), offset(8), length(8)"),
    ("0x02", "OPEN_ACK", "设备→主机", "status(1), max_chunk(2), total_len(8), crc_mode(1)"),
    ("0x03", "DATA", "设备→主机", "原始数据；SEQ 块号，无 ACK/重传"),
    ("0x04", "CLOSE", "设备→主机", "total_crc32c(4)"),
    ("0x05", "CLOSE_ACK", "主机→设备", "status(1), bytes(8)"),
    ("0x06", "ABORT", "双向", "reason(1)"),
    ("0x07", "ERROR", "双向", "code(2)"),
]
for item in bp:
    for index, value in enumerate(item, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if index in (1, 3) else LEFT
        cell.border = BORDER
    set_row_height(ws, row, 30)
    row += 1

row += 1
merge_cell(ws, f"A{row}:D{row}", "二、UDP 发现（UDP 9100）", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
merge_cell(ws, f"A{row}:D{row}",
           "主机广播 MGMT identify（SVC=1, GRP=0, OBJ=1, NODE=0）；设备单播应答，返回身份。"
           "一个 UDP 数据报只放一帧，不做字节级重组。",
           BODY_FONT, GROUP_FILL, LEFT_TOP)
set_row_height(ws, row, 42)

row += 2
merge_cell(ws, f"A{row}:D{row}", "三、RTSP（TCP 8554，测试服务端）", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
for index, value in enumerate(["方法", "方向", "状态", "说明"], start=1):
    cell = ws.cell(row=row, column=index, value=value)
    cell.font = HEADER_FONT
    cell.fill = fill(BLUE)
    cell.alignment = CENTER
    cell.border = BORDER
row += 1
rtsp = [
    ("OPTIONS", "主机→设备", "已实现", "查询支持的方法"),
    ("DESCRIBE", "主机→设备", "已实现", "返回测试 SDP"),
    ("SETUP", "主机→设备", "已实现", "建立传输会话"),
    ("PLAY", "主机→设备", "已实现", "开始播放（测试）"),
    ("TEARDOWN", "主机→设备", "已实现", "结束会话"),
]
for item in rtsp:
    for index, value in enumerate(item, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT if index == 4 else CENTER
        cell.border = BORDER
    set_row_height(ws, row, 26)
    row += 1
merge_cell(ws, f"A{row}:D{row}", "当前 RTSP 仅控制握手，不发送真实 RTP 媒体；媒体编码不在本表范围。", NOTE_FONT, NOTE_FILL, LEFT_TOP)
set_row_height(ws, row, 34)

ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 4: conventions
# ---------------------------------------------------------------------------
ws = wb.create_sheet("说明")
ws.sheet_view.showGridLines = False
ws.sheet_properties.tabColor = "7F7F7F"
widths4 = [22, 18, 65]
for index, width in enumerate(widths4, start=1):
    ws.column_dimensions[get_column_letter(index)].width = width

merge_cell(ws, "A1:C1", "OTL/1 组帧约定（本表阅读说明）", TITLE_FONT, NAVY, CENTER)
set_row_height(ws, 1, 32)
merge_cell(ws, "A2:C2", "SDK v0.8.0 ｜ 协议 OTL/1 v0.6；本表以“功能/方向/数据头/长度/功能码/数据/校验”展示。", SUBTITLE_FONT, BLUE, LEFT)
set_row_height(ws, 2, 24)

row = 4
conventions = [
    ("数据头", "0xA5 0x5A", "CP 帧固定 SOF；后面还有 VER、ID、LEN。"),
    ("VER", "0x01", "v1；未知版本丢弃。"),
    ("ID", "4B 小端", "29 位：PRI(3)/DIR(1)/SVC(5)/GRP(4)/OBJ(8)/NODE(8)；bit31..29=0。"),
    ("LEN", "1B", "TP 段长度 1..64；整帧=10+LEN，最大 74B。"),
    ("TP", "LEN B", "请求 TID(2)+SUB(1)+ARGS；应答 TID(2)+SUB(1)+RESULT(1)+DATA。"),
    ("CRC16", "2B 小端", "CRC-16/CCITT-FALSE，覆盖 VER..TP。"),
    ("TID", "2B", "本表示例固定 0x1234；实际由主机分配。"),
    ("SUB", "1B", "本表示例 0x00；对象子项。"),
    ("RESULT", "1B", "0 OK、1 ACCEPTED、2 INVALID、3 STATE、4 UNSUPPORTED、5 BUSY、6 DENIED、7 FAILED。"),
    ("CP 端口", "TCP 9100", "OTL CP 长连接；串口可选。"),
    ("BP 端口", "TCP 9101", "只读批量面，独立连接。"),
    ("RTSP", "TCP 8554", "rtsp://<ip>:8554/OptTrace；以太网。"),
    ("发现", "UDP 9100", "MGMT identify 广播。"),
]
for index, value in enumerate(["项目", "值", "说明"], start=1):
    cell = ws.cell(row=row, column=index, value=value)
    cell.font = HEADER_FONT
    cell.fill = fill(BLUE)
    cell.alignment = CENTER
    cell.border = BORDER
row += 1
for item in conventions:
    for index, value in enumerate(item, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if index in (1, 2) else LEFT
        cell.border = BORDER
        cell.fill = fill(WHITE if row % 2 == 0 else GROUP_FILL)
    set_row_height(ws, row, 28)
    row += 1

row += 1
merge_cell(ws, f"A{row}:C{row}",
           "本表的数据列用字段语义表示参数；真实字节以对象描述符的类型、长度、单位和设备文档为准。"
           "厂商自定义对象 0xF:... 与设备参数 0x2:0x20..0xFF 不展开。",
           NOTE_FONT, NOTE_FILL, LEFT_TOP)
set_row_height(ws, row, 44)

ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# Footer
for sheet in wb.worksheets:
    sheet.oddFooter.center.text = "SDK v0.8.0 ｜ OTL/1 v0.6 ｜ 功能总表"
    sheet.oddFooter.right.text = "第 &P 页 / 共 &N 页"
    sheet.oddFooter.center.size = 8
    sheet.oddFooter.right.size = 8
    sheet.oddFooter.center.color = "808080"
    sheet.oddFooter.right.color = "808080"

wb.save(OUT)
print("saved", OUT)
print("functions", len(functions), "read", read_count, "write", write_count, "action", action_count)

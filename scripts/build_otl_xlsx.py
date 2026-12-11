from __future__ import annotations

import sys

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.utils import get_column_letter

OUT = sys.argv[1] if len(sys.argv) > 1 else r"I:\Code\OptTrace-link\DOC\references\无人机与高光谱载荷通信V1.4-OTL-SDK0.8.0.xlsx"

# Palette
NAVY = "1F4E79"
BLUE = "2F5597"
LIGHT_BLUE = "D9E2F3"
VERY_LIGHT = "F2F6FC"
NOTE_YELLOW = "FFF2CC"
RED = "C00000"
GREY = "666666"
BORDER_COLOR = "B4C6E7"

FONT_NAME = "Microsoft YaHei"
THIN = Side(style="thin", color=BORDER_COLOR)
BORDER = Border(left=THIN, right=THIN, top=THIN, bottom=THIN)

TITLE_FONT = Font(name=FONT_NAME, size=18, bold=True, color="FFFFFF")
SUBTITLE_FONT = Font(name=FONT_NAME, size=10, color="FFFFFF")
SECTION_FONT = Font(name=FONT_NAME, size=11, bold=True, color=NAVY)
HEADER_FONT = Font(name=FONT_NAME, size=10, bold=True, color="FFFFFF")
BODY_FONT = Font(name=FONT_NAME, size=10, color="222222")
SMALL_FONT = Font(name=FONT_NAME, size=9, color="222222")
NOTE_FONT = Font(name=FONT_NAME, size=9, color=RED)
BOLD_FONT = Font(name=FONT_NAME, size=10, bold=True, color="222222")

TITLE_FILL = PatternFill("solid", fgColor=NAVY)
SECTION_FILL = PatternFill("solid", fgColor=LIGHT_BLUE)
HEADER_FILL = PatternFill("solid", fgColor=BLUE)
NOTE_FILL = PatternFill("solid", fgColor=NOTE_YELLOW)
ALT_FILL = PatternFill("solid", fgColor=VERY_LIGHT)

CENTER = Alignment(horizontal="center", vertical="center", wrap_text=True)
LEFT = Alignment(horizontal="left", vertical="center", wrap_text=True)
LEFT_TOP = Alignment(horizontal="left", vertical="top", wrap_text=True)


def title(ws, row: int, text: str, end_col: int) -> None:
    ws.merge_cells(start_row=row, start_column=1, end_row=row, end_column=end_col)
    cell = ws.cell(row=row, column=1, value=text)
    cell.font = TITLE_FONT
    cell.fill = TITLE_FILL
    cell.alignment = CENTER
    ws.row_dimensions[row].height = 32


def subtitle(ws, row: int, text: str, end_col: int) -> None:
    ws.merge_cells(start_row=row, start_column=1, end_row=row, end_column=end_col)
    cell = ws.cell(row=row, column=1, value=text)
    cell.font = SUBTITLE_FONT
    cell.fill = PatternFill("solid", fgColor=BLUE)
    cell.alignment = LEFT
    ws.row_dimensions[row].height = 22


def section(ws, row: int, text: str, end_col: int) -> None:
    ws.merge_cells(start_row=row, start_column=1, end_row=row, end_column=end_col)
    cell = ws.cell(row=row, column=1, value=text)
    cell.font = SECTION_FONT
    cell.fill = SECTION_FILL
    cell.alignment = LEFT
    cell.border = BORDER
    ws.row_dimensions[row].height = 24


def note(ws, row: int, text: str, end_col: int) -> None:
    ws.merge_cells(start_row=row, start_column=1, end_row=row, end_column=end_col)
    cell = ws.cell(row=row, column=1, value=text)
    cell.font = NOTE_FONT
    cell.fill = NOTE_FILL
    cell.alignment = LEFT_TOP
    cell.border = BORDER
    ws.row_dimensions[row].height = 30


def table_header(ws, row: int, values: list[str], widths: list[int] | None = None) -> None:
    for index, value in enumerate(values, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = HEADER_FONT
        cell.fill = HEADER_FILL
        cell.alignment = CENTER
        cell.border = BORDER
    ws.row_dimensions[row].height = 30


def table_rows(ws, start_row: int, rows: list[list[str]], center_cols: set[int] | None = None,
               heights: int | list[int] = 28) -> int:
    center_cols = center_cols or set()
    for offset, values in enumerate(rows):
        row = start_row + offset
        for index, value in enumerate(values, start=1):
            cell = ws.cell(row=row, column=index, value=value)
            cell.font = BODY_FONT
            cell.alignment = CENTER if index in center_cols else LEFT
            cell.border = BORDER
            if offset % 2 == 1:
                cell.fill = ALT_FILL
        height = heights[offset] if isinstance(heights, list) else heights
        ws.row_dimensions[row].height = height
    return start_row + len(rows)


def widths(ws, values: list[int]) -> None:
    for index, value in enumerate(values, start=1):
        ws.column_dimensions[get_column_letter(index)].width = value


wb = Workbook()
wb.properties.title = "无人机与高光谱载荷通信（OTL/1 版）"
wb.properties.subject = "SDK v0.8.0 / OTL/1 v0.6 帧格式、华飞对比与业务指令映射"
wb.properties.creator = "OptTrace-link"
wb.properties.description = "参考 无人机与高光谱载荷通信V1.4.xlsx 生成"

# ---------------------------------------------------------------------------
# Sheet 1: OTL frame format
# ---------------------------------------------------------------------------
ws = wb.active
ws.title = "OTL帧格式"
ws.sheet_properties.tabColor = "1F4E79"
ws.sheet_view.showGridLines = False
widths(ws, [16, 20, 40, 22, 24, 18])

title(ws, 1, "无人机与高光谱载荷通信（OTL/1 版）", 6)
subtitle(ws, 2, "参考：无人机与高光谱载荷通信V1.4.xlsx ｜ SDK v0.8.0 ｜ 目标协议：OTL/1 v0.6 ｜ 适用：OTL CP 帧", 6)
note(ws, 3, "注：1Byte = 8bits；OTL/1 CP 帧最大 74 字节；LEN 是 TP 段长度，不是整帧长度。", 6)

section(ws, 5, "一、OTL/1 帧格式（与 V1.4 表对应）", 6)
table_header(ws, 6, ["指令头", "数据位长度", "功能码", "数据位[变长\\小端]", "校验位", "整帧"])
mirror = [[
    "2 Byte\nA5 5A",
    "1 Byte\nLEN = 1..64",
    "4 Byte ID\nSVC + GRP + OBJ\n（无独立 1B 功能码）",
    "1..64 Byte\nTP（OTL-TP 段）",
    "2 Byte\nCRC-16/CCITT-FALSE",
    "10 + LEN Byte\n最大 74 Byte",
]]
table_rows(ws, 7, mirror, center_cols={1, 2, 3, 4, 5, 6}, heights=70)

section(ws, 9, "二、字段明细", 6)
table_header(ws, 10, ["字段", "长度", "OTL/1 值 / 范围", "说明"])
ws.merge_cells(start_row=10, start_column=4, end_row=10, end_column=6)
# Merge the last two columns of the detail table for a wider description.
for row in range(11, 18):
    ws.merge_cells(start_row=row, start_column=4, end_row=row, end_column=6)
detail = [
    ["SOF 指令头", "2 Byte", "固定 A5 5A", "帧头；接收方按 SOF + LEN 分帧。"],
    ["VER 版本", "1 Byte", "0x01（v1）", "版本不匹配时丢弃该帧，不按 v1 解析。"],
    ["ID 标识符", "4 Byte", "29 位，小端；bit31..29 = 0",
     "PRI(3) / DIR(1) / SVC(5) / GRP(4) / OBJ(8) / NODE(8)"],
    ["LEN 数据长度", "1 Byte", "1..64", "本帧 TP 段长度；不是整帧长度。"],
    ["TP 数据位", "LEN Byte", "1..64 Byte", "承载 TID/SUB/参数；长消息由 TP 的 FF/CF/FC 分段。"],
    ["CRC16 校验", "2 Byte", "CRC-16/CCITT-FALSE，低字节在前",
     "覆盖 VER..TP；poly 0x1021，init 0xFFFF，不反射。"],
    ["整帧长度", "—", "10 + LEN Byte，最大 74", "2 + 1 + 4 + 1 + LEN + 2。"],
]
table_rows(ws, 11, detail, center_cols={1, 2}, heights=[26, 30, 42, 26, 42, 42, 28])

section(ws, 19, "三、TP 数据位（LEN 字节内部）", 6)
table_header(ws, 20, ["位置", "字段", "长度", "说明"])
ws.merge_cells(start_row=20, start_column=4, end_row=20, end_column=6)
for row in range(21, 24):
    ws.merge_cells(start_row=row, start_column=4, end_row=row, end_column=6)
tp = [
    ["请求 TP", "TID(2) + SUB(1) + ARGS", "3 + N", "TID 关联请求/应答；SUB 为子项号；ARGS 为对象参数。"],
    ["应答 TP", "TID(2) + SUB(1) + RESULT(1) + DATA", "4 + N", "RESULT: 0 OK / 1 ACCEPTED / 2 INVALID / 3 STATE / 4 UNSUPPORTED"],
    ["分段 TP", "SF / FF / CF / FC", "1..64", "长消息由 OTL-TP 分段；CP 帧仍是单个 TP 段。"],
]
table_rows(ws, 21, tp, center_cols={1}, heights=[32, 38, 38])

section(ws, 25, "四、帧示例（MGMT identify）", 6)
table_header(ws, 26, ["SOF", "VER", "ID", "LEN", "TP", "CRC16"])
example = [["A5 5A", "01", "01 01 10 04", "04", "03 34 12 00", "F8 7D"]]
table_rows(ws, 27, example, center_cols={1, 2, 3, 4, 5, 6}, heights=28)
note(ws, 28, "示例整帧：A5 5A 01 | 01 01 10 04 | 04 | 03 34 12 00 | F8 7D；CRC 覆盖 VER..TP。", 6)

section(ws, 30, "五、与华飞 V1.4 的关键差异", 6)
differences = [
    "1. OTL 没有独立的 1 Byte 功能码：SVC(5b)、GRP(4b)、OBJ(8b) 都在 4 Byte ID 内，NODE 也在 ID 内。",
    "2. OTL LEN 是 TP 段长度（1..64），不是整帧长度；整帧固定开销 10 Byte，最大 74 Byte。",
    "3. 校验从华飞 SUM8 改为 CRC-16/CCITT-FALSE（2 Byte，低字节在前），覆盖 VER..TP。",
    "4. OTL 用 TID + SUB + RESULT 关联请求/应答；华飞用 FUNC 回显 + err，没有请求 ID。",
    "5. OTL 支持 TP 的 SF/FF/CF/FC 流控与长消息；华飞是单帧 payload，无 TP 分段。",
]
for index, text in enumerate(differences, start=31):
    ws.merge_cells(start_row=index, start_column=1, end_row=index, end_column=6)
    cell = ws.cell(row=index, column=1, value=text)
    cell.font = BODY_FONT
    cell.alignment = LEFT
    cell.border = BORDER
    cell.fill = ALT_FILL if index % 2 == 0 else PatternFill("solid", fgColor="FFFFFF")
    ws.row_dimensions[index].height = 28

ws.freeze_panes = "A7"
ws.print_title_rows = "1:3"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 2: Huafei vs OTL
# ---------------------------------------------------------------------------
ws = wb.create_sheet("华飞对比")
ws.sheet_properties.tabColor = "2F5597"
ws.sheet_view.showGridLines = False
widths(ws, [22, 48, 48, 34])
title(ws, 1, "华飞 V1.4 与 OTL/1 帧格式对比", 4)
subtitle(ws, 2, "两者是不同协议栈；功能可映射，但字节不兼容，不能直接替换。", 4)
note(ws, 3, "迁移原则：先按业务语义映射到 OTL 对象/动作，再按 OTL 的 ID、TP、TID 重新组帧。", 4)
section(ws, 5, "逐项对比", 4)
table_header(ws, 6, ["项目", "华飞 V1.4", "OTL/1 v0.6", "迁移说明"])
rows = [
    ["帧头", "FF 5A 5B 5C（4 Byte）", "A5 5A（2 Byte）", "接收端按各自 SOF 分帧。"],
    ["长度字段", "2 Byte 小端；payload + 1；6..8192", "1 Byte；TP 长度 1..64；整帧 10+LEN",
     "OTL 不把整帧长度放进 LEN。"],
    ["功能码", "1 Byte FUNC（0x08..0x18）", "ID 内 SVC(5)+GRP(4)+OBJ(8)",
     "OTL 用对象/动作寻址，不是单一功能码。"],
    ["数据位", "FUNC 后变长；payload 最小 5 Byte", "TP 1..64 Byte；长消息 TP 分段",
     "OTL 先组 TP，再装入 CP 帧。"],
    ["校验", "SUM8：FUNC+DATA，1 Byte", "CRC-16/CCITT-FALSE，2 Byte，低字节在前",
     "OTL 覆盖 VER..TP；不是简单加和。"],
    ["端序", "小端", "小端", "多字节字段都按小端。"],
    ["最大帧", "8198 Byte（长度字段上限 8192）", "74 Byte（LEN 最大 64）",
     "OTL 单帧短，长消息依赖 TP。"],
    ["传输", "TCP 9001，单连接", "CP：TCP 9100 或串口；BP：TCP 9101；RTSP：TCP 8554",
     "OTL 把控制/批量/媒体分开。"],
    ["请求关联", "FUNC 回显；无 TID；同一命令连续发无法区分", "TID(2) 关联；SUB/RESULT",
     "OTL 可并发多个请求，靠 TID 匹配。"],
    ["会话/状态", "设备每 500 ms 推 0x09 心跳", "hello + subscribe + TELEM 页 1..6",
     "OTL 遥测需要订阅，默认页 1。"],
    ["发现", "无标准发现", "UDP 9100 MGMT identify", "OTL 主机可先发现再连接。"],
    ["数据模型", "命令码 + 固定业务字段", "对象字典 + 参数/状态/动作/事件",
     "迁移时按业务对象重写，不能按字节平移"],
]
table_rows(ws, 7, rows, center_cols={1}, heights=34)

section(ws, 20, "结论", 4)
conclusions = [
    "华飞 V1.4 适合既有设备：实现简单、单连接、命令码直接；没有 TID、TP、对象字典和标准发现。",
    "OTL/1 适合新设备/统一接入：29 位 ID 做优先级与寻址，对象字典表达能力，TP 承载长消息，TID 关联请求。",
    "双栈 SDK 的做法是两套客户端并存：HuafeiClient 对接 9001，Client 对接 OTL 9100；不是把华飞帧翻译成 OTL 帧。",
]
for index, text in enumerate(conclusions, start=21):
    ws.merge_cells(start_row=index, start_column=1, end_row=index, end_column=4)
    cell = ws.cell(row=index, column=1, value=text)
    cell.font = BODY_FONT
    cell.alignment = LEFT
    cell.border = BORDER
    cell.fill = ALT_FILL
    ws.row_dimensions[index].height = 38

ws.freeze_panes = "A7"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 3: command mapping
# ---------------------------------------------------------------------------
ws = wb.create_sheet("命令映射")
ws.sheet_properties.tabColor = "C55A11"
ws.sheet_view.showGridLines = False
widths(ws, [12, 22, 38, 18, 20, 38, 32])
title(ws, 1, "华飞功能码 → OTL/1 业务映射", 7)
subtitle(ws, 2, "按业务语义映射，不是逐字节翻译；OTL 参数/单位可能不同。", 7)
note(ws, 3, "重点差异：华飞空间估算单位 MB，OTL 返回 Byte；华飞视频类型 u32，OTL 为 u8；华飞 GPS UTC 为秒。", 7)
section(ws, 5, "功能码映射", 7)
table_header(ws, 6, ["华飞 FUNC", "华飞命令", "华飞请求 / 应答", "OTL 服务", "OTL 地址",
                     "OTL 请求 / 应答", "迁移说明"])
rows = [
    ["0x11", "START_PROJ", "无参数；11 00 00 00 00 → 11 [err] 00 00 00",
     "ACTION", "0x3:0x01", "mode(u8), name_len(u8), name；返回 task/session/params_hash；事件 0x0010",
     "OTL 支持命名会话和任务 ID。"],
    ["0x10", "STOP_PROJ", "无参数；10 ... → 10 [err] ...",
     "ACTION", "0x3:0x02", "mode(u8)；返回 task_id；事件 0x0011", "OTL 正常停止保留数据。"],
    ["0x13", "PROJ_INTERRUPT", "无参数；13 ... → 13 [err] ...",
     "ACTION", "0x3:0x03 + 0x3:0x04", "abort(reason) → 0x0012；delete(session,confirm) → 0x0020",
     "华飞中断并删除；OTL 拆成中断与显式删除。"],
    ["0x14", "FORMAT_SSD", "无参数；14 ... → 14 [err] ...",
     "ACTION", "0x5:0x05", "target/quick/confirm；事件 0x0024/0x0023/0x0022",
     "OTL 需要确认令牌；破坏性操作。"],
    ["0x15", "GET_NEED_SPACE", "runtime_s(u32) → need_mb(u32)",
     "READ", "0x5:0x04", "runtime_s(u32), mode(u8) → need_bytes(u64)",
     "华飞 MB；OTL Byte，注意单位换算。"],
    ["0x16", "SET_FLIGHT_HEIGHT", "height(u32) → [err]",
     "WRITE", "0x6:0x04", "altitude_ref_m(f32, m) → [RESULT]", "华飞整数；OTL f32 米。"],
    ["0x17", "SET_VIDEO_TYPE", "type(u32) → [err]",
     "WRITE", "0x7:0x02", "preview_source(u8: 0/1/2/3) → [RESULT]", "OTL 多一个 3=处理图。"],
    ["0x18", "GET_VIDEO_TYPE", "无参数 → type(u32)",
     "READ", "0x7:0x02", "preview_source(u8)", "按 u8 解析，不是 u32。"],
    ["0x12", "AUTO_CALIBRATION", "无参数 → [err]",
     "ACTION", "0x3:0x05", "type(u8), mode(u8)；事件 0x0021", "OTL 标定类型由设备定义。"],
    ["0x08", "GPS_DATA", "40 Byte：utc(s)+lon/lat(f64)+alt/yaw/roll/pitch(f32)",
     "WRITE", "0x6:0x03", "metadata_inject(50 Byte)；详见协议 6.7", "OTL 字段更全，含精度/来源。"],
    ["0x09", "HEARTBEAT", "total_mb/free_mb/proj_status，500 ms",
     "TELEM", "0x4:0x10 / 0x4:0x11", "页 1 基础/页 2 存储；需 hello + subscribe",
     "OTL 用遥测页，不是命令应答。"],
]
table_rows(ws, 7, rows, center_cols={1, 4, 5}, heights=56)

section(ws, 21, "迁移注意事项", 7)
notes = [
    "1. 华飞有 1 Byte 功能码和 SUM8；OTL 有 29 位 ID、TP、CRC16、TID；不要做字段级“等价替换”。",
    "2. 华飞的 err 非 0 只表示失败；OTL RESULT 有 OK/ACCEPTED/INVALID/STATE/UNSUPPORTED/BUSY/DENIED/FAILED。",
    "3. 华飞 START 需要有效 GNSS 时间；OTL acquire.start 也建议先完成时间同步/元数据注入。",
    "4. 华飞中断会删除采集目录；OTL 的 abort 保留数据，删除必须显式 session.delete。",
    "5. 华飞格式化没有确认令牌；OTL storage.format 需要 confirm，业务层应二次确认。",
]
for index, text in enumerate(notes, start=22):
    ws.merge_cells(start_row=index, start_column=1, end_row=index, end_column=7)
    cell = ws.cell(row=index, column=1, value=text)
    cell.font = BODY_FONT
    cell.alignment = LEFT
    cell.border = BORDER
    cell.fill = ALT_FILL
    ws.row_dimensions[index].height = 30

ws.freeze_panes = "A7"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 4: OTL business commands
# ---------------------------------------------------------------------------
ws = wb.create_sheet("OTL业务指令")
ws.sheet_properties.tabColor = "548235"
ws.sheet_view.showGridLines = False
widths(ws, [18, 12, 22, 40, 34, 42])
title(ws, 1, "OTL/1 业务指令速查", 6)
subtitle(ws, 2, "按业务功能给出 OTL 服务/地址；完整字段见 otl-protocol.md v0.6。", 6)
note(ws, 3, "OTL 请求/应答都使用 TID+SUB；ACTION 返回 RESULT=1 仅表示受理，完成看事件/状态对象。", 6)
section(ws, 5, "设备/会话", 6)
table_header(ws, 6, ["业务", "类别", "OTL 地址", "请求", "应答/完成", "说明"])
rows = [
    ["读取身份", "MGMT", "0x01 identify", "无", "node/vendor/product/serial/fw/proto/dict", "可广播；串口 NODE=0 为本地。"],
    ["建立控制", "MGMT", "0x05 hello", "client_epoch(4)", "node + epoch", "启用页 1 遥测/事件。"],
    ["订阅遥测", "MGMT", "0x04 subscribe", "page/period/ttl", "granted_period", "页 1..6；页 1 默认。"],
    ["读设备状态", "READ", "0x0:0x03", "无", "device_state(u8)", "设备状态机。"],
    ["读参数", "READ", "0x2:0x01 等", "无", "对象值", "类型/范围以描述符为准。"],
    ["写参数", "WRITE", "0x2:0x01 等", "对象值", "RESULT", "长度/类型必须匹配。"],
]
table_rows(ws, 7, rows, center_cols={2, 3}, heights=30)

section(ws, 14, "采集/存储", 6)
table_header(ws, 15, ["业务", "类别", "OTL 地址", "请求", "应答/完成", "说明"])
rows = [
    ["开始采集", "ACTION", "0x3:0x01", "mode(u8), name_len(u8), name", "task_id/session_id/params_hash；事件 0x0010", "RESULT=1 仅受理。"],
    ["正常停止", "ACTION", "0x3:0x02", "mode(u8)", "task_id；事件 0x0011", "保留数据。"],
    ["中断", "ACTION", "0x3:0x03", "reason(u8)", "task_id；事件 0x0012", "保留数据，不删除。"],
    ["删除会话", "ACTION", "0x3:0x04", "session_id(4), confirm(4)", "job_id；事件 0x0020", "需确认令牌。"],
    ["标定", "ACTION", "0x3:0x05", "type(u8), mode(u8)", "job_id；事件 0x0021", "类型由设备定义。"],
    ["格式化", "ACTION", "0x5:0x05", "target/quick/confirm", "job_id；事件 0x0024/0x0023/0x0022", "破坏性，二次确认。"],
    ["空间估算", "READ", "0x5:0x04", "runtime_s(u32), mode(u8)", "need_bytes(u64)", "单位 Byte，不是 MB。"],
    ["读存储状态", "READ", "0x5:0x03", "无", "storage_state(enum)", "容量/介质信息见 0x5:0x01/0x02/0x07。"],
]
table_rows(ws, 16, rows, center_cols={2, 3}, heights=36)

section(ws, 25, "预览/数据", 6)
table_header(ws, 26, ["业务", "类别", "OTL 地址", "请求", "应答/完成", "说明"])
rows = [
    ["预览启动", "ACTION", "0x7:0x05", "source/profile/transport", "stream_id；事件 0x0030", "视频仍走以太网 RTSP。"],
    ["预览停止", "ACTION", "0x7:0x06", "stream_id(4)", "事件 0x0031", "—"],
    ["取 RTSP URL", "READ", "0x7:0x07", "无", "preview_uri(string)", "默认 rtsp://<ip>:8554/OptTrace。"],
    ["设置视频源", "WRITE", "0x7:0x02", "source(u8)", "RESULT", "0 高光谱/1 RGB/2 瀑布/3 处理图。"],
    ["元数据注入", "WRITE", "0x6:0x03", "50 Byte metadata", "RESULT", "时间/GPS/姿态/精度。"],
    ["范围读文件", "READ", "0x8:0x04", "session/file/offset/length", "bytes", "长读用 BP 9101 更快。"],
    ["BP 只读取数", "BP", "TCP 9101", "OPEN/DATA/CLOSE", "CRC32C", "独立连接，只读。"],
]
table_rows(ws, 27, rows, center_cols={2, 3}, heights=34)

section(ws, 35, "链路/配置", 6)
table_header(ws, 36, ["业务", "类别", "OTL 地址", "请求", "应答/完成", "说明"])
rows = [
    ["CP 选择", "READ/WRITE", "0x0:0x1A", "cp_link_select(u8)", "RESULT", "bit0 串口/以太网；复位生效。"],
    ["串口参数", "READ/WRITE", "0x0:0x1B..0x1D", "port/baud/format", "RESULT", "COM/tty/虚拟串口。"],
    ["链路状态", "READ", "0x0:0x1E/0x1F", "无", "serial_status/cp_link_active", "只读。"],
    ["打开失败回退", "—", "—", "—", "serial_status=2，回退以太网", "设备行为，见协议 4.6.5。"],
]
table_rows(ws, 37, rows, center_cols={2, 3}, heights=34)

ws.freeze_panes = "A7"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 5: ID/TP/result
# ---------------------------------------------------------------------------
ws = wb.create_sheet("字段与ID")
ws.sheet_properties.tabColor = "7F7F7F"
ws.sheet_view.showGridLines = False
widths(ws, [18, 26, 22, 48])
title(ws, 1, "OTL/1 标识符、TP、结果码与端口", 4)
subtitle(ws, 2, "用于组帧/解析时核对字段；完整规则见 OTL/1 v0.6 第 3.4、4.3、5.1 节。", 4)

section(ws, 4, "29 位标识符（存于 4 Byte ID，小端）", 4)
table_header(ws, 5, ["位", "字段", "宽度", "说明"])
id_rows = [
    ["28..26", "PRI", "3", "优先级，0 最高、7 最低。"],
    ["25", "DIR", "1", "0=主机→设备请求；1=设备→主机应答/事件/遥测。"],
    ["24..20", "SVC", "5", "服务码：MGMT/READ/WRITE/ACTION/EVENT/TELEM/LOG。"],
    ["19..16", "GRP", "4", "对象组：0 系统、1 能力、2 参数、3 任务……"],
    ["15..8", "OBJ", "8", "组内对象号。"],
    ["7..0", "NODE", "8", "请求目标节点；应答/上报源节点；0=广播。"],
]
table_rows(ws, 6, id_rows, center_cols={1, 2, 3}, heights=28)
note(ws, 12, "bit31..29 必须为 0；ID 是 29 位逻辑标识符，不是华飞的 1 Byte 功能码。", 4)

section(ws, 14, "服务码", 4)
table_header(ws, 15, ["SVC", "名称", "方向", "说明"])
svc_rows = [
    ["0x01", "MGMT", "双向", "发现、时间、复位、订阅、hello。"],
    ["0x02", "READ", "主机→设备", "读对象/计算值。"],
    ["0x03", "WRITE", "主机→设备", "写对象。"],
    ["0x04", "ACTION", "主机→设备", "触发动作，异步完成。"],
    ["0x05", "EVENT", "设备→主机", "状态变化/错误/任务完成。"],
    ["0x06", "TELEM", "设备→主机", "周期遥测页。"],
    ["0x08", "LOG", "设备→主机", "文本日志。"],
]
table_rows(ws, 16, svc_rows, center_cols={1, 2, 3}, heights=24)

section(ws, 24, "OTL-TP 段类型", 4)
table_header(ws, 25, ["类型", "名称", "方向", "用途"])
tp_rows = [
    ["SF", "Single Frame", "双向", "单帧消息；首字节低 4 位为长度。"],
    ["FF", "First Frame", "发送方→接收方", "多帧首段；携带总长度。"],
    ["CF", "Consecutive Frame", "发送方→接收方", "后续段；序号递增。"],
    ["FC", "Flow Control", "接收方→发送方", "BS/STmin 流控；DIR 与被流控消息相反。"],
]
table_rows(ws, 26, tp_rows, center_cols={1, 2, 3}, heights=28)

section(ws, 31, "RESULT 码", 4)
table_header(ws, 32, ["值", "名称", "含义", "业务处理"])
res_rows = [
    ["0", "OK", "成功", "读取数据/写入完成。"],
    ["1", "ACCEPTED", "动作已受理", "等待完成事件或读状态。"],
    ["2", "INVALID", "参数/长度无效", "检查类型、范围、长度。"],
    ["3", "STATE", "当前状态不允许", "查设备/任务状态。"],
    ["4", "UNSUPPORTED", "服务/对象不支持", "查能力位/描述符。"],
    ["5", "BUSY", "忙", "退避重试。"],
    ["6", "DENIED", "拒绝/确认令牌错误", "检查权限/confirm。"],
    ["7", "FAILED", "执行失败", "查 error_last/事件/日志。"],
]
table_rows(ws, 33, res_rows, center_cols={1, 2}, heights=24)

section(ws, 42, "端口与 CRC", 4)
table_header(ws, 43, ["项目", "值", "说明"])
ws.merge_cells(start_row=43, start_column=3, end_row=43, end_column=4)
port_rows = [
    ["CP TCP", "9100", "OTL CP 长连接；串口可选。", ""],
    ["BP TCP", "9101", "只读批量传输，独立连接。", ""],
    ["RTSP", "8554", "rtsp://<ip>:8554/OptTrace；以太网。", ""],
    ["UDP 发现", "9100", "MGMT identify 广播。", ""],
    ["CRC16", "poly 0x1021 / init 0xFFFF", "不反射、xorout 0；覆盖 VER..TP。", ""],
    ["CRC32C", "Castagnoli", "BP 整条传输/帧校验。", ""],
]
for offset, values in enumerate(port_rows):
    row = 44 + offset
    for col, value in enumerate(values[:3], start=1):
        cell = ws.cell(row=row, column=col, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if col in (1, 2) else LEFT
        cell.border = BORDER
    ws.merge_cells(start_row=row, start_column=3, end_row=row, end_column=4)
    ws.row_dimensions[row].height = 24

ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# Print headers/footers
for sheet in wb.worksheets:
    sheet.oddFooter.center.text = "SDK v0.8.0 ｜ OTL/1 v0.6 ｜ OptTrace-link"
    sheet.oddFooter.right.text = "第 &P 页 / 共 &N 页"
    sheet.oddFooter.center.size = 8
    sheet.oddFooter.right.size = 8
    sheet.oddFooter.center.color = "808080"
    sheet.oddFooter.right.color = "808080"

wb.save(OUT)
print("saved", OUT)

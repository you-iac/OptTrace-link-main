from __future__ import annotations

import re
from pathlib import Path
import sys

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.utils import get_column_letter

MD = Path(r"I:\Code\OptTrace-link\sdk\docs\API命名规范.md")
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r"I:\Code\OptTrace-link\sdk\docs\SDK_API_NAMING.xlsx")

NAVY = "1F4E79"
BLUE = "2F5597"
LIGHT_BLUE = "D9E2F3"
P0_FILL = "DDEBF7"
P1_FILL = "E2EFDA"
P2_FILL = "FFF2CC"
EXISTING_FILL = "F2F2F2"
NOTE_FILL = "FFF2CC"
WHITE = "FFFFFF"
GREY = "666666"
RED = "C00000"

FONT_NAME = "Microsoft YaHei"
MONO_NAME = "Consolas"
THIN = Side(style="thin", color="B4C6E7")
BORDER = Border(left=THIN, right=THIN, top=THIN, bottom=THIN)

TITLE_FONT = Font(name=FONT_NAME, size=18, bold=True, color=WHITE)
SUBTITLE_FONT = Font(name=FONT_NAME, size=10, color=WHITE)
SECTION_FONT = Font(name=FONT_NAME, size=11, bold=True, color=NAVY)
HEADER_FONT = Font(name=FONT_NAME, size=10, bold=True, color=WHITE)
BODY_FONT = Font(name=FONT_NAME, size=9, color="222222")
SMALL_FONT = Font(name=FONT_NAME, size=8, color="222222")
NOTE_FONT = Font(name=FONT_NAME, size=9, color=RED)
BOLD_FONT = Font(name=FONT_NAME, size=9, bold=True, color="222222")
MONO_FONT = Font(name=MONO_NAME, size=8, color="222222")

CENTER = Alignment(horizontal="center", vertical="center", wrap_text=True)
LEFT = Alignment(horizontal="left", vertical="center", wrap_text=True)
LEFT_TOP = Alignment(horizontal="left", vertical="top", wrap_text=True)


def fill(color: str) -> PatternFill:
    return PatternFill("solid", fgColor=color)


def clean(value: str) -> str:
    value = value.strip()
    if value.startswith("`") and value.endswith("`"):
        value = value[1:-1]
    value = value.replace("**", "")
    return value.replace("`", "").strip()


def one_cabi(value: str) -> str:
    value = clean(value)
    value = re.sub(r"^保留\s*", "", value)
    value = re.sub(r"^建议新增\s*", "", value)
    if not value or value in {"—", "见第 11 节", "-"}:
        return value
    if value.startswith("otl_"):
        return value
    return "otl_client_" + value


def normalize_cabi(value: str) -> str:
    value = clean(value)
    if " / " in value:
        return " / ".join(one_cabi(part) for part in value.split(" / "))
    return one_cabi(value)


def parse_sections(text: str):
    lines = text.splitlines()
    sections = []
    current = ""
    i = 0
    while i < len(lines):
        line = lines[i]
        if line.startswith("## "):
            current = line[3:].strip()
        if (
            line.strip().startswith("|")
            and i + 1 < len(lines)
            and set(lines[i + 1].replace("|", "").replace("-", "").replace(" ", "")) <= {":"}
        ):
            header = [clean(x) for x in line.strip().strip("|").split("|")]
            rows = []
            j = i + 2
            while j < len(lines) and lines[j].strip().startswith("|") and lines[j].strip().endswith("|"):
                rows.append([clean(x) for x in lines[j].strip().strip("|").split("|")])
                j += 1
            sections.append((current, header, rows))
            i = j
            continue
        i += 1
    return sections


def merge_cell(ws, cell_range: str, value, font=BODY_FONT, fill_color=None, align=LEFT):
    ws.merge_cells(cell_range)
    cell = ws[cell_range.split(":")[0]]
    cell.value = value
    cell.font = font
    cell.alignment = align
    if fill_color:
        cell.fill = fill(fill_color)
    cell.border = BORDER
    return cell


def style_header(ws, row: int, headers: list[str]):
    for index, value in enumerate(headers, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = HEADER_FONT
        cell.fill = fill(BLUE)
        cell.alignment = CENTER
        cell.border = BORDER
    ws.row_dimensions[row].height = 30


def style_row(ws, row: int, values: list[str], fill_color: str, height: int = 42):
    for index, value in enumerate(values, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if index in (1, 10, 11) else LEFT
        cell.border = BORDER
        cell.fill = fill(fill_color)
    ws.row_dimensions[row].height = height


sections = parse_sections(MD.read_text(encoding="utf-8"))
by_prefix = {section.split(".")[0]: (section, header, rows) for section, header, rows in sections}

# 8-column business tables, sections 4..10
group_map = {
    "4": "设备/能力/状态",
    "5": "参数",
    "6": "采集/任务",
    "7": "存储",
    "8": "时间/元数据",
    "9": "预览",
    "10": "会话/文件",
}
rows = []
for key in ("4", "5", "6", "7", "8", "9", "10"):
    section, header, table = by_prefix[key]
    for row in table:
        if len(row) != 8:
            continue
        priority = row[7]
        rows.append({
            "group": group_map[key],
            "feature": row[0],
            "address": row[1],
            "current": row[2],
            "cabi": normalize_cabi(row[3]),
            "cpppy": row[4],
            "input": row[5],
            "output": row[6],
            "priority": priority,
            "status": "已有" if priority == "已有" else "建议",
        })

# 4-column event/link table
link_address = {
    "建立控制": "MGMT 0x05",
    "订阅遥测": "MGMT 0x04",
    "取事件": "EVENT",
    "取遥测": "TELEM",
    "等待指定事件": "EVENT",
    "读链路选择": "0x0:0x1A",
    "写链路选择": "0x0:0x1A",
    "串口路径": "0x0:0x1B",
    "串口波特率": "0x0:0x1C",
    "串口格式": "0x0:0x1D",
    "串口状态": "0x0:0x1E",
    "实际 CP 承载": "0x0:0x1F",
    "复位": "MGMT 0x03",
    "日志级别": "0xA:0x01",
    "自检": "ACTION 0xA:0x02",
}
link_priority = {
    "建立控制": "已有",
    "订阅遥测": "已有",
    "取事件": "已有",
    "取遥测": "已有",
    "等待指定事件": "P1",
    "读链路选择": "P0",
    "写链路选择": "P0",
    "串口路径": "P1",
    "串口波特率": "P1",
    "串口格式": "P1",
    "串口状态": "P1",
    "实际 CP 承载": "P1",
    "复位": "P1",
    "日志级别": "P2",
    "自检": "P2",
}
for row in by_prefix["11"][2]:
    if len(row) != 4:
        continue
    feature, iface, inp, out = row
    priority = link_priority.get(feature, "P1")
    rows.append({
        "group": "事件/遥测/链路",
        "feature": feature,
        "address": link_address.get(feature, "—"),
        "current": "—",
        "cabi": normalize_cabi(iface),
        "cpppy": iface,
        "input": inp,
        "output": out,
        "priority": priority,
        "status": "已有" if priority == "已有" else "建议",
    })

# Discovery/BP: use section 10 BP and section 12 UDP discovery; skip duplicate pointer rows.
for row in by_prefix["12"][2]:
    if len(row) != 4:
        continue
    feature, iface, inp, out = row
    if "BP" in feature or "链路选择" in feature:
        continue
    rows.append({
        "group": "发现/BP",
        "feature": feature,
        "address": "UDP 9100",
        "current": "—",
        "cabi": normalize_cabi(iface),
        "cpppy": "discover(host,port,timeout) / discover(host,port,timeout_ms)",
        "input": inp,
        "output": out,
        "priority": "已有",
        "status": "已有",
    })

# Huafei table
huafei_func = {
    "连接": "—",
    "开始": "0x11",
    "停止": "0x10",
    "中断": "0x13",
    "标定": "0x12",
    "格式化": "0x14",
    "飞行高度": "0x16",
    "设置视频": "0x17",
    "读取视频": "0x18",
    "空间估算": "0x15",
    "GPS": "0x08",
    "心跳": "0x09",
    "超时": "local",
}
for row in by_prefix["13"][2]:
    if len(row) != 5:
        continue
    feature, cabi, cpppy, inp, out = row
    code = huafei_func.get(feature, "—")
    address = "TCP 9001" if code in ("—", "local") else f"TCP 9001 / FUNC {code}"
    rows.append({
        "group": "华飞 TCP 9001",
        "feature": feature,
        "address": address,
        "current": "—",
        "cabi": clean(cabi),
        "cpppy": cpppy,
        "input": inp,
        "output": out,
        "priority": "已有",
        "status": "已有",
    })

# Add BP from section 10 if not already (it's already in rows with address TCP 9101).
# No extra.

DRAFT_FEATURES = {"自动对焦", "帧率", "时序模式", "自动曝光配置", "自动曝光状态", "单次自动曝光"}
for item in rows:
    if item["feature"] in DRAFT_FEATURES:
        item["status"] = "草案"

# Workbook
wb = Workbook()
wb.properties.title = "OTL SDK 业务 API 命名与输入输出"
wb.properties.subject = "SDK v0.8.0 / OTL/1 v0.7 草案（SDK 基线 v0.6）；功能、建议函数名、输入输出与协议地址"
wb.properties.creator = "OptTrace-link"

ws = wb.active
ws.title = "SDK业务API"
ws.sheet_view.showGridLines = False
ws.sheet_properties.tabColor = NAVY

widths = [5, 15, 23, 19, 30, 48, 34, 40, 42, 9, 9]
for index, width in enumerate(widths, start=1):
    ws.column_dimensions[get_column_letter(index)].width = width

merge_cell(
    ws, "A1:K1",
    "OTL SDK 业务 API 命名与输入输出建议",
    TITLE_FONT, NAVY, CENTER,
)
ws.row_dimensions[1].height = 32
merge_cell(
    ws, "A2:K2",
    "SDK v0.8.0 ｜ 协议 OTL/1 v0.7 草案 ｜ 扩展对象已实现 ｜ 建议命名，不改变线上协议",
    SUBTITLE_FONT, BLUE, LEFT,
)
ws.row_dimensions[2].height = 24
merge_cell(
    ws, "A3:K3",
    "P0/P1/P2 为建议新增的 typed wrapper；“已有”表示当前 SDK 已有可调用接口。"
    "现有 otl_client_read/write/action 继续保留，作为厂商自定义对象的兜底。",
    NOTE_FONT, NOTE_FILL, LEFT_TOP,
)
ws.row_dimensions[3].height = 38

header_row = 4
header = ["序号", "分组", "业务功能", "协议地址", "现有通用调用", "建议 C ABI",
          "建议 C++ / Python", "输入", "输出", "优先级", "状态"]
style_header(ws, header_row, header)
ws.freeze_panes = "D5"
ws.sheet_view.zoomScale = 80

priority_fill = {
    "P0": P0_FILL,
    "P1": P1_FILL,
    "P2": P2_FILL,
    "已有": EXISTING_FILL,
}
row = header_row + 1
for index, item in enumerate(rows, start=1):
    values = [
        str(index),
        item["group"],
        item["feature"],
        item["address"],
        item["current"],
        item["cabi"],
        item["cpppy"],
        item["input"],
        item["output"],
        item["priority"],
        item["status"],
    ]
    color = priority_fill.get(item["priority"], WHITE)
    style_row(ws, row, values, color, height=52)
    row += 1

last_row = row - 1
ws.auto_filter.ref = f"A{header_row}:K{last_row}"
ws.print_title_rows = f"1:{header_row}"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# Naming rules
ws2 = wb.create_sheet("命名规则")
ws2.sheet_view.showGridLines = False
ws2.sheet_properties.tabColor = "2F5597"
for col, width in zip("ABC", [20, 32, 70]):
    ws2.column_dimensions[col].width = width
merge_cell(ws2, "A1:C1", "命名与返回约定", TITLE_FONT, NAVY, CENTER)
ws2.row_dimensions[1].height = 30
merge_cell(ws2, "A2:C2", "SDK v0.8.0 ｜ 建议 API 命名；C ABI 统一前缀 otl_client_",
           SUBTITLE_FONT, BLUE, LEFT)
ws2.row_dimensions[2].height = 22
style_header(ws2, 4, ["类别", "建议命名", "示例"])
r = 5
for row_values in by_prefix["2"][2]:
    for c, value in enumerate(row_values[:3], start=1):
        cell = ws2.cell(row=r, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if c == 1 else LEFT
        cell.border = BORDER
        cell.fill = fill(WHITE if r % 2 == 0 else EXISTING_FILL)
    ws2.row_dimensions[r].height = 28
    r += 1

merge_cell(ws2, f"A{r+1}:C{r+1}", "C ABI 返回约定", SECTION_FONT, LIGHT_BLUE, LEFT)
conventions = [
    ("返回值", "0 成功，-1 传输/参数/协议错误。"),
    ("RESULT", "通过 uint8_t* result 返回；0 OK，1 ACCEPTED，2 INVALID，3 STATE，4 UNSUPPORTED，5 BUSY，6 DENIED，7 FAILED。"),
    ("错误文本", "otl_last_error()"),
    ("数组/字符串", "out + capacity + out_len；调用者拥有缓冲区。"),
    ("ACTION", "RESULT=1 只表示已受理，完成看事件；start/format 不阻塞等待。"),
    ("兜底接口", "otl_client_read/write/action 保留，用于厂商自定义对象。"),
]
r += 2
for name, desc in conventions:
    ws2.cell(row=r, column=1, value=name).font = BOLD_FONT
    ws2.merge_cells(start_row=r, start_column=2, end_row=r, end_column=3)
    ws2.cell(row=r, column=2, value=desc).font = BODY_FONT
    ws2.cell(row=r, column=1).border = BORDER
    ws2.cell(row=r, column=2).border = BORDER
    ws2.cell(row=r, column=1).alignment = LEFT
    ws2.cell(row=r, column=2).alignment = LEFT
    ws2.row_dimensions[r].height = 34
    r += 1

# Priority
ws3 = wb.create_sheet("实施优先级")
ws3.sheet_view.showGridLines = False
ws3.sheet_properties.tabColor = "548235"
for col, width in zip("ABC", [12, 80, 60]):
    ws3.column_dimensions[col].width = width
merge_cell(ws3, "A1:C1", "typed wrapper 实施优先级", TITLE_FONT, NAVY, CENTER)
ws3.row_dimensions[1].height = 30
merge_cell(ws3, "A2:C2", "建议按 P0 → P1 → P2 实现；每项补 C ABI、C++、Python 和 Mock 测试。",
           SUBTITLE_FONT, BLUE, LEFT)
ws3.row_dimensions[2].height = 22
style_header(ws3, 4, ["优先级", "包装范围", "原因"])
r = 5
for row_values in by_prefix["14"][2]:
    for c, value in enumerate(row_values[:3], start=1):
        cell = ws3.cell(row=r, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if c == 1 else LEFT
        cell.border = BORDER
        cell.fill = fill(priority_fill.get(value, WHITE))
    ws3.row_dimensions[r].height = 44
    r += 1

# C ABI structs code
ws4 = wb.create_sheet("C ABI结构体")
ws4.sheet_view.showGridLines = False
ws4.sheet_properties.tabColor = "7F7F7F"
ws4.column_dimensions["A"].width = 130
merge_cell(ws4, "A1:A1", "v0.7 扩展 C ABI 结构体（已实现）", TITLE_FONT, NAVY, CENTER)
ws4.row_dimensions[1].height = 30
text = MD.read_text(encoding="utf-8")
blocks = re.findall(r"```c\n(.*?)\n```", text, re.S)
code_block = next((block for block in blocks if "otl_active_task_t" in block), "")
code_lines = code_block.splitlines() if code_block else []
r = 3
for line in code_lines:
    cell = ws4.cell(row=r, column=1, value=line)
    cell.font = MONO_FONT
    cell.alignment = Alignment(horizontal="left", vertical="center")
    cell.border = BORDER
    cell.fill = fill(WHITE if r % 2 else EXISTING_FILL)
    ws4.row_dimensions[r].height = 16
    r += 1

# Notes
ws5 = wb.create_sheet("说明")
ws5.sheet_view.showGridLines = False
ws5.sheet_properties.tabColor = "C55A11"
for col, width in zip("AB", [24, 100]):
    ws5.column_dimensions[col].width = width
merge_cell(ws5, "A1:B1", "阅读说明与边界", TITLE_FONT, NAVY, CENTER)
ws5.row_dimensions[1].height = 30
notes = [
    ("版本", "SDK v0.8.0；协议 OTL/1 v0.7 草案；SDK 已实现扩展对象，保持 v0.6 基线兼容。"),
    ("表的状态", "“已有”是 v0.6 基线能力；“建议/草案”是 v0.7 命名建议；实现状态见“实现状态”工作表。"),
    ("不改变协议", "所有建议 wrapper 内部仍使用 READ/WRITE/ACTION；线上帧格式、对象地址、TID/TP 不变。"),
    ("保留通用接口", "otl_client_read/write/action 继续用于厂商自定义对象；typed wrapper 只覆盖标准功能。"),
    ("异步边界", "typed wrapper 仍是同步请求/应答；5 个 READ 真并发需单独 submit/await pipeline。"),
    ("长任务", "start/format 返回 ACCEPTED 后通过事件完成；格式化期间的对时能力需设备/规范明确。"),
    ("确认令牌", "删除 0x4F544C21，格式化 0x4F544C46；业务必须二次确认。"),
    ("自动对焦", "0x2:0x0B 已由 SDK 的 otl_client_autofocus/autofocus() 实现。"),
    ("链路切换", "cp_link_select/串口参数写入后按协议复位生效，不能假设当前连接立即切换。"),
    ("单位", "时间 ns；空间 Byte；华飞空间 MB；曝光 us；高度 m。"),
]
r = 3
for name, desc in notes:
    ws5.cell(row=r, column=1, value=name).font = BOLD_FONT
    ws5.cell(row=r, column=2, value=desc).font = BODY_FONT
    ws5.cell(row=r, column=1).alignment = LEFT_TOP
    ws5.cell(row=r, column=2).alignment = LEFT_TOP
    ws5.cell(row=r, column=1).border = BORDER
    ws5.cell(row=r, column=2).border = BORDER
    ws5.cell(row=r, column=1).fill = fill(EXISTING_FILL)
    ws5.cell(row=r, column=2).fill = fill(WHITE if r % 2 else EXISTING_FILL)
    ws5.row_dimensions[r].height = 34
    r += 1

# Implementation status
ws6 = wb.create_sheet("实现状态")
ws6.sheet_view.showGridLines = False
ws6.sheet_properties.tabColor = "548235"
for col, width in zip("ABC", [22, 70, 14]):
    ws6.column_dimensions[col].width = width
merge_cell(ws6, "A1:C1", "v0.7 扩展对象实现状态", TITLE_FONT, NAVY, CENTER)
ws6.row_dimensions[1].height = 30
merge_cell(ws6, "A2:C2", "SDK v0.8.0 已实现 C++、C ABI、Python 和 Mock；固件升级仍为 TBD。",
           SUBTITLE_FONT, BLUE, LEFT)
ws6.row_dimensions[2].height = 22
style_header(ws6, 4, ["类别", "能力", "状态"])
impl_rows = [
    ("相机", "设备别名/挂载路径", "已实现"),
    ("相机", "行周期/帧率/时序模式", "已实现"),
    ("相机", "自动曝光配置/状态/单次 AE", "已实现"),
    ("相机", "自动对焦", "已实现"),
    ("相机", "采集配置", "已实现"),
    ("相机", "RGB 对焦/EV/焦距", "已实现"),
    ("遥测", "位置/姿态/飞行状态/时间同步", "已实现"),
    ("云台", "状态/限位/控制/复位/摆扫", "已实现"),
    ("工程", "复制/复制进度", "已实现"),
    ("存储", "存储目标", "已实现"),
    ("电源", "电源状态/CPU 状态/关机", "已实现"),
    ("通用设备", "设备发现/描述符/通道描述符", "已实现"),
    ("通用设备", "电机角度/行程/回零/停止/编码器", "已实现"),
    ("通用设备", "电气布尔/数值控制", "已实现"),
    ("通用设备", "布尔/数值传感器", "已实现"),
    ("通用设备", "周期控制/状态", "已实现"),
    ("固件", "固件升级", "TBD"),
]
r = 5
for item in impl_rows:
    color = P1_FILL if item[2] == "已实现" else P2_FILL
    for c, value in enumerate(item, start=1):
        cell = ws6.cell(row=r, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if c == 3 else LEFT
        cell.border = BORDER
        cell.fill = fill(color)
    ws6.row_dimensions[r].height = 26
    r += 1

for sheet in wb.worksheets:
    sheet.oddFooter.center.text = "SDK v0.8.0 ｜ OTL/1 v0.7 草案 ｜ OptTrace-link"
    sheet.oddFooter.right.text = "第 &P 页 / 共 &N 页"
    sheet.oddFooter.center.size = 8
    sheet.oddFooter.right.size = 8
    sheet.oddFooter.center.color = "808080"
    sheet.oddFooter.right.color = "808080"

wb.save(OUT)
print("saved", OUT)
print("rows", len(rows))

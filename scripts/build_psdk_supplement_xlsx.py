from __future__ import annotations

import re
from pathlib import Path

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.utils import get_column_letter

MD = Path(r"I:\Code\OptTrace-link\DOC\protocol\psdk-business-supplement.md")
OUT = Path(r"I:\Code\OptTrace-link\DOC\protocol\PSDK_BUSINESS_SUPPLEMENT.xlsx")

NAVY = "1F4E79"
BLUE = "2F5597"
HEADER_FILL = "2F5597"
TITLE_FONT_COLOR = "FFFFFF"
LIGHT_BLUE = "DDEBF7"
LIGHT_GREEN = "E2EFDA"
LIGHT_YELLOW = "FFF2CC"
LIGHT_ORANGE = "FCE4D6"
LIGHT_GRAY = "F2F2F2"
WHITE = "FFFFFF"
RED = "C00000"

FONT_NAME = "Microsoft YaHei"
MONO_NAME = "Consolas"
THIN = Side(style="thin", color="B4C6E7")
BORDER = Border(left=THIN, right=THIN, top=THIN, bottom=THIN)

TITLE_FONT = Font(name=FONT_NAME, size=18, bold=True, color=TITLE_FONT_COLOR)
SUBTITLE_FONT = Font(name=FONT_NAME, size=10, color=TITLE_FONT_COLOR)
SECTION_FONT = Font(name=FONT_NAME, size=11, bold=True, color=NAVY)
HEADER_FONT = Font(name=FONT_NAME, size=10, bold=True, color=TITLE_FONT_COLOR)
BODY_FONT = Font(name=FONT_NAME, size=9, color="222222")
BOLD_FONT = Font(name=FONT_NAME, size=9, bold=True, color="222222")
NOTE_FONT = Font(name=FONT_NAME, size=9, color=RED)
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
    return value.replace("**", "").replace("`", "").strip()


def parse_tables(text: str):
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


def merge(ws, cells: str, value, font=BODY_FONT, color=None, align=LEFT):
    ws.merge_cells(cells)
    cell = ws[cells.split(":")[0]]
    cell.value = value
    cell.font = font
    cell.alignment = align
    cell.border = BORDER
    if color:
        cell.fill = fill(color)
    return cell


def header(ws, row: int, values: list[str]):
    for index, value in enumerate(values, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = HEADER_FONT
        cell.fill = fill(HEADER_FILL)
        cell.alignment = CENTER
        cell.border = BORDER
    ws.row_dimensions[row].height = 30


text = MD.read_text(encoding="utf-8")
sections = parse_tables(text)
by_prefix = {section.split(".")[0]: (section, header, rows) for section, header, rows in sections}

coverage = by_prefix["2"][2]
objects = by_prefix["3"][2]
apis = by_prefix["5"][2]

# Data layouts: heading + code block
layout_re = re.compile(r"### 4\.\d+\s+([^\n]+)\n\n```text\n(.*?)\n```", re.S)
layouts = []
for title, body in layout_re.findall(text):
    size_match = re.search(r"（(\d+)\s*B）", title)
    size = size_match.group(1) + " B" if size_match else "—"
    name = re.sub(r"（.*?）", "", title).strip()
    layouts.append((name, size, body))

wb = Workbook()
wb.properties.title = "PSDK 业务功能与 OTL 协议补充"
wb.properties.subject = "参考 Payload-SDK-OptA7S manifold3 业务层，补充 OTL/1 v0.7 草案"
wb.properties.creator = "OptTrace-link"

# ---------------------------------------------------------------------------
# Coverage
# ---------------------------------------------------------------------------
ws = wb.active
ws.title = "覆盖对照"
ws.sheet_view.showGridLines = False
ws.sheet_properties.tabColor = NAVY
widths = [5, 28, 30, 30, 11, 40]
for index, width in enumerate(widths, start=1):
    ws.column_dimensions[get_column_letter(index)].width = width

merge(ws, "A1:F1", "PSDK 业务功能与 OTL 协议覆盖对照", TITLE_FONT, NAVY, CENTER)
ws.row_dimensions[1].height = 32
merge(ws, "A2:F2",
      "参考 Payload-SDK-OptA7S manifold3 ｜ SDK v0.8.0 ｜ 协议 OTL/1 v0.7 草案 ｜ 已实现（固件 TBD）",
      SUBTITLE_FONT, BLUE, LEFT)
ws.row_dimensions[2].height = 24
merge(ws, "A3:F3",
      "原则：已有能力直接复用；只补充跨设备共性；PSDK API、Widget、平台电气特性不进入 OTL。"
      "“补充”为建议新增，“厂商”保留在厂商扩展区。",
      NOTE_FONT, LIGHT_YELLOW, LEFT_TOP)
ws.row_dimensions[3].height = 38

header_row = 4
header(ws, header_row, ["#", "PSDK 业务功能", "源码位置", "OTL 现状", "处理", "建议对象/API"])
ws.freeze_panes = "A5"
status_fill = {
    "已有": LIGHT_GREEN,
    "补充": LIGHT_BLUE,
    "补充（可选）": LIGHT_BLUE,
    "部分补充": LIGHT_YELLOW,
    "厂商": LIGHT_GRAY,
    "不改": LIGHT_GRAY,
    "待确认": LIGHT_ORANGE,
}
row = header_row + 1
for item in coverage:
    if len(item) < 6:
        continue
    values = item[:6]
    color = status_fill.get(values[4], WHITE)
    for c, value in enumerate(values, start=1):
        cell = ws.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if c in (1, 5) else LEFT
        cell.border = BORDER
        cell.fill = fill(color)
    ws.row_dimensions[row].height = 40
    row += 1
ws.auto_filter.ref = f"A{header_row}:F{row-1}"
ws.sheet_view.zoomScale = 85

# ---------------------------------------------------------------------------
# Objects
# ---------------------------------------------------------------------------
ws2 = wb.create_sheet("新增对象")
ws2.sheet_view.showGridLines = False
ws2.sheet_properties.tabColor = "C55A11"
for col, width in zip("ABCDE", [16, 27, 10, 42, 50]):
    ws2.column_dimensions[col].width = width
merge(ws2, "A1:E1", "建议新增对象/动作（v0.7 草案）", TITLE_FONT, NAVY, CENTER)
ws2.row_dimensions[1].height = 30
merge(ws2, "A2:E2", "地址为建议值；未列出的对象保持 OTL/1 v0.6 基线不变。", SUBTITLE_FONT, BLUE, LEFT)
ws2.row_dimensions[2].height = 22
header(ws2, 4, ["地址", "名称", "访问", "数据", "说明"])
r = 5
for item in objects:
    if len(item) < 5:
        continue
    for c, value in enumerate(item[:5], start=1):
        cell = ws2.cell(row=r, column=c, value=value)
        cell.font = MONO_FONT if c == 1 else BODY_FONT
        cell.alignment = CENTER if c in (1, 3) else LEFT
        cell.border = BORDER
        cell.fill = fill(WHITE if r % 2 else LIGHT_BLUE)
    ws2.row_dimensions[r].height = 38
    r += 1
ws2.freeze_panes = "A5"
ws2.auto_filter.ref = f"A4:E{r-1}"

# ---------------------------------------------------------------------------
# Layouts
# ---------------------------------------------------------------------------
ws3 = wb.create_sheet("数据布局")
ws3.sheet_view.showGridLines = False
ws3.sheet_properties.tabColor = "548235"
for col, width in zip("ABC", [30, 10, 110]):
    ws3.column_dimensions[col].width = width
merge(ws3, "A1:C1", "新增结构布局（小端、紧凑、无填充）", TITLE_FONT, NAVY, CENTER)
ws3.row_dimensions[1].height = 30
merge(ws3, "A2:C2", "字段顺序固定；新增字段只能追加，并提升 dictionary_revision。", SUBTITLE_FONT, BLUE, LEFT)
ws3.row_dimensions[2].height = 22
header(ws3, 4, ["结构", "字节", "字段布局"])
r = 5
for name, size, body in layouts:
    ws3.cell(row=r, column=1, value=name).font = BOLD_FONT
    ws3.cell(row=r, column=2, value=size).font = BODY_FONT
    ws3.cell(row=r, column=3, value=body).font = MONO_FONT
    for c in range(1, 4):
        cell = ws3.cell(row=r, column=c)
        cell.border = BORDER
        cell.alignment = Alignment(horizontal="center", vertical="top", wrap_text=True) if c == 2 else LEFT_TOP
        cell.fill = fill(WHITE if r % 2 else LIGHT_GREEN)
    ws3.row_dimensions[r].height = 82
    r += 1

# ---------------------------------------------------------------------------
# APIs
# ---------------------------------------------------------------------------
ws4 = wb.create_sheet("建议API")
ws4.sheet_view.showGridLines = False
ws4.sheet_properties.tabColor = "7030A0"
for col, width in zip("ABCDE", [26, 52, 40, 38, 34]):
    ws4.column_dimensions[col].width = width
merge(ws4, "A1:E1", "建议 API（草案）", TITLE_FONT, NAVY, CENTER)
ws4.row_dimensions[1].height = 30
merge(ws4, "A2:E2", "命名与返回约定沿用 SDK v0.8.0；这些接口尚未实现。", SUBTITLE_FONT, BLUE, LEFT)
ws4.row_dimensions[2].height = 22
header(ws4, 4, ["功能", "建议 C ABI", "C++ / Python", "输入", "输出"])
r = 5
for item in apis:
    if len(item) < 5:
        continue
    for c, value in enumerate(item[:5], start=1):
        cell = ws4.cell(row=r, column=c, value=value)
        cell.font = BODY_FONT if c == 1 else MONO_FONT
        cell.alignment = LEFT
        cell.border = BORDER
        cell.fill = fill(WHITE if r % 2 else LIGHT_BLUE)
    ws4.row_dimensions[r].height = 46
    r += 1
ws4.freeze_panes = "A5"
ws4.auto_filter.ref = f"A4:E{r-1}"

# ---------------------------------------------------------------------------
# Notes
# ---------------------------------------------------------------------------
ws5 = wb.create_sheet("说明")
ws5.sheet_view.showGridLines = False
ws5.sheet_properties.tabColor = "7F7F7F"
for col, width in zip("AB", [24, 110]):
    ws5.column_dimensions[col].width = width
merge(ws5, "A1:B1", "说明与待确认", TITLE_FONT, NAVY, CENTER)
ws5.row_dimensions[1].height = 30
notes = [
    ("来源", "Payload-SDK-OptA7S/samples/sample_c/platform/linux/manifold3，PSDK 3.17.0 业务层。"),
    ("状态", "已并入 OTL/1 v0.7；SDK 已实现新增对象/API（固件升级 TBD），保持 v0.6 基线兼容。"),
    ("原则", "已有能力复用；仅补跨设备共性；PSDK Widget/平台电气特性不进入 OTL。"),
    ("自动对焦", "0x2:0x0B 已并入 v0.7；SDK 已实现 otl_client_autofocus/autofocus()。"),
    ("云台", "0x9 已并入 v0.7；SDK 已实现状态/限位/控制/复位/摆扫。"),
    ("定位/时间", "position/attitude/flight_status/time_sync_status 为只读对象；坐标和 PPS 语义待确认。"),
    ("采集配置", "capture_profile 覆盖 PSDK proj_start 的 mode/time/height/speed/lens/saveRGB 共性参数。"),
    ("固件升级", "涉及签名、回滚、断电保护，未固化布局；能力位 22 保持 0 直至安全方案确认。"),
    ("厂商项", "瀑布颜色、光谱曲线/竖线、Widget 布局保留在 0x2:0x80+ 厂商区。"),
    ("待确认", "scan_mode 枚举、WGS84/本地坐标、云台 joint/Euler、固件传输方式、storage_target 枚举。"),
]
for i, (name, desc) in enumerate(notes, start=3):
    ws5.cell(row=i, column=1, value=name).font = BOLD_FONT
    ws5.cell(row=i, column=2, value=desc).font = BODY_FONT
    for c in (1, 2):
        cell = ws5.cell(row=i, column=c)
        cell.border = BORDER
        cell.alignment = LEFT_TOP
        cell.fill = fill(LIGHT_BLUE if c == 1 else WHITE)
    ws5.row_dimensions[i].height = 34

for sheet in wb.worksheets:
    sheet.oddFooter.center.text = "SDK v0.8.0 ｜ OTL/1 v0.7 草案 ｜ PSDK 业务补充"
    sheet.oddFooter.right.text = "第 &P 页 / 共 &N 页"
    sheet.oddFooter.center.size = 8
    sheet.oddFooter.right.size = 8
    sheet.oddFooter.center.color = "808080"
    sheet.oddFooter.right.color = "808080"

wb.save(OUT)
print("saved", OUT)
print("coverage", len(coverage), "objects", len(objects), "layouts", len(layouts), "apis", len(apis))

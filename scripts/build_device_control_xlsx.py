from __future__ import annotations

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.utils import get_column_letter

OUT = r"I:\Code\OptTrace-link\sdk\docs\DEVICE_CONTROL_MODEL.xlsx"

NAVY = "1F4E79"
BLUE = "2F5597"
LIGHT_BLUE = "D9E2F3"
P0_FILL = "DDEBF7"
P1_FILL = "E2EFDA"
P2_FILL = "FFF2CC"
DRAFT_FILL = "FCE4D6"
NOTE_FILL = "FFF2CC"
WHITE = "FFFFFF"
GREY = "666666"
RED = "C00000"

FONT_NAME = "Microsoft YaHei"
THIN = Side(style="thin", color="B4C6E7")
BORDER = Border(left=THIN, right=THIN, top=THIN, bottom=THIN)

TITLE_FONT = Font(name=FONT_NAME, size=18, bold=True, color=WHITE)
SUBTITLE_FONT = Font(name=FONT_NAME, size=10, color=WHITE)
SECTION_FONT = Font(name=FONT_NAME, size=11, bold=True, color=NAVY)
HEADER_FONT = Font(name=FONT_NAME, size=10, bold=True, color=WHITE)
BODY_FONT = Font(name=FONT_NAME, size=9, color="222222")
BOLD_FONT = Font(name=FONT_NAME, size=9, bold=True, color="222222")
NOTE_FONT = Font(name=FONT_NAME, size=9, color=RED)

CENTER = Alignment(horizontal="center", vertical="center", wrap_text=True)
LEFT = Alignment(horizontal="left", vertical="center", wrap_text=True)
LEFT_TOP = Alignment(horizontal="left", vertical="top", wrap_text=True)


def fill(color: str) -> PatternFill:
    return PatternFill("solid", fgColor=color)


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
        cell.fill = fill(BLUE)
        cell.alignment = CENTER
        cell.border = BORDER
    ws.row_dimensions[row].height = 30


def row_values(ws, row: int, values: list[str], color: str = WHITE, center_cols=(1,)):
    for index, value in enumerate(values, start=1):
        cell = ws.cell(row=row, column=index, value=value)
        cell.font = BODY_FONT
        cell.alignment = CENTER if index in center_cols else LEFT
        cell.border = BORDER
        cell.fill = fill(color)
    ws.row_dimensions[row].height = 50


wb = Workbook()
wb.properties.title = "OTL SDK 设备控制抽象（草案）"
wb.properties.subject = "ID 抽象、设备/通道描述符、电机角度/行程/编码器、电气控制与传感器"
wb.properties.creator = "OptTrace-link"

# ---------------------------------------------------------------------------
# Sheet 1: API
# ---------------------------------------------------------------------------
ws = wb.active
ws.title = "设备控制API"
ws.sheet_view.showGridLines = False
ws.sheet_properties.tabColor = NAVY

widths = [5, 15, 24, 18, 34, 62, 36, 34, 38, 12]
for index, width in enumerate(widths, start=1):
    ws.column_dimensions[get_column_letter(index)].width = width

merge(ws, "A1:J1", "OTL SDK 设备控制抽象（草案）", TITLE_FONT, NAVY, CENTER)
ws.row_dimensions[1].height = 32
merge(ws, "A2:J2", "SDK v0.8.0 ｜ 协议草案 OTL/1 v0.7 附录 E.4 ｜ SDK 增量已实现 ｜ GRP=0xB",
      SUBTITLE_FONT, BLUE, LEFT)
ws.row_dimensions[2].height = 24
merge(ws, "A3:J3",
      "用 32 位 device_uid 抽象设备：NODE(8) + DEVICE_ID(16) + CHANNEL(8)。"
      "先发现设备/通道，再按描述符决定可接受的控制和输出参数；不要假设电机一定有编码器。",
      NOTE_FONT, NOTE_FILL, LEFT_TOP)
ws.row_dimensions[3].height = 40

header_row = 4
header(ws, header_row, ["序号", "分组", "业务功能", "协议地址", "现有 SDK 调用",
                        "建议 C ABI", "建议 C++ / Python", "输入", "输出", "状态"])

api_rows = [
    # group, feature, addr, current, cabi, cpppy, input, output
    ("设备发现", "设备数量", "0xB:0x01", "—",
     "otl_client_get_device_count(c,uint16_t* count)", "get_device_count()",
     "无", "u16 count"),
    ("设备发现", "设备 ID 列表", "0xB:0x02", "—",
     "otl_client_list_device_ids(c,uint16_t* out,uint32_t cap,uint32_t* count)",
     "list_device_ids()", "无", "u16[]；主机组合 uid"),
    ("设备发现", "设备描述符", "0xB:0x03", "—",
     "otl_client_get_device_descriptor(c,uint32_t uid,otl_device_desc_t* out)",
     "get_device_descriptor(uid)", "uid（channel=0）", "class/type/capabilities/control_modes/channel_count"),
    ("设备发现", "通道 ID 列表", "0xB:0x04", "—",
     "otl_client_list_channel_ids(c,uint32_t uid,uint8_t* out,uint32_t cap,uint32_t* count)",
     "list_channel_ids(uid)", "uid（channel=0）", "u8[]"),
    ("设备发现", "通道描述符", "0xB:0x05", "—",
     "otl_client_get_channel_descriptor(c,uint32_t uid,otl_channel_desc_t* out)",
     "get_channel_descriptor(uid)", "uid", "kind/access/unit/min/max/step"),
    ("电机", "角度运动", "ACTION 0xB:0x12", "—",
     "otl_client_move_angle(c,uint32_t uid,float angle,float speed,float accel,uint8_t mode,uint32_t* job_id,uint8_t* result)",
     "move_angle(uid,angle,speed,accel,mode)",
     "uid, angle deg, speed deg/s, accel deg/s², mode 0绝对/1相对", "job_id, ACCEPTED"),
    ("电机", "行程运动", "ACTION 0xB:0x13", "—",
     "otl_client_move_travel(c,uint32_t uid,float travel,float speed,float accel,uint8_t mode,uint32_t* job_id,uint8_t* result)",
     "move_travel(uid,travel,speed,accel,mode)",
     "uid, travel mm, speed mm/s, accel mm/s², mode 0绝对/1相对", "job_id, ACCEPTED"),
    ("电机", "回零", "ACTION 0xB:0x14", "—",
     "otl_client_home_motor(c,uint32_t uid,uint8_t direction,uint32_t* job_id,uint8_t* result)",
     "home_motor(uid,direction)", "uid, direction 0负/1正/2自动", "job_id"),
    ("电机", "停止", "ACTION 0xB:0x15", "—",
     "otl_client_stop_motor(c,uint32_t uid,uint8_t mode,uint8_t* result)",
     "stop_motor(uid,mode)", "uid, mode 0减速/1急停", "result"),
    ("电机", "电机状态", "0xB:0x16", "—",
     "otl_client_get_motor_status(c,uint32_t uid,otl_motor_status_t* out)",
     "get_motor_status(uid)", "uid", "position/target/velocity/state/limits/encoder"),
    ("电机/编码器", "编码器读取", "0xB:0x22", "—",
     "otl_client_read_encoder(c,uint32_t uid,otl_encoder_t* out)",
     "read_encoder(uid)", "uid（kind=encoder 的通道）", "count/angle/velocity/index_valid"),
    ("电气", "布尔控制", "0xB:0x10", "—",
     "otl_client_control_bool(c,uint32_t uid,uint8_t value,uint8_t* result)",
     "control_bool(uid,value)", "uid, value 0/1", "result"),
    ("电气", "数值控制", "0xB:0x11", "—",
     "otl_client_control_numeric(c,uint32_t uid,float value,uint8_t* result)",
     "control_numeric(uid,value)", "uid, value f32（单位由描述符）", "result"),
    ("传感器", "布尔传感器", "0xB:0x20", "—",
     "otl_client_read_sensor_bool(c,uint32_t uid,uint8_t* value)",
     "read_sensor_bool(uid)", "uid", "u8 value"),
    ("传感器", "数值传感器", "0xB:0x21", "—",
     "otl_client_read_sensor_numeric(c,uint32_t uid,float* value)",
     "read_sensor_numeric(uid)", "uid", "f32 value（单位由描述符）"),
    ("设备", "设备状态", "0xB:0x23", "—",
     "otl_client_get_device_status(c,uint32_t uid,otl_device_status_t* out)",
     "get_device_status(uid)", "uid（channel=0）", "state/fault_flags"),
    ("周期控制", "周期启动", "ACTION 0xB:0x30", "—",
     "otl_client_start_periodic(c,uint32_t uid,uint8_t profile,uint32_t period_ms,uint16_t count,uint16_t duty,float p1,float p2,float speed,float accel,uint32_t* job_id,uint8_t* result)",
     "start_periodic(uid,profile,period,count,duty,p1,p2,speed,accel)",
     "uid, profile, period_ms, count, duty‰, p1/p2, speed/accel", "job_id, ACCEPTED"),
    ("周期控制", "周期停止", "ACTION 0xB:0x31", "—",
     "otl_client_stop_periodic(c,uint32_t uid,uint8_t mode,uint8_t* result)",
     "stop_periodic(uid,mode)", "uid, mode 0完成当前周期/1立即", "result"),
    ("周期控制", "周期状态", "0xB:0x32", "—",
     "otl_client_get_periodic_status(c,uint32_t uid,otl_periodic_status_t* out)",
     "get_periodic_status(uid)", "uid", "state/job/period/count_done/current"),
]

row = header_row + 1
for index, item in enumerate(api_rows, start=1):
    group, feature, addr, current, cabi, cpppy, inp, out = item
    values = [str(index), group, feature, addr, current, cabi, cpppy, inp, out, "已实现"]
    color = DRAFT_FILL if group in ("电机", "电机/编码器") else P0_FILL
    row_values(ws, row, values, color)
    row += 1

ws.freeze_panes = "D5"
ws.sheet_view.zoomScale = 80
ws.auto_filter.ref = f"A{header_row}:J{row-1}"
ws.print_title_rows = f"1:{header_row}"
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True

# ---------------------------------------------------------------------------
# Sheet 2: descriptors
# ---------------------------------------------------------------------------
ws2 = wb.create_sheet("设备与通道")
ws2.sheet_view.showGridLines = False
ws2.sheet_properties.tabColor = "C55A11"
for col, width in zip("ABCD", [22, 24, 14, 85]):
    ws2.column_dimensions[col].width = width

merge(ws2, "A1:D1", "设备描述符与通道描述符", TITLE_FONT, NAVY, CENTER)
ws2.row_dimensions[1].height = 30
merge(ws2, "A2:D2", "设备描述符回答“是什么、接受什么控制”；通道描述符回答“这个通道能控制/输出什么”。",
      SUBTITLE_FONT, BLUE, LEFT)
ws2.row_dimensions[2].height = 24

row = 4
merge(ws2, f"A{row}:D{row}", "一、device_desc 字段", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws2, row, ["字段", "类型", "长度/取值", "说明"])
row += 1
device_fields = [
    ("device_id", "u16", "1..65534", "节点内唯一；0/65535 保留"),
    ("device_class", "u8", "1 电机 / 2 电气", "设备大类"),
    ("device_type", "u16", "0x0101..0x0203", "细分类型见下表"),
    ("capabilities", "u32", "位图", "编码器/闭环/回零/限位/抱闸等"),
    ("control_modes", "u16", "位图", "角度/行程/速度/回零/停止/使能；bit12 周期控制"),
    ("min_period_ms", "u32", "0 或最小值", "周期控制最小周期"),
    ("max_period_ms", "u32", "0 或最大值", "周期控制最大周期"),
    ("max_period_count", "u16", "0..65535", "有限周期最大次数；0 表示不适用"),
    ("periodic_profiles", "u8", "bit0/1/2", "翻转/扫掠/脉冲"),
    ("channel_count", "u8", "1..255", "通道数"),
    ("name_len", "u8", "0..32", "名称长度"),
    ("name", "UTF-8", "name_len", "设备名，如 pan_motor"),
]
for item in device_fields:
    for c, value in enumerate(item, start=1):
        cell = ws2.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
        cell.fill = fill(WHITE if row % 2 else P0_FILL)
    ws2.row_dimensions[row].height = 34
    row += 1

row += 1
merge(ws2, f"A{row}:D{row}", "二、设备类型", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws2, row, ["class", "type", "名称", "说明"])
row += 1
device_types = [
    ("0x01", "0x0101", "旋转电机", "角度控制；可带编码器"),
    ("0x01", "0x0102", "直线电机/推杆", "行程控制；可带编码器"),
    ("0x02", "0x0201", "电气控制设备", "布尔/数值输出"),
    ("0x02", "0x0202", "电气传感器设备", "布尔/数值输入"),
    ("0x02", "0x0203", "电气 I/O 组合", "控制 + 传感器混合"),
]
for item in device_types:
    for c, value in enumerate(item, start=1):
        cell = ws2.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws2.row_dimensions[row].height = 26
    row += 1

row += 1
merge(ws2, f"A{row}:D{row}", "三、capabilities 能力位", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws2, row, ["位", "能力", "适用", "说明"])
row += 1
caps = [
    ("0", "有编码器", "电机", "可读取 encoder 通道"),
    ("1", "闭环控制", "电机", "有位置/速度反馈"),
    ("2", "支持回零", "电机", "home 可用"),
    ("3", "硬件限位", "电机", "limit_flags 有效"),
    ("4", "抱闸", "电机", "brake 通道"),
    ("5", "电流反馈", "电机/电气", "current 通道"),
    ("6", "温度反馈", "电机/电气", "temperature 通道"),
    ("7", "支持相对运动", "电机", "mode=1 可用"),
    ("8", "支持速度控制", "电机", "速度模式"),
    ("9", "支持力矩控制", "电机", "可选"),
    ("10", "行程已标定", "直线电机", "unit=mm 可信"),
    ("11", "多圈绝对编码器", "电机", "编码器计数不回绕/有圈数"),
    ("12", "周期控制", "电机/电气", "支持 start_periodic"),
    ("13", "有限周期", "电机/电气", "支持 count>0"),
    ("14", "无限周期", "电机/电气", "支持 count=0"),
]
for item in caps:
    for c, value in enumerate(item, start=1):
        cell = ws2.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws2.row_dimensions[row].height = 24
    row += 1

row += 1
merge(ws2, f"A{row}:D{row}", "四、control_modes 控制模式位", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws2, row, ["位", "模式", "适用", "说明"])
row += 1
modes = [
    ("0", "角度绝对定位", "旋转电机", "move_angle mode=0"),
    ("1", "角度相对定位", "旋转电机", "move_angle mode=1"),
    ("2", "行程绝对定位", "直线电机", "move_travel mode=0"),
    ("3", "行程相对定位", "直线电机", "move_travel mode=1"),
    ("4", "速度模式", "电机", "速度控制"),
    ("5", "加速度可配", "电机", "accel 有效"),
    ("6", "回零", "电机", "home"),
    ("7", "停止/急停", "全部", "stop"),
    ("8", "使能/失能", "电机", "enable 通道"),
    ("9", "抱闸控制", "电机", "brake 通道"),
    ("10", "布尔输出", "电气", "control_bool"),
    ("11", "数值输出", "电气", "control_numeric"),
    ("12", "周期控制", "电机/电气", "periodic_start"),
]
for item in modes:
    for c, value in enumerate(item, start=1):
        cell = ws2.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws2.row_dimensions[row].height = 24
    row += 1

row += 1
merge(ws2, f"A{row}:D{row}", "五、channel_desc 字段", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws2, row, ["字段", "类型", "长度/取值", "说明"])
row += 1
channel_fields = [
    ("channel_id", "u8", "1..255", "0 保留给设备级"),
    ("kind", "u8", "0x01..0x06", "motor_axis/control_bool/control_numeric/sensor_bool/sensor_numeric/encoder"),
    ("access", "u8", "0 R / 1 W / 2 RW / 3 CMD", "控制或读取方向"),
    ("data_type", "u8", "0 bool..5 i64", "数据类型"),
    ("unit", "u8", "协议单位码", "deg/mm/mm/s/deg/s/V/A/°C 等"),
    ("flags", "u16", "位图", "反相/绝对/相对/闭环/故障/限位"),
    ("min", "f32", "最小值", "不适用填 NaN"),
    ("max", "f32", "最大值", "不适用填 NaN"),
    ("step", "f32", "分辨率/步进", "不适用填 0"),
    ("default", "f32", "默认值", "不适用填 NaN"),
    ("name_len", "u8", "0..32", "名称长度"),
    ("name", "UTF-8", "name_len", "如 angle/travel/encoder_count"),
]
for item in channel_fields:
    for c, value in enumerate(item, start=1):
        cell = ws2.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws2.row_dimensions[row].height = 42
    row += 1

row += 1
merge(ws2, f"A{row}:D{row}", "六、channel kind", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws2, row, ["值", "类型", "方向", "说明"])
row += 1
kinds = [
    ("0x01", "motor_axis", "RW/CMD", "电机轴，角度或行程"),
    ("0x02", "control_bool", "W/RW", "使能、抱闸、继电器"),
    ("0x03", "control_numeric", "W/RW", "电压/电流/PWM/占空比"),
    ("0x04", "sensor_bool", "R", "到位、限位、故障"),
    ("0x05", "sensor_numeric", "R", "电压/电流/温度/压力"),
    ("0x06", "encoder", "R", "编码器计数/角度/速度"),
]
for item in kinds:
    for c, value in enumerate(item, start=1):
        cell = ws2.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws2.row_dimensions[row].height = 26
    row += 1

# ---------------------------------------------------------------------------
# Sheet 3: ID and discovery
# ---------------------------------------------------------------------------
ws3 = wb.create_sheet("ID与发现")
ws3.sheet_view.showGridLines = False
ws3.sheet_properties.tabColor = "548235"
for col, width in zip("ABCD", [20, 30, 24, 80]):
    ws3.column_dimensions[col].width = width

merge(ws3, "A1:D1", "device_uid 与设备发现", TITLE_FONT, NAVY, CENTER)
ws3.row_dimensions[1].height = 30
merge(ws3, "A2:D2", "32 位 UID 将节点、设备、通道抽象为一个整数；业务不接触 GPIO/寄存器。",
      SUBTITLE_FONT, BLUE, LEFT)
ws3.row_dimensions[2].height = 24

row = 4
merge(ws3, f"A{row}:D{row}", "一、device_uid 位布局", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws3, row, ["位", "字段", "宽度", "说明"])
row += 1
uid_rows = [
    ("31..24", "NODE_ID", "8", "1..254；0 保留"),
    ("23..8", "DEVICE_ID", "16", "1..65534；0/65535 保留"),
    ("7..0", "CHANNEL_ID", "8", "0=设备级；1..255 通道"),
]
for item in uid_rows:
    for c, value in enumerate(item, start=1):
        cell = ws3.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws3.row_dimensions[row].height = 26
    row += 1
merge(ws3, f"A{row}:D{row}", "C 宏：OTL_DEVICE_UID(node,device,channel) = (node<<24) | (device<<8) | channel", BODY_FONT, P0_FILL, LEFT)
ws3.row_dimensions[row].height = 26
row += 2

merge(ws3, f"A{row}:D{row}", "二、发现流程", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws3, row, ["步骤", "操作", "对象", "说明"])
row += 1
steps = [
    ("1", "读设备数量", "READ 0xB:0x01", "返回 u16"),
    ("2", "读设备 ID 列表", "READ 0xB:0x02", "返回 u16[]"),
    ("3", "读设备描述符", "READ 0xB:0x03", "参数 device_id；得到 class/type/capabilities/control_modes"),
    ("4", "读通道 ID 列表", "READ 0xB:0x04", "参数 device_id；返回 u8[]"),
    ("5", "读通道描述符", "READ 0xB:0x05", "参数 device_id/channel；得到 kind/access/unit/range"),
    ("6", "缓存", "本地", "按 node + dictionary_revision + config_crc 缓存"),
]
for item in steps:
    for c, value in enumerate(item, start=1):
        cell = ws3.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws3.row_dimensions[row].height = 34
    row += 1

row += 2
merge(ws3, f"A{row}:D{row}", "三、协议对象（GRP=0xB，已并入 v0.7）", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws3, row, ["地址", "名称", "访问", "数据"])
row += 1
objects = [
    ("0xB:0x01", "device_count", "R", "u16"),
    ("0xB:0x02", "device_id_list", "R", "u16[]"),
    ("0xB:0x03", "device_descriptor", "R", "参数 device_id；device_desc"),
    ("0xB:0x04", "channel_id_list", "R", "参数 device_id；u8[]"),
    ("0xB:0x05", "channel_descriptor", "R", "参数 device_id/channel；channel_desc"),
    ("0xB:0x10", "control_bool", "W", "uid, value(u8)"),
    ("0xB:0x11", "control_numeric", "W", "uid, value(f32)"),
    ("0xB:0x12", "motor_move_angle", "ACTION", "uid, angle/speed/accel(f32), mode(u8)"),
    ("0xB:0x13", "motor_move_travel", "ACTION", "uid, travel/speed/accel(f32), mode(u8)"),
    ("0xB:0x14", "motor_home", "ACTION", "uid, direction(u8)"),
    ("0xB:0x15", "motor_stop", "ACTION", "uid, mode(u8)"),
    ("0xB:0x16", "motor_status", "R", "uid；motor_status"),
    ("0xB:0x20", "sensor_bool", "R", "uid；u8"),
    ("0xB:0x21", "sensor_numeric", "R", "uid；f32"),
    ("0xB:0x22", "encoder_read", "R", "uid；encoder"),
    ("0xB:0x23", "device_status", "R", "uid；state/fault"),
    ("0xB:0x30", "periodic_start", "ACTION", "uid, profile, period, count, duty, p1/p2, speed/accel"),
    ("0xB:0x31", "periodic_stop", "ACTION", "uid, mode"),
    ("0xB:0x32", "periodic_status", "R", "uid；state/job/period/count/current"),
]
for item in objects:
    for c, value in enumerate(item, start=1):
        cell = ws3.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws3.row_dimensions[row].height = 26
    row += 1

row += 2
merge(ws3, f"A{row}:D{row}", "四、事件（草案）", SECTION_FONT, LIGHT_BLUE, LEFT)
row += 1
header(ws3, row, ["事件码", "名称", "方向", "数据"])
row += 1
events = [
    ("0x0B01", "motor.move_done", "设备→主机", "uid, job_id, result, position"),
    ("0x0B02", "motor.stalled", "设备→主机", "uid, job_id, error"),
    ("0x0B03", "motor.limit", "设备→主机", "uid, limit_flags"),
    ("0x0B10", "electrical.fault", "设备→主机", "uid, fault_flags"),
    ("0x0B11", "sensor.change", "设备→主机", "uid, value"),
    ("0x0B05", "periodic.done", "设备→主机", "uid, job_id, count_done, result"),
    ("0x0B06", "periodic.stopped", "设备→主机", "uid, job_id, reason"),
    ("0x0B07", "periodic.error", "设备→主机", "uid, job_id, error"),
]
for item in events:
    for c, value in enumerate(item, start=1):
        cell = ws3.cell(row=row, column=c, value=value)
        cell.font = BODY_FONT
        cell.alignment = LEFT
        cell.border = BORDER
    ws3.row_dimensions[row].height = 26
    row += 1

# ---------------------------------------------------------------------------
# Sheet 4: notes
# ---------------------------------------------------------------------------
ws4 = wb.create_sheet("说明")
ws4.sheet_view.showGridLines = False
ws4.sheet_properties.tabColor = "7F7F7F"
for col, width in zip("AB", [24, 105]):
    ws4.column_dimensions[col].width = width
merge(ws4, "A1:B1", "设备控制抽象说明", TITLE_FONT, NAVY, CENTER)
ws4.row_dimensions[1].height = 30
notes = [
    ("状态", "已并入 OTL/1 v0.7 附录 E.4；SDK 已提供 C++/C ABI/Python/Mock 增量，实际设备仍需声明支持。"),
    ("ID", "device_uid = node(8) + device_id(16) + channel(8)；channel=0 为设备级。"),
    ("发现", "先读 count/ID 列表，再读 device_desc/channel_desc；业务不假设设备能力。"),
    ("电机", "角度/行程是两种设备类型；descriptor 的 control_modes 决定支持哪些运动。"),
    ("编码器", "编码器是能力位/通道，不是所有电机都有；无编码器 read_encoder 返回 UNSUPPORTED。"),
    ("电气", "布尔/数值控制用 control_bool/control_numeric；布尔/数值输入用 sensor_*。"),
    ("单位", "单位来自 channel_desc.unit；min/max/step 来自描述符，不能只按数值猜。"),
    ("周期控制", "periodic_start 是执行器动作，不是遥测订阅；周期/次数受 descriptor min/max/max_count 限制。"),
    ("安全", "急停/抱闸应有硬件安全链路；协议控制不能替代安全回路。"),
    ("服务端", "设备必须拒绝不支持的 channel/kind/mode，返回 UNSUPPORTED 或 STATE。"),
]
r = 3
for name, desc in notes:
    cell = ws4.cell(row=r, column=1, value=name)
    cell.font = BOLD_FONT
    cell.fill = fill(P0_FILL)
    cell.border = BORDER
    cell.alignment = LEFT_TOP
    cell = ws4.cell(row=r, column=2, value=desc)
    cell.font = BODY_FONT
    cell.border = BORDER
    cell.alignment = LEFT_TOP
    ws4.row_dimensions[r].height = 36
    r += 1

for sheet in wb.worksheets:
    sheet.oddFooter.center.text = "SDK v0.8.0 ｜ OTL/1 v0.7 草案 ｜ 设备控制"
    sheet.oddFooter.right.text = "第 &P 页 / 共 &N 页"
    sheet.oddFooter.center.size = 8
    sheet.oddFooter.right.size = 8
    sheet.oddFooter.center.color = "808080"
    sheet.oddFooter.right.color = "808080"

wb.save(OUT)
print("saved", OUT)

# PSDK 业务功能与 OTL 协议补充（草案）

参考实现：`I:\Code\Payload-SDK-OptA7S\samples\sample_c\platform\linux\manifold3`

适用：SDK v0.8.0；协议草案 OTL/1 v0.7；SDK 已实现本文新增对象（固件升级除外）。

> 状态：已并入 OTL/1 v0.7，SDK 已实现（固件升级 TBD）。本文只提取 PSDK 业务层**可复用的共性能力**；
> DJI PSDK 的 API、枚举和控件不作为 OTL 协议的一部分。

## 1. 参考代码范围

| 文件/目录 | 业务内容 |
| --- | --- |
| `application/hyper_dji.c` | 飞控订阅、GPS/RTK、姿态、云台角、飞行状态、RGB 保存、手动采集 |
| `application/optdev_dji_lib.c` | PPS/时间、定位、挂载路径、别名、序列号、固件版本、网络 |
| `module_sample/widget/test_widget.c` | 曝光/FPS/增益/binning、采集模式、飞行高度/速度、RGB 保存、图传切换、RGB 对焦/EV、存储/工程管理 |
| `module_sample/xport/test_payload_xport.c` | 云台限位、复位、相对角度摆扫 |
| `module_sample/fc_subscription/test_fc_subscription.c` | GPS 位置/日期/时间/fix、四元数、飞行状态、云台角 |
| `module_sample/positioning` / `time_sync` | RTK 定位、PPS、飞机时间转换 |
| `module_sample/upgrade` | 固件升级状态机 |
| `application/opt_power.c` | 高压申请、关机通知 |
| `custom/libs` | 高光谱/RGB 采集、工程、存储、原始 ring、H.264 |

### 1.1 关键业务行为

- `proj_start(name, lens, flight_height, flight_speed, duration, capture_mode, save_rgb)`：
  工程启动参数包含镜头、飞行高度、飞行速度、采集时长、采集模式和是否同时保存 RGB。
- `hsCam_setOptics(exposure_us, fps, gain, binx, biny)`：曝光、帧率、增益、binning 一起设置。
- `DjiXPort_ResetSync` / `DjiXPort_SetLimitAngleSync` / 相对角度旋转：云台复位、限位和摆扫。
- `DjiFcSubscription_*`：GPS、四元数、飞行状态、云台角等飞控遥测。
- `storage_mode`、工程 next/prev/copy/delete、外部盘删除：工程/介质管理。
- `DjiUpgrade_*`：固件升级状态机；`opt_power`：高压申请和关机准备。

## 2. 覆盖对照

状态说明：

- `已有`：OTL v0.6 基线已覆盖，直接映射；
- `补充`：已作为 v0.7 新增对象/动作；
- `厂商`：产品/平台专用，放厂商扩展，不进入核心；
- `部分补充`：已有对象可覆盖一部分，仍需新增字段/对象。
- `补充（可选）`：仅在设备声明对应能力时使用。
- `待确认`：需要安全或协议评审，暂不固化。
- `不改`：属于上位机 UI 或平台机制，不进入 OTL。

| # | PSDK 业务功能 | 源码位置 | OTL 现状 | 处理 | 建议对象/API |
| --- | --- | --- | --- | --- | --- |
| 1 | 设备序列号/固件版本 | `optdev_dji_lib.c`、`hyper_dji.c` | `0x0:0x12/0x14` | 已有 | 保持 |
| 2 | 设备别名 | `Optdev_setAlias`、`hyper_set_sn_and_alias` | 无 | 补充 | `0x0:0x20 alias` |
| 3 | 存储挂载路径 | `Optdev_mountDevice/GetMountPath` | 容量/状态有，路径无 | 补充 | `0x0:0x21 mount_path` |
| 4 | WiFi/IP 信息 | `Optdev_getWifiInfo` | 链路状态部分覆盖 | 厂商 | 设备文档/厂商对象 |
| 5 | PPS/飞机时间同步 | `Optdev_initCoreTimePosition`、`time_sync` | `time.set/probe`、`time_now` | 部分补充 | `0x6:0x0A time_sync_status` |
| 6 | RTK/GNSS 位置 | `positioning`、`Optdev_getHistoryPosition` | `metadata_inject` 只解决主机→设备 | 补充 | `0x6:0x07 position` |
| 7 | GPS 时间/日期/fix | `fcGpsTime/Date/Detail` | 时间/元数据部分覆盖 | 补充 | `position.fix_type`、`time_sync_status` |
| 8 | 飞行状态/显示模式 | `fcFlightStatus/Displaymode` | 无 | 补充 | `0x6:0x09 flight_status` |
| 9 | 四元数/飞机姿态 | `fcQuaternion` | 无 | 补充 | `0x6:0x08 attitude` |
| 10 | 云台角/系统状态 | `fcGimbleAngle`、`xport` | `0x9` 预留 | 补充 | `0x9:0x01 gimbal_state` |
| 11 | 云台限位/复位/模式 | `DjiXPort_*Limit*`、`ResetSync` | `0x9` 预留 | 补充 | `0x9:0x02 limits`、`0x9:0x11 reset` |
| 12 | 云台摆扫 | xport 相对角度旋转 | 无 | 补充 | `0x9:0x12..0x14` |
| 13 | 曝光/FPS/增益/binning | `hsCam_setOptics`、widget | `0x2:0x01..0x04`；FPS 可用 `line_period_us` 或新增帧率 | 已有/补充 | 行周期保持；帧率用 `0x2:0x0F` |
| 14 | 手动对焦 | widget `Ind_FOC`、`boot_rgb` | `0x2:0x0A focus_position` | 已有 | 保持 |
| 15 | 自动对焦 | widget `Ind_RGBFC`、boot | 无 | 补充 | `ACTION 0x2:0x0B autofocus` |
| 16 | RGB 对焦/EV | widget `Ind_RGBFC/RGBEV` | 无 | 补充（可选） | `0x2:0x0C/0x0D` |
| 17 | 镜头焦距 | `proj.lens_mm`、`proj_start` | 无 | 补充（可选） | `0x2:0x0E lens_focal_mm` |
| 18 | 采集模式/时长/飞行高度/速度 | `proj_start`、widget | start 只有 mode/name；高度有 `0x6:0x04 altitude_ref_m` | 补充 | `0x3:0x12 capture_profile`；高度复用 `0x6:0x04` |
| 19 | 开始/停止采集 | `proj_start/proj_stop` | `0x3:0x01/0x02` | 已有 | 保持 |
| 20 | 手动触发采集 | `manualLaunch` | `0x3:0x06 trigger` | 已有 | 保持 |
| 21 | 同时保存 RGB | `is_saveRgb`、`hyper_camRgb_write_withExif` | 无 | 补充 | `capture_profile.flags.bit0` |
| 22 | 三路图传 HS/RGB/瀑布 | `proj_sendCamHs/Rgb/Waterfall` | `0x7:0x02 preview_source` 0/1/2 | 已有 | 保持 |
| 23 | H.264 分辨率/FPS/GOP/码率 | 编码器/`preview_profile` | `0x7:0x04 preview_profiles` | 已有 | 保持；设备可声明 profile |
| 24 | RGB JPEG 保存 | `hyper_camRgb_write_withExif` | 会话/文件对象有 | 部分补充 | `file_entry.kind=5 RGB JPEG` |
| 25 | 高光谱原始保存 | ring 写线程 | `file_entry.kind=0` | 已有 | 保持 |
| 26 | 容量/格式化 | `storage` | `0x5:0x01..0x06` | 已有 | 保持 |
| 27 | 存储模式/外部盘 | widget `Ind_STRG`、`storage_mode` | 无 | 补充（可选） | `0x5:0x08 storage_target` |
| 28 | 工程 next/prev/copy/delete | widget `Ind_NEXT/PRVS/COPY/DELET` | 列表/删除有，复制无 | 部分补充 | `0x8:0x10 copy`、`0x8:0x11 progress`；next/prev 由主机选择 |
| 29 | 固件升级 | `upgrade` | 能力位 22 预留，无对象 | 待确认 | 需独立安全设计，暂不固化 |
| 30 | 高压申请/关机 | `opt_power.c` | 无 | 补充（可选） | `0xA:0x04..0x09` |
| 31 | CPU 温度/频率 | `cpu_monitor` | 无 | 补充（可选） | `0xA:0x06..0x08` |
| 32 | 光谱曲线/竖线、瀑布颜色 | widget/boot | 无 | 厂商 | `0x2:0x80+` 厂商参数 |
| 33 | PSDK Widget UI | `test_widget.c` | 无 | 不改 | 上位机/平台 UI |
| 34 | 行周期/帧率时序 | `hsCam_setOptics` 的 fps、编码 FPS | `line_period_us` 有，帧率/时序模式无 | 补充 | `0x2:0x0F frame_rate`、`0x2:0x13 timing_mode` |
| 35 | 自动曝光 | 新需求，PSDK 样例无完整 AE | 无 | 补充 | `0x2:0x10..0x12` |

## 3. 新增对象

地址和布局已并入 OTL/1 v0.7 附录 E；未列出的对象保持 v0.6 基线不变。

| 地址 | 名称 | 访问 | 数据 | 说明 |
| --- | --- | --- | --- | --- |
| `0x0:0x20` | alias | RW | string，≤64 B | 设备别名，UTF-8 |
| `0x0:0x21` | mount_path | R | string，≤128 B | 当前数据盘挂载路径 |
| `0x2:0x0B` | autofocus | ACTION | `mode(u8), roi(8B), timeout_ms(u16)` | 自动对焦；完成事件 `0x0B20` |
| `0x2:0x0C` | rgb_focus | RW | i32 | RGB 副相机对焦刻度，设备定义 |
| `0x2:0x0D` | rgb_ev_x10 | RW | i16 | RGB 曝光补偿 ×10 |
| `0x2:0x0E` | lens_focal_mm | RW | f32 | 镜头焦距，mm；0=设备默认 |
| `0x2:0x0F` | frame_rate_x100 | RW | u32 | 帧率 ×100（0.01 fps） |
| `0x2:0x10` | auto_exposure | RW | 28 B，见 §4 | 自动曝光配置 |
| `0x2:0x11` | auto_exposure_state | R | 16 B，见 §4 | 自动曝光状态 |
| `0x2:0x12` | auto_exposure_once | ACTION | `timeout_ms(u16)` | 单次自动曝光 |
| `0x2:0x13` | timing_mode | RW | u8（0 行/1 帧/2 独立） | 行周期/帧率主参数 |
| `0x3:0x12` | capture_profile | RW | 16 B，见 §4 | 采集模式/时长/速度/保存 RGB；高度用 `0x6:0x04` |
| `0x5:0x08` | storage_target | RW | u8 | 0 内部、1 外部、2 自动、3 厂商 |
| `0x6:0x07` | position | R | 40 B，见 §4 | RTK/GNSS 位置 |
| `0x6:0x08` | attitude | R | 32 B，见 §4 | 飞机四元数/欧拉角 |
| `0x6:0x09` | flight_status | R | 24 B，见 §4 | 飞行状态/高度/速度 |
| `0x6:0x0A` | time_sync_status | R | 24 B，见 §4 | 时间源/PPS/不确定度 |
| `0x9:0x01` | gimbal_state | R | 28 B，见 §4 | 云台模式/姿态/复位状态 |
| `0x9:0x02` | gimbal_limits | R | 28 B，见 §4 | 三轴限位 |
| `0x9:0x10` | gimbal_control | ACTION | 20 B，见 §4 | 绝对/相对/速度控制 |
| `0x9:0x11` | gimbal_reset | ACTION | `mode(u8)` | 复位 |
| `0x9:0x12` | gimbal_sweep_start | ACTION | 12 B，见 §4 | 云台摆扫 |
| `0x9:0x13` | gimbal_sweep_stop | ACTION | 无 | 停止摆扫 |
| `0x9:0x14` | gimbal_sweep_status | R | 20 B，见 §4 | 摆扫状态 |
| `0x8:0x10` | session_copy | ACTION | `src(u32), dst_len(u8), dst, confirm(u32)` | 工程复制，返回 job_id |
| `0x8:0x11` | copy_progress | R | 28 B，见 §4 | 参数 `job_id(u32)` |
| `0xA:0x04` | input_voltage_mv | R | u32 | 输入电压，mV |
| `0xA:0x05` | input_current_ma | R | u32 | 输入电流，mA |
| `0xA:0x06` | board_temp_c_x10 | R | i16 | 板温 ×10，℃ |
| `0xA:0x07` | cpu_temp_c_x10 | R | i16 | CPU 温度 ×10，℃ |
| `0xA:0x08` | cpu_freq_mhz | R | u16 | CPU 频率，MHz |
| `0xA:0x09` | shutdown | ACTION | `mode(u8)` | 0 正常关机、1 立即；需安全确认 |
| `0xA:0x10` | firmware_update | ACTION | TBD | 固件升级，安全/分片待设计 |
| `0xA:0x11` | firmware_progress | R | `job_id(u32)` → 16 B | 状态/进度/错误 |

### 3.1 能力位

- `capability_bitmap.bit28`：支持自动对焦（bit25 已改为授权状态查询）。
- `capability_bitmap.bit26`：支持自动曝光。
- `capability_bitmap.bit27`：支持行/帧时序模式选择。
- `capability_bitmap.bit16`：云台控制（已有位，v0.6 预留）。
- `capability_bitmap.bit22`：固件更新（已有位，实现前保持 0）。
- PPS/定位/飞行状态不单独占能力位，按 `0x6:0x07..0x0A` 描述符是否存在判断。
- 电源/CPU 监控为可选对象，设备未实现时返回 `UNSUPPORTED`。

## 4. 数据布局

以下均为小端、紧凑拼接、无对齐填充；字段顺序固定，新增字段只能追加。

### 4.1 capture_profile（16 B）

```text
scan_mode(1) | scan_axis(1) | flags(1) | reserved(1)
| scan_half_angle_deg(2) | duration_s(4)
| flight_speed_dm_s(2) | lens_focal_mm(2) | reserved2(2)
```

- `scan_mode`：0 推扫、1 摆扫 pitch、2 摆扫 roll、3 自由/连续、4 悬停、5 厂商定义。
- `scan_axis`：0 pitch、1 roll；非摆扫填 0。
- `flags`：bit0 同时保存 RGB、bit1 自动飞行速度、bit2 自动采集时长、bit3 连续采集。
- `duration_s=0`：直到 stop；设备可限制最大值。
- 飞行高度不在此结构重复，使用 `0x6:0x04 altitude_ref_m`。
- `flight_speed_dm_s`：0.1 m/s；0=自动/不指定。
- `lens_focal_mm`：0=设备默认；设备不支持时返回 `UNSUPPORTED`。

### 4.2 position（40 B）

```text
fix_type(1) | flags(1) | satellites(1) | reserved(1)
| latitude_deg(f64) | longitude_deg(f64)
| altitude_m(f32) | hdop(f32) | utc_ns(u64) | age_ms(2) | reserved2(2)
```

- `fix_type`：0 无定位、1 2D、2 3D、3 RTK float、4 RTK fixed、5 仅时间。
- `flags`：bit0 有效、bit1 RTK、bit2 差分。
- 经纬度单位度；高度米；`age_ms` 为数据年龄。

### 4.3 attitude（32 B）

```text
q0(f32) | q1(f32) | q2(f32) | q3(f32)
| roll_deg(f32) | pitch_deg(f32) | yaw_deg(f32)
| flags(1) | reserved(3)
```

- 四元数顺序 `q0(w), q1(x), q2(y), q3(z)`。
- `flags`：bit0 四元数有效、bit1 欧拉角有效。

### 4.4 flight_status（24 B）

```text
flight_status(1) | display_mode(1) | reserved(2)
| height_m(f32) | speed_mps(f32) | vertical_speed_mps(f32)
| utc_ns(u64)
```

- `flight_status`：0 地面停机、1 地面转桨、2 空中。
- `display_mode`：设备/飞控定义，0 表示未知。

### 4.5 time_sync_status（24 B）

```text
source(1) | pps_state(1) | flags(2)
| last_pps_age_ms(4) | uncertainty_ns(4)
| utc_ns(8) | reserved(4)
```

- `source`：0 无、1 GPS、2 PPS、3 PTP、4 主机。
- `pps_state`：0 无、1 锁定、2 丢失。
- `flags`：bit0 时间有效、bit1 PPS 有效、bit2 UTC 有效。

### 4.6 gimbal_state（28 B）

```text
mode(1) | mounted_upward(1) | reset_state(1) | fault(1)
| pitch_deg(f32) | roll_deg(f32) | yaw_deg(f32)
| utc_ns(u64) | flags(4)
```

- `mode`：0 关闭、1 跟随、2 锁定、3 自由、4 摆扫。
- `reset_state`：0 空闲、1 复位中、2 完成、3 失败。
- `fault`：位图，设备定义；bit0 过温、bit1 堵转、bit2 限位。

### 4.7 gimbal_limits（28 B）

```text
pitch_min(f32) | pitch_max(f32)
| roll_min(f32) | roll_max(f32)
| yaw_min(f32) | yaw_max(f32)
| flags(u32)
```

- 角度单位度；`flags` bit0 限位有效、bit1 支持连续旋转。

### 4.8 gimbal_control（20 B）

```text
mode(1) | axis_mask(1) | reserved(2)
| pitch_deg(f32) | roll_deg(f32) | yaw_deg(f32)
| duration_ms(2) | reserved2(2)
```

- `mode`：0 绝对、1 相对、2 速度。
- `axis_mask`：bit0 pitch、bit1 roll、bit2 yaw。
- `duration_ms`：0=设备默认。

### 4.9 gimbal_sweep_start（12 B）

```text
axis(1) | reserved(1) | half_angle_deg(2)
| period_ms(4) | speed_dps(2) | count(2)
```

- `axis`：0 pitch、1 roll。
- `half_angle_deg`：± 半角；范围由云台限位决定。
- `count=0`：无限，需设备支持。

### 4.10 gimbal_sweep_status（20 B）

```text
job_id(u32) | period_ms(u32) | count_total(u16) | count_done(u16)
| current_angle_deg(f32) | state(1) | reserved(3)
```

- `state`：0 空闲、1 运行、2 完成、3 故障。

### 4.11 copy_progress（28 B）

```text
job_id(u32) | state(1) | percent(1) | reserved(2)
| eta_s(u32) | bytes_done(u64) | bytes_total(u64)
```

### 4.12 firmware_progress（16 B）

```text
state(1) | percent(1) | reserved(2)
| bytes_done(u32) | bytes_total(u32) | error(u32)
```

固件传输/签名方式未定；在安全方案确认前，设备应保持能力位 22=0，主机不得调用。

### 4.13 auto_exposure（28 B）

```text
enable(1) | mode(1) | metering(1) | flags(1)
| target_luma(2) | roi(8)
| min_exposure_us(4) | max_exposure_us(4)
| max_gain_x100(2) | speed(1) | reserved(3)
```

- `mode`：0 关闭、1 连续、2 单次。
- `metering`：0 平均、1 中央、2 点测、3 ROI。
- `flags`：bit0 冻结、bit1 高光优先、bit2 ROI 有效。
- `target_luma`：0..1000，对应 0..100.0%。
- `speed`：0 慢、1 正常、2 快。
- `exposure_us` 写操作在 AE 使能时应返回 `STATE`；先关闭 AE。

### 4.14 auto_exposure_state（16 B）

```text
state(1) | flags(1) | reserved(2)
| applied_exposure_us(4) | applied_gain_x100(2)
| current_luma(2) | target_luma(2) | reserved2(2)
```

- `state`：0 空闲、1 收敛中、2 锁定、3 失败。
- `flags`：bit0 已收敛、bit1 达到曝光上限、bit2 达到增益上限。

### 4.15 行周期与帧率

- `line_period_us`（0x2:0x02）是行周期；`frame_rate_x100`（0x2:0x0F）是帧率 ×100。
- `timing_mode`（0x2:0x13）：
  - 0 行时序：`line_period_us` 为主，帧率只读/推导；
  - 1 帧时序：`frame_rate_x100` 为主，行周期只读/推导；
  - 2 独立：两者都可写，设备校验一致性。
- 不支持的组合返回 `UNSUPPORTED` 或 `STATE`，不得静默截断。

## 5. SDK API

| 功能 | 建议 C ABI | C++ / Python | 输入 | 输出 |
| --- | --- | --- | --- | --- |
| 设备别名 | `otl_client_get_device_alias` / `otl_client_set_device_alias` | `get_device_alias` / `set_device_alias` | string | string / result |
| 挂载路径 | `otl_client_get_mount_path` | `get_mount_path` | 无 | string |
| 行周期 | `otl_client_get_line_period_us` / `otl_client_set_line_period_us` | 同名 | u32 us | u32 / result |
| 帧率 | `otl_client_get_frame_rate_x100` / `otl_client_set_frame_rate_x100` | 同名 | u32 0.01fps | u32 / result |
| 时序模式 | `otl_client_get_timing_mode` / `otl_client_set_timing_mode` | 同名 | u8 | u8 / result |
| 自动曝光 | `otl_client_get_auto_exposure` / `otl_client_set_auto_exposure` | 同名 | 28 B struct | struct / result |
| AE 状态 | `otl_client_get_auto_exposure_state` | `get_auto_exposure_state` | 无 | 16 B struct |
| 单次 AE | `otl_client_auto_exposure_once` | `auto_exposure_once` | timeout_ms | result |
| 自动对焦 | `otl_client_autofocus` | `autofocus` | mode/roi/timeout | job/position/score |
| RGB 对焦/EV | `otl_client_get_rgb_focus` / `otl_client_set_rgb_focus`；`otl_client_get_rgb_ev` / `otl_client_set_rgb_ev` | 同名 | i32/i16 | 值 / result |
| 镜头焦距 | `otl_client_get_lens_focal_mm` / `otl_client_set_lens_focal_mm` | 同名 | f32 | f32 / result |
| 采集配置 | `otl_client_get_capture_profile` / `otl_client_set_capture_profile` | 同名 | 16 B struct | struct / result |
| 位置 | `otl_client_get_position` | `get_position` | 无 | 40 B struct |
| 姿态 | `otl_client_get_attitude` | `get_attitude` | 无 | 32 B struct |
| 飞行状态 | `otl_client_get_flight_status` | `get_flight_status` | 无 | 24 B struct |
| 时间同步 | `otl_client_get_time_sync_status` | `get_time_sync_status` | 无 | 24 B struct |
| 云台状态/限位 | `otl_client_get_gimbal_state` / `otl_client_get_gimbal_limits` | 同名 | 无 | struct |
| 云台控制 | `otl_client_gimbal_control` | `gimbal_control` | 20 B args | result |
| 云台复位 | `otl_client_gimbal_reset` | `gimbal_reset` | mode | result |
| 云台摆扫 | `otl_client_gimbal_sweep_start` / `otl_client_gimbal_sweep_stop` / `otl_client_get_gimbal_sweep_status` | 同名 | 12 B / 无 / 无 | job/status |
| 工程复制 | `otl_client_copy_session` | `copy_session` | src/dst/confirm | job_id |
| 复制进度 | `otl_client_get_copy_progress` | `get_copy_progress` | job_id | 28 B struct |
| 存储目标 | `otl_client_get_storage_target` / `otl_client_set_storage_target` | 同名 | u8 | u8 / result |
| 电源状态 | `otl_client_get_power_status` | `get_power_status` | 无 | voltage/current/temp |
| CPU 状态 | `otl_client_get_cpu_status` | `get_cpu_status` | 无 | temp/freq |
| 关机 | `otl_client_shutdown` | `shutdown` | mode | result |
| 固件升级 | TBD | TBD | TBD | TBD |

## 6. 兼容性与实施建议

- 新增对象/动作不改变 v0.6 基线帧格式、对象地址语义和状态机；属于 v0.7。
- 设备未实现的对象必须不出现在字典中，或返回 `UNSUPPORTED`；主机按能力/描述符隐藏入口。
- `capture_profile`、云台和定位对象依赖具体硬件；设备文档需声明取值范围和坐标定义。
- PSDK 的 `next/prev project` 是 UI 导航，OTL 由主机读取会话列表后选择，不新增协议对象。
- 瀑布颜色、光谱曲线/竖线、PSDK Widget 布局属于产品/平台差异，保留在厂商参数区。
- 固件升级涉及签名、回滚、断电保护，必须单独做安全设计，不能直接照搬 PSDK 状态机。
- 电源高压申请是平台电气特性，OTL 只暴露电压/电流/温度/关机请求，不定义硬件引脚。

## 7. 待确认

1. `capture_profile` 的 `scan_mode` 枚举是否按本表固定，还是由设备类型声明。
2. `position` 使用 WGS84 经纬度还是本地坐标；高光谱 GSD 需要明确的参考。
3. 云台角是 joint 还是 Euler；pitch/roll/yaw 的零点和方向需统一。
4. 固件升级是否复用 BP/文件传输，还是新增流式对象。
5. PPS/时间源是否允许主机注入；当前 `time.set` 在 MAINTENANCE 下的行为仍未明确。
6. `storage_target` 的内部/外部枚举是否所有设备一致。

---

相关文档：

- [OTL/1 协议](otl-protocol.md)
- [PSDK 业务补充 Excel](PSDK_BUSINESS_SUPPLEMENT.xlsx)
- [业务 API 命名与输入输出](../../sdk/docs/API命名规范.md)
- [设备控制抽象](../../sdk/docs/设备控制模型.md)

# OTL SDK 扩展对象 API

适用：SDK v0.8.0 的 **v0.7 扩展对象实现**。SDK 保持 v0.6 基线兼容，实现 v0.7 附录 E 的对象；
设备未声明的对象仍返回 `UNSUPPORTED`，调用方应按协议描述符/能力隐藏入口。

## 0. 标准业务 API 优先

当前设备对象均有 typed API；`otl_client_read/write/action` 仅作为未声明对象或调试兜底。

| 业务 | C++ / C ABI / Python |
| --- | --- |
| 身份字符串 | `get_vendor_name` / `get_product_name` / `get_serial_string` |
| 曝光 | `get_exposure_us` / `set_exposure_us` |
| 设备状态 | `get_device_state` |
| 开始采集 | `start_acquisition(mode, name)` |
| 停止/中断 | `stop_acquisition` / `abort_acquisition` |
| 任务状态 | `get_active_task` |
| 串口/链路配置 | `get/set_cp_link_select`、`get/set_serial_port/baud/format`、`reset` |
| 存储 | `get_total_bytes`、`get_free_bytes`、`estimate_space`、`format_storage`、`get_format_progress` |
| 时间 | `get_time_now`、`set_time` |
| 预览 | `get/set_preview_source`、`get_preview_uri`、`preview_start/stop` |
| 会话/能力 | `delete_session`、`calibrate`、`get_capability_bitmap`、`get_limits` |

这些方法内部完成对象地址、长度、小端编码和 `RESULT` 检查；业务代码不应再拼 `0x2:0x01` 或字节数组。

## 1. 已实现范围

| 功能 | 协议地址 | C++ | C ABI | Python |
| --- | --- | --- | --- | --- |
| 对象字典 | `0x1:0x04` | `get_dictionary` | 同名 | 同名 |
| 单条描述符 | `0x1:0x05` | `get_descriptor` | 同名 | 同名 || 会话列表/描述 | `0x8:0x01/02` | `list_sessions`、`describe_session` | 同名 | 同名 |
| 文件列表 | `0x8:0x03` | `list_files` | 同名 | 同名 |
| 文件范围读取 | `0x8:0x04` | `read_file` | 同名 | 同名 |
| 预览源/状态/档位 | `0x7:0x01/03/04` | `get_preview_sources`、`get_preview_state`、`get_preview_profiles` | 同名 | 同名 |
| 设备别名 | `0x0:0x20` | `get/set_device_alias` | `otl_client_get/set_device_alias` | `get/set_device_alias` |
| 挂载路径 | `0x0:0x21` | `get_mount_path` | `otl_client_get_mount_path` | `get_mount_path` |
| 行周期 | `0x2:0x02` | `get/set_line_period_us` | 同名 | 同名 |
| 帧率 | `0x2:0x0F` | `get/set_frame_rate_x100` | 同名 | 同名 |
| 时序模式 | `0x2:0x13` | `get/set_timing_mode` | 同名 | 同名 |
| 自动曝光配置 | `0x2:0x10` | `get/set_auto_exposure` | 同名 | 同名 |
| AE 状态 | `0x2:0x11` | `get_auto_exposure_state` | 同名 | 同名 |
| 单次 AE | `0x2:0x12` | `auto_exposure_once` | 同名 | 同名 |
| 自动对焦 | `0x2:0x0B` | `autofocus` | 同名 | 同名 |
| 采集配置 | `0x3:0x12` | `get/set_capture_profile` | 同名 | 同名；设备已支持，`duration_s=0` 不限时，默认 1800；`flags.bit2` 表示已显式设定 |
| 位置 | `0x6:0x07` | `get_position` | 同名 | 同名 |
| 姿态 | `0x6:0x08` | `get_attitude` | 同名 | 同名 |
| 飞行状态 | `0x6:0x09` | `get_flight_status` | 同名 | 同名 |
| 时间同步 | `0x6:0x0A` | `get_time_sync_status` | 同名 | 同名 |
| RGB 对焦/EV/焦距 | `0x2:0x0C..0E` | `get/set_rgb_focus`、`get/set_rgb_ev_x10`、`get/set_lens_focal_mm` | 同名 | 同名 |
| 存储目标 | `0x5:0x08` | `get/set_storage_target` | 同名 | 同名 |
| 云台状态/限位 | `0x9:0x01..02` | `get_gimbal_state`、`get_gimbal_limits` | 同名 | 同名 |
| 云台控制/复位 | `0x9:0x10..11` | `gimbal_control`、`gimbal_reset` | 同名 | 同名 |
| 云台摆扫 | `0x9:0x12..14` | `gimbal_sweep_start/stop`、`get_gimbal_sweep_status` | 同名 | 同名 |
| 工程复制 | `0x8:0x10..11` | `copy_session`、`get_copy_progress` | 同名 | 同名 |
| 电源/CPU/关机 | `0xA:0x04..09` | `get_power_status`、`get_cpu_status`、`shutdown` | 同名 | 同名 |
| 设备发现/描述符 | `0xB:0x01..05` | `get_device_count`、`list_device_ids`、`get_device_descriptor`、`list_channel_ids`、`get_channel_descriptor` | 同名 | 同名 |
| 电气控制/传感器 | `0xB:0x10/11/20/21` | `control_bool/numeric`、`read_sensor_bool/numeric` | 同名 | 同名 |
| 电机/编码器 | `0xB:0x12..16/22` | `move_angle/travel`、`home_motor`、`stop_motor`、`get_motor_status`、`read_encoder` | 同名 | 同名 |
| 周期控制 | `0xB:0x30..32` | `start_periodic/stop`、`get_periodic_status` | 同名 | 同名 |
| 设备状态 | `0xB:0x23` | `get_device_status` | 同名 | 同名 |

## 1.1 常用参数与设备信息（typed）

| 功能 | 协议地址 | C++ | C ABI | Python |
| --- | --- | --- | --- | --- |
| 光学参数 | `0x2:0x20` | `get/set_optics_config` | `otl_client_get/set_optics_config` | 同名 |
| 像素合并 | `0x2:0x04` | `get/set_binning` | `otl_client_get/set_binning` | 同名 |
| 触发/输出模式 | `0x2:0x07/08` | `get/set_trigger_mode`、`get/set_output_mode` | 同名 | 同名 |
| 高度基准 | `0x6:0x04` | `get/set_altitude_reference` | 同名 | 同名 |
| 日志等级 | `0xA:0x01` | `get/set_log_level` | 同名 | 同名 |
| 传感器序列号 | `0x0:0x32` | `get_sensor_serial` | `otl_client_get_sensor_serial` | 同名 |
| 设备/固件信息 | `0x0:0x02/04/13/19`、`0x1:0x02` | `get_device_type`、`get_uptime_ms`、`get_hardware_version`、`get_capabilities_hash`、`get_conformance_level` | 同名 | 同名 |
| 存储健康/错误快照 | `0x5:0x03`、`0x4:0x03` | `get_storage_health`、`get_error_last` | 同名 | 同名；错误为 `ErrorRecord` 20 B |

当前设备对象均已封装；`read/write/request` 仅用于未声明对象或调试。

## 2. 时序语义

- `line_period_us`：行周期，单位 us。
- `frame_rate_x100`：帧率 ×100。
- `timing_mode`：
  - `0` 行时序：`line_period_us` 为主，帧率只读/推导；
  - `1` 帧时序：`frame_rate_x100` 为主，行周期只读/推导；
  - `2` 独立：两者均可写，设备负责校验一致性。
- 不支持的组合返回 `UNSUPPORTED` 或 `STATE`，SDK 不静默改值。

## 3. 自动曝光

```cpp
otl::objects::AutoExposure ae;
ae.enable = 1;
ae.mode = 1;          // 连续
ae.metering = 3;      // ROI
ae.target_luma = 600; // 60.0%
ae.roi = {10, 20, 300, 200};
ae.min_exposure_us = 100;
ae.max_exposure_us = 8000;

client.set_auto_exposure(ae);
otl::objects::AutoExposureState state = client.get_auto_exposure_state();
```

- `auto_exposure.enable=1` 时直接写 `exposure_us` 应返回 `STATE`；先关闭 AE。
- `mode=2` 或 `auto_exposure_once()` 执行单次 AE。
- `AutoExposureState` 返回实际曝光、增益、当前亮度、目标亮度和收敛状态。

## 4. 自动对焦

```cpp
otl::objects::Roi roi{0, 0, 0, 0};  // 全画面
otl::objects::FocusResult result = client.autofocus(0, roi, 500);
```

- `mode=0` 单次；`mode=1` 连续（设备可选）。
- 异步设备返回 `ACCEPTED`，完成事件为 `0x0B20`。
- 设备不支持时返回 `UNSUPPORTED`。

### 5.1 云台、工程复制和电源

```cpp
otl::objects::GimbalControl gimbal;
gimbal.mode = 0;          // GimbalControl.mode：0 绝对/1 相对/2 速度（不是 GimbalState.mode）
gimbal.axis_mask = 0x07;  // pitch/roll/yaw
gimbal.pitch_deg = 10.0f;
gimbal.yaw_deg = 45.0f;
client.gimbal_control(gimbal);

otl::objects::GimbalSweepStart sweep;
sweep.axis = 0;
sweep.half_angle_deg = 20;
sweep.period_ms = 2000;
client.gimbal_sweep_start(sweep);

const std::uint32_t job =
    client.copy_session(0x0000A001, "copy_01", 0x4F544C21);
const auto progress = client.get_copy_progress(job);
const auto power = client.get_power_status();
const auto cpu = client.get_cpu_status();
```

- 云台控制/复位返回 `ACCEPTED` 或 `OK`；摆扫状态由 `0x9:0x14` 读取。
- 工程复制确认令牌为 `0x4F544C21`，进度按 `job_id` 查询。
- 电源/CPU 是多个标量对象的组合读取；`shutdown` 只发请求，设备必须自行完成安全关机。

### 5.2 通用设备控制（`GRP=0xB`）

```cpp
const std::uint32_t motor = otl::device::make_uid(1, 1, 1);  // node=1, device=1, ch=1
const auto count = client.get_device_count();
const auto ids = client.list_device_ids();
const auto desc = client.get_device_descriptor(1);
const auto channels = client.list_channel_ids(1);
const auto axis = client.get_channel_descriptor(motor);

client.move_angle(motor, 90.0f, 30.0f, 60.0f, 0);
const auto status = client.get_motor_status(motor);
const auto encoder = client.read_encoder(otl::device::make_uid(1, 1, 2));

otl::device::PeriodicStart periodic;
periodic.profile = otl::device::kPeriodicSweep;
periodic.period_ms = 2000;
periodic.p1 = -20.0f;
periodic.p2 = 20.0f;
client.start_periodic(motor, periodic);
```

- 先读 `device_count`、设备描述符和通道描述符，再按 `kind/access/unit/min/max` 决定控制方式。
- `device_uid = NODE(8) | DEVICE_ID(16) | CHANNEL(8)`；`make_uid`/`otl_device_uid` 生成。
- 电机、电气、传感器共用 ID 路径，不绑定 GPIO/寄存器。
- 周期控制是执行器动作，不是遥测订阅。

## 5. C ABI 示例

```c
otl_auto_exposure_t ae = {0};
ae.enable = 1;
ae.mode = 1;
ae.target_luma = 600;
uint8_t result = 0;
if (otl_client_set_auto_exposure(client, &ae, &result) < 0) {
  /* otl_last_error() */
}
```

新增 C 结构体均使用 `#pragma pack(1)`，与协议紧凑布局一致：

- `otl_auto_exposure_t` 28 B
- `otl_auto_exposure_state_t` 16 B
- `otl_capture_profile_t` 16 B
- `otl_focus_result_t` 16 B
- `otl_position_t` 40 B
- `otl_attitude_t` 32 B
- `otl_flight_status_t` 24 B
- `otl_time_sync_status_t` 24 B
- `otl_gimbal_state_t` 28 B
- `otl_gimbal_limits_t` 28 B
- `otl_gimbal_control_t` 20 B
- `otl_gimbal_sweep_start_t` 12 B
- `otl_gimbal_sweep_status_t` 20 B
- `otl_copy_progress_t` 28 B
- `otl_power_status_t` 12 B
- `otl_cpu_status_t` 4 B
- `otl_device_descriptor_t` 56 B（含 32 B 名称）
- `otl_channel_descriptor_t` 56 B（含 32 B 名称）
- `otl_motor_status_t` 36 B
- `otl_encoder_t` 32 B
- `otl_device_status_t` 16 B
- `otl_periodic_status_t` 24 B
- `otl_periodic_start_t` 25 B

## 6. Python 示例

```python
from otl_sdk import AutoExposure, Client

with Client.loopback() as client:
    client.hello()
    ae = AutoExposure(1, 1, 3, 4, 600, (10, 20, 300, 200), 100, 8000, 1200, 2)
    client.set_auto_exposure(ae)
    print(client.get_auto_exposure_state())
    print(client.autofocus(0, (0, 0, 0, 0), 500))
```

## 7. 测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/test.ps1
```

新增：

- `sdk/tests/objects_test.cpp`：C++ 相机、遥测、云台、复制、电源和通用设备控制；
- `tests/test_smoke.py::ExtendedObjectsTests`：Python C ABI 路径。

## 8. 调用约定

- Mock 的默认值只用于协议/绑定测试，不代表真实设备能力；
- 真实设备必须按对象字典声明这些对象，未声明时 SDK 返回 `UNSUPPORTED`。

"""ctypes binding for the OTL/1 C++ test SDK.

The shared library is built from ``sdk/``; see ``sdk/README.md``. Set
``OTL_SDK_LIB`` to an explicit library path when it is not under ``sdk/build``.
"""

from __future__ import annotations

import ctypes
from enum import IntEnum
import struct
import os
import sys
from dataclasses import dataclass
from pathlib import Path

__all__ = [
    "ActiveTask",
    "Descriptor",
    "Dictionary",
    "SessionEntry",
    "FileEntry",
    "PreviewSource",
    "PreviewState",
    "PreviewProfile",
    "AutoExposure",
    "AutoExposureState",
    "Attitude",
    "CaptureProfile",
    "OpticsConfig",
    "Binning",
    "ErrorRecord",
    "CopyProgress",
    "CpuStatus",
    "DeviceDescriptor",
    "DeviceStatus",
    "Encoder",
    "MotorStatus",
    "PeriodicStart",
    "PeriodicStatus",
    "ChannelDescriptor",
    "Client",
    "Discovery",
    "Event",
    "HuafeiClient",
    "HuafeiHeartbeat",
    "FlightStatus",
    "FocusResult",
    "FormatProgress",
    "Limits",
    "LicenseStatus",
    "EVENT_LICENSE_UNLICENSED",
    "EVENT_TASK_FINISHED",
    "FinishReason",
    "finish_reason_name",
    "TimeInfo",
    "GimbalControl",
    "GimbalLimits",
    "GimbalSweepStart",
    "GimbalSweepStatus",
    "GimbalState",
    "Frame",
    "Identity",
    "MockDevice",
    "MockHuafeiDevice",
    "OtlError",
    "Position",
    "PowerStatus",
    "Response",
    "StartResult",
    "architecture",
    "bp_read",
    "pointer_bits",
    "Telemetry",
    "TimeSyncStatus",
    "crc16",
    "crc32c",
    "decode_frame",
    "device_uid",
    "discover",
    "encode_frame",
    "tp_segment",
    "tp_segment_count",
]

__version__ = "0.8.0"
EVENT_LICENSE_UNLICENSED = 0x0A01
EVENT_TASK_FINISHED = 0x0013


class OtlError(RuntimeError):
    """Raised when the native SDK reports an error."""


class _FrameStruct(ctypes.Structure):
    _fields_ = [
        ("id", ctypes.c_uint32),
        ("version", ctypes.c_uint8),
        ("tp_len", ctypes.c_uint8),
        ("tp", ctypes.c_uint8 * 64),
    ]


class _IdentityStruct(ctypes.Structure):
    _fields_ = [
        ("node_id", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("vendor_id", ctypes.c_uint16),
        ("product_id", ctypes.c_uint16),
        ("serial_number", ctypes.c_uint32),
        ("fw_version", ctypes.c_uint32),
        ("protocol_version", ctypes.c_uint16),
        ("dictionary_revision", ctypes.c_uint16),
        ("vendor", ctypes.c_char * 17),
        ("product", ctypes.c_char * 17),
        ("serial", ctypes.c_char * 65),
    ]


class _DiscoveryStruct(ctypes.Structure):
    _fields_ = [
        ("node_id", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("vendor_id", ctypes.c_uint16),
        ("product_id", ctypes.c_uint16),
        ("serial_number", ctypes.c_uint32),
        ("fw_version", ctypes.c_uint32),
        ("protocol_version", ctypes.c_uint16),
        ("dictionary_revision", ctypes.c_uint16),
        ("address", ctypes.c_char * 46),
        ("port", ctypes.c_uint16),
        ("reserved2", ctypes.c_uint16),
    ]


class _HuafeiHeartbeatStruct(ctypes.Structure):
    _fields_ = [
        ("total_mb", ctypes.c_uint32),
        ("free_mb", ctypes.c_uint32),
        ("project_status", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 3),
    ]


class _TelemetryStruct(ctypes.Structure):
    _fields_ = [
        ("seq", ctypes.c_uint16),
        ("flags", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("data_len", ctypes.c_uint16),
        ("data", ctypes.c_uint8 * 256),
    ]


class _EventStruct(ctypes.Structure):
    _fields_ = [
        ("seq", ctypes.c_uint16),
        ("code", ctypes.c_uint16),
        ("event_class", ctypes.c_uint8),
        ("src_grp", ctypes.c_uint8),
        ("src_obj", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("data_len", ctypes.c_uint16),
        ("data", ctypes.c_uint8 * 256),
    ]


class _RoiStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("x0", ctypes.c_uint16),
        ("y0", ctypes.c_uint16),
        ("width", ctypes.c_uint16),
        ("height", ctypes.c_uint16),
    ]


class _AutoExposureStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("enable", ctypes.c_uint8),
        ("mode", ctypes.c_uint8),
        ("metering", ctypes.c_uint8),
        ("flags", ctypes.c_uint8),
        ("target_luma", ctypes.c_uint16),
        ("roi", _RoiStruct),
        ("min_exposure_us", ctypes.c_uint32),
        ("max_exposure_us", ctypes.c_uint32),
        ("max_gain_x100", ctypes.c_uint16),
        ("speed", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 3),
    ]


class _AutoExposureStateStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("state", ctypes.c_uint8),
        ("flags", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
        ("applied_exposure_us", ctypes.c_uint32),
        ("applied_gain_x100", ctypes.c_uint16),
        ("current_luma", ctypes.c_uint16),
        ("target_luma", ctypes.c_uint16),
        ("reserved2", ctypes.c_uint8 * 2),
    ]


class _FocusResultStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("job_id", ctypes.c_uint32),
        ("position", ctypes.c_int32),
        ("score", ctypes.c_float),
        ("result", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 3),
    ]


class _CaptureProfileStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("scan_mode", ctypes.c_uint8),
        ("scan_axis", ctypes.c_uint8),
        ("flags", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("scan_half_angle_deg", ctypes.c_uint16),
        ("duration_s", ctypes.c_uint32),
        ("flight_speed_dm_s", ctypes.c_uint16),
        ("lens_focal_mm", ctypes.c_uint16),
        ("reserved2", ctypes.c_uint16),
    ]


class _PositionStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("fix_type", ctypes.c_uint8),
        ("flags", ctypes.c_uint8),
        ("satellites", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("latitude_deg", ctypes.c_double),
        ("longitude_deg", ctypes.c_double),
        ("altitude_m", ctypes.c_float),
        ("hdop", ctypes.c_float),
        ("utc_ns", ctypes.c_uint64),
        ("age_ms", ctypes.c_uint16),
        ("reserved2", ctypes.c_uint16),
    ]


class _AttitudeStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("q0", ctypes.c_float),
        ("q1", ctypes.c_float),
        ("q2", ctypes.c_float),
        ("q3", ctypes.c_float),
        ("roll_deg", ctypes.c_float),
        ("pitch_deg", ctypes.c_float),
        ("yaw_deg", ctypes.c_float),
        ("flags", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 3),
    ]


class _FlightStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("flight_status", ctypes.c_uint8),
        ("display_mode", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
        ("height_m", ctypes.c_float),
        ("speed_mps", ctypes.c_float),
        ("vertical_speed_mps", ctypes.c_float),
        ("utc_ns", ctypes.c_uint64),
    ]


class _TimeSyncStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("source", ctypes.c_uint8),
        ("pps_state", ctypes.c_uint8),
        ("flags", ctypes.c_uint16),
        ("last_pps_age_ms", ctypes.c_uint32),
        ("uncertainty_ns", ctypes.c_uint32),
        ("utc_ns", ctypes.c_uint64),
        ("reserved", ctypes.c_uint32),
    ]


class _GimbalStateStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("mode", ctypes.c_uint8),
        ("mounted_upward", ctypes.c_uint8),
        ("reset_state", ctypes.c_uint8),
        ("fault", ctypes.c_uint8),
        ("pitch_deg", ctypes.c_float),
        ("roll_deg", ctypes.c_float),
        ("yaw_deg", ctypes.c_float),
        ("utc_ns", ctypes.c_uint64),
        ("flags", ctypes.c_uint32),
    ]


class _GimbalLimitsStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("pitch_min_deg", ctypes.c_float),
        ("pitch_max_deg", ctypes.c_float),
        ("roll_min_deg", ctypes.c_float),
        ("roll_max_deg", ctypes.c_float),
        ("yaw_min_deg", ctypes.c_float),
        ("yaw_max_deg", ctypes.c_float),
        ("flags", ctypes.c_uint32),
    ]


class _GimbalControlStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("mode", ctypes.c_uint8),
        ("axis_mask", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
        ("pitch_deg", ctypes.c_float),
        ("roll_deg", ctypes.c_float),
        ("yaw_deg", ctypes.c_float),
        ("duration_ms", ctypes.c_uint16),
        ("reserved2", ctypes.c_uint16),
    ]


class _GimbalSweepStartStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("axis", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("half_angle_deg", ctypes.c_uint16),
        ("period_ms", ctypes.c_uint32),
        ("speed_dps", ctypes.c_uint16),
        ("count", ctypes.c_uint16),
    ]


class _GimbalSweepStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("job_id", ctypes.c_uint32),
        ("period_ms", ctypes.c_uint32),
        ("count_total", ctypes.c_uint16),
        ("count_done", ctypes.c_uint16),
        ("current_angle_deg", ctypes.c_float),
        ("state", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 3),
    ]


class _CopyProgressStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("job_id", ctypes.c_uint32),
        ("state", ctypes.c_uint8),
        ("percent", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
        ("eta_s", ctypes.c_uint32),
        ("bytes_done", ctypes.c_uint64),
        ("bytes_total", ctypes.c_uint64),
    ]


class _PowerStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("input_voltage_mv", ctypes.c_uint32),
        ("input_current_ma", ctypes.c_uint32),
        ("board_temp_c_x10", ctypes.c_int16),
        ("reserved", ctypes.c_uint16),
    ]


class _CpuStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("cpu_temp_c_x10", ctypes.c_int16),
        ("cpu_freq_mhz", ctypes.c_uint16),
    ]


class _DeviceDescriptorStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("device_id", ctypes.c_uint16),
        ("device_class", ctypes.c_uint8),
        ("device_type", ctypes.c_uint16),
        ("capabilities", ctypes.c_uint32),
        ("control_modes", ctypes.c_uint16),
        ("min_period_ms", ctypes.c_uint32),
        ("max_period_ms", ctypes.c_uint32),
        ("max_period_count", ctypes.c_uint16),
        ("periodic_profiles", ctypes.c_uint8),
        ("channel_count", ctypes.c_uint8),
        ("name_len", ctypes.c_uint8),
        ("name", ctypes.c_char * 32),
    ]


class _ChannelDescriptorStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("channel_id", ctypes.c_uint8),
        ("kind", ctypes.c_uint8),
        ("access", ctypes.c_uint8),
        ("data_type", ctypes.c_uint8),
        ("unit", ctypes.c_uint8),
        ("flags", ctypes.c_uint16),
        ("min", ctypes.c_float),
        ("max", ctypes.c_float),
        ("step", ctypes.c_float),
        ("default_value", ctypes.c_float),
        ("name_len", ctypes.c_uint8),
        ("name", ctypes.c_char * 32),
    ]


class _MotorStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("position", ctypes.c_float),
        ("target", ctypes.c_float),
        ("velocity", ctypes.c_float),
        ("state", ctypes.c_uint8),
        ("limit_flags", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
        ("encoder_count", ctypes.c_int64),
        ("encoder_valid", ctypes.c_uint8),
        ("reserved2", ctypes.c_uint8 * 3),
        ("utc_ns", ctypes.c_uint64),
    ]


class _EncoderStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("count", ctypes.c_int64),
        ("angle_deg", ctypes.c_float),
        ("velocity_dps", ctypes.c_float),
        ("utc_ns", ctypes.c_uint64),
        ("index_valid", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 7),
    ]


class _DeviceStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("state", ctypes.c_uint8),
        ("fault", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
        ("error_code", ctypes.c_uint32),
        ("utc_ns", ctypes.c_uint64),
    ]


class _PeriodicStatusStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("job_id", ctypes.c_uint32),
        ("period_ms", ctypes.c_uint32),
        ("next_in_ms", ctypes.c_uint32),
        ("count_total", ctypes.c_uint16),
        ("count_done", ctypes.c_uint16),
        ("current", ctypes.c_float),
        ("profile", ctypes.c_uint8),
        ("state", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
    ]


class _PeriodicStartStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("profile", ctypes.c_uint8),
        ("period_ms", ctypes.c_uint32),
        ("count", ctypes.c_uint16),
        ("duty_permille", ctypes.c_uint16),
        ("p1", ctypes.c_float),
        ("p2", ctypes.c_float),
        ("speed", ctypes.c_float),
        ("accel", ctypes.c_float),
    ]


class _StartResultStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("task_id", ctypes.c_uint32),
        ("session_id", ctypes.c_uint32),
        ("params_hash", ctypes.c_uint32),
    ]


class _ActiveTaskStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("task_id", ctypes.c_uint32),
        ("session_id", ctypes.c_uint32),
        ("state", ctypes.c_uint8),
        ("started_utc_ns", ctypes.c_uint64),
        ("params_hash", ctypes.c_uint32),
    ]


class _FormatProgressStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("state", ctypes.c_uint8),
        ("percent", ctypes.c_uint8),
        ("eta_s", ctypes.c_uint32),
    ]


class _TimeInfoStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("utc_ns", ctypes.c_uint64),
        ("mono_ns", ctypes.c_uint64),
        ("sync_state", ctypes.c_uint8),
        ("uncertainty_ns", ctypes.c_uint32),
    ]


class _LimitsStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("max_tp_message", ctypes.c_uint32),
        ("max_read_len", ctypes.c_uint32),
        ("max_chunk", ctypes.c_uint16),
        ("max_transfers", ctypes.c_uint8),
        ("max_subscriptions", ctypes.c_uint8),
        ("dedup_window_ms", ctypes.c_uint16),
        ("tp_seg_max", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
    ]

class _LicenseStruct(ctypes.Structure):
    _pack_ = 1
    _fields_ = [
        ("state", ctypes.c_uint8),
        ("flags", ctypes.c_uint8),
        ("detail", ctypes.c_uint16),
        ("expiry_utc", ctypes.c_uint32),
        ("info", ctypes.c_char * 64),
    ]



class FinishReason(IntEnum):
    HOST_STOP = 0
    DURATION = 1
    CAMERA_STOP = 2
    STORAGE_LOW = 3
    ERROR = 4
    ABORT = 5


def finish_reason_name(value: int) -> str | None:
    return {
        0: "host-stop",
        1: "duration",
        2: "camera-stop",
        3: "storage-low",
        4: "error",
        5: "abort",
    }.get(int(value))

@dataclass(frozen=True)
class Frame:
    id: int
    version: int
    tp: bytes


@dataclass(frozen=True)
class Identity:
    node_id: int
    vendor_id: int
    product_id: int
    serial_number: int
    fw_version: int
    protocol_version: int
    dictionary_revision: int
    vendor: str = ""
    product: str = ""
    serial: str = ""


@dataclass(frozen=True)
class Discovery:
    node_id: int
    vendor_id: int
    product_id: int
    serial_number: int
    fw_version: int
    protocol_version: int
    dictionary_revision: int
    address: str
    port: int


@dataclass(frozen=True)
class HuafeiHeartbeat:
    total_mb: int
    free_mb: int
    project_status: int


@dataclass(frozen=True)
class Response:
    result: int
    data: bytes


@dataclass(frozen=True)
class Descriptor:
    addr: int
    sub: int
    type: int
    access: int
    apply: int
    unit: int
    flags: int
    min_value: float
    max_value: float
    default_value: float


@dataclass(frozen=True)
class Dictionary:
    count: int
    revision: int
    crc32c: int
    crc_valid: bool
    descriptors: list["Descriptor"]


@dataclass(frozen=True)
class SessionEntry:
    session_id: int
    state: int
    task_id: int
    created_utc_ns: int


@dataclass(frozen=True)
class FileEntry:
    file_id: int
    kind: int
    flags: int
    size: int
    crc32c: int
    name: str


@dataclass(frozen=True)
class PreviewSource:
    source: int
    state: int
    name: str


@dataclass(frozen=True)
class PreviewState:
    stream_id: int
    state: int
    source: int
    fps_x10: int
    last_frame_age_ms: int


@dataclass(frozen=True)
class PreviewProfile:
    profile_id: int
    codec: int
    width: int
    height: int
    fps_x10: int
    bitrate_kbps: int


@dataclass(frozen=True)
class Telemetry:
    seq: int
    flags: int
    data: bytes


@dataclass(frozen=True)
class Event:
    seq: int
    code: int
    event_class: int
    src_grp: int
    src_obj: int
    data: bytes


@dataclass(frozen=True)
class AutoExposure:
    enable: int
    mode: int
    metering: int
    flags: int
    target_luma: int
    roi: tuple[int, int, int, int]
    min_exposure_us: int
    max_exposure_us: int
    max_gain_x100: int
    speed: int


@dataclass(frozen=True)
class AutoExposureState:
    state: int
    flags: int
    applied_exposure_us: int
    applied_gain_x100: int
    current_luma: int
    target_luma: int


@dataclass(frozen=True)
class FocusResult:
    job_id: int
    position: int
    score: float
    result: int


@dataclass(frozen=True)
class CaptureProfile:
    scan_mode: int
    scan_axis: int
    flags: int
    scan_half_angle_deg: int
    duration_s: int
    flight_speed_dm_s: int
    lens_focal_mm: int


@dataclass(frozen=True)
class OpticsConfig:
    exposure_us: int
    fps_x100: int
    gain_x100: int
    binw: int
    binh: int


@dataclass(frozen=True)
class Binning:
    x: int
    y: int

@dataclass(frozen=True)
class ErrorRecord:
    code: int
    error_class: int
    seq: int
    utc_ns: int
    src_grp: int
    src_obj: int
    sub: int
    detail: int

@dataclass(frozen=True)
class Position:
    fix_type: int
    flags: int
    satellites: int
    latitude_deg: float
    longitude_deg: float
    altitude_m: float
    hdop: float
    utc_ns: int
    age_ms: int


@dataclass(frozen=True)
class Attitude:
    q0: float
    q1: float
    q2: float
    q3: float
    roll_deg: float
    pitch_deg: float
    yaw_deg: float
    flags: int


@dataclass(frozen=True)
class FlightStatus:
    flight_status: int
    display_mode: int
    height_m: float
    speed_mps: float
    vertical_speed_mps: float
    utc_ns: int


@dataclass(frozen=True)
class TimeSyncStatus:
    source: int
    pps_state: int
    flags: int
    last_pps_age_ms: int
    uncertainty_ns: int
    utc_ns: int


@dataclass(frozen=True)
class GimbalState:
    mode: int
    mounted_upward: int
    reset_state: int
    fault: int
    pitch_deg: float
    roll_deg: float
    yaw_deg: float
    utc_ns: int
    flags: int


@dataclass(frozen=True)
class GimbalLimits:
    pitch_min_deg: float
    pitch_max_deg: float
    roll_min_deg: float
    roll_max_deg: float
    yaw_min_deg: float
    yaw_max_deg: float
    flags: int


@dataclass(frozen=True)
class GimbalControl:
    mode: int
    axis_mask: int
    pitch_deg: float
    roll_deg: float
    yaw_deg: float
    duration_ms: int = 0


@dataclass(frozen=True)
class GimbalSweepStart:
    axis: int
    half_angle_deg: int
    period_ms: int
    speed_dps: int
    count: int


@dataclass(frozen=True)
class GimbalSweepStatus:
    job_id: int
    period_ms: int
    count_total: int
    count_done: int
    current_angle_deg: float
    state: int


@dataclass(frozen=True)
class CopyProgress:
    job_id: int
    state: int
    percent: int
    eta_s: int
    bytes_done: int
    bytes_total: int


@dataclass(frozen=True)
class PowerStatus:
    input_voltage_mv: int
    input_current_ma: int
    board_temp_c_x10: int


@dataclass(frozen=True)
class CpuStatus:
    cpu_temp_c_x10: int
    cpu_freq_mhz: int


@dataclass(frozen=True)
class StartResult:
    task_id: int
    session_id: int
    params_hash: int


@dataclass(frozen=True)
class ActiveTask:
    task_id: int
    session_id: int
    state: int
    started_utc_ns: int
    params_hash: int


@dataclass(frozen=True)
class FormatProgress:
    state: int
    percent: int
    eta_s: int


@dataclass(frozen=True)
class TimeInfo:
    utc_ns: int
    mono_ns: int
    sync_state: int
    uncertainty_ns: int


@dataclass(frozen=True)
class Limits:
    max_tp_message: int
    max_read_len: int
    max_chunk: int
    max_transfers: int
    max_subscriptions: int
    dedup_window_ms: int
    tp_seg_max: int


@dataclass(frozen=True)
class LicenseStatus:
    state: int
    flags: int
    detail: int
    expiry_utc: int
    info: str = ""


@dataclass(frozen=True)
class DeviceDescriptor:
    device_id: int
    device_class: int
    device_type: int
    capabilities: int
    control_modes: int
    min_period_ms: int
    max_period_ms: int
    max_period_count: int
    periodic_profiles: int
    channel_count: int
    name: str


@dataclass(frozen=True)
class ChannelDescriptor:
    channel_id: int
    kind: int
    access: int
    data_type: int
    unit: int
    flags: int
    min: float
    max: float
    step: float
    default_value: float
    name: str


@dataclass(frozen=True)
class MotorStatus:
    position: float
    target: float
    velocity: float
    state: int
    limit_flags: int
    encoder_count: int
    encoder_valid: int
    utc_ns: int


@dataclass(frozen=True)
class Encoder:
    count: int
    angle_deg: float
    velocity_dps: float
    utc_ns: int
    index_valid: int


@dataclass(frozen=True)
class DeviceStatus:
    state: int
    fault: int
    error_code: int
    utc_ns: int


@dataclass(frozen=True)
class PeriodicStatus:
    job_id: int
    period_ms: int
    next_in_ms: int
    count_total: int
    count_done: int
    current: float
    profile: int
    state: int


@dataclass(frozen=True)
class PeriodicStart:
    profile: int
    period_ms: int
    count: int = 0
    duty_permille: int = 0
    p1: float = 0.0
    p2: float = 0.0
    speed: float = 0.0
    accel: float = 0.0


def _library_names() -> list[str]:
    if sys.platform == "win32":
        return ["otl_sdk.dll"]
    if sys.platform == "darwin":
        return ["libotl_sdk.dylib"]
    return ["libotl_sdk.so", "otl_sdk.so"]


def _candidate_paths() -> list[Path]:
    env = os.environ.get("OTL_SDK_LIB")
    candidates: list[Path] = []
    if env:
        candidates.append(Path(env))
    sdk_root = Path(__file__).resolve().parents[2]
    for base in (
        sdk_root / "bin",              # 分发包布局：otl-sdk-x.y.z/bin
        sdk_root / "build" / "bin",
        sdk_root / "build",
        Path.cwd() / "bin",
        Path.cwd() / "sdk" / "build" / "bin",
        Path.cwd() / "build" / "bin",
    ):
        for name in _library_names():
            candidates.append(base / name)
    return candidates


def _load_library() -> ctypes.CDLL:
    errors: list[str] = []
    for path in _candidate_paths():
        if not path.exists():
            continue
        try:
            if sys.platform == "win32" and hasattr(os, "add_dll_directory"):
                os.add_dll_directory(str(path.parent))
            lib = ctypes.CDLL(str(path))
            _configure(lib)
            return lib
        except OSError as error:
            errors.append(f"{path}: {error}")
    detail = "\n".join(errors) if errors else "no candidate path found"
    raise OtlError(
        "cannot load otl_sdk shared library; build it with scripts/build.ps1 (Windows) "
        "or scripts/build.sh (Linux), or set OTL_SDK_LIB.\n" + detail
    )


def _configure(lib: ctypes.CDLL) -> None:
    lib.otl_version.restype = ctypes.c_char_p
    lib.otl_last_error.restype = ctypes.c_char_p
    lib.otl_arch.restype = ctypes.c_char_p
    lib.otl_pointer_bits.restype = ctypes.c_uint32

    lib.otl_crc16.argtypes = [ctypes.POINTER(ctypes.c_uint8), ctypes.c_uint32]
    lib.otl_crc16.restype = ctypes.c_uint16
    lib.otl_crc32c.argtypes = [ctypes.POINTER(ctypes.c_uint8), ctypes.c_uint32]
    lib.otl_crc32c.restype = ctypes.c_uint32

    lib.otl_frame_encode.argtypes = [
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
    ]
    lib.otl_frame_encode.restype = ctypes.c_int
    lib.otl_frame_decode.argtypes = [
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(_FrameStruct),
    ]
    lib.otl_frame_decode.restype = ctypes.c_int

    lib.otl_tp_segment_count.argtypes = [ctypes.c_uint32]
    lib.otl_tp_segment_count.restype = ctypes.c_int
    lib.otl_tp_segment.argtypes = [
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
    ]
    lib.otl_tp_segment.restype = ctypes.c_int

    lib.otl_client_new_loopback.argtypes = [ctypes.c_uint8]
    lib.otl_client_new_loopback.restype = ctypes.c_void_p
    lib.otl_client_new_tcp.argtypes = [ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint8]
    lib.otl_client_new_tcp.restype = ctypes.c_void_p
    lib.otl_client_new_serial.argtypes = [
        ctypes.c_char_p,
        ctypes.c_uint32,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
    ]
    lib.otl_client_new_serial.restype = ctypes.c_void_p
    lib.otl_client_new_virtual_serial.argtypes = [ctypes.c_uint8]
    lib.otl_client_new_virtual_serial.restype = ctypes.c_void_p
    lib.otl_discover.argtypes = [
        ctypes.c_char_p,
        ctypes.c_uint16,
        ctypes.c_uint32,
        ctypes.POINTER(_DiscoveryStruct),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_discover.restype = ctypes.c_int
    lib.otl_huafei_new.argtypes = [ctypes.c_char_p, ctypes.c_uint16]
    lib.otl_huafei_new.restype = ctypes.c_void_p
    lib.otl_huafei_free.argtypes = [ctypes.c_void_p]
    lib.otl_huafei_free.restype = None
    for name in (
        "otl_huafei_start",
        "otl_huafei_stop",
        "otl_huafei_abort",
        "otl_huafei_auto_calibration",
        "otl_huafei_format_ssd",
        "otl_huafei_reconnect",
    ):
        getattr(lib, name).argtypes = [ctypes.c_void_p]
        getattr(lib, name).restype = ctypes.c_int
    lib.otl_huafei_set_flight_height.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    lib.otl_huafei_set_flight_height.restype = ctypes.c_int
    lib.otl_huafei_set_video_type.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    lib.otl_huafei_set_video_type.restype = ctypes.c_int
    lib.otl_huafei_get_video_type.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint32)]
    lib.otl_huafei_get_video_type.restype = ctypes.c_int
    lib.otl_huafei_get_need_space.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_huafei_get_need_space.restype = ctypes.c_int
    lib.otl_huafei_send_raw.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_huafei_send_raw.restype = ctypes.c_int
    lib.otl_huafei_send_gps.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint64,
        ctypes.c_double,
        ctypes.c_double,
        ctypes.c_float,
        ctypes.c_float,
        ctypes.c_float,
        ctypes.c_float,
    ]
    lib.otl_huafei_send_gps.restype = ctypes.c_int
    lib.otl_huafei_poll_heartbeat.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_HuafeiHeartbeatStruct),
        ctypes.c_uint32,
    ]
    lib.otl_huafei_poll_heartbeat.restype = ctypes.c_int
    lib.otl_huafei_set_timeout.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    lib.otl_huafei_set_timeout.restype = None
    lib.otl_huafei_mock_new.argtypes = [ctypes.c_uint16, ctypes.POINTER(ctypes.c_uint16)]
    lib.otl_huafei_mock_new.restype = ctypes.c_void_p
    lib.otl_huafei_mock_free.argtypes = [ctypes.c_void_p]
    lib.otl_huafei_mock_free.restype = None
    lib.otl_client_free.argtypes = [ctypes.c_void_p]
    lib.otl_client_identify_v2.argtypes = [ctypes.c_void_p, ctypes.POINTER(_IdentityStruct)]
    lib.otl_client_identify_v2.restype = ctypes.c_int
    lib.otl_client_request_tid.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint16,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_request_tid.restype = ctypes.c_int
    lib.otl_client_hello.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    lib.otl_client_hello.restype = ctypes.c_int
    lib.otl_client_reconnect.argtypes = [ctypes.c_void_p]
    lib.otl_client_reconnect.restype = ctypes.c_int
    lib.otl_client_subscribe.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint16,
        ctypes.c_uint16,
        ctypes.POINTER(ctypes.c_uint16),
    ]
    lib.otl_client_subscribe.restype = ctypes.c_int
    lib.otl_client_poll_telemetry.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_TelemetryStruct),
        ctypes.c_uint32,
    ]
    lib.otl_client_poll_telemetry.restype = ctypes.c_int

    lib.otl_client_read.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_read.restype = ctypes.c_int
    lib.otl_client_read_args.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_read_args.restype = ctypes.c_int
    lib.otl_client_write.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_write.restype = ctypes.c_int
    lib.otl_client_action.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_action.restype = ctypes.c_int
    # v0.7 camera timing, exposure and telemetry.
    lib.otl_client_get_device_alias.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_char),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_get_device_alias.restype = ctypes.c_int
    lib.otl_client_set_device_alias.argtypes = [
        ctypes.c_void_p,
        ctypes.c_char_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_device_alias.restype = ctypes.c_int
    lib.otl_client_get_mount_path.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_char),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_get_mount_path.restype = ctypes.c_int
    for name in (
        "otl_client_get_line_period_us",
        "otl_client_get_frame_rate_x100",
    ):
        getattr(lib, name).argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint32)]
        getattr(lib, name).restype = ctypes.c_int
    for name in ("otl_client_set_line_period_us", "otl_client_set_frame_rate_x100"):
        getattr(lib, name).argtypes = [
            ctypes.c_void_p,
            ctypes.c_uint32,
            ctypes.POINTER(ctypes.c_uint8),
        ]
        getattr(lib, name).restype = ctypes.c_int
    lib.otl_client_get_timing_mode.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_get_timing_mode.restype = ctypes.c_int
    lib.otl_client_set_timing_mode.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_timing_mode.restype = ctypes.c_int
    lib.otl_client_get_auto_exposure.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_AutoExposureStruct),
    ]
    lib.otl_client_get_auto_exposure.restype = ctypes.c_int
    lib.otl_client_set_auto_exposure.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_AutoExposureStruct),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_auto_exposure.restype = ctypes.c_int
    lib.otl_client_get_auto_exposure_state.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_AutoExposureStateStruct),
    ]
    lib.otl_client_get_auto_exposure_state.restype = ctypes.c_int
    lib.otl_client_auto_exposure_once.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint16,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_auto_exposure_once.restype = ctypes.c_int
    lib.otl_client_autofocus.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(_RoiStruct),
        ctypes.c_uint16,
        ctypes.POINTER(_FocusResultStruct),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_autofocus.restype = ctypes.c_int
    lib.otl_client_get_capture_profile.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_CaptureProfileStruct),
    ]
    lib.otl_client_get_capture_profile.restype = ctypes.c_int
    lib.otl_client_set_capture_profile.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_CaptureProfileStruct),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_capture_profile.restype = ctypes.c_int
    lib.otl_client_get_position.argtypes = [ctypes.c_void_p, ctypes.POINTER(_PositionStruct)]
    lib.otl_client_get_position.restype = ctypes.c_int
    lib.otl_client_get_attitude.argtypes = [ctypes.c_void_p, ctypes.POINTER(_AttitudeStruct)]
    lib.otl_client_get_attitude.restype = ctypes.c_int
    lib.otl_client_get_flight_status.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_FlightStatusStruct),
    ]
    lib.otl_client_get_flight_status.restype = ctypes.c_int
    lib.otl_client_get_time_sync_status.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_TimeSyncStatusStruct),
    ]
    lib.otl_client_get_time_sync_status.restype = ctypes.c_int
    lib.otl_client_get_rgb_focus.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_int32)]
    lib.otl_client_get_rgb_focus.restype = ctypes.c_int
    lib.otl_client_set_rgb_focus.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_rgb_focus.restype = ctypes.c_int
    lib.otl_client_get_rgb_ev_x10.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_int16)]
    lib.otl_client_get_rgb_ev_x10.restype = ctypes.c_int
    lib.otl_client_set_rgb_ev_x10.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int16,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_rgb_ev_x10.restype = ctypes.c_int
    lib.otl_client_get_lens_focal_mm.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_float)]
    lib.otl_client_get_lens_focal_mm.restype = ctypes.c_int
    lib.otl_client_set_lens_focal_mm.argtypes = [
        ctypes.c_void_p,
        ctypes.c_float,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_lens_focal_mm.restype = ctypes.c_int
    lib.otl_client_get_storage_target.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint8)]
    lib.otl_client_get_storage_target.restype = ctypes.c_int
    lib.otl_client_set_storage_target.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_storage_target.restype = ctypes.c_int
    lib.otl_client_get_gimbal_state.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_GimbalStateStruct),
    ]
    lib.otl_client_get_gimbal_state.restype = ctypes.c_int
    lib.otl_client_get_gimbal_limits.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_GimbalLimitsStruct),
    ]
    lib.otl_client_get_gimbal_limits.restype = ctypes.c_int
    lib.otl_client_gimbal_control.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_GimbalControlStruct),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_gimbal_control.restype = ctypes.c_int
    lib.otl_client_gimbal_reset.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_gimbal_reset.restype = ctypes.c_int
    lib.otl_client_gimbal_sweep_start.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_GimbalSweepStartStruct),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_gimbal_sweep_start.restype = ctypes.c_int
    lib.otl_client_gimbal_sweep_stop.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_gimbal_sweep_stop.restype = ctypes.c_int
    lib.otl_client_get_gimbal_sweep_status.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_GimbalSweepStatusStruct),
    ]
    lib.otl_client_get_gimbal_sweep_status.restype = ctypes.c_int
    lib.otl_client_copy_session.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_char_p,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_copy_session.restype = ctypes.c_int
    lib.otl_client_get_copy_progress.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(_CopyProgressStruct),
    ]
    lib.otl_client_get_copy_progress.restype = ctypes.c_int
    lib.otl_client_get_power_status.argtypes = [ctypes.c_void_p, ctypes.POINTER(_PowerStatusStruct)]
    lib.otl_client_get_power_status.restype = ctypes.c_int
    lib.otl_client_get_cpu_status.argtypes = [ctypes.c_void_p, ctypes.POINTER(_CpuStatusStruct)]
    lib.otl_client_get_cpu_status.restype = ctypes.c_int
    lib.otl_client_shutdown.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_shutdown.restype = ctypes.c_int
    lib.otl_client_get_exposure_us.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint32)]
    lib.otl_client_get_exposure_us.restype = ctypes.c_int
    lib.otl_client_set_exposure_us.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_exposure_us.restype = ctypes.c_int
    lib.otl_client_get_device_state.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint8)]
    lib.otl_client_get_device_state.restype = ctypes.c_int
    lib.otl_client_start_acquisition.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_char_p,
        ctypes.POINTER(_StartResultStruct),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_start_acquisition.restype = ctypes.c_int
    lib.otl_client_stop_acquisition.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_stop_acquisition.restype = ctypes.c_int
    lib.otl_client_abort_acquisition.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_abort_acquisition.restype = ctypes.c_int
    lib.otl_client_trigger.argtypes = [ctypes.c_void_p, ctypes.c_uint8, ctypes.POINTER(ctypes.c_uint8)]
    lib.otl_client_trigger.restype = ctypes.c_int
    lib.otl_client_get_active_task.argtypes = [ctypes.c_void_p, ctypes.POINTER(_ActiveTaskStruct)]
    lib.otl_client_get_active_task.restype = ctypes.c_int
    lib.otl_client_get_total_bytes.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint64)]
    lib.otl_client_get_total_bytes.restype = ctypes.c_int
    lib.otl_client_get_free_bytes.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint64)]
    lib.otl_client_get_free_bytes.restype = ctypes.c_int
    lib.otl_client_estimate_space.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint64),
    ]
    lib.otl_client_estimate_space.restype = ctypes.c_int
    lib.otl_client_format_storage.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_format_storage.restype = ctypes.c_int
    lib.otl_client_get_format_progress.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_FormatProgressStruct),
    ]
    lib.otl_client_get_format_progress.restype = ctypes.c_int
    lib.otl_client_get_time_now.argtypes = [ctypes.c_void_p, ctypes.POINTER(_TimeInfoStruct)]
    lib.otl_client_get_time_now.restype = ctypes.c_int
    lib.otl_client_set_time.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint64,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint64),
    ]
    lib.otl_client_set_time.restype = ctypes.c_int
    lib.otl_client_get_preview_source.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_get_preview_source.restype = ctypes.c_int
    lib.otl_client_set_preview_source.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_preview_source.restype = ctypes.c_int
    lib.otl_client_get_preview_uri.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_char),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_get_preview_uri.restype = ctypes.c_int
    lib.otl_client_delete_session.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_delete_session.restype = ctypes.c_int
    lib.otl_client_calibrate.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_calibrate.restype = ctypes.c_int
    lib.otl_client_preview_start.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_preview_start.restype = ctypes.c_int
    lib.otl_client_preview_stop.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_preview_stop.restype = ctypes.c_int
    lib.otl_client_get_vendor_name.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_char),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_get_vendor_name.restype = ctypes.c_int
    lib.otl_client_get_product_name.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_char),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_get_product_name.restype = ctypes.c_int
    lib.otl_client_get_serial_string.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_char),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_get_serial_string.restype = ctypes.c_int
    lib.otl_client_get_license_status.argtypes = [ctypes.c_void_p, ctypes.POINTER(_LicenseStruct)]
    lib.otl_client_get_license_status.restype = ctypes.c_int
    lib.otl_client_is_authorized.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_int)]
    lib.otl_client_is_authorized.restype = ctypes.c_int
    lib.otl_client_get_capability_bitmap.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint64),
    ]
    lib.otl_client_get_capability_bitmap.restype = ctypes.c_int
    lib.otl_client_get_limits.argtypes = [ctypes.c_void_p, ctypes.POINTER(_LimitsStruct)]
    lib.otl_client_get_limits.restype = ctypes.c_int
    lib.otl_client_get_cp_link_select.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_get_cp_link_select.restype = ctypes.c_int
    lib.otl_client_set_cp_link_select.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_cp_link_select.restype = ctypes.c_int
    lib.otl_client_get_serial_port.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_char),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_get_serial_port.restype = ctypes.c_int
    lib.otl_client_set_serial_port.argtypes = [
        ctypes.c_void_p,
        ctypes.c_char_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_serial_port.restype = ctypes.c_int
    lib.otl_client_get_serial_baud.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint32)]
    lib.otl_client_get_serial_baud.restype = ctypes.c_int
    lib.otl_client_set_serial_baud.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_serial_baud.restype = ctypes.c_int
    lib.otl_client_get_serial_format.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_get_serial_format.restype = ctypes.c_int
    lib.otl_client_set_serial_format.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_set_serial_format.restype = ctypes.c_int
    lib.otl_client_get_serial_status.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_get_serial_status.restype = ctypes.c_int
    lib.otl_client_get_cp_link_active.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_get_cp_link_active.restype = ctypes.c_int
    lib.otl_client_reset.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_reset.restype = ctypes.c_int
    lib.otl_device_uid.argtypes = [ctypes.c_uint8, ctypes.c_uint16, ctypes.c_uint8]
    lib.otl_device_uid.restype = ctypes.c_uint32
    lib.otl_client_get_device_count.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint16)]
    lib.otl_client_get_device_count.restype = ctypes.c_int
    lib.otl_client_list_device_ids.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint16),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_list_device_ids.restype = ctypes.c_int
    lib.otl_client_get_device_descriptor.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint16,
        ctypes.POINTER(_DeviceDescriptorStruct),
    ]
    lib.otl_client_get_device_descriptor.restype = ctypes.c_int
    lib.otl_client_list_channel_ids.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint16,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_client_list_channel_ids.restype = ctypes.c_int
    lib.otl_client_get_channel_descriptor.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(_ChannelDescriptorStruct),
    ]
    lib.otl_client_get_channel_descriptor.restype = ctypes.c_int
    lib.otl_client_control_bool.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_control_bool.restype = ctypes.c_int
    lib.otl_client_control_numeric.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_float,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_control_numeric.restype = ctypes.c_int
    for name in ("otl_client_move_angle", "otl_client_move_travel"):
        getattr(lib, name).argtypes = [
            ctypes.c_void_p,
            ctypes.c_uint32,
            ctypes.c_float,
            ctypes.c_float,
            ctypes.c_float,
            ctypes.c_uint8,
            ctypes.POINTER(ctypes.c_uint8),
        ]
        getattr(lib, name).restype = ctypes.c_int
    lib.otl_client_home_motor.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_home_motor.restype = ctypes.c_int
    lib.otl_client_stop_motor.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_stop_motor.restype = ctypes.c_int
    lib.otl_client_get_motor_status.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(_MotorStatusStruct),
    ]
    lib.otl_client_get_motor_status.restype = ctypes.c_int
    lib.otl_client_read_sensor_bool.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_read_sensor_bool.restype = ctypes.c_int
    lib.otl_client_read_sensor_numeric.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_float),
    ]
    lib.otl_client_read_sensor_numeric.restype = ctypes.c_int
    lib.otl_client_read_encoder.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(_EncoderStruct),
    ]
    lib.otl_client_read_encoder.restype = ctypes.c_int
    lib.otl_client_get_device_status.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(_DeviceStatusStruct),
    ]
    lib.otl_client_get_device_status.restype = ctypes.c_int
    lib.otl_client_start_periodic.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(_PeriodicStartStruct),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_start_periodic.restype = ctypes.c_int
    lib.otl_client_stop_periodic.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.otl_client_stop_periodic.restype = ctypes.c_int
    lib.otl_client_get_periodic_status.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.POINTER(_PeriodicStatusStruct),
    ]
    lib.otl_client_get_periodic_status.restype = ctypes.c_int
    lib.otl_client_poll_event.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(_EventStruct),
        ctypes.c_uint32,
    ]
    lib.otl_client_poll_event.restype = ctypes.c_int

    lib.otl_device_new_tcp.argtypes = [
        ctypes.c_uint16,
        ctypes.c_uint8,
        ctypes.POINTER(ctypes.c_uint16),
    ]
    lib.otl_device_new_tcp.restype = ctypes.c_void_p
    lib.otl_device_free.argtypes = [ctypes.c_void_p]
    lib.otl_device_drop_client.argtypes = [ctypes.c_void_p]
    lib.otl_device_set_silent_once.argtypes = [ctypes.c_void_p, ctypes.c_int]
    lib.otl_device_set_identity_strings.argtypes = [
        ctypes.c_void_p,
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_char_p,
    ]
    lib.otl_device_set_identity_strings.restype = ctypes.c_int
    lib.otl_device_bp_port.argtypes = [ctypes.c_void_p]
    lib.otl_device_bp_port.restype = ctypes.c_uint16
    lib.otl_device_udp_port.argtypes = [ctypes.c_void_p]
    lib.otl_device_udp_port.restype = ctypes.c_uint16
    lib.otl_device_rtsp_port.argtypes = [ctypes.c_void_p]
    lib.otl_device_rtsp_port.restype = ctypes.c_uint16
    lib.otl_bp_read.argtypes = [
        ctypes.c_char_p,
        ctypes.c_uint16,
        ctypes.c_uint32,
        ctypes.c_uint16,
        ctypes.c_uint64,
        ctypes.c_uint64,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_uint32,
        ctypes.POINTER(ctypes.c_uint32),
    ]
    lib.otl_bp_read.restype = ctypes.c_int


_lib = _load_library()


def _last_error() -> str:
    value = _lib.otl_last_error()
    return value.decode("utf-8", "replace") if value else "unknown native error"


def _buffer(data: bytes):
    if not data:
        return None, None
    array = (ctypes.c_uint8 * len(data)).from_buffer_copy(data)
    return array, ctypes.cast(array, ctypes.POINTER(ctypes.c_uint8))


def architecture() -> str:
    value = _lib.otl_arch()
    return value.decode("ascii", "replace") if value else "unknown"


def pointer_bits() -> int:
    return int(_lib.otl_pointer_bits())


def crc16(data: bytes) -> int:
    array, pointer = _buffer(data)
    return int(_lib.otl_crc16(pointer, len(data)))


def crc32c(data: bytes) -> int:
    array, pointer = _buffer(data)
    return int(_lib.otl_crc32c(pointer, len(data)))


def encode_frame(frame_id: int, tp: bytes) -> bytes:
    array, pointer = _buffer(tp)
    out = (ctypes.c_uint8 * 128)()
    length = _lib.otl_frame_encode(frame_id, pointer, len(tp), out, 128)
    if length < 0:
        raise OtlError(_last_error())
    return bytes(out[:length])


def decode_frame(data: bytes) -> Frame:
    array, pointer = _buffer(data)
    out = _FrameStruct()
    if _lib.otl_frame_decode(pointer, len(data), ctypes.byref(out)) < 0:
        raise OtlError(_last_error())
    return Frame(out.id, out.version, bytes(out.tp[: out.tp_len]))


def tp_segment_count(message_len: int) -> int:
    count = _lib.otl_tp_segment_count(message_len)
    if count < 0:
        raise OtlError(_last_error())
    return count


def tp_segment(message: bytes, index: int) -> bytes:
    array, pointer = _buffer(message)
    out = (ctypes.c_uint8 * 128)()
    length = _lib.otl_tp_segment(pointer, len(message), index, out, 128)
    if length < 0:
        raise OtlError(_last_error())
    return bytes(out[:length])


def discover(
    host: str = "255.255.255.255",
    port: int = 9100,
    timeout_ms: int = 1000,
    capacity: int = 32,
) -> list[Discovery]:
    """Send UDP identify and return all devices that answer within timeout_ms."""
    if capacity <= 0:
        return []
    results = (_DiscoveryStruct * capacity)()
    count = ctypes.c_uint32(0)
    status = _lib.otl_discover(
        host.encode("utf-8"), port, timeout_ms, results, capacity, ctypes.byref(count)
    )
    if status < 0:
        raise OtlError(_last_error())
    devices: list[Discovery] = []
    for index in range(count.value):
        item = results[index]
        devices.append(
            Discovery(
                node_id=int(item.node_id),
                vendor_id=int(item.vendor_id),
                product_id=int(item.product_id),
                serial_number=int(item.serial_number),
                fw_version=int(item.fw_version),
                protocol_version=int(item.protocol_version),
                dictionary_revision=int(item.dictionary_revision),
                address=item.address.decode("ascii", "replace"),
                port=int(item.port),
            )
        )
    return devices


def bp_read(
    host: str,
    port: int,
    session_id: int,
    file_id: int,
    offset: int = 0,
    length: int = 0,
) -> bytes:
    out = (ctypes.c_uint8 * (64 * 1024 * 1024))()
    out_len = ctypes.c_uint32()
    status = _lib.otl_bp_read(
        host.encode("utf-8"),
        port,
        session_id,
        file_id,
        offset,
        length,
        out,
        len(out),
        ctypes.byref(out_len),
    )
    if status < 0:
        raise OtlError(_last_error())
    return bytes(out[: out_len.value])


def device_uid(node_id: int, device_id: int, channel_id: int = 0) -> int:
    return int(_lib.otl_device_uid(node_id, device_id, channel_id))


class Client:
    """OTL/1 test client."""

    def __init__(self, handle: int):
        if not handle:
            raise OtlError(_last_error())
        self._handle = handle

    @classmethod
    def loopback(cls, node_id: int = 1) -> "Client":
        return cls(_lib.otl_client_new_loopback(node_id))

    @classmethod
    def tcp(cls, host: str, port: int, node_id: int = 1) -> "Client":
        return cls(_lib.otl_client_new_tcp(host.encode("utf-8"), port, node_id))

    @classmethod
    def serial(
        cls,
        port: str,
        baud: int = 115200,
        data_bits: int = 8,
        parity: int = 0,
        stop_bits: int = 1,
        flow: int = 0,
        node_id: int = 1,
    ) -> "Client":
        return cls(
            _lib.otl_client_new_serial(
                port.encode("utf-8"),
                baud,
                data_bits,
                parity,
                stop_bits,
                flow,
                node_id,
            )
        )

    @classmethod
    def virtual_serial(cls, node_id: int = 1) -> "Client":
        return cls(_lib.otl_client_new_virtual_serial(node_id))

    def close(self) -> None:
        if self._handle:
            _lib.otl_client_free(self._handle)
            self._handle = None

    def __enter__(self) -> "Client":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:
            pass

    def identify(self) -> Identity:
        out = _IdentityStruct()
        if _lib.otl_client_identify_v2(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return Identity(
            out.node_id,
            out.vendor_id,
            out.product_id,
            out.serial_number,
            out.fw_version,
            out.protocol_version,
            out.dictionary_revision,
            bytes(out.vendor).split(b"\0", 1)[0].decode("utf-8", "replace"),
            bytes(out.product).split(b"\0", 1)[0].decode("utf-8", "replace"),
            bytes(out.serial).split(b"\0", 1)[0].decode("utf-8", "replace"),
        )

    def get_exposure_us(self) -> int:
        value = ctypes.c_uint32()
        if _lib.otl_client_get_exposure_us(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def get_optics_config(self) -> OpticsConfig:
        data = self.read(0x02, 0x20).data
        if len(data) < 12:
            raise OtlError("optics_config malformed")
        return OpticsConfig(*struct.unpack_from("<IIHBB", data, 0))

    def set_optics_config(self, value: OpticsConfig) -> Response:
        return self.write(0x02, 0x20, 0, struct.pack("<IIHBB", value.exposure_us,
                           value.fps_x100, value.gain_x100, value.binw, value.binh))

    def get_binning(self) -> Binning:
        data = self.read(0x02, 0x04).data
        if len(data) < 2:
            raise OtlError("binning malformed")
        return Binning(data[0], data[1])

    def set_binning(self, value: Binning) -> Response:
        return self.write(0x02, 0x04, 0, bytes([value.x, value.y]))

    def get_trigger_mode(self) -> int:
        return self.read(0x02, 0x07).data[0]

    def set_trigger_mode(self, value: int) -> Response:
        return self.write(0x02, 0x07, 0, bytes([value & 0xFF]))

    def get_output_mode(self) -> int:
        return self.read(0x02, 0x08).data[0]

    def set_output_mode(self, value: int) -> Response:
        return self.write(0x02, 0x08, 0, bytes([value & 0xFF]))

    def get_altitude_reference(self) -> float:
        return struct.unpack_from("<f", self.read(0x06, 0x04).data, 0)[0]

    def set_altitude_reference(self, value: float) -> Response:
        return self.write(0x06, 0x04, 0, struct.pack("<f", value))

    def get_log_level(self) -> int:
        return self.read(0x0A, 0x01).data[0]

    def set_log_level(self, value: int) -> Response:
        return self.write(0x0A, 0x01, 0, bytes([value & 0xFF]))

    def get_sensor_serial(self) -> str:
        return self.read(0x00, 0x32).data.split(b"\0", 1)[0].decode("utf-8", "replace")

    def get_device_type(self) -> int:
        return struct.unpack_from("<H", self.read(0x00, 0x02).data, 0)[0]

    def get_uptime_ms(self) -> int:
        return struct.unpack_from("<I", self.read(0x00, 0x04).data, 0)[0]

    def get_hardware_version(self) -> int:
        return struct.unpack_from("<H", self.read(0x00, 0x13).data, 0)[0]

    def get_capabilities_hash(self) -> int:
        return struct.unpack_from("<I", self.read(0x00, 0x19).data, 0)[0]

    def get_conformance_level(self) -> int:
        return self.read(0x01, 0x02).data[0]

    def get_storage_health(self) -> int:
        return self.read(0x05, 0x03).data[0]

    def get_error_last(self) -> ErrorRecord:
        data = self.read(0x04, 0x03).data
        if len(data) < 20:
            raise OtlError("error_last malformed")
        return ErrorRecord(*struct.unpack_from("<HBHQBBBI", data, 0))


    def set_exposure_us(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_exposure_us(self._handle, value, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_device_state(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_device_state(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def start_acquisition(self, mode: int = 0, name: str = "") -> StartResult:
        out = _StartResultStruct()
        result = ctypes.c_uint8()
        if _lib.otl_client_start_acquisition(
            self._handle,
            mode,
            name.encode("utf-8"),
            ctypes.byref(out),
            ctypes.byref(result),
        ) < 0:
            raise OtlError(_last_error())
        if result.value not in (0, 1):
            raise OtlError(f"start_acquisition result={result.value}")
        return StartResult(out.task_id, out.session_id, out.params_hash)

    def stop_acquisition(self, mode: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_stop_acquisition(self._handle, mode, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def abort_acquisition(self, reason: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_abort_acquisition(self._handle, reason, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def trigger(self, count: int = 1) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_trigger(self._handle, count, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_cp_link_select(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_cp_link_select(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_cp_link_select(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_cp_link_select(
            self._handle, value, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_serial_port(self) -> str:
        out = ctypes.create_string_buffer(256)
        length = ctypes.c_uint32()
        if _lib.otl_client_get_serial_port(
            self._handle, out, len(out), ctypes.byref(length)
        ) < 0:
            raise OtlError(_last_error())
        return bytes(out[: length.value]).decode("utf-8")

    def set_serial_port(self, port: str) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_serial_port(
            self._handle, port.encode("utf-8"), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_serial_baud(self) -> int:
        value = ctypes.c_uint32()
        if _lib.otl_client_get_serial_baud(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_serial_baud(self, baud: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_serial_baud(self._handle, baud, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_serial_format(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_serial_format(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_serial_format(self, fmt: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_serial_format(
            self._handle, fmt, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_serial_status(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_serial_status(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def get_cp_link_active(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_cp_link_active(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def get_total_bytes(self) -> int:
        value = ctypes.c_uint64()
        if _lib.otl_client_get_total_bytes(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def get_free_bytes(self) -> int:
        value = ctypes.c_uint64()
        if _lib.otl_client_get_free_bytes(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def estimate_space(self, runtime_s: int, mode: int = 0) -> int:
        value = ctypes.c_uint64()
        if _lib.otl_client_estimate_space(
            self._handle, runtime_s, mode, ctypes.byref(value)
        ) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def format_storage(
        self, target: int = 0, quick: int = 1, confirm: int = 0x4F544C46
    ) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_format_storage(
            self._handle, target, quick, confirm, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_format_progress(self) -> FormatProgress:
        out = _FormatProgressStruct()
        if _lib.otl_client_get_format_progress(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return FormatProgress(out.state, out.percent, out.eta_s)

    def get_time_now(self) -> TimeInfo:
        out = _TimeInfoStruct()
        if _lib.otl_client_get_time_now(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return TimeInfo(out.utc_ns, out.mono_ns, out.sync_state, out.uncertainty_ns)

    def set_time(self, utc_ns: int, uncertainty_ns: int = 0) -> int:
        applied = ctypes.c_uint64()
        if _lib.otl_client_set_time(
            self._handle, utc_ns, uncertainty_ns, ctypes.byref(applied)
        ) < 0:
            raise OtlError(_last_error())
        return int(applied.value)

    def time_set(self, utc_ns: int, uncertainty_ns: int = 0) -> int:
        return self.set_time(utc_ns, uncertainty_ns)

    def get_preview_source(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_preview_source(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_preview_source(self, source: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_preview_source(
            self._handle, source, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_dictionary(self) -> Dictionary:
        """0x1:0x04 对象字典（含逐条 32 B 描述符与 CRC 校验）。"""
        r = self.read(0x01, 0x04)
        if r.result != 0:
            raise OtlError("get_dictionary rejected: result=%d" % r.result)
        if len(r.data) < 8:
            raise OtlError("dictionary malformed")
        count, revision, crc = struct.unpack_from("<HHI", r.data, 0)
        body = r.data[8:]
        if len(body) != count * 32:
            raise OtlError("dictionary malformed: length mismatch")
        descriptors = []
        for off in range(0, len(body), 32):
            addr, sub, typ, access, apply_, unit, flags, mn, mx, df = struct.unpack_from(
                "<HBBBBBBddd", body, off)
            descriptors.append(Descriptor(addr, sub, typ, access, apply_, unit, flags, mn, mx, df))
        return Dictionary(count, revision, crc, crc32c(body) == crc, descriptors)

    def get_descriptor(self, addr: int, sub: int = 0) -> Descriptor:
        """0x1:0x05 单条描述符。"""
        r = self.read(0x01, 0x05, 0, struct.pack("<HB", addr, sub))
        if r.result != 0:
            raise OtlError("get_descriptor rejected: result=%d" % r.result)
        if len(r.data) < 32:
            raise OtlError("descriptor malformed")
        vals = struct.unpack_from("<HBBBBBBddd", r.data, 0)
        return Descriptor(*vals)
    def list_sessions(self) -> list[SessionEntry]:
        """0x8:0x01 会话列表（session_id 由设备定义）。"""
        r = self.read(0x08, 0x01)
        if r.result != 0:
            raise OtlError("list_sessions rejected: result=%d" % r.result)
        out = []
        for off in range(0, len(r.data) - 16, 17):
            sid, state, task, created = struct.unpack_from("<IBIQ", r.data, off)
            out.append(SessionEntry(sid, state, task, created))
        return out

    def describe_session(self, session_id: int) -> SessionEntry:
        r = self.read(0x08, 0x02, 0, struct.pack("<I", session_id))
        if r.result != 0:
            raise OtlError("describe_session rejected: result=%d" % r.result)
        sid, state, task, created = struct.unpack_from("<IBIQ", r.data, 0)
        return SessionEntry(sid, state, task, created)

    def list_files(self, session_id: int) -> list[FileEntry]:
        """0x8:0x03 文件列表；name 为会话目录内相对路径。"""
        r = self.read(0x08, 0x03, 0, struct.pack("<I", session_id))
        if r.result != 0:
            raise OtlError("list_files rejected: result=%d" % r.result)
        out = []
        off = 0
        while off + 17 <= len(r.data):
            fid, kind, flags, size, crc, nlen = struct.unpack_from("<HBBQIB", r.data, off)
            name = r.data[off + 17:off + 17 + nlen].decode("utf-8", "replace")
            out.append(FileEntry(fid, kind, flags, size, crc, name))
            off += 17 + nlen
        return out

    def read_file(self, session_id: int, file_id: int, offset: int, length: int) -> bytes:
        """0x8:0x04 范围读取（大文件优先走 BP）。"""
        args = struct.pack("<IHQI", session_id, file_id, offset, length)
        r = self.read(0x08, 0x04, 0, args)
        if r.result != 0:
            raise OtlError("read_file rejected: result=%d" % r.result)
        return r.data

    def get_preview_sources(self) -> list[PreviewSource]:
        r = self.read(0x07, 0x01)
        if r.result != 0:
            raise OtlError("preview_sources rejected: result=%d" % r.result)
        out = []
        off = 0
        while off + 3 <= len(r.data):
            source, state, nlen = struct.unpack_from("<BBB", r.data, off)
            name = r.data[off + 3:off + 3 + nlen].decode("utf-8", "replace")
            out.append(PreviewSource(source, state, name))
            off += 3 + nlen
        return out

    def get_preview_state(self) -> PreviewState:
        r = self.read(0x07, 0x03)
        if r.result != 0:
            raise OtlError("preview_state rejected: result=%d" % r.result)
        stream_id, state, source, fps_x10, age = struct.unpack_from("<IBBHH", r.data, 0)
        return PreviewState(stream_id, state, source, fps_x10, age)

    def get_preview_profiles(self) -> list[PreviewProfile]:
        r = self.read(0x07, 0x04)
        if r.result != 0:
            raise OtlError("preview_profiles rejected: result=%d" % r.result)
        out = []
        for off in range(0, len(r.data) - 11, 12):
            pid, codec, w, h, fps, br = struct.unpack_from("<BBHHHI", r.data, off)
            out.append(PreviewProfile(pid, codec, w, h, fps, br))
        return out
    def get_preview_uri(self) -> str:
        out = ctypes.create_string_buffer(1024)
        length = ctypes.c_uint32()
        if _lib.otl_client_get_preview_uri(
            self._handle, out, len(out), ctypes.byref(length)
        ) < 0:
            raise OtlError(_last_error())
        return bytes(out[: length.value]).decode("utf-8")

    def delete_session(
        self, session_id: int, confirm: int = 0x4F544C21
    ) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_delete_session(
            self._handle, session_id, confirm, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def calibrate(self, type_: int, mode: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_calibrate(
            self._handle, type_, mode, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def preview_start(
        self, source: int = 0, profile: int = 0, transport: int = 0
    ) -> int:
        stream_id = ctypes.c_uint32()
        if _lib.otl_client_preview_start(
            self._handle, source, profile, transport, ctypes.byref(stream_id)
        ) < 0:
            raise OtlError(_last_error())
        return int(stream_id.value)

    def preview_stop(self, stream_id: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_preview_stop(
            self._handle, stream_id, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def _fixed_string(self, func: object, size: int = 128) -> str:
        out = ctypes.create_string_buffer(size)
        length = ctypes.c_uint32()
        if func(self._handle, out, len(out), ctypes.byref(length)) < 0:
            raise OtlError(_last_error())
        return bytes(out[: length.value]).decode("utf-8")

    def get_vendor_name(self) -> str:
        return self._fixed_string(_lib.otl_client_get_vendor_name, 32)

    def get_product_name(self) -> str:
        return self._fixed_string(_lib.otl_client_get_product_name, 32)

    def get_serial_string(self) -> str:
        return self._fixed_string(_lib.otl_client_get_serial_string, 128)

    def get_license_status(self) -> LicenseStatus:
        out = _LicenseStruct()
        if _lib.otl_client_get_license_status(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return LicenseStatus(
            out.state,
            out.flags,
            out.detail,
            out.expiry_utc,
            bytes(out.info).split(b"\0", 1)[0].decode("utf-8", "replace"),
        )

    def is_authorized(self) -> bool:
        out = ctypes.c_int()
        if _lib.otl_client_is_authorized(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return out.value != 0

    def get_capability_bitmap(self) -> int:
        value = ctypes.c_uint64()
        if _lib.otl_client_get_capability_bitmap(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def get_limits(self) -> Limits:
        out = _LimitsStruct()
        if _lib.otl_client_get_limits(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return Limits(
            out.max_tp_message,
            out.max_read_len,
            out.max_chunk,
            out.max_transfers,
            out.max_subscriptions,
            out.dedup_window_ms,
            out.tp_seg_max,
        )

    def reset(self, mode: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_reset(self._handle, mode, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_active_task(self) -> ActiveTask:
        out = _ActiveTaskStruct()
        if _lib.otl_client_get_active_task(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return ActiveTask(
            out.task_id, out.session_id, out.state, out.started_utc_ns, out.params_hash
        )

    def request_tid(
        self,
        svc: int,
        grp: int,
        obj: int,
        sub: int,
        tid: int,
        args: bytes = b"",
        timeout_ms: int = 1500,
    ) -> Response:
        array, pointer = _buffer(args)
        out = (ctypes.c_uint8 * (1024 * 1024))()
        result = ctypes.c_uint8()
        length = _lib.otl_client_request_tid(
            self._handle,
            svc,
            grp,
            obj,
            sub,
            tid,
            pointer,
            len(args),
            timeout_ms,
            out,
            len(out),
            ctypes.byref(result),
        )
        if length < 0:
            raise OtlError(_last_error())
        return Response(result.value, bytes(out[:length]))

    def hello(self, client_epoch: int = 0x4F544C01) -> None:
        if _lib.otl_client_hello(self._handle, client_epoch) < 0:
            raise OtlError(_last_error())

    def reconnect(self) -> None:
        if _lib.otl_client_reconnect(self._handle) < 0:
            raise OtlError(_last_error())

    def subscribe(self, page: int, period_ms: int, ttl_s: int = 0) -> int:
        granted = ctypes.c_uint16()
        if _lib.otl_client_subscribe(
            self._handle, page, period_ms, ttl_s, ctypes.byref(granted)
        ) < 0:
            raise OtlError(_last_error())
        return int(granted.value)

    def read(self, grp: int, obj: int, sub: int = 0, args: bytes = b"") -> Response:
        out = (ctypes.c_uint8 * (1024 * 1024))()
        result = ctypes.c_uint8()
        if args:
            array, pointer = _buffer(args)
            length = _lib.otl_client_read_args(
                self._handle, grp, obj, sub, pointer, len(args), out, len(out),
                ctypes.byref(result))
        else:
            length = _lib.otl_client_read(
                self._handle, grp, obj, sub, out, len(out), ctypes.byref(result)
            )
        if length < 0:
            raise OtlError(_last_error())
        return Response(result.value, bytes(out[:length]))

    def write(self, grp: int, obj: int, sub: int, data: bytes) -> Response:
        array, pointer = _buffer(data)
        result = ctypes.c_uint8()
        if _lib.otl_client_write(
            self._handle, grp, obj, sub, pointer, len(data), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def action(self, grp: int, obj: int, sub: int, args: bytes = b"") -> Response:
        array, pointer = _buffer(args)
        out = (ctypes.c_uint8 * (64 * 1024))()
        result = ctypes.c_uint8()
        length = _lib.otl_client_action(
            self._handle,
            grp,
            obj,
            sub,
            pointer,
            len(args),
            out,
            len(out),
            ctypes.byref(result),
        )
        if length < 0:
            raise OtlError(_last_error())
        return Response(result.value, bytes(out[:length]))

    # ---- OTL/1 v0.7 camera timing, auto exposure and telemetry ----
    def get_device_alias(self) -> str:
        out = ctypes.create_string_buffer(256)
        length = ctypes.c_uint32()
        if _lib.otl_client_get_device_alias(
            self._handle, out, len(out), ctypes.byref(length)
        ) < 0:
            raise OtlError(_last_error())
        return bytes(out[: length.value]).decode("utf-8")

    def set_device_alias(self, alias: str) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_device_alias(
            self._handle, alias.encode("utf-8"), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_mount_path(self) -> str:
        out = ctypes.create_string_buffer(256)
        length = ctypes.c_uint32()
        if _lib.otl_client_get_mount_path(
            self._handle, out, len(out), ctypes.byref(length)
        ) < 0:
            raise OtlError(_last_error())
        return bytes(out[: length.value]).decode("utf-8")

    def get_line_period_us(self) -> int:
        value = ctypes.c_uint32()
        if _lib.otl_client_get_line_period_us(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_line_period_us(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_line_period_us(
            self._handle, value, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_frame_rate_x100(self) -> int:
        value = ctypes.c_uint32()
        if _lib.otl_client_get_frame_rate_x100(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_frame_rate_x100(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_frame_rate_x100(
            self._handle, value, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_timing_mode(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_timing_mode(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_timing_mode(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_timing_mode(
            self._handle, value, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_auto_exposure(self) -> AutoExposure:
        out = _AutoExposureStruct()
        if _lib.otl_client_get_auto_exposure(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return AutoExposure(
            out.enable,
            out.mode,
            out.metering,
            out.flags,
            out.target_luma,
            (out.roi.x0, out.roi.y0, out.roi.width, out.roi.height),
            out.min_exposure_us,
            out.max_exposure_us,
            out.max_gain_x100,
            out.speed,
        )

    def set_auto_exposure(self, value: AutoExposure) -> Response:
        out = _AutoExposureStruct()
        out.enable = value.enable
        out.mode = value.mode
        out.metering = value.metering
        out.flags = value.flags
        out.target_luma = value.target_luma
        out.roi.x0, out.roi.y0, out.roi.width, out.roi.height = value.roi
        out.min_exposure_us = value.min_exposure_us
        out.max_exposure_us = value.max_exposure_us
        out.max_gain_x100 = value.max_gain_x100
        out.speed = value.speed
        result = ctypes.c_uint8()
        if _lib.otl_client_set_auto_exposure(
            self._handle, ctypes.byref(out), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_auto_exposure_state(self) -> AutoExposureState:
        out = _AutoExposureStateStruct()
        if _lib.otl_client_get_auto_exposure_state(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return AutoExposureState(
            out.state,
            out.flags,
            out.applied_exposure_us,
            out.applied_gain_x100,
            out.current_luma,
            out.target_luma,
        )

    def auto_exposure_once(self, timeout_ms: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_auto_exposure_once(
            self._handle, timeout_ms, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def autofocus(
        self,
        mode: int = 0,
        roi: tuple[int, int, int, int] = (0, 0, 0, 0),
        timeout_ms: int = 0,
    ) -> FocusResult:
        roi_struct = _RoiStruct(*roi)
        out = _FocusResultStruct()
        result = ctypes.c_uint8()
        if _lib.otl_client_autofocus(
            self._handle,
            mode,
            ctypes.byref(roi_struct),
            timeout_ms,
            ctypes.byref(out),
            ctypes.byref(result),
        ) < 0:
            raise OtlError(_last_error())
        return FocusResult(out.job_id, out.position, out.score, result.value)

    def get_capture_profile(self) -> CaptureProfile:
        out = _CaptureProfileStruct()
        if _lib.otl_client_get_capture_profile(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return CaptureProfile(
            out.scan_mode,
            out.scan_axis,
            out.flags,
            out.scan_half_angle_deg,
            out.duration_s,
            out.flight_speed_dm_s,
            out.lens_focal_mm,
        )

    def set_capture_profile(self, value: CaptureProfile) -> Response:
        out = _CaptureProfileStruct()
        out.scan_mode = value.scan_mode
        out.scan_axis = value.scan_axis
        out.flags = value.flags
        out.scan_half_angle_deg = value.scan_half_angle_deg
        out.duration_s = value.duration_s
        out.flight_speed_dm_s = value.flight_speed_dm_s
        out.lens_focal_mm = value.lens_focal_mm
        result = ctypes.c_uint8()
        if _lib.otl_client_set_capture_profile(
            self._handle, ctypes.byref(out), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_position(self) -> Position:
        out = _PositionStruct()
        if _lib.otl_client_get_position(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return Position(
            out.fix_type,
            out.flags,
            out.satellites,
            out.latitude_deg,
            out.longitude_deg,
            out.altitude_m,
            out.hdop,
            out.utc_ns,
            out.age_ms,
        )

    def get_attitude(self) -> Attitude:
        out = _AttitudeStruct()
        if _lib.otl_client_get_attitude(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return Attitude(
            out.q0,
            out.q1,
            out.q2,
            out.q3,
            out.roll_deg,
            out.pitch_deg,
            out.yaw_deg,
            out.flags,
        )

    def get_flight_status(self) -> FlightStatus:
        out = _FlightStatusStruct()
        if _lib.otl_client_get_flight_status(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return FlightStatus(
            out.flight_status,
            out.display_mode,
            out.height_m,
            out.speed_mps,
            out.vertical_speed_mps,
            out.utc_ns,
        )

    def get_time_sync_status(self) -> TimeSyncStatus:
        out = _TimeSyncStatusStruct()
        if _lib.otl_client_get_time_sync_status(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return TimeSyncStatus(
            out.source,
            out.pps_state,
            out.flags,
            out.last_pps_age_ms,
            out.uncertainty_ns,
            out.utc_ns,
        )

    def get_rgb_focus(self) -> int:
        value = ctypes.c_int32()
        if _lib.otl_client_get_rgb_focus(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_rgb_focus(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_rgb_focus(self._handle, value, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_rgb_ev_x10(self) -> int:
        value = ctypes.c_int16()
        if _lib.otl_client_get_rgb_ev_x10(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_rgb_ev_x10(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_rgb_ev_x10(self._handle, value, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_lens_focal_mm(self) -> float:
        value = ctypes.c_float()
        if _lib.otl_client_get_lens_focal_mm(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return float(value.value)

    def set_lens_focal_mm(self, value: float) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_lens_focal_mm(
            self._handle, value, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_storage_target(self) -> int:
        value = ctypes.c_uint8()
        if _lib.otl_client_get_storage_target(self._handle, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return int(value.value)

    def set_storage_target(self, value: int) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_set_storage_target(
            self._handle, value, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_gimbal_state(self) -> GimbalState:
        out = _GimbalStateStruct()
        if _lib.otl_client_get_gimbal_state(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return GimbalState(
            out.mode,
            out.mounted_upward,
            out.reset_state,
            out.fault,
            out.pitch_deg,
            out.roll_deg,
            out.yaw_deg,
            out.utc_ns,
            out.flags,
        )

    def get_gimbal_limits(self) -> GimbalLimits:
        out = _GimbalLimitsStruct()
        if _lib.otl_client_get_gimbal_limits(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return GimbalLimits(
            out.pitch_min_deg,
            out.pitch_max_deg,
            out.roll_min_deg,
            out.roll_max_deg,
            out.yaw_min_deg,
            out.yaw_max_deg,
            out.flags,
        )

    def gimbal_control(self, value: GimbalControl) -> Response:
        out = _GimbalControlStruct()
        out.mode = value.mode
        out.axis_mask = value.axis_mask
        out.pitch_deg = value.pitch_deg
        out.roll_deg = value.roll_deg
        out.yaw_deg = value.yaw_deg
        out.duration_ms = value.duration_ms
        result = ctypes.c_uint8()
        if _lib.otl_client_gimbal_control(
            self._handle, ctypes.byref(out), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def gimbal_reset(self, mode: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_gimbal_reset(self._handle, mode, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def gimbal_sweep_start(self, value: GimbalSweepStart) -> Response:
        out = _GimbalSweepStartStruct()
        out.axis = value.axis
        out.half_angle_deg = value.half_angle_deg
        out.period_ms = value.period_ms
        out.speed_dps = value.speed_dps
        out.count = value.count
        result = ctypes.c_uint8()
        if _lib.otl_client_gimbal_sweep_start(
            self._handle, ctypes.byref(out), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def gimbal_sweep_stop(self) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_gimbal_sweep_stop(self._handle, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_gimbal_sweep_status(self) -> GimbalSweepStatus:
        out = _GimbalSweepStatusStruct()
        if _lib.otl_client_get_gimbal_sweep_status(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return GimbalSweepStatus(
            out.job_id,
            out.period_ms,
            out.count_total,
            out.count_done,
            out.current_angle_deg,
            out.state,
        )

    def copy_session(
        self, source_session: int, destination_name: str, confirm: int
    ) -> int:
        job_id = ctypes.c_uint32()
        if _lib.otl_client_copy_session(
            self._handle,
            source_session,
            destination_name.encode("utf-8"),
            confirm,
            ctypes.byref(job_id),
        ) < 0:
            raise OtlError(_last_error())
        return int(job_id.value)

    def get_copy_progress(self, job_id: int) -> CopyProgress:
        out = _CopyProgressStruct()
        if _lib.otl_client_get_copy_progress(
            self._handle, job_id, ctypes.byref(out)
        ) < 0:
            raise OtlError(_last_error())
        return CopyProgress(
            out.job_id,
            out.state,
            out.percent,
            out.eta_s,
            out.bytes_done,
            out.bytes_total,
        )

    def get_power_status(self) -> PowerStatus:
        out = _PowerStatusStruct()
        if _lib.otl_client_get_power_status(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return PowerStatus(
            out.input_voltage_mv,
            out.input_current_ma,
            out.board_temp_c_x10,
        )

    def get_cpu_status(self) -> CpuStatus:
        out = _CpuStatusStruct()
        if _lib.otl_client_get_cpu_status(self._handle, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return CpuStatus(out.cpu_temp_c_x10, out.cpu_freq_mhz)

    def shutdown(self, mode: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_shutdown(self._handle, mode, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_device_count(self) -> int:
        count = ctypes.c_uint16()
        if _lib.otl_client_get_device_count(self._handle, ctypes.byref(count)) < 0:
            raise OtlError(_last_error())
        return int(count.value)

    def list_device_ids(self) -> list[int]:
        out = (ctypes.c_uint16 * 256)()
        count = ctypes.c_uint32()
        if _lib.otl_client_list_device_ids(
            self._handle, out, len(out), ctypes.byref(count)
        ) < 0:
            raise OtlError(_last_error())
        return [int(out[i]) for i in range(count.value)]

    def get_device_descriptor(self, device_id: int) -> DeviceDescriptor:
        out = _DeviceDescriptorStruct()
        if _lib.otl_client_get_device_descriptor(
            self._handle, device_id, ctypes.byref(out)
        ) < 0:
            raise OtlError(_last_error())
        return DeviceDescriptor(
            out.device_id,
            out.device_class,
            out.device_type,
            out.capabilities,
            out.control_modes,
            out.min_period_ms,
            out.max_period_ms,
            out.max_period_count,
            out.periodic_profiles,
            out.channel_count,
            bytes(out.name[: out.name_len]).decode("utf-8"),
        )

    def list_channel_ids(self, device_id: int) -> list[int]:
        out = (ctypes.c_uint8 * 256)()
        count = ctypes.c_uint32()
        if _lib.otl_client_list_channel_ids(
            self._handle, device_id, out, len(out), ctypes.byref(count)
        ) < 0:
            raise OtlError(_last_error())
        return [int(out[i]) for i in range(count.value)]

    def get_channel_descriptor(self, uid: int) -> ChannelDescriptor:
        out = _ChannelDescriptorStruct()
        if _lib.otl_client_get_channel_descriptor(
            self._handle, uid, ctypes.byref(out)
        ) < 0:
            raise OtlError(_last_error())
        return ChannelDescriptor(
            out.channel_id,
            out.kind,
            out.access,
            out.data_type,
            out.unit,
            out.flags,
            out.min,
            out.max,
            out.step,
            out.default_value,
            bytes(out.name[: out.name_len]).decode("utf-8"),
        )

    def control_bool(self, uid: int, value: bool) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_control_bool(
            self._handle, uid, 1 if value else 0, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def control_numeric(self, uid: int, value: float) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_control_numeric(
            self._handle, uid, value, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def move_angle(
        self,
        uid: int,
        angle_deg: float,
        speed_dps: float = 0.0,
        accel_dps2: float = 0.0,
        mode: int = 0,
    ) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_move_angle(
            self._handle, uid, angle_deg, speed_dps, accel_dps2, mode, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def move_travel(
        self,
        uid: int,
        travel_mm: float,
        speed_mm_s: float = 0.0,
        accel_mm_s2: float = 0.0,
        mode: int = 0,
    ) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_move_travel(
            self._handle, uid, travel_mm, speed_mm_s, accel_mm_s2, mode, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def home_motor(self, uid: int, direction: int = 2) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_home_motor(
            self._handle, uid, direction, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def stop_motor(self, uid: int, mode: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_stop_motor(self._handle, uid, mode, ctypes.byref(result)) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_motor_status(self, uid: int) -> MotorStatus:
        out = _MotorStatusStruct()
        if _lib.otl_client_get_motor_status(self._handle, uid, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return MotorStatus(
            out.position,
            out.target,
            out.velocity,
            out.state,
            out.limit_flags,
            out.encoder_count,
            out.encoder_valid,
            out.utc_ns,
        )

    def read_sensor_bool(self, uid: int) -> bool:
        value = ctypes.c_uint8()
        if _lib.otl_client_read_sensor_bool(self._handle, uid, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return bool(value.value)

    def read_sensor_numeric(self, uid: int) -> float:
        value = ctypes.c_float()
        if _lib.otl_client_read_sensor_numeric(self._handle, uid, ctypes.byref(value)) < 0:
            raise OtlError(_last_error())
        return float(value.value)

    def read_encoder(self, uid: int) -> Encoder:
        out = _EncoderStruct()
        if _lib.otl_client_read_encoder(self._handle, uid, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return Encoder(
            out.count, out.angle_deg, out.velocity_dps, out.utc_ns, out.index_valid
        )

    def get_device_status(self, uid: int) -> DeviceStatus:
        out = _DeviceStatusStruct()
        if _lib.otl_client_get_device_status(self._handle, uid, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return DeviceStatus(out.state, out.fault, out.error_code, out.utc_ns)

    def start_periodic(self, uid: int, value: PeriodicStart) -> Response:
        out = _PeriodicStartStruct()
        out.profile = value.profile
        out.period_ms = value.period_ms
        out.count = value.count
        out.duty_permille = value.duty_permille
        out.p1 = value.p1
        out.p2 = value.p2
        out.speed = value.speed
        out.accel = value.accel
        result = ctypes.c_uint8()
        if _lib.otl_client_start_periodic(
            self._handle, uid, ctypes.byref(out), ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def stop_periodic(self, uid: int, mode: int = 0) -> Response:
        result = ctypes.c_uint8()
        if _lib.otl_client_stop_periodic(
            self._handle, uid, mode, ctypes.byref(result)
        ) < 0:
            raise OtlError(_last_error())
        return Response(result.value, b"")

    def get_periodic_status(self, uid: int) -> PeriodicStatus:
        out = _PeriodicStatusStruct()
        if _lib.otl_client_get_periodic_status(self._handle, uid, ctypes.byref(out)) < 0:
            raise OtlError(_last_error())
        return PeriodicStatus(
            out.job_id,
            out.period_ms,
            out.next_in_ms,
            out.count_total,
            out.count_done,
            out.current,
            out.profile,
            out.state,
        )

    def poll_telemetry(self, timeout_ms: int = 1000) -> Telemetry | None:
        out = _TelemetryStruct()
        status = _lib.otl_client_poll_telemetry(self._handle, ctypes.byref(out), timeout_ms)
        if status < 0:
            raise OtlError(_last_error())
        if status == 0:
            return None
        return Telemetry(out.seq, out.flags, bytes(out.data[: out.data_len]))

    def poll_event(self, timeout_ms: int = 1000) -> Event | None:
        out = _EventStruct()
        status = _lib.otl_client_poll_event(self._handle, ctypes.byref(out), timeout_ms)
        if status < 0:
            raise OtlError(_last_error())
        if status == 0:
            return None
        return Event(
            out.seq,
            out.code,
            out.event_class,
            out.src_grp,
            out.src_obj,
            bytes(out.data[: out.data_len]),
        )


class HuafeiClient:
    """Huafei legacy protocol client (TCP 9001)."""

    def __init__(self, handle: int):
        if not handle:
            raise OtlError(_last_error())
        self._handle = handle

    @classmethod
    def connect(cls, host: str, port: int = 9001) -> "HuafeiClient":
        return cls(_lib.otl_huafei_new(host.encode("utf-8"), port))

    def close(self) -> None:
        if self._handle:
            _lib.otl_huafei_free(self._handle)
            self._handle = None

    def __enter__(self) -> "HuafeiClient":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:
            pass

    def _ok(self, status: int) -> bool:
        if status < 0:
            raise OtlError(_last_error())
        return status == 0

    def start(self) -> bool:
        return self._ok(_lib.otl_huafei_start(self._handle))

    def stop(self) -> bool:
        return self._ok(_lib.otl_huafei_stop(self._handle))

    def abort(self) -> bool:
        return self._ok(_lib.otl_huafei_abort(self._handle))

    def auto_calibration(self) -> bool:
        return self._ok(_lib.otl_huafei_auto_calibration(self._handle))

    def format_ssd(self) -> bool:
        return self._ok(_lib.otl_huafei_format_ssd(self._handle))

    def set_flight_height(self, height: int) -> bool:
        return self._ok(_lib.otl_huafei_set_flight_height(self._handle, height))

    def set_video_type(self, video_type: int) -> bool:
        return self._ok(_lib.otl_huafei_set_video_type(self._handle, video_type))

    def get_video_type(self) -> int:
        value = ctypes.c_uint32(0)
        self._ok(_lib.otl_huafei_get_video_type(self._handle, ctypes.byref(value)))
        return int(value.value)

    def get_need_space(self, runtime_s: int) -> int:
        value = ctypes.c_uint32(0)
        self._ok(_lib.otl_huafei_get_need_space(self._handle, runtime_s, ctypes.byref(value)))
        return int(value.value)

    def send_raw(self, func: int, data: bytes = b"") -> Response:
        array, pointer = _buffer(data)
        out = (ctypes.c_uint8 * 4096)()
        out_len = ctypes.c_uint32()
        status = _lib.otl_huafei_send_raw(
            self._handle,
            func,
            pointer,
            len(data),
            out,
            len(out),
            ctypes.byref(out_len),
        )
        if status < 0:
            raise OtlError(_last_error())
        return Response(0, bytes(out[: out_len.value]))

    def send_gps(
        self,
        utc_seconds: int,
        longitude: float,
        latitude: float,
        altitude: float,
        yaw: float,
        roll: float,
        pitch: float,
    ) -> bool:
        return self._ok(
            _lib.otl_huafei_send_gps(
                self._handle, utc_seconds, longitude, latitude, altitude, yaw, roll, pitch
            )
        )

    def poll_heartbeat(self, timeout_ms: int = 1000) -> HuafeiHeartbeat | None:
        value = _HuafeiHeartbeatStruct()
        status = _lib.otl_huafei_poll_heartbeat(
            self._handle, ctypes.byref(value), timeout_ms
        )
        if status < 0:
            raise OtlError(_last_error())
        if status == 0:
            return None
        return HuafeiHeartbeat(
            total_mb=int(value.total_mb),
            free_mb=int(value.free_mb),
            project_status=int(value.project_status),
        )

    def reconnect(self) -> bool:
        return self._ok(_lib.otl_huafei_reconnect(self._handle))

    def set_timeout(self, timeout_ms: int) -> None:
        _lib.otl_huafei_set_timeout(self._handle, timeout_ms)


class MockHuafeiDevice:
    """TCP Huafei test device used by dual-stack smoke tests."""

    def __init__(self, port: int = 0):
        actual = ctypes.c_uint16(0)
        self._handle = _lib.otl_huafei_mock_new(port, ctypes.byref(actual))
        if not self._handle:
            raise OtlError(_last_error())
        self.port = int(actual.value)

    def close(self) -> None:
        if self._handle:
            _lib.otl_huafei_mock_free(self._handle)
            self._handle = None

    def __enter__(self) -> "MockHuafeiDevice":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:
            pass


class MockDevice:
    """TCP mock device exposed for transport smoke tests."""

    def __init__(self, node_id: int = 1, port: int = 0):
        actual = ctypes.c_uint16()
        self._handle = _lib.otl_device_new_tcp(port, node_id, ctypes.byref(actual))
        if not self._handle:
            raise OtlError(_last_error())
        self.port = int(actual.value)
        self.bp_port = int(_lib.otl_device_bp_port(self._handle))
        self.udp_port = int(_lib.otl_device_udp_port(self._handle))
        self.rtsp_port = int(_lib.otl_device_rtsp_port(self._handle))

    def drop_client(self) -> None:
        if self._handle:
            _lib.otl_device_drop_client(self._handle)

    def set_identity_strings(self, vendor: str, product: str, serial: str) -> None:
        if _lib.otl_device_set_identity_strings(
            self._handle,
            vendor.encode("utf-8"),
            product.encode("utf-8"),
            serial.encode("utf-8"),
        ) < 0:
            raise OtlError(_last_error())

    def silent_once(self) -> None:
        if self._handle:
            _lib.otl_device_set_silent_once(self._handle, 1)

    def close(self) -> None:
        if self._handle:
            _lib.otl_device_free(self._handle)
            self._handle = None

    def __enter__(self) -> "MockDevice":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:
            pass

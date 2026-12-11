#pragma once

#include <stdint.h>
#include <stddef.h>

#if defined(_WIN32)
#if defined(OTL_SDK_BUILD)
#define OTL_API __declspec(dllexport)
#else
#define OTL_API __declspec(dllimport)
#endif
#else
#define OTL_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct otl_client_t otl_client_t;
typedef struct otl_device_t otl_device_t;
typedef struct otl_huafei_t otl_huafei_t;
typedef struct otl_huafei_mock_t otl_huafei_mock_t;

typedef struct otl_identity_t {
  uint8_t node_id;
  uint8_t reserved;
  uint16_t vendor_id;
  uint16_t product_id;
  uint32_t serial_number;
  uint32_t fw_version;
  uint16_t protocol_version;
  uint16_t dictionary_revision;
} otl_identity_t;

// v0.7 extended identity. otl_identity_t remains unchanged for ABI compatibility.
typedef struct otl_identity_v2_t {
  uint8_t node_id;
  uint8_t reserved;
  uint16_t vendor_id;
  uint16_t product_id;
  uint32_t serial_number;
  uint32_t fw_version;
  uint16_t protocol_version;
  uint16_t dictionary_revision;
  char vendor[17];   // 16 chars + NUL
  char product[17];  // 16 chars + NUL
  char serial[65];   // 64 chars + NUL
} otl_identity_v2_t;

typedef struct otl_frame_t {
  uint32_t id;
  uint8_t version;
  uint8_t tp_len;
  uint8_t tp[64];
} otl_frame_t;

/* 0x0013 task.finished 的 finish_reason；未定义值按原始数字显示 */
typedef enum otl_finish_reason_t {
  OTL_FINISH_HOST_STOP = 0,
  OTL_FINISH_DURATION = 1,
  OTL_FINISH_CAMERA_STOP = 2,
  OTL_FINISH_STORAGE_LOW = 3,
  OTL_FINISH_ERROR = 4,
  OTL_FINISH_ABORT = 5
} otl_finish_reason_t;
typedef struct otl_event_t {
  uint16_t seq;
  uint16_t code;
  uint8_t event_class;
  uint8_t src_grp;
  uint8_t src_obj;
  uint8_t reserved;
  uint16_t data_len;
  uint8_t data[256];
} otl_event_t;

typedef struct otl_huafei_heartbeat_t {
  uint32_t total_mb;
  uint32_t free_mb;
  uint8_t project_status;
  uint8_t reserved[3];
} otl_huafei_heartbeat_t;

typedef struct otl_discovery_t {
  uint8_t node_id;
  uint8_t reserved;
  uint16_t vendor_id;
  uint16_t product_id;
  uint32_t serial_number;
  uint32_t fw_version;
  uint16_t protocol_version;
  uint16_t dictionary_revision;
  char address[46];
  uint16_t port;
  uint16_t reserved2;
} otl_discovery_t;

typedef struct otl_telemetry_t {
  uint16_t seq;
  uint8_t flags;
  uint8_t reserved;
  uint16_t data_len;
  uint8_t data[256];
} otl_telemetry_t;

#pragma pack(push, 1)
typedef struct otl_roi_t {
  uint16_t x0;
  uint16_t y0;
  uint16_t width;
  uint16_t height;
} otl_roi_t;

typedef struct otl_auto_exposure_t {
  uint8_t enable;
  uint8_t mode;
  uint8_t metering;
  uint8_t flags;
  uint16_t target_luma;
  otl_roi_t roi;
  uint32_t min_exposure_us;
  uint32_t max_exposure_us;
  uint16_t max_gain_x100;
  uint8_t speed;
  uint8_t reserved[3];
} otl_auto_exposure_t;

typedef struct otl_auto_exposure_state_t {
  uint8_t state;
  uint8_t flags;
  uint8_t reserved[2];
  uint32_t applied_exposure_us;
  uint16_t applied_gain_x100;
  uint16_t current_luma;
  uint16_t target_luma;
  uint8_t reserved2[2];
} otl_auto_exposure_state_t;

typedef struct otl_focus_result_t {
  uint32_t job_id;
  int32_t position;
  float score;
  uint8_t result;
  uint8_t reserved[3];
} otl_focus_result_t;

/* 会话/文件/预览（L3 数据访问）—— 定长 C 结构，packed 与线上字段一致 */
#pragma pack(push, 1)
typedef struct otl_session_entry_t {
    uint32_t session_id;
    uint8_t state;
    uint32_t task_id;
    uint64_t created_utc_ns;
} otl_session_entry_t;

typedef struct otl_file_entry_t {
    uint16_t file_id;
    uint8_t kind;
    uint8_t flags;
    uint64_t size;
    uint32_t crc32c;
    uint8_t name_len;
    char name[64];
} otl_file_entry_t;

typedef struct otl_preview_source_t {
    uint8_t source;
    uint8_t state;
    uint8_t name_len;
    char name[32];
} otl_preview_source_t;

typedef struct otl_preview_state_t {
    uint32_t stream_id;
    uint8_t state;
    uint8_t source;
    uint16_t fps_x10;
    uint16_t last_frame_age_ms;
} otl_preview_state_t;

typedef struct otl_preview_profile_t {
    uint8_t profile_id;
    uint8_t codec;
    uint16_t width;
    uint16_t height;
    uint16_t fps_x10;
    uint32_t bitrate_kbps;
} otl_preview_profile_t;
#pragma pack(pop)
/* 对象字典描述符（host 结构，非线上 packed 布局） */
typedef struct otl_descriptor_t {
    uint16_t addr;
    uint8_t sub;
    uint8_t type;
    uint8_t access;
    uint8_t apply;
    uint8_t unit;
    uint8_t flags;
    double min_value;
    double max_value;
    double default_value;
} otl_descriptor_t;

typedef struct otl_dictionary_info_t {
    uint16_t count;
    uint16_t revision;
    uint32_t crc32c;
    uint8_t crc_valid;
    uint8_t reserved[3];
} otl_dictionary_info_t;
typedef struct otl_optics_config_t {
  uint32_t exposure_us;
  uint32_t fps_x100;
  uint16_t gain_x100;
  uint8_t binw;
  uint8_t binh;
} otl_optics_config_t;

typedef struct otl_error_record_t {
  uint16_t code;
  uint8_t error_class;
  uint16_t seq;
  uint64_t utc_ns;
  uint8_t src_grp;
  uint8_t src_obj;
  uint8_t sub;
  uint32_t detail;
} otl_error_record_t;
typedef struct otl_binning_t {
  uint8_t x;
  uint8_t y;
} otl_binning_t;
typedef struct otl_capture_profile_t {
  uint8_t scan_mode;
  uint8_t scan_axis;
  uint8_t flags;
  uint8_t reserved;
  uint16_t scan_half_angle_deg;
  uint32_t duration_s;
  uint16_t flight_speed_dm_s;
  uint16_t lens_focal_mm;
  uint16_t reserved2;
} otl_capture_profile_t;

typedef struct otl_position_t {
  uint8_t fix_type;
  uint8_t flags;
  uint8_t satellites;
  uint8_t reserved;
  double latitude_deg;
  double longitude_deg;
  float altitude_m;
  float hdop;
  uint64_t utc_ns;
  uint16_t age_ms;
  uint16_t reserved2;
} otl_position_t;

typedef struct otl_attitude_t {
  float q0;
  float q1;
  float q2;
  float q3;
  float roll_deg;
  float pitch_deg;
  float yaw_deg;
  uint8_t flags;
  uint8_t reserved[3];
} otl_attitude_t;

typedef struct otl_flight_status_t {
  uint8_t flight_status;
  uint8_t display_mode;
  uint8_t reserved[2];
  float height_m;
  float speed_mps;
  float vertical_speed_mps;
  uint64_t utc_ns;
} otl_flight_status_t;

typedef struct otl_time_sync_status_t {
  uint8_t source;
  uint8_t pps_state;
  uint16_t flags;
  uint32_t last_pps_age_ms;
  uint32_t uncertainty_ns;
  uint64_t utc_ns;
  uint32_t reserved;
} otl_time_sync_status_t;

typedef struct otl_gimbal_state_t {
  uint8_t mode;
  uint8_t mounted_upward;
  uint8_t reset_state;
  uint8_t fault;
  float pitch_deg;
  float roll_deg;
  float yaw_deg;
  uint64_t utc_ns;
  uint32_t flags;
} otl_gimbal_state_t;

typedef struct otl_gimbal_limits_t {
  float pitch_min_deg;
  float pitch_max_deg;
  float roll_min_deg;
  float roll_max_deg;
  float yaw_min_deg;
  float yaw_max_deg;
  uint32_t flags;
} otl_gimbal_limits_t;

typedef struct otl_gimbal_control_t {
  uint8_t mode;
  uint8_t axis_mask;
  uint8_t reserved[2];
  float pitch_deg;
  float roll_deg;
  float yaw_deg;
  uint16_t duration_ms;
  uint16_t reserved2;
} otl_gimbal_control_t;

typedef struct otl_gimbal_sweep_start_t {
  uint8_t axis;
  uint8_t reserved;
  uint16_t half_angle_deg;
  uint32_t period_ms;
  uint16_t speed_dps;
  uint16_t count;
} otl_gimbal_sweep_start_t;

typedef struct otl_gimbal_sweep_status_t {
  uint32_t job_id;
  uint32_t period_ms;
  uint16_t count_total;
  uint16_t count_done;
  float current_angle_deg;
  uint8_t state;
  uint8_t reserved[3];
} otl_gimbal_sweep_status_t;

typedef struct otl_copy_progress_t {
  uint32_t job_id;
  uint8_t state;
  uint8_t percent;
  uint8_t reserved[2];
  uint32_t eta_s;
  uint64_t bytes_done;
  uint64_t bytes_total;
} otl_copy_progress_t;

typedef struct otl_power_status_t {
  uint32_t input_voltage_mv;
  uint32_t input_current_ma;
  int16_t board_temp_c_x10;
  uint16_t reserved;
} otl_power_status_t;

typedef struct otl_cpu_status_t {
  int16_t cpu_temp_c_x10;
  uint16_t cpu_freq_mhz;
} otl_cpu_status_t;

typedef struct otl_device_descriptor_t {
  uint16_t device_id;
  uint8_t device_class;
  uint16_t device_type;
  uint32_t capabilities;
  uint16_t control_modes;
  uint32_t min_period_ms;
  uint32_t max_period_ms;
  uint16_t max_period_count;
  uint8_t periodic_profiles;
  uint8_t channel_count;
  uint8_t name_len;
  char name[32];
} otl_device_descriptor_t;

typedef struct otl_channel_descriptor_t {
  uint8_t channel_id;
  uint8_t kind;
  uint8_t access;
  uint8_t data_type;
  uint8_t unit;
  uint16_t flags;
  float min;
  float max;
  float step;
  float default_value;
  uint8_t name_len;
  char name[32];
} otl_channel_descriptor_t;

typedef struct otl_motor_status_t {
  float position;
  float target;
  float velocity;
  uint8_t state;
  uint8_t limit_flags;
  uint8_t reserved[2];
  int64_t encoder_count;
  uint8_t encoder_valid;
  uint8_t reserved2[3];
  uint64_t utc_ns;
} otl_motor_status_t;

typedef struct otl_encoder_t {
  int64_t count;
  float angle_deg;
  float velocity_dps;
  uint64_t utc_ns;
  uint8_t index_valid;
  uint8_t reserved[7];
} otl_encoder_t;

typedef struct otl_device_status_t {
  uint8_t state;
  uint8_t fault;
  uint8_t reserved[2];
  uint32_t error_code;
  uint64_t utc_ns;
} otl_device_status_t;

typedef struct otl_periodic_status_t {
  uint32_t job_id;
  uint32_t period_ms;
  uint32_t next_in_ms;
  uint16_t count_total;
  uint16_t count_done;
  float current;
  uint8_t profile;
  uint8_t state;
  uint8_t reserved[2];
} otl_periodic_status_t;

typedef struct otl_periodic_start_t {
  uint8_t profile;
  uint32_t period_ms;
  uint16_t count;
  uint16_t duty_permille;
  float p1;
  float p2;
  float speed;
  float accel;
} otl_periodic_start_t;

typedef struct otl_start_result_t {
  uint32_t task_id;
  uint32_t session_id;
  uint32_t params_hash;
} otl_start_result_t;

typedef struct otl_active_task_t {
  uint32_t task_id;
  uint32_t session_id;
  uint8_t state;
  uint64_t started_utc_ns;
  uint32_t params_hash;
} otl_active_task_t;

typedef struct otl_format_progress_t {
  uint8_t state;
  uint8_t percent;
  uint32_t eta_s;
} otl_format_progress_t;

typedef struct otl_time_info_t {
  uint64_t utc_ns;
  uint64_t mono_ns;
  uint8_t sync_state;
  uint32_t uncertainty_ns;
} otl_time_info_t;

typedef struct otl_limits_t {
  uint32_t max_tp_message;
  uint32_t max_read_len;
  uint16_t max_chunk;
  uint8_t max_transfers;
  uint8_t max_subscriptions;
  uint16_t dedup_window_ms;
  uint8_t tp_seg_max;
  uint8_t reserved;
} otl_limits_t;

typedef struct otl_license_t {
  uint8_t state;       /* 0 authorized, 1 missing, 2 invalid, 3 expired, 4 bound */
  uint8_t flags;
  uint16_t detail;
  uint32_t expiry_utc;
  char info[64];
} otl_license_t;
#pragma pack(pop)

#define OTL_EVENT_LICENSE_UNLICENSED 0x0A01
#define OTL_CAP_LICENSE_STATUS (1ull << 25)
#define OTL_CAP_AUTOFOCUS (1ull << 28)

OTL_API const char* otl_version(void);
// Target architecture: x86, amd64, arm64, armhf, or unknown.
OTL_API const char* otl_arch(void);
// Pointer width in bits (32 or 64).
OTL_API uint32_t otl_pointer_bits(void);
OTL_API const char* otl_last_error(void);

OTL_API uint16_t otl_crc16(const uint8_t* data, uint32_t len);
OTL_API uint32_t otl_crc32c(const uint8_t* data, uint32_t len);

// Returns encoded frame length, or -1 on invalid arguments.
OTL_API int otl_frame_encode(uint32_t id, const uint8_t* tp, uint32_t tp_len, uint8_t* out,
                             uint32_t out_cap);
// Returns 0 on success, -1 on invalid arguments/protocol error.
OTL_API int otl_frame_decode(const uint8_t* data, uint32_t len, otl_frame_t* out);

// Number of TP segments for a message; -1 if the message is too large.
OTL_API int otl_tp_segment_count(uint32_t message_len);
// Copies segment `index` into out. Returns segment length, or -1.
OTL_API int otl_tp_segment(const uint8_t* message, uint32_t message_len, uint32_t index,
                           uint8_t* out, uint32_t out_cap);

// Loopback client with an internal mock device (for smoke tests).
OTL_API otl_client_t* otl_client_new_loopback(uint8_t node_id);
// TCP CP client targeting host:port (long connection).
OTL_API otl_client_t* otl_client_new_tcp(const char* host, uint16_t port, uint8_t node_id);
// Serial CP client. port: COMx / /dev/tty* / virtual serial path.
OTL_API otl_client_t* otl_client_new_serial(const char* port, uint32_t baud, uint8_t data_bits,
                                            uint8_t parity, uint8_t stop_bits, uint8_t flow,
                                            uint8_t node_id);
// In-process virtual serial pair with an internal mock device (for smoke tests).
OTL_API otl_client_t* otl_client_new_virtual_serial(uint8_t node_id);
OTL_API void otl_client_free(otl_client_t* client);

// UDP discovery: send MGMT identify to host:port (NULL host = 255.255.255.255) and collect replies.
// Returns 0 on success (count may be 0), -1 on transport/argument error. Copies at most capacity.
OTL_API int otl_discover(const char* host, uint16_t port, uint32_t timeout_ms,
                         otl_discovery_t* out, uint32_t capacity, uint32_t* count);

// Huafei protocol (legacy TCP 9001). All command functions return 0/-1.
OTL_API otl_huafei_t* otl_huafei_new(const char* host, uint16_t port);
OTL_API void otl_huafei_free(otl_huafei_t* client);
OTL_API int otl_huafei_start(otl_huafei_t* client);
OTL_API int otl_huafei_stop(otl_huafei_t* client);
OTL_API int otl_huafei_abort(otl_huafei_t* client);
OTL_API int otl_huafei_auto_calibration(otl_huafei_t* client);
OTL_API int otl_huafei_format_ssd(otl_huafei_t* client);
OTL_API int otl_huafei_set_flight_height(otl_huafei_t* client, uint32_t height);
OTL_API int otl_huafei_set_video_type(otl_huafei_t* client, uint32_t type);
OTL_API int otl_huafei_get_video_type(otl_huafei_t* client, uint32_t* type);
OTL_API int otl_huafei_get_need_space(otl_huafei_t* client, uint32_t runtime_s,
                                      uint32_t* need_mb);
OTL_API int otl_huafei_send_gps(otl_huafei_t* client, uint64_t utc_seconds, double longitude,
                                double latitude, float altitude, float yaw, float roll,
                                float pitch);
// 原始报文：发送 func + data 组帧，等待同 func 应答帧；out 收到应答 data（含 status 字节）。
OTL_API int otl_huafei_send_raw(otl_huafei_t* client, uint8_t func, const uint8_t* data,
                                uint32_t len, uint8_t* out, uint32_t out_cap,
                                uint32_t* out_len);
// Returns 1 when heartbeat copied, 0 on timeout, -1 on error.
OTL_API int otl_huafei_poll_heartbeat(otl_huafei_t* client, otl_huafei_heartbeat_t* out,
                                      uint32_t timeout_ms);
OTL_API int otl_huafei_reconnect(otl_huafei_t* client);
OTL_API void otl_huafei_set_timeout(otl_huafei_t* client, uint32_t timeout_ms);

// Huafei test device.
OTL_API otl_huafei_mock_t* otl_huafei_mock_new(uint16_t port, uint16_t* out_port);
OTL_API void otl_huafei_mock_free(otl_huafei_mock_t* device);

OTL_API int otl_client_identify(otl_client_t* client, otl_identity_t* out);
OTL_API int otl_client_identify_v2(otl_client_t* client, otl_identity_v2_t* out);

// 原始 CP 帧回调（调试抓包）：tx=1 发送、0 接收；data 为完整帧（含帧头/CRC）。
// 回调在 SDK 工作线程里同步调用，不要在回调里做阻塞操作。
typedef void (*otl_raw_frame_cb)(void* user, int tx, const uint8_t* data, uint32_t len);
OTL_API int otl_client_set_raw_frame_cb(otl_client_t* client, otl_raw_frame_cb cb, void* user);
OTL_API int otl_huafei_set_raw_frame_cb(otl_huafei_t* client, otl_raw_frame_cb cb, void* user);
// Generic request with an explicit TID (0 = auto); used for dedup tests.
OTL_API int otl_client_request_tid(otl_client_t* client, uint8_t svc, uint8_t grp, uint8_t obj,
                                   uint8_t sub, uint16_t tid, const uint8_t* args,
                                   uint32_t args_len, uint32_t timeout_ms, uint8_t* out,
                                   uint32_t out_cap, uint8_t* result);
OTL_API int otl_client_hello(otl_client_t* client, uint32_t client_epoch);
OTL_API int otl_client_reconnect(otl_client_t* client);
OTL_API int otl_client_subscribe(otl_client_t* client, uint8_t page, uint16_t period_ms,
                                 uint16_t ttl_s, uint16_t* granted_period_ms);
OTL_API int otl_client_poll_telemetry(otl_client_t* client, otl_telemetry_t* out,
                                      uint32_t timeout_ms);

// Returns data length, or a negative error code. result receives the protocol RESULT byte.
OTL_API int otl_client_get_optics_config(otl_client_t* client, otl_optics_config_t* out);
OTL_API int otl_client_set_optics_config(otl_client_t* client, const otl_optics_config_t* value,
                                         uint8_t* result);
OTL_API int otl_client_get_binning(otl_client_t* client, otl_binning_t* out);
OTL_API int otl_client_set_binning(otl_client_t* client, const otl_binning_t* value,
                                   uint8_t* result);
OTL_API int otl_client_get_trigger_mode(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_trigger_mode(otl_client_t* client, uint8_t value, uint8_t* result);
OTL_API int otl_client_get_output_mode(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_output_mode(otl_client_t* client, uint8_t value, uint8_t* result);
OTL_API int otl_client_get_altitude_reference(otl_client_t* client, float* value);
OTL_API int otl_client_set_altitude_reference(otl_client_t* client, float value, uint8_t* result);
OTL_API int otl_client_get_log_level(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_log_level(otl_client_t* client, uint8_t value, uint8_t* result);
OTL_API int otl_client_get_sensor_serial(otl_client_t* client, char* out, uint32_t capacity,
                                         uint32_t* length);
OTL_API int otl_client_get_device_type(otl_client_t* client, uint16_t* value);
OTL_API int otl_client_get_uptime_ms(otl_client_t* client, uint32_t* value);
OTL_API int otl_client_get_hardware_version(otl_client_t* client, uint16_t* value);
OTL_API int otl_client_get_capabilities_hash(otl_client_t* client, uint32_t* value);
OTL_API int otl_client_get_conformance_level(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_get_storage_health(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_get_error_last(otl_client_t* client, otl_error_record_t* out);
OTL_API int otl_client_get_exposure_us(otl_client_t* client, uint32_t* value);
OTL_API int otl_client_set_exposure_us(otl_client_t* client, uint32_t value,
                                       uint8_t* result);
OTL_API int otl_client_get_device_state(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_start_acquisition(otl_client_t* client, uint8_t mode,
                                         const char* name, otl_start_result_t* out,
                                         uint8_t* result);
OTL_API int otl_client_stop_acquisition(otl_client_t* client, uint8_t mode,
                                        uint8_t* result);
OTL_API int otl_client_abort_acquisition(otl_client_t* client, uint8_t reason,
                                         uint8_t* result);
OTL_API int otl_client_trigger(otl_client_t* client, uint8_t count, uint8_t* result);
OTL_API int otl_client_get_active_task(otl_client_t* client, otl_active_task_t* out);

OTL_API int otl_client_get_total_bytes(otl_client_t* client, uint64_t* value);
OTL_API int otl_client_get_free_bytes(otl_client_t* client, uint64_t* value);
OTL_API int otl_client_estimate_space(otl_client_t* client, uint32_t runtime_s, uint8_t mode,
                                      uint64_t* need_bytes);
OTL_API int otl_client_format_storage(otl_client_t* client, uint8_t target, uint8_t quick,
                                      uint32_t confirm, uint8_t* result);
OTL_API int otl_client_get_format_progress(otl_client_t* client, otl_format_progress_t* out);
OTL_API int otl_client_get_time_now(otl_client_t* client, otl_time_info_t* out);
OTL_API int otl_client_set_time(otl_client_t* client, uint64_t utc_ns,
                                uint32_t uncertainty_ns, uint64_t* applied_utc_ns);
OTL_API int otl_client_time_set(otl_client_t* client, uint64_t utc_ns,
                                 uint32_t uncertainty_ns, uint64_t* applied_utc_ns);
OTL_API int otl_client_get_preview_source(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_preview_source(otl_client_t* client, uint8_t source,
                                          uint8_t* result);
OTL_API int otl_client_get_preview_uri(otl_client_t* client, char* out, uint32_t out_cap,
                                       uint32_t* out_len);
/* 会话/文件（0x8:0x01..0x04） */
OTL_API int otl_client_list_sessions(otl_client_t* client, otl_session_entry_t* out,
                                     uint32_t capacity, uint32_t* count);
OTL_API int otl_client_describe_session(otl_client_t* client, uint32_t session_id,
                                        otl_session_entry_t* out);
OTL_API int otl_client_list_files(otl_client_t* client, uint32_t session_id,
                                  otl_file_entry_t* out, uint32_t capacity, uint32_t* count);
OTL_API int otl_client_read_file(otl_client_t* client, uint32_t session_id, uint16_t file_id,
                                 uint64_t offset, uint32_t length, uint8_t* out,
                                 uint32_t out_cap, uint32_t* out_len);
/* 预览源/状态/档位（0x7:0x01/0x03/0x04） */
OTL_API int otl_client_list_preview_sources(otl_client_t* client, otl_preview_source_t* out,
                                            uint32_t capacity, uint32_t* count);
OTL_API int otl_client_get_preview_state(otl_client_t* client, otl_preview_state_t* out);
OTL_API int otl_client_list_preview_profiles(otl_client_t* client, otl_preview_profile_t* out,
                                             uint32_t capacity, uint32_t* count);
OTL_API int otl_client_delete_session(otl_client_t* client, uint32_t session_id,
                                      uint32_t confirm, uint8_t* result);
OTL_API int otl_client_calibrate(otl_client_t* client, uint8_t type, uint8_t mode,
                                 uint8_t* result);
OTL_API int otl_client_preview_start(otl_client_t* client, uint8_t source, uint8_t profile,
                                     uint8_t transport, uint32_t* stream_id);
OTL_API int otl_client_preview_stop(otl_client_t* client, uint32_t stream_id,
                                    uint8_t* result);
OTL_API int otl_client_get_vendor_name(otl_client_t* client, char* out, uint32_t out_cap,
                                       uint32_t* out_len);
OTL_API int otl_client_get_product_name(otl_client_t* client, char* out, uint32_t out_cap,
                                        uint32_t* out_len);
OTL_API int otl_client_get_serial_string(otl_client_t* client, char* out, uint32_t out_cap,
                                         uint32_t* out_len);
OTL_API int otl_client_get_license_status(otl_client_t* client, otl_license_t* out);
OTL_API int otl_client_is_authorized(otl_client_t* client, int* out);
OTL_API int otl_client_get_capability_bitmap(otl_client_t* client, uint64_t* value);
OTL_API int otl_client_get_limits(otl_client_t* client, otl_limits_t* out);

OTL_API int otl_client_get_cp_link_select(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_cp_link_select(otl_client_t* client, uint8_t value,
                                          uint8_t* result);
OTL_API int otl_client_get_serial_port(otl_client_t* client, char* out, uint32_t out_cap,
                                       uint32_t* out_len);
OTL_API int otl_client_set_serial_port(otl_client_t* client, const char* port,
                                       uint8_t* result);
OTL_API int otl_client_get_serial_baud(otl_client_t* client, uint32_t* value);
OTL_API int otl_client_set_serial_baud(otl_client_t* client, uint32_t baud, uint8_t* result);
OTL_API int otl_client_get_serial_format(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_serial_format(otl_client_t* client, uint8_t format,
                                         uint8_t* result);
OTL_API int otl_client_get_serial_status(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_get_cp_link_active(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_reset(otl_client_t* client, uint8_t mode, uint8_t* result);

OTL_API int otl_client_read(otl_client_t* client, uint8_t grp, uint8_t obj, uint8_t sub,
                            uint8_t* out, uint32_t out_cap, uint8_t* result);

/* 带请求参数的 READ（如 0x1:0x05 descriptor：addr(u16)+sub(u8)） */
/* 对象字典（0x1:0x04 / 0x1:0x05） */
OTL_API int otl_client_get_dictionary(otl_client_t* client, otl_descriptor_t* out,
                                      uint32_t capacity, otl_dictionary_info_t* info);
OTL_API int otl_client_get_descriptor(otl_client_t* client, uint16_t addr, uint8_t sub,
                                      otl_descriptor_t* out);OTL_API int otl_client_read_args(otl_client_t* client, uint8_t grp, uint8_t obj, uint8_t sub,
                                 const uint8_t* args, uint32_t args_len, uint8_t* out,
                                 uint32_t out_cap, uint8_t* result);
OTL_API int otl_client_write(otl_client_t* client, uint8_t grp, uint8_t obj, uint8_t sub,
                             const uint8_t* data, uint32_t data_len, uint8_t* result);
OTL_API int otl_client_action(otl_client_t* client, uint8_t grp, uint8_t obj, uint8_t sub,
                              const uint8_t* args, uint32_t args_len, uint8_t* out,
                              uint32_t out_cap, uint8_t* result);

// OTL/1 v0.7 camera timing, exposure and telemetry (draft; not in v0.6 baseline).
OTL_API int otl_client_get_device_alias(otl_client_t* client, char* out, uint32_t out_cap,
                                        uint32_t* out_len);
OTL_API int otl_client_set_device_alias(otl_client_t* client, const char* alias,
                                        uint8_t* result);
OTL_API int otl_client_get_mount_path(otl_client_t* client, char* out, uint32_t out_cap,
                                      uint32_t* out_len);
OTL_API int otl_client_get_line_period_us(otl_client_t* client, uint32_t* value);
OTL_API int otl_client_set_line_period_us(otl_client_t* client, uint32_t value,
                                          uint8_t* result);
OTL_API int otl_client_get_frame_rate_x100(otl_client_t* client, uint32_t* value);
OTL_API int otl_client_set_frame_rate_x100(otl_client_t* client, uint32_t value,
                                           uint8_t* result);
OTL_API int otl_client_get_timing_mode(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_timing_mode(otl_client_t* client, uint8_t value,
                                       uint8_t* result);
OTL_API int otl_client_get_auto_exposure(otl_client_t* client, otl_auto_exposure_t* out);
OTL_API int otl_client_set_auto_exposure(otl_client_t* client,
                                         const otl_auto_exposure_t* value,
                                         uint8_t* result);
OTL_API int otl_client_get_auto_exposure_state(otl_client_t* client,
                                               otl_auto_exposure_state_t* out);
OTL_API int otl_client_auto_exposure_once(otl_client_t* client, uint16_t timeout_ms,
                                          uint8_t* result);
OTL_API int otl_client_autofocus(otl_client_t* client, uint8_t mode,
                                 const otl_roi_t* roi, uint16_t timeout_ms,
                                 otl_focus_result_t* out, uint8_t* result);
OTL_API int otl_client_get_capture_profile(otl_client_t* client,
                                           otl_capture_profile_t* out);
OTL_API int otl_client_set_capture_profile(otl_client_t* client,
                                           const otl_capture_profile_t* value,
                                           uint8_t* result);
OTL_API int otl_client_get_position(otl_client_t* client, otl_position_t* out);
OTL_API int otl_client_get_attitude(otl_client_t* client, otl_attitude_t* out);
OTL_API int otl_client_get_flight_status(otl_client_t* client, otl_flight_status_t* out);
OTL_API int otl_client_get_time_sync_status(otl_client_t* client,
                                            otl_time_sync_status_t* out);

OTL_API int otl_client_get_rgb_focus(otl_client_t* client, int32_t* value);
OTL_API int otl_client_set_rgb_focus(otl_client_t* client, int32_t value, uint8_t* result);
OTL_API int otl_client_get_rgb_ev_x10(otl_client_t* client, int16_t* value);
OTL_API int otl_client_set_rgb_ev_x10(otl_client_t* client, int16_t value, uint8_t* result);
OTL_API int otl_client_get_lens_focal_mm(otl_client_t* client, float* value);
OTL_API int otl_client_set_lens_focal_mm(otl_client_t* client, float value, uint8_t* result);

OTL_API int otl_client_get_storage_target(otl_client_t* client, uint8_t* value);
OTL_API int otl_client_set_storage_target(otl_client_t* client, uint8_t value,
                                          uint8_t* result);

OTL_API int otl_client_get_gimbal_state(otl_client_t* client, otl_gimbal_state_t* out);
OTL_API int otl_client_get_gimbal_limits(otl_client_t* client, otl_gimbal_limits_t* out);
OTL_API int otl_client_gimbal_control(otl_client_t* client,
                                      const otl_gimbal_control_t* value, uint8_t* result);
OTL_API int otl_client_gimbal_reset(otl_client_t* client, uint8_t mode, uint8_t* result);
OTL_API int otl_client_gimbal_sweep_start(otl_client_t* client,
                                          const otl_gimbal_sweep_start_t* value,
                                          uint8_t* result);
OTL_API int otl_client_gimbal_sweep_stop(otl_client_t* client, uint8_t* result);
OTL_API int otl_client_get_gimbal_sweep_status(otl_client_t* client,
                                               otl_gimbal_sweep_status_t* out);

OTL_API int otl_client_copy_session(otl_client_t* client, uint32_t source_session,
                                    const char* destination_name, uint32_t confirm,
                                    uint32_t* job_id);
OTL_API int otl_client_get_copy_progress(otl_client_t* client, uint32_t job_id,
                                         otl_copy_progress_t* out);

OTL_API int otl_client_get_power_status(otl_client_t* client, otl_power_status_t* out);
OTL_API int otl_client_get_cpu_status(otl_client_t* client, otl_cpu_status_t* out);
OTL_API int otl_client_shutdown(otl_client_t* client, uint8_t mode, uint8_t* result);

// Generic device control: 32-bit uid = NODE(8) | DEVICE_ID(16) | CHANNEL(8).
OTL_API uint32_t otl_device_uid(uint8_t node, uint16_t device_id, uint8_t channel);
OTL_API int otl_client_get_device_count(otl_client_t* client, uint16_t* count);
OTL_API int otl_client_list_device_ids(otl_client_t* client, uint16_t* out, uint32_t capacity,
                                       uint32_t* count);
OTL_API int otl_client_get_device_descriptor(otl_client_t* client, uint16_t device_id,
                                             otl_device_descriptor_t* out);
OTL_API int otl_client_list_channel_ids(otl_client_t* client, uint16_t device_id,
                                        uint8_t* out, uint32_t capacity, uint32_t* count);
OTL_API int otl_client_get_channel_descriptor(otl_client_t* client, uint32_t uid,
                                              otl_channel_descriptor_t* out);
OTL_API int otl_client_control_bool(otl_client_t* client, uint32_t uid, uint8_t value,
                                    uint8_t* result);
OTL_API int otl_client_control_numeric(otl_client_t* client, uint32_t uid, float value,
                                       uint8_t* result);
OTL_API int otl_client_move_angle(otl_client_t* client, uint32_t uid, float angle_deg,
                                  float speed_dps, float accel_dps2, uint8_t mode,
                                  uint8_t* result);
OTL_API int otl_client_move_travel(otl_client_t* client, uint32_t uid, float travel_mm,
                                   float speed_mm_s, float accel_mm_s2, uint8_t mode,
                                   uint8_t* result);
OTL_API int otl_client_home_motor(otl_client_t* client, uint32_t uid, uint8_t direction,
                                  uint8_t* result);
OTL_API int otl_client_stop_motor(otl_client_t* client, uint32_t uid, uint8_t mode,
                                  uint8_t* result);
OTL_API int otl_client_get_motor_status(otl_client_t* client, uint32_t uid,
                                        otl_motor_status_t* out);
OTL_API int otl_client_read_sensor_bool(otl_client_t* client, uint32_t uid, uint8_t* value);
OTL_API int otl_client_read_sensor_numeric(otl_client_t* client, uint32_t uid, float* value);
OTL_API int otl_client_read_encoder(otl_client_t* client, uint32_t uid, otl_encoder_t* out);
OTL_API int otl_client_get_device_status(otl_client_t* client, uint32_t uid,
                                         otl_device_status_t* out);
OTL_API int otl_client_start_periodic(otl_client_t* client, uint32_t uid,
                                      const otl_periodic_start_t* value, uint8_t* result);
OTL_API int otl_client_stop_periodic(otl_client_t* client, uint32_t uid, uint8_t mode,
                                     uint8_t* result);
OTL_API int otl_client_get_periodic_status(otl_client_t* client, uint32_t uid,
                                           otl_periodic_status_t* out);

// Returns 1 when an event was copied, 0 on timeout, negative on error.
OTL_API int otl_client_poll_event(otl_client_t* client, otl_event_t* out, uint32_t timeout_ms);

// TCP mock device. port may be 0; actual bound port is written to out_port.
OTL_API otl_device_t* otl_device_new_tcp(uint16_t port, uint8_t node_id, uint16_t* out_port);
OTL_API void otl_device_free(otl_device_t* device);
// Close the currently accepted CP connection (test helper).
OTL_API void otl_device_drop_client(otl_device_t* device);
OTL_API void otl_device_set_silent_once(otl_device_t* device, int silent);
// Test helper: set the mock identity strings (max 16/16/64 UTF-8 bytes).
OTL_API int otl_device_set_identity_strings(otl_device_t* device, const char* vendor,
                                             const char* product, const char* serial);
OTL_API uint16_t otl_device_bp_port(otl_device_t* device);
OTL_API uint16_t otl_device_udp_port(otl_device_t* device);
OTL_API uint16_t otl_device_rtsp_port(otl_device_t* device);

// Read-only BP transfer. Returns 0 on success, -1 on error; out_len is required.
OTL_API int otl_bp_read(const char* host, uint16_t port, uint32_t session_id, uint16_t file_id,
                        uint64_t offset, uint64_t length, uint8_t* out, uint32_t out_cap,
                        uint32_t* out_len);

#ifdef __cplusplus
}
#endif

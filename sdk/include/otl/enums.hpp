// ============================================================================
//  enums.hpp —— OTL/1 协议定义的枚举与名称（上位机可直接引用，无需猜数值）
//
//  说明：
//    * 这里只包含**协议/对象字典明确给出**的枚举；
//    * 设备私有或由设备文档定义的字段（fix_type、flight_status、time_sync.source 等）
//      不在这里臆造名称——未知值请按数值显示，见 docs/枚举与状态.md。
//
//  用法：
//    #include "otl/enums.hpp"
//    printf("%s\n", otl::enums::device_state_name(state));
// ============================================================================
#ifndef OTL_ENUMS_HPP
#define OTL_ENUMS_HPP

#include <cstdint>

namespace otl {
namespace enums {

/* 设备状态（遥测页 1 device_state / 0x0:0x03） */
inline const char* device_state_name(std::uint8_t value) {
    switch (value) {
        case 0: return "INIT";
        case 1: return "SELF_TEST";
        case 2: return "IDLE";
        case 3: return "ACQUIRING";
        case 4: return "STOPPING";
        case 5: return "FAULT";
        case 6: return "MAINTENANCE";
        case 7: return "SLEEP";
        default: return "UNKNOWN";
    }
}

/* 任务状态（遥测页 1 task_state / 0x3:0x10） */
inline const char* task_state_name(std::uint8_t value) {
    switch (value) {
        case 0: return "NONE";
        case 1: return "STARTING";
        case 2: return "RUNNING";
        case 3: return "STOPPING";
        case 4: return "COMPLETED";
        case 5: return "FAILED";
        case 6: return "ABORTED";
        default: return "UNKNOWN";
    }
}

/* acquire.start 的 mode */
inline const char* acquire_mode_name(std::uint8_t value) {
    switch (value) {
        case 0: return "IMMEDIATE";
        case 1: return "EXTERNAL_TRIGGER";
        case 2: return "SOFTWARE_TRIGGER";
        default: return "UNKNOWN";
    }
}

/* 完成事件公共头里的 result（注意：不是普通应答的 RESULT 码表） */
inline const char* completion_result_name(std::uint8_t value) {
    switch (value) {
        case 0: return "SUCCESS";
        case 1: return "FAILED";
        case 2: return "ABORTED";
        case 3: return "REJECTED";
        default: return "UNKNOWN";
    }
}

/* 完成事件公共头里的 job_kind */
inline const char* job_kind_name(std::uint8_t value) {
    switch (value) {
        case 1: return "ACQUISITION";
        case 2: return "SESSION_DELETE";
        case 3: return "CALIBRATE_OR_FORMAT";
        case 4: return "PREVIEW";
        default: return "UNKNOWN";
    }
}

/* 事件等级（0x5:0x04 事件头 class；class_mask 的 bit0..3 同义） */
inline const char* event_class_name(std::uint8_t value) {
    switch (value) {
        case 0: return "INFO";
        case 1: return "WARN";
        case 2: return "ERROR";
        case 3: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

/* 0x0013 task.finished 的 finish_reason */
enum class FinishReason : std::uint8_t {
    HOST_STOP = 0,
    DURATION = 1,
    CAMERA_STOP = 2,
    STORAGE_LOW = 3,
    ERROR = 4,
    ABORT = 5,
};

/* 返回协议名称；未定义值返回 nullptr，由调用方按原始数字显示 */
inline const char* finish_reason_name(std::uint8_t value) {
    switch (value) {
        case 0: return "host-stop";
        case 1: return "duration";
        case 2: return "camera-stop";
        case 3: return "storage-low";
        case 4: return "error";
        case 5: return "abort";
        default: return nullptr;
    }
}
/* 格式化进度 state（0x5:0x06） */
inline const char* format_state_name(std::uint8_t value) {
    switch (value) {
        case 0: return "IDLE";
        case 1: return "RUNNING";
        case 2: return "DONE";
        case 3: return "FAILED";
        default: return "UNKNOWN";
    }
}

/* 串口状态（0x0:0x1E） */
inline const char* serial_status_name(std::uint8_t value) {
    switch (value) {
        case 0: return "CLOSED";
        case 1: return "OPEN";
        case 2: return "ERROR";
        case 3: return "NOT_CONFIGURED";
        default: return "UNKNOWN";
    }
}

/* 当前 CP 承载（0x0:0x1F） */
inline const char* cp_link_active_name(std::uint8_t value) {
    switch (value) {
        case 0: return "ETHERNET";
        case 1: return "HARDWARE_SERIAL";
        case 2: return "VIRTUAL_SERIAL";
        default: return "UNKNOWN";
    }
}

/* 云台状态（GimbalState.mode，0x9:0x01） */
inline const char* gimbal_mode_name(std::uint8_t value) {
    switch (value) {
        case 0: return "OFF";
        case 1: return "FOLLOW";
        case 2: return "LOCK";
        case 3: return "FREE";
        case 4: return "SWEEP";
        default: return "UNKNOWN";
    }
}

/* 云台复位状态（GimbalState.reset_state） */
inline const char* gimbal_reset_state_name(std::uint8_t value) {
    switch (value) {
        case 0: return "IDLE";
        case 1: return "RESETTING";
        case 2: return "DONE";
        case 3: return "FAILED";
        default: return "UNKNOWN";
    }
}

/* 云台控制模式（GimbalControl.mode，0x9:0x10）——与 GimbalState.mode 是两套枚举 */
inline const char* gimbal_control_mode_name(std::uint8_t value) {
    switch (value) {
        case 0: return "ABSOLUTE";
        case 1: return "RELATIVE";
        case 2: return "SPEED";
        default: return "UNKNOWN";
    }
}

/* 能力位名称（0x1:0x01，位号 0..63；标准位定义见 docs/上位机能力适配.md） */
inline const char* capability_name(unsigned bit) {
    switch (bit) {
        case 0: return "PARAMS";
        case 1: return "ACQUIRE";
        case 2: return "ABORT";
        case 3: return "STORAGE";
        case 4: return "SPACE_ESTIMATE";
        case 5: return "FORMAT";
        case 6: return "CALIBRATE";
        case 7: return "SESSION_FILE";
        case 8: return "REALTIME_STREAM";
        case 9: return "PREVIEW_MAIN";
        case 10: return "PREVIEW_RGB";
        case 11: return "PREVIEW_WATERFALL";
        case 12: return "PREVIEW_SOURCE_SWITCH";
        case 13: return "GPS_ATTITUDE";
        case 14: return "TIME_SYNC";
        case 15: return "MULTI_TASK";
        case 16: return "GIMBAL";
        case 17: return "LOG";
        case 18: return "BP";
        case 19: return "PARAM_PERSIST";
        case 20: return "RUNTIME_PARAM_CHANGE";
        case 21: return "FAULT_CLEAR";
        case 22: return "FIRMWARE_UPDATE";
        case 23: return "MULTI_HOST";
        case 24: return "CP_SERIAL";
        case 25: return "LICENSE_STATUS";
        case 26: return "AUTO_EXPOSURE";
        case 27: return "TIMING_MODE";
        case 28: return "AUTOFOCUS";
        default: return "UNKNOWN";
    }
}

/* 普通应答 RESULT 码（READ/WRITE/ACTION 应答） */
inline const char* result_name(std::uint8_t value) {
    switch (value) {
        case 0x00: return "OK";
        case 0x01: return "ACCEPTED";
        case 0x02: return "INVALID";
        case 0x03: return "STATE";
        case 0x04: return "UNSUPPORTED";
        case 0x05: return "BUSY";
        case 0x06: return "DENIED";
        case 0x07: return "FAILED";
        default: return "UNKNOWN";
    }
}

}  // namespace enums
}  // namespace otl

#endif  // OTL_ENUMS_HPP

/* Huafei legacy protocol C ABI example. */
#include <stdio.h>

#include "otl/otl_c_api.h"

int main(void) {
  uint16_t port = 0;
  otl_huafei_mock_t* device = otl_huafei_mock_new(0, &port);
  if (device == NULL) {
    fprintf(stderr, "mock create failed: %s\n", otl_last_error());
    return 1;
  }

  otl_huafei_t* camera = otl_huafei_new("127.0.0.1", port);
  if (camera == NULL) {
    fprintf(stderr, "connect failed: %s\n", otl_last_error());
    otl_huafei_mock_free(device);
    return 1;
  }

  otl_huafei_heartbeat_t heartbeat;
  if (otl_huafei_poll_heartbeat(camera, &heartbeat, 1000) < 0) {
    fprintf(stderr, "heartbeat failed: %s\n", otl_last_error());
  } else {
    printf("heartbeat: total=%u MB free=%u MB status=%u\n", heartbeat.total_mb,
           heartbeat.free_mb, (unsigned)heartbeat.project_status);
  }

  if (otl_huafei_start(camera) != 0) {
    fprintf(stderr, "start failed: %s\n", otl_last_error());
  }
  otl_huafei_set_timeout(camera, 60000);
  if (otl_huafei_set_flight_height(camera, 120) != 0) {
    fprintf(stderr, "height failed: %s\n", otl_last_error());
  }

  uint32_t need_mb = 0;
  if (otl_huafei_get_need_space(camera, 60, &need_mb) == 0) {
    printf("need_space_60s=%u MB\n", need_mb);
  }

  if (otl_huafei_set_video_type(camera, 2) != 0) {
    fprintf(stderr, "video set failed: %s\n", otl_last_error());
  }
  uint32_t video_type = 0;
  if (otl_huafei_get_video_type(camera, &video_type) == 0) {
    printf("video_type=%u\n", video_type);
  }

  if (otl_huafei_send_gps(camera, 1794363258ULL, 116.4, 39.9, 100.0f, 1.0f, 2.0f,
                          3.0f) != 0) {
    fprintf(stderr, "gps failed: %s\n", otl_last_error());
  }
  if (otl_huafei_stop(camera) != 0) {
    fprintf(stderr, "stop failed: %s\n", otl_last_error());
  }

  otl_huafei_free(camera);
  otl_huafei_mock_free(device);
  return 0;
}

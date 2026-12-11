/*
 * OTL SDK C ABI example.
 *
 * All calls are typed business APIs: no object addresses, byte arrays or manual
 * little-endian encoding.
 */
#include <stdint.h>
#include <stdio.h>

#include "otl/otl_c_api.h"

static int fail(otl_client_t* client, const char* what) {
  fprintf(stderr, "%s failed: %s\n", what, otl_last_error());
  if (client != NULL) otl_client_free(client);
  return 1;
}

int main(void) {
  otl_client_t* client = otl_client_new_loopback(1);
  if (client == NULL) {
    fprintf(stderr, "create loopback client failed: %s\n", otl_last_error());
    return 1;
  }

  printf("OTL SDK %s, target %s (%u-bit)\n", otl_version(), otl_arch(),
         (unsigned)otl_pointer_bits());

  otl_identity_v2_t identity;
  if (otl_client_identify_v2(client, &identity) < 0) return fail(client, "identify");
  printf("identity: node=%u vendor=%s product=%s\n", (unsigned)identity.node_id,
         identity.vendor, identity.product);

  uint32_t exposure_us = 0;
  if (otl_client_get_exposure_us(client, &exposure_us) < 0) return fail(client, "get exposure");
  printf("exposure: %u us\n", (unsigned)exposure_us);

  uint8_t result = 0;
  if (otl_client_set_exposure_us(client, 1234, &result) < 0) return fail(client, "set exposure");
  printf("set exposure: result=%u\n", (unsigned)result);

  uint32_t frame_rate = 0;
  if (otl_client_get_frame_rate_x100(client, &frame_rate) < 0) return fail(client, "get frame rate");
  printf("frame rate: %.2f fps\n", frame_rate / 100.0);

  uint8_t device_state = 0;
  if (otl_client_get_device_state(client, &device_state) < 0) return fail(client, "device state");
  printf("device state: %u\n", (unsigned)device_state);

  if (otl_client_hello(client, 0x12345678u) < 0) return fail(client, "hello");

  otl_start_result_t started;
  if (otl_client_start_acquisition(client, 0, "demo_line_scan", &started, &result) < 0) {
    return fail(client, "start acquisition");
  }
  printf("start: task=0x%08X session=0x%08X result=%u\n", (unsigned)started.task_id,
         (unsigned)started.session_id, (unsigned)result);

  otl_active_task_t active;
  if (otl_client_get_active_task(client, &active) < 0) return fail(client, "active task");
  printf("active: task=0x%08X state=%u\n", (unsigned)active.task_id, (unsigned)active.state);

  if (otl_client_stop_acquisition(client, 0, &result) < 0) return fail(client, "stop acquisition");
  printf("stop: result=%u\n", (unsigned)result);

  otl_event_t event;
  for (int i = 0; i < 5; ++i) {
    const int got = otl_client_poll_event(client, &event, 500);
    if (got < 0) return fail(client, "poll event");
    if (got == 0) continue;
    printf("event: seq=%u code=0x%04X\n", (unsigned)event.seq, (unsigned)event.code);
    if (event.code == 0x0010) break;
  }

  otl_telemetry_t telemetry;
  if (otl_client_poll_telemetry(client, &telemetry, 1000) > 0) {
    printf("telemetry: seq=%u len=%u\n", (unsigned)telemetry.seq, (unsigned)telemetry.data_len);
  }

  uint16_t device_count = 0;
  if (otl_client_get_device_count(client, &device_count) < 0) return fail(client, "device count");
  printf("defined devices: %u\n", (unsigned)device_count);

  otl_client_free(client);
  return 0;
}

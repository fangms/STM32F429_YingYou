#include "hwtest_io.h"
#include "ntc_temperature.h"
#include <string.h>

unsigned HWTest_NTCConvert(uint16_t raw, int16_t compensation10, int32_t *temperature10)
{ return (unsigned)NTC_Convert(raw,compensation10,temperature10); }

bool HWTest_LoRaFrame(const uint8_t *frame, size_t length, uint8_t address, uint8_t out[7])
{
  if (frame == NULL || out == NULL || length != 10u ||
      frame[0] != 0xC1u || frame[1] != address || frame[2] != 7u) return false;
  if (address != 0u && address != 0x80u) return false;
  if (address == 0u && frame[8] > 83u) return false; /* 400MHz variant CH=0..83. */
  bool all_ff = true, all_zero = true;
  for (unsigned i = 3u; i < 10u; ++i) {
    if (frame[i] != 0xFFu) all_ff = false;
    if (frame[i] != 0u) all_zero = false;
  }
  if (all_ff || (address == 0x80u && all_zero)) return false;
  memcpy(out, frame + 3u, 7u);
  return true;
}

const char *HWTest_ResultName(HWTestResult result)
{
  static const char *const names[] = {"NOT TESTED", "RUNNING", "PASS", "FAIL", "STOPPED"};
  return (unsigned)result < sizeof names / sizeof names[0] ? names[result] : "INVALID";
}

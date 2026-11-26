#ifndef BOARD_SSD2828_H
#define BOARD_SSD2828_H

#include "ssd2828_bus.h"

typedef struct {
  const char *phase;
  uint16_t last_isr;
  uint8_t last_command;
  bool commands_sent, video_enabled;
  bool register_mismatch;
  uint8_t failed_register;
  uint16_t expected, actual;
} BoardSSD2828_DisplayReport;

/* Optional main-thread service between waits/transactions; never reenter this
   driver. NULL keeps the original synchronous HWTEST behaviour. */
void BoardSSD2828_SetService(void (*service)(void));
/* Same power/command profile without requesting light. APP holds PD13 LOW
   until its first committed frame; subsequent recovery keeps the light off. */
SSD2828_Status BoardSSD2828_StartPanelDark(bool rgb_scan_ready, BoardSSD2828_DisplayReport *report);
bool BoardSSD2828_SetBacklight(bool on);
/* Active-video, read-only check of ID and fixed configuration; no status clear. */
SSD2828_Status BoardSSD2828_CheckVideo(BoardSSD2828_DisplayReport *report);

SSD2828_Status BoardSSD2828_Probe(SSD2828_ProbeReport *report);
/* Optional boot diagnostic, after Probe and before StartPanel. Reads 0C/0A/0B,
   always powers down/resets and probes again. Return value is RESTORE status,
   not panel acceptance; detailed diagnostic results are printed separately. */
SSD2828_Status BoardSSD2828_CollectPanelEvidence(SSD2828_ProbeReport *probe);
/* Call after a fresh probe PASS and LTDC starts with valid pixels or a disabled
   layer/background. On failure panel/bridge power and backlight are shut down. */
SSD2828_Status BoardSSD2828_StartPanel(bool rgb_scan_ready, BoardSSD2828_DisplayReport *report);

#define BOARD_SSD2828_SNAPSHOT_COUNT 18u
typedef struct {
  uint8_t registers[BOARD_SSD2828_SNAPSHOT_COUNT];
  uint16_t values[BOARD_SSD2828_SNAPSHOT_COUNT];
  unsigned count;
} BoardSSD2828_Snapshot;
SSD2828_Status BoardSSD2828_ReadSnapshot(BoardSSD2828_Snapshot *snapshot);
/* Active panel: same edge is read-only; alternate edge requires a full restart. */
SSD2828_Status BoardSSD2828_SetSamplingEdge(bool falling, BoardSSD2828_DisplayReport *report);
SSD2828_Status BoardSSD2828_SetBIST(bool enable, BoardSSD2828_DisplayReport *report);
void BoardSSD2828_Shutdown(void);
#endif

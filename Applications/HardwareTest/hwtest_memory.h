#ifndef HWTEST_MEMORY_H
#define HWTEST_MEMORY_H
#include "board_sdram.h"
/* Boot-only destructive quick check: sparse full address space + frame range.
   tested_bytes reports the frame range, never a full-capacity qualification. */
BoardSDRAM_Status HWTestMemory_Quick(volatile uint16_t *memory, size_t total_bytes,
                                    size_t frame_bytes, BoardSDRAM_Report *report);
#endif

#ifndef HWTEST_FLASH_H
#define HWTEST_FLASH_H
#include "spi_nor.h"
#define HWFLASH_BASE 0xE00000u
#define HWFLASH_OWNER HWFLASH_BASE
#define HWFLASH_RECORD 0xE01000u
#define HWFLASH_PATTERN 0xE02000u
#define HWFLASH_PATTERN_SIZE 8192u
#define HWFLASH_PACKAGE 0xF00000u
#define HWFLASH_PACKAGE_SIZE 0x100000u

typedef enum { FLASH_NOT_RUN, FLASH_RUNNING, FLASH_PASS, FLASH_FAIL, FLASH_STOPPED } FlashResult;
typedef enum { RET_CHECKING, RET_EMPTY, RET_PASS, RET_INCOMPLETE, RET_UNKNOWN, RET_FAIL } FlashRetention;
typedef enum {
  FP_PROBE, FP_OWNER_READ, FP_BLANK_SCAN, FP_RECORD_READ, FP_RETENTION,
  FP_IDLE, FP_GUARDS, FP_CLAIM, FP_CLAIM_CHECK, FP_INVALIDATE, FP_INVALID_CHECK,
  FP_PATTERN_ERASE, FP_PATTERN_BLANK, FP_PATTERN_WRITE, FP_PATTERN_READ,
  FP_PACKAGE_ERASE, FP_PACKAGE_BLANK, FP_PACKAGE_WRITE, FP_PACKAGE_READ,
  FP_GUARD_CHECK, FP_COMMIT, FP_COMMIT_CHECK
} FlashPhase;
typedef struct {
  FlashResult result;
  FlashRetention retention;
  FlashPhase phase;
  NorResult transport;
  uint32_t done, total, elapsed_ms, bad_address, crc;
  uint8_t expected, actual, id[3], sr1, sr2;
  bool ready, owned, waiting, mismatch;
  const char *error;
} HWFlashInfo;
typedef struct {
  SpiNor nor;
  HWFlashInfo info;
  uint32_t started, wait_started, wait_limit, cursor, crc_state, expected_crc, stored_crc;
  uint8_t buffer[256], guards[48];
  unsigned pattern;
  bool cancel;
} HWFlash;
void HWFlash_Init(HWFlash *test, NorBus bus, uint32_t tick);
bool HWFlash_Start(HWFlash *test, uint32_t tick);
void HWFlash_Stop(HWFlash *test);
void HWFlash_Update(HWFlash *test, uint32_t tick);
const char *HWFlash_PhaseName(FlashPhase phase);
const char *HWFlash_RetentionName(FlashRetention retention);
const char *HWFlash_ResultName(FlashResult result);
#endif

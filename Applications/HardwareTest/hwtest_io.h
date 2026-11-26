#ifndef HWTEST_IO_H
#define HWTEST_IO_H
void HWTestIO_USART1_IRQHandler(void);
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hwtest_flash.h"

typedef enum { HWTEST_NOT_RUN, HWTEST_RUNNING, HWTEST_PASS, HWTEST_FAIL, HWTEST_STOPPED } HWTestResult;
#define HWTEST_RX_DISPLAY 48u
typedef struct {
  uint8_t bytes[HWTEST_RX_DISPLAY];
  unsigned size;
  uint32_t omitted;
  uint32_t updated_tick;
} HWTestRxData;
typedef struct {
  uint16_t raw;
  int32_t temperature10;
  unsigned condition; /* 0=estimated, 1=short?, 2=open?, 3=range, 4=ADC error */
  bool valid;
} HWTestNTC;
typedef struct {
  HWTestResult state;
  uint32_t attempts, ok, timeouts, errors;
  uint8_t config[7], product[7];
  bool config_valid, product_valid;
} HWTestLoRa;
typedef struct {
  HWTestNTC ntc[2];
  HWTestLoRa lora;
  HWFlashInfo flash;
  uint32_t flow_pulses, flow_millihz, radar_events;
  uint32_t uart_rx[5], uart_errors[5], uart_drops[5]; /* LOG,U5,H863,VOICE,TDS */
  HWTestRxData rx[5]; /* Current receive batch only. Replaced by the next batch; no history. */
  uint32_t reset_flags, flow_remaining_ms;
  bool flow_power;
} HWTestIO;

/* Test application service; never linked into the future product target. */
void HWTestIO_Init(void);
void HWTestIO_Update(uint32_t tick);
const HWTestIO *HWTestIO_Get(void);
void HWTestIO_Stop(void);
void HWTestIO_StartFlash(void);
void HWTestIO_StartLoRa(void);
void HWTestIO_ToggleFlow(uint32_t tick);

/* Pure functions shared with host tests; no hardware side effects. */
unsigned HWTest_NTCConvert(uint16_t raw, int16_t compensation10, int32_t *temperature10);
bool HWTest_LoRaFrame(const uint8_t *frame, size_t length, uint8_t address, uint8_t out[7]);
const char *HWTest_ResultName(HWTestResult result);
#endif

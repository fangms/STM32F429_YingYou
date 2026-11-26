#ifndef PRODUCT_IO_H
#define PRODUCT_IO_H
#include "product_control.h"
/* Actual sensor transfer function and safe input voltage are not known yet. */
#define APP_PRESSURE_CONFIGURED 0
#define APP_PRESSURE_STOP_RAW 0u
#define APP_PRESSURE_RECOVER_RAW 0u
#if APP_PRESSURE_CONFIGURED && (APP_PRESSURE_STOP_RAW==0 || APP_PRESSURE_RECOVER_RAW<=APP_PRESSURE_STOP_RAW || APP_PRESSURE_RECOVER_RAW>=4091)
#error "Verified pressure thresholds and input adaptation are required"
#endif
typedef struct {
  AppInputs inputs;
  unsigned short_keys, long_keys,keys_down;
  bool radar_level;
  uint32_t lora_bytes, lora_errors, lora_last_at, flow_pulses;
  bool lora_received;
} AppIO;
void AppIO_Init(void);
const AppIO *AppIO_Update(uint32_t now,bool display_ok);
void AppIO_Pump(bool on);
void AppIO_Beep(void);
void AppIO_Safe(void);
bool AppIO_WatchdogStart(void);
void AppIO_WatchdogFeed(void);
#endif

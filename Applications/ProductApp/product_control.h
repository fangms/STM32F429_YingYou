#ifndef PRODUCT_CONTROL_H
#define PRODUCT_CONTROL_H
#include <stdbool.h>
#include <stdint.h>
#include "product_antifreeze.h"

#define APP_MIN_RUN_MS 30000u
#define APP_MAX_RUN_MS 600000u
#define APP_SAMPLE_MAX_AGE_MS 1000u
/* auto_sleep is a timeout option (product_screen_policy.h), not a boolean. */
typedef struct { uint32_t target10, duration_s, language, care, portrait, auto_sleep, radar_wake, pressure_enabled, antifreeze_enabled; } AppSettings;
typedef enum { APP_OFF, APP_READY, APP_RUNNING } AppMode;
typedef enum {
  APP_OK, APP_STOP_TEMPERATURE, APP_STOP_TIME, APP_STOP_MANUAL,
  APP_NO_WATER, APP_WATER_FAULT, APP_PRESSURE_FAULT, APP_PRESSURE_UNSET,
  APP_DISPLAY_FAULT, APP_OVERRUN
} AppReason;
typedef enum { APP_REQUEST_NONE, APP_REQUEST_POWER, APP_REQUEST_CYCLE } AppRequest;
typedef struct {
  int32_t water10, ambient10;
  uint16_t water_raw, ambient_raw, pressure_raw;
  uint32_t sampled_at,pressure_at;
  uint16_t pressure_display_raw;
  bool pressure_sample_ok; /* Independent from calibrated pressure_valid. */
  bool sampled, water_valid, ambient_valid, pressure_configured, pressure_valid;
  bool supply_ok, flow, display_ok;
} AppInputs;
typedef struct {
  AppSettings settings;
  AppFrost frost;
  AppMode mode;
  AppReason fault, reason;
  uint32_t started_at, elapsed_ms, cycles;
  bool flow_armed,automation_suspended;
} AppControl;
AppSettings AppSettings_Default(void);
bool AppSettings_Valid(const AppSettings *s);
void AppControl_Init(AppControl *s, const AppSettings *settings);
void AppControl_Step(AppControl *s, const AppInputs *in, uint32_t now, AppRequest request);
bool AppControl_Pump(const AppControl *s);
bool AppNTC_Convert(uint16_t raw, int16_t compensation10, int32_t *temperature10);
#endif

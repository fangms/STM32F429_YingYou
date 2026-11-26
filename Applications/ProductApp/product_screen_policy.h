#ifndef PRODUCT_SCREEN_POLICY_H
#define PRODUCT_SCREEN_POLICY_H
#include <stdbool.h>
#include <stdint.h>

/* User confirmed 2026-11-25: HIGH=presence, LOW=absence. Display wake only. */
#ifndef APP_RADAR_ACTIVE_LEVEL
#define APP_RADAR_ACTIVE_LEVEL 1
#endif
#if APP_RADAR_ACTIVE_LEVEL < -1 || APP_RADAR_ACTIVE_LEVEL > 1
#error "Radar active level must be -1 (unknown), 0 or 1"
#endif
#define APP_SCREEN_IDLE_MS 30000u
/* Keep legacy 0=never / 1=enabled; the menu traverses 1,2,3,4,0. */
enum { APP_SLEEP_NEVER, APP_SLEEP_30S, APP_SLEEP_1MIN, APP_SLEEP_3MIN,
       APP_SLEEP_5MIN, APP_SLEEP_COUNT };
uint32_t AppScreenPolicy_TimeoutMs(uint32_t option);
typedef struct {
  uint32_t activity_at,scan_at,candidate_at,events;
  int active_level;
  bool awake,level,candidate,settled,swallow_keys;
} AppScreenPolicy;
void AppScreenPolicy_Init(AppScreenPolicy *,uint32_t now,bool radar_high,int active_level);
void AppScreenPolicy_Activity(AppScreenPolicy *,uint32_t now);
void AppScreenPolicy_Keys(AppScreenPolicy *,uint32_t now,unsigned down,bool running,
                          unsigned *short_keys,unsigned *long_keys);
void AppScreenPolicy_Update(AppScreenPolicy *,uint32_t now,bool radar_high,
                            uint32_t timeout_ms,bool radar_enabled);
#endif

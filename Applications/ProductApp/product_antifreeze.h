#ifndef PRODUCT_ANTIFREEZE_H
#define PRODUCT_ANTIFREEZE_H
#include <stdbool.h>
#include <stdint.h>
/* Initial engineering parameters; validate on the actual water circuit.
   This board controls circulation, not the external heater. */
#define APP_FROST_START10 20
#define APP_FROST_STOP10 50
#define APP_FROST_RUN_MS 180000u
#define APP_FROST_REST_MS 180000u
typedef enum {APP_FROST_OFF,APP_FROST_MONITOR,APP_FROST_RUN,APP_FROST_REST,APP_FROST_BLOCKED} AppFrostPhase;
typedef struct {
  AppFrostPhase phase;
  uint32_t since;
  bool demand;
} AppFrost;
void AppFrost_Update(AppFrost *,uint32_t,bool enabled,bool ambient_valid,int32_t ambient10,bool safe,bool ordinary_running);
void AppFrost_Pause(AppFrost *,uint32_t);
#endif

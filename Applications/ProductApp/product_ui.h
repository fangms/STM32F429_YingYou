#ifndef PRODUCT_UI_H
#define PRODUCT_UI_H
#include "product_control.h"
#include "display_surface.h"
#include "h863_protocol.h"
#include "ba111_protocol.h"
typedef enum { APP_NOTICE_NONE, APP_NOTICE_SAVED, APP_NOTICE_SAVE_FAILED, APP_NOTICE_RUNNING, APP_NOTICE_UNAVAILABLE, APP_NOTICE_BLOCKED, APP_NOTICE_STORAGE } AppNotice;
typedef enum {
  APP_SETTING_TEMPERATURE, APP_SETTING_DURATION, APP_SETTING_LANGUAGE, APP_SETTING_CARE,
  APP_SETTING_ORIENTATION, APP_SETTING_SLEEP, APP_SETTING_RADAR, APP_SETTING_PRESSURE, APP_SETTING_ANTIFREEZE, APP_SETTING_VERSION, APP_SETTING_BACK, APP_SETTING_COUNT
} AppSettingItem;
typedef struct {
  const AppControl *control;
  const AppInputs *inputs;
  AppSettings draft;
  uint32_t now,lora_at;
  unsigned selection;
  AppNotice notice;
  bool settings,editing,lora_seen,wifi_online;
  H863Date date;
  BA111Reading tds; /* Frozen for the entire rendered frame. */
} AppView;
bool AppUI_Draw(const AppView *view,volatile uint16_t *pixels,size_t bytes);
const char *AppUI_Reason(AppReason reason,bool english);
#endif

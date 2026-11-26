#ifndef PRODUCT_GRAPHICS_H
#define PRODUCT_GRAPHICS_H
#include "display_surface.h"
typedef enum {
  APP_FONT_TEXT, APP_FONT_TITLE, APP_FONT_NUMBER, APP_FONT_COMPACT, APP_FONT_VALUE,
  APP_FONT_CARE_TEXT, APP_FONT_CARE_STATUS, APP_FONT_CARE_TITLE, APP_FONT_CARE_NUMBER,
  APP_FONT_CARE_COMPACT, APP_FONT_CARE_UNIT, APP_FONT_CARE_VALUE, APP_FONT_COUNT
} AppFont;
typedef enum { APP_ICON_TDS=7, APP_ICON_COUNT=8 } AppIcon;
void AppGfx_SetService(void (*service)(void));
void AppGfx_Service(void);
unsigned AppGfx_Width(AppFont font,const char *text);
unsigned AppGfx_Text(const DisplaySurface *s,int x,int y,unsigned width,AppFont font,const char *text,uint16_t color);
void AppGfx_Icon(const DisplaySurface *s,unsigned icon,int x,int y,uint16_t color,bool care);
/* Dedicated 44px/48px assets for the portrait seven-icon status row. */
void AppGfx_PortraitIcon(const DisplaySurface *s,unsigned icon,int x,int y,uint16_t color,bool care);
void AppGfx_Round(const DisplaySurface *s,int x,int y,unsigned w,unsigned h,unsigned radius,uint16_t color);
#endif

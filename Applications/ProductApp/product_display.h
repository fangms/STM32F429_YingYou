#ifndef PRODUCT_DISPLAY_H
#define PRODUCT_DISPLAY_H
#include <stdbool.h>
#include <stdint.h>

/* Main-thread only. service must keep communication/protection alive without
   calling the display driver, drawing, or saving Flash recursively. */
void AppDisplay_Init(bool prerequisites_ok, void (*init_ltdc)(void),
                     bool (*draw)(unsigned frame), void (*service)(void));
void AppDisplay_Update(uint32_t now);
bool AppDisplay_Ready(void);
bool AppDisplay_Visible(void);
void AppDisplay_SetAwake(bool awake);
const char *AppDisplay_State(void);
#endif
